#include <array>
#include <string>
#include <utility>
#include <vector>

#include <windows.h>
#include <wil/resource.h>

#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>
#include <koyu/window.hpp>

namespace koyu::window {
    namespace {
        [[nodiscard]] auto require_hwnd(std::uintptr_t raw_hwnd) -> HWND {
            auto* hwnd = reinterpret_cast<HWND>(raw_hwnd);
            if (hwnd == nullptr || ::IsWindow(hwnd) == FALSE) {
                throw_error(std::errc::invalid_argument, "window handle is invalid or destroyed");
            }
            return hwnd;
        }

        [[nodiscard]] auto read_window_title(HWND hwnd) -> std::string {
            const int len = ::GetWindowTextLengthW(hwnd);
            if (len <= 0) {
                return {};
            }
            std::wstring buf(static_cast<std::size_t>(len) + 1U, L'\0');
            const int written = ::GetWindowTextW(hwnd, buf.data(), len + 1);
            if (written <= 0) {
                return {};
            }
            buf.resize(static_cast<std::size_t>(written));
            return detail::wide_to_utf8(buf);
        }

        [[nodiscard]] auto read_window_class(HWND hwnd) -> std::string {
            std::array<wchar_t, 256> buf{};
            const int written = ::GetClassNameW(hwnd, buf.data(), static_cast<int>(buf.size()));
            if (written <= 0) {
                return {};
            }
            return detail::wide_to_utf8(std::wstring_view{buf.data(), static_cast<std::size_t>(written)});
        }

        [[nodiscard]] auto query_process_image_path(DWORD pid) -> std::string {
            if (pid == 0U) {
                return {};
            }
            const wil::unique_handle proc(::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
            if (!proc) {
                return {};
            }
            std::wstring buf(1024U, L'\0');
            auto size = static_cast<DWORD>(buf.size());
            if (::QueryFullProcessImageNameW(proc.get(), 0U, buf.data(), &size) == FALSE) {
                return {};
            }
            buf.resize(static_cast<std::size_t>(size));
            return detail::wide_to_utf8(buf);
        }

        [[nodiscard]] auto query_window_info(HWND hwnd) -> window_info {
            window_info out;
            out.hwnd = reinterpret_cast<std::uintptr_t>(hwnd);
            out.title = read_window_title(hwnd);
            out.class_name = read_window_class(hwnd);

            DWORD pid = 0;
            const DWORD tid = ::GetWindowThreadProcessId(hwnd, &pid);
            out.process_id = pid;
            out.thread_id = tid;
            out.executable_path = query_process_image_path(pid);

            RECT win_rect{};
            if (::GetWindowRect(hwnd, &win_rect) != FALSE) {
                out.bounds = rect{
                    .left = win_rect.left,
                    .top = win_rect.top,
                    .right = win_rect.right,
                    .bottom = win_rect.bottom,
                };
            }

            RECT cli_rect{};
            if (::GetClientRect(hwnd, &cli_rect) != FALSE) {
                POINT tl{.x = cli_rect.left, .y = cli_rect.top};
                POINT br{.x = cli_rect.right, .y = cli_rect.bottom};
                (void)::ClientToScreen(hwnd, &tl);
                (void)::ClientToScreen(hwnd, &br);
                out.client_bounds = rect{.left = tl.x, .top = tl.y, .right = br.x, .bottom = br.y};
            }

            out.is_visible = ::IsWindowVisible(hwnd) != FALSE;
            out.is_minimized = ::IsIconic(hwnd) != FALSE;
            out.is_maximized = ::IsZoomed(hwnd) != FALSE;
            const LONG_PTR ex_style = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            out.is_topmost = (ex_style & WS_EX_TOPMOST) != 0;
            out.is_foreground = ::GetForegroundWindow() == hwnd;
            out.is_elevated = is_elevated_process(pid);
            return out;
        }

        struct enum_context {
            const window_enum_options* options = nullptr;
            std::vector<window_info>* results = nullptr;
        };

        auto CALLBACK enum_windows_proc(HWND hwnd, LPARAM lparam) -> BOOL {
            auto* ctx = reinterpret_cast<enum_context*>(lparam);
            if (ctx == nullptr || ctx->options == nullptr || ctx->results == nullptr) {
                return FALSE;
            }
            const auto& opts = *ctx->options;

            if (opts.visible_only && ::IsWindowVisible(hwnd) == FALSE) {
                return TRUE;
            }

            if (opts.process_id.has_value()) {
                DWORD pid = 0;
                (void)::GetWindowThreadProcessId(hwnd, &pid);
                if (pid != *opts.process_id) {
                    return TRUE;
                }
            }

            if (opts.class_name.has_value()) {
                if (read_window_class(hwnd) != *opts.class_name) {
                    return TRUE;
                }
            }

            const std::string title = read_window_title(hwnd);
            if (opts.titled_only && title.empty()) {
                return TRUE;
            }
            if (opts.title_contains.has_value() && title.find(*opts.title_contains) == std::string::npos) {
                return TRUE;
            }

            try {
                ctx->results->push_back(query_window_info(hwnd));
            }
            catch (...) {
                return TRUE;
            }
            return TRUE;
        }
    } // namespace

    auto enumerate(const window_enum_options& options) -> std::vector<window_info> {
        std::vector<window_info> results;
        enum_context ctx{.options = &options, .results = &results};
        if (::EnumWindows(&enum_windows_proc, reinterpret_cast<LPARAM>(&ctx)) == FALSE) {
            throw_win32(::GetLastError(), "EnumWindows failed");
        }
        return results;
    }

    auto info(std::uintptr_t hwnd) -> window_info {
        return query_window_info(require_hwnd(hwnd));
    }

    auto foreground() -> std::optional<window_info> {
        HWND fg = ::GetForegroundWindow();
        if (fg == nullptr || ::IsWindow(fg) == FALSE) {
            return std::nullopt;
        }
        return query_window_info(fg);
    }

    auto exists(std::uintptr_t hwnd) noexcept -> bool {
        auto* native = reinterpret_cast<HWND>(hwnd);
        return native != nullptr && ::IsWindow(native) != FALSE;
    }

    auto is_elevated_process(std::uint32_t process_id) noexcept -> bool {
        if (process_id == 0U) {
            return false;
        }
        const wil::unique_handle proc(::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id));
        if (!proc) {
            return ::GetLastError() == ERROR_ACCESS_DENIED;
        }
        wil::unique_handle token;
        if (::OpenProcessToken(proc.get(), TOKEN_QUERY, token.put()) == FALSE) {
            return false;
        }
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        if (::GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &size) == FALSE) {
            return false;
        }
        return elevation.TokenIsElevated != 0U;
    }

    auto activate(std::uintptr_t hwnd) -> void {
        HWND target = require_hwnd(hwnd);
        if (::IsIconic(target) != FALSE) {
            (void)::ShowWindow(target, SW_RESTORE);
        }
        if (::SetForegroundWindow(target) != FALSE) {
            return;
        }

        // AttachThreadInput fallback when foreground lock prevents direct SetForegroundWindow.
        HWND fg = ::GetForegroundWindow();
        const DWORD fg_tid = fg != nullptr ? ::GetWindowThreadProcessId(fg, nullptr) : 0U;
        const DWORD target_tid = ::GetWindowThreadProcessId(target, nullptr);
        const DWORD cur_tid = ::GetCurrentThreadId();

        const bool attached_fg = (fg_tid != 0U && fg_tid != cur_tid) && (::AttachThreadInput(cur_tid, fg_tid, TRUE) != FALSE);
        const bool attached_target =
            (target_tid != 0U && target_tid != cur_tid) && (::AttachThreadInput(cur_tid, target_tid, TRUE) != FALSE);

        (void)::BringWindowToTop(target);
        (void)::ShowWindow(target, SW_SHOW);
        (void)::SetForegroundWindow(target);

        if (attached_target) {
            (void)::AttachThreadInput(cur_tid, target_tid, FALSE);
        }
        if (attached_fg) {
            (void)::AttachThreadInput(cur_tid, fg_tid, FALSE);
        }
    }

    auto minimize(std::uintptr_t hwnd) -> void {
        (void)::ShowWindow(require_hwnd(hwnd), SW_MINIMIZE);
    }

    auto maximize(std::uintptr_t hwnd) -> void {
        (void)::ShowWindow(require_hwnd(hwnd), SW_MAXIMIZE);
    }

    auto restore(std::uintptr_t hwnd) -> void {
        (void)::ShowWindow(require_hwnd(hwnd), SW_RESTORE);
    }

    auto close(std::uintptr_t hwnd) -> void {
        if (::PostMessageW(require_hwnd(hwnd), WM_CLOSE, 0, 0) == FALSE) {
            throw_win32(::GetLastError(), "PostMessageW(WM_CLOSE) failed");
        }
    }

    auto set_topmost(std::uintptr_t hwnd, bool topmost) -> void {
        HWND insert_after = topmost ? HWND_TOPMOST : HWND_NOTOPMOST;
        if (::SetWindowPos(require_hwnd(hwnd), insert_after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) == FALSE) {
            throw_win32(::GetLastError(), "SetWindowPos(topmost) failed");
        }
    }

    auto move_resize(std::uintptr_t hwnd, rect bounds) -> void {
        if (::SetWindowPos(require_hwnd(hwnd),
                           nullptr,
                           bounds.left,
                           bounds.top,
                           bounds.width(),
                           bounds.height(),
                           SWP_NOZORDER | SWP_NOACTIVATE)
            == FALSE) {
            throw_win32(::GetLastError(), "SetWindowPos(move_resize) failed");
        }
    }
} // namespace koyu::window
