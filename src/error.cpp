#include <format>
#include <string>

#include <windows.h>
#include <objbase.h>
#include <UIAutomation.h>

#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>

namespace koyu {
    namespace {
        class koyu_error_category final : public std::error_category {
        public:
            [[nodiscard]] auto name() const noexcept -> const char* override {
                return "koyu";
            }

            [[nodiscard]] auto message(int condition) const -> std::string override {
                switch (static_cast<errc>(condition)) {
                    case errc::ok:
                        return "success";
                    case errc::element_not_found:
                        return "UI element not found";
                    case errc::element_stale:
                        return "UI element is no longer available";
                    case errc::pattern_not_supported:
                        return "UI Automation control pattern is not supported";
                    case errc::property_not_supported:
                        return "UI Automation property is not supported";
                    case errc::remote_operation_unsupported:
                        return "UI Automation Remote Operations are not supported";
                    case errc::remote_operation_failed:
                        return "UI Automation Remote Operation execution failed";
                    case errc::input_blocked:
                        return "input injection was blocked by the system or UIPI";
                    case errc::window_error:
                        return "window operation failed";
                    case errc::clipboard_error:
                        return "clipboard operation failed";
                    case errc::com_error:
                        return "COM / UI Automation error";
                    case errc::win32_error:
                        return "Win32 API error";
                }
                return std::format("unknown koyu error ({})", condition);
            }

            [[nodiscard]] auto equivalent(int code, const std::error_condition& condition) const noexcept -> bool override {
                if (default_error_condition(code) == condition) {
                    return true;
                }
                const auto semantic = static_cast<errc>(code);
                if (semantic == errc::pattern_not_supported || semantic == errc::property_not_supported
                    || semantic == errc::remote_operation_unsupported) {
                    return condition == std::errc::operation_not_supported;
                }
                return false;
            }
        };

        [[nodiscard]] auto map_hresult_to_condition(HRESULT hr) noexcept -> std::error_condition {
            if (SUCCEEDED(hr)) {
                return make_error_condition(errc::ok);
            }
            switch (static_cast<std::uint32_t>(hr)) {
                case static_cast<std::uint32_t>(UIA_E_ELEMENTNOTAVAILABLE):
                    return make_error_condition(errc::element_stale);
                case static_cast<std::uint32_t>(UIA_E_ELEMENTNOTENABLED):
                case static_cast<std::uint32_t>(E_INVALIDARG):
                    return std::make_error_condition(std::errc::invalid_argument);
                case static_cast<std::uint32_t>(UIA_E_NOTSUPPORTED):
                case static_cast<std::uint32_t>(E_NOINTERFACE):
                case static_cast<std::uint32_t>(E_NOTIMPL):
                    return make_error_condition(errc::pattern_not_supported);
                case static_cast<std::uint32_t>(UIA_E_TIMEOUT):
                case static_cast<std::uint32_t>(HRESULT_FROM_WIN32(ERROR_TIMEOUT)):
                case static_cast<std::uint32_t>(HRESULT_FROM_WIN32(WAIT_TIMEOUT)):
                    return std::make_error_condition(std::errc::timed_out);
                case static_cast<std::uint32_t>(E_ABORT):
                case static_cast<std::uint32_t>(HRESULT_FROM_WIN32(ERROR_CANCELLED)):
                    return std::make_error_condition(std::errc::operation_canceled);
                case static_cast<std::uint32_t>(E_ACCESSDENIED):
                    return std::make_error_condition(std::errc::permission_denied);
                default:
                    return make_error_condition(errc::com_error);
            }
        }

        [[nodiscard]] auto map_win32_to_condition(DWORD code) noexcept -> std::error_condition {
            switch (code) {
                case ERROR_SUCCESS:
                    return make_error_condition(errc::ok);
                case ERROR_ACCESS_DENIED:
                    return std::make_error_condition(std::errc::permission_denied);
                case ERROR_TIMEOUT:
                case WAIT_TIMEOUT:
                    return std::make_error_condition(std::errc::timed_out);
                case ERROR_CANCELLED:
                case ERROR_OPERATION_ABORTED:
                    return std::make_error_condition(std::errc::operation_canceled);
                case ERROR_INVALID_PARAMETER:
                case ERROR_INVALID_WINDOW_HANDLE:
                    return std::make_error_condition(std::errc::invalid_argument);
                default:
                    return make_error_condition(errc::win32_error);
            }
        }

        class hresult_error_category final : public std::error_category {
        public:
            [[nodiscard]] auto name() const noexcept -> const char* override {
                return "koyu.hresult";
            }

            [[nodiscard]] auto message(int code) const -> std::string override {
                const auto hr = static_cast<HRESULT>(code);
                std::string text = detail::format_system_message(static_cast<DWORD>(hr));
                if (text.empty()) {
                    return std::format("HRESULT 0x{:08X}", static_cast<std::uint32_t>(hr));
                }
                return std::format("{} (HRESULT 0x{:08X})", text, static_cast<std::uint32_t>(hr));
            }

            [[nodiscard]] auto default_error_condition(int code) const noexcept -> std::error_condition override {
                return map_hresult_to_condition(static_cast<HRESULT>(code));
            }

            [[nodiscard]] auto equivalent(int code, const std::error_condition& condition) const noexcept -> bool override {
                const std::error_condition mapped = default_error_condition(code);
                if (mapped == condition) {
                    return true;
                }
                if (mapped == make_error_condition(errc::pattern_not_supported)) {
                    return condition == std::errc::operation_not_supported;
                }
                return false;
            }
        };

        class win32_error_category final : public std::error_category {
        public:
            [[nodiscard]] auto name() const noexcept -> const char* override {
                return "koyu.win32";
            }

            [[nodiscard]] auto message(int code) const -> std::string override {
                const auto win32_code = static_cast<DWORD>(code);
                std::string text = detail::format_system_message(win32_code);
                if (text.empty()) {
                    return std::format("Win32 error {}", win32_code);
                }
                return std::format("{} (Win32 {})", text, win32_code);
            }

            [[nodiscard]] auto default_error_condition(int code) const noexcept -> std::error_condition override {
                return map_win32_to_condition(static_cast<DWORD>(code));
            }
        };
    } // namespace

    auto koyu_category() noexcept -> const std::error_category& {
        static const koyu_error_category instance;
        return instance;
    }

    auto hresult_category() noexcept -> const std::error_category& {
        static const hresult_error_category instance;
        return instance;
    }

    auto win32_category() noexcept -> const std::error_category& {
        static const win32_error_category instance;
        return instance;
    }

    auto make_error_code(errc code) noexcept -> std::error_code {
        return {static_cast<int>(code), koyu_category()};
    }

    auto make_error_condition(errc code) noexcept -> std::error_condition {
        return {static_cast<int>(code), koyu_category()};
    }

    auto make_hresult_error_code(std::int32_t hr) noexcept -> std::error_code {
        return {static_cast<int>(hr), hresult_category()};
    }

    auto make_win32_error_code(std::uint32_t win32_error) noexcept -> std::error_code {
        return {static_cast<int>(win32_error), win32_category()};
    }

    auto throw_error(errc code, std::string_view context) -> void {
        throw std::system_error(make_error_code(code), std::string(context));
    }

    auto throw_error(std::errc code, std::string_view context) -> void {
        throw std::system_error(std::make_error_code(code), std::string(context));
    }

    auto throw_hresult(std::int32_t hr, std::string_view context) -> void {
        throw std::system_error(make_hresult_error_code(hr), std::string(context));
    }

    auto throw_win32(std::uint32_t win32_error, std::string_view context) -> void {
        throw std::system_error(make_win32_error_code(win32_error), std::string(context));
    }
} // namespace koyu
