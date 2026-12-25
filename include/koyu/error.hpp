#pragma once

#include <cstdint>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace koyu {
    // Domain-specific error conditions not covered by std::errc.
    // Standard conditions (timed_out, permission_denied, invalid_argument,
    // operation_not_supported, operation_canceled) reuse std::errc directly.
    enum class errc : int {
        ok = 0,
        element_not_found,
        element_stale,
        pattern_not_supported,
        property_not_supported,
        remote_operation_unsupported,
        remote_operation_failed,
        input_blocked,
        window_error,
        clipboard_error,
        com_error,
        win32_error
    };

    [[nodiscard]] auto koyu_category() noexcept -> const std::error_category&;
    [[nodiscard]] auto hresult_category() noexcept -> const std::error_category&;
    [[nodiscard]] auto win32_category() noexcept -> const std::error_category&;

    [[nodiscard]] auto make_error_code(errc code) noexcept -> std::error_code;
    [[nodiscard]] auto make_error_condition(errc code) noexcept -> std::error_condition;
    [[nodiscard]] auto make_hresult_error_code(std::int32_t hr) noexcept -> std::error_code;
    [[nodiscard]] auto make_win32_error_code(std::uint32_t win32_error) noexcept -> std::error_code;

    [[noreturn]] auto throw_error(errc code, std::string_view context) -> void;
    [[noreturn]] auto throw_error(std::errc code, std::string_view context) -> void;
    [[noreturn]] auto throw_hresult(std::int32_t hr, std::string_view context) -> void;
    [[noreturn]] auto throw_win32(std::uint32_t win32_error, std::string_view context) -> void;
} // namespace koyu

template<>
struct std::is_error_condition_enum<koyu::errc> : std::true_type {};
