#include <cstring>
#include <thread>

#include <windows.h>

#include <koyu/detail/utf8.hpp>
#include <koyu/clipboard.hpp>
#include <koyu/error.hpp>

namespace koyu::clipboard {
    namespace {
        class clipboard_guard {
        public:
            explicit clipboard_guard(std::chrono::milliseconds timeout) {
                const auto deadline = std::chrono::steady_clock::now() + timeout;
                while (true) {
                    if (::OpenClipboard(nullptr) != FALSE) {
                        opened_ = true;
                        return;
                    }
                    const DWORD err = ::GetLastError();
                    if (std::chrono::steady_clock::now() >= deadline) {
                        throw_win32(err, "OpenClipboard failed");
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds{10});
                }
            }

            clipboard_guard(const clipboard_guard&) = delete;

            clipboard_guard(clipboard_guard&&) = delete;

        public:
            ~clipboard_guard() noexcept {
                if (opened_) {
                    ::CloseClipboard();
                }
            }

        public:
            auto operator=(const clipboard_guard&) -> clipboard_guard& = delete;

            auto operator=(clipboard_guard&&) -> clipboard_guard& = delete;

        private:
            bool opened_ = false;
        };

        class global_lock_guard {
        public:
            explicit global_lock_guard(HGLOBAL handle) noexcept :
                handle_(handle), ptr_(handle != nullptr ? ::GlobalLock(handle) : nullptr) {
            }

            global_lock_guard(const global_lock_guard&) = delete;

            global_lock_guard(global_lock_guard&&) = delete;

        public:
            ~global_lock_guard() noexcept {
                if (ptr_ != nullptr) {
                    ::GlobalUnlock(handle_);
                }
            }

        public:
            auto operator=(const global_lock_guard&) -> global_lock_guard& = delete;

            auto operator=(global_lock_guard&&) -> global_lock_guard& = delete;

        public:
            [[nodiscard]] auto data() const noexcept -> void* {
                return ptr_;
            }

        private:
            HGLOBAL handle_ = nullptr;
            void* ptr_ = nullptr;
        };
    } // namespace

    auto has_text() -> bool {
        return ::IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
    }

    auto get_text(std::chrono::milliseconds retry_timeout) -> std::optional<std::string> {
        if (!has_text()) {
            return std::nullopt;
        }
        const clipboard_guard guard(retry_timeout);
        HANDLE data_handle = ::GetClipboardData(CF_UNICODETEXT);
        if (data_handle == nullptr) {
            return std::nullopt;
        }

        const global_lock_guard lock(data_handle);
        if (lock.data() == nullptr) {
            throw_win32(::GetLastError(), "GlobalLock failed while reading clipboard");
        }
        const auto* wide_ptr = static_cast<const wchar_t*>(lock.data());
        return detail::wide_to_utf8(wide_ptr);
    }

    auto set_text(std::string_view utf8, std::chrono::milliseconds retry_timeout) -> void {
        const std::wstring wide = detail::utf8_to_wide(utf8);
        const std::size_t bytes = (wide.size() + 1U) * sizeof(wchar_t);

        const clipboard_guard guard(retry_timeout);
        if (::EmptyClipboard() == FALSE) {
            throw_win32(::GetLastError(), "EmptyClipboard failed");
        }

        HGLOBAL mem = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (mem == nullptr) {
            throw_win32(::GetLastError(), "GlobalAlloc failed for clipboard text");
        }

        {
            const global_lock_guard lock(mem);
            if (lock.data() == nullptr) {
                const DWORD err = ::GetLastError();
                ::GlobalFree(mem);
                throw_win32(err, "GlobalLock failed for clipboard text");
            }
            std::memcpy(lock.data(), wide.c_str(), bytes);
        }

        if (::SetClipboardData(CF_UNICODETEXT, mem) == nullptr) {
            const DWORD err = ::GetLastError();
            ::GlobalFree(mem);
            throw_win32(err, "SetClipboardData failed");
        }
    }

    auto clear(std::chrono::milliseconds retry_timeout) -> void {
        const clipboard_guard guard(retry_timeout);
        if (::EmptyClipboard() == FALSE) {
            throw_win32(::GetLastError(), "EmptyClipboard failed");
        }
    }
} // namespace koyu::clipboard
