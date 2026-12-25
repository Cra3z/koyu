#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <windows.h>
#include <oleauto.h>
#include <wil/resource.h>

namespace koyu::detail {
    [[nodiscard]] inline auto utf8_to_wide(std::string_view utf8) -> std::wstring {
        if (utf8.empty()) {
            return {};
        }
        if (utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return {};
        }

        const int required = ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (required <= 0) {
            return {};
        }

        std::wstring result(static_cast<std::size_t>(required), L'\0');
        const int written =
            ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), result.data(), required);
        if (written <= 0) {
            return {};
        }
        return result;
    }

    [[nodiscard]] inline auto wide_to_utf8(std::wstring_view wide) -> std::string {
        if (wide.empty()) {
            return {};
        }
        if (wide.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return {};
        }

        const int required =
            ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
        if (required <= 0) {
            return {};
        }

        std::string result(static_cast<std::size_t>(required), '\0');
        const int written = ::WideCharToMultiByte(
            CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), result.data(), required, nullptr, nullptr);
        if (written <= 0) {
            return {};
        }
        return result;
    }

    [[nodiscard]] inline auto bstr_to_utf8(BSTR bstr) -> std::string {
        if (bstr == nullptr) {
            return {};
        }
        const UINT len = ::SysStringLen(bstr);
        if (len == 0U) {
            return {};
        }
        return wide_to_utf8(std::wstring_view{bstr, static_cast<std::size_t>(len)});
    }

    [[nodiscard]] inline auto utf8_to_bstr(std::string_view utf8) -> wil::unique_bstr {
        const std::wstring wide = utf8_to_wide(utf8);
        return wil::make_bstr_nothrow(wide.c_str());
    }

    [[nodiscard]] inline auto format_system_message(DWORD code) -> std::string {
        LPWSTR raw_buffer = nullptr;
        const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
        const DWORD chars = ::FormatMessageW(
            flags, nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), reinterpret_cast<LPWSTR>(&raw_buffer), 0, nullptr);

        wil::unique_hlocal_ptr<WCHAR> guard(raw_buffer);
        if (chars == 0U || raw_buffer == nullptr) {
            return {};
        }

        std::wstring_view msg(raw_buffer, static_cast<std::size_t>(chars));
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) {
            msg.remove_suffix(1);
        }
        return wide_to_utf8(msg);
    }
} // namespace koyu::detail
