#include <algorithm>
#include <limits>
#include <string_view>

#include <windows.h>
#include <objbase.h>
#include <winstring.h>
#include <windows.ui.uiautomation.core.h>

#include <koyu/detail/context_state.hpp>
#include <koyu/detail/element_state.hpp>
#include <koyu/context.hpp>
#include <koyu/error.hpp>

namespace koyu {
    namespace {
        [[nodiscard]] auto probe_remote_operations_available() noexcept -> bool {
            constexpr std::wstring_view class_name = L"Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation";
            detail::unique_hstring class_id;
            if (FAILED(::WindowsCreateString(class_name.data(), static_cast<UINT32>(class_name.size()), class_id.put()))) {
                return false;
            }

            wil::com_ptr<IInspectable> inspectable;
            if (FAILED(::RoActivateInstance(class_id.get(), inspectable.put()))) {
                return false;
            }

            wil::com_ptr<ABI::Windows::UI::UIAutomation::Core::ICoreAutomationRemoteOperation> op;
            return inspectable.try_query_to(op.put()) && static_cast<bool>(op);
        }

        [[nodiscard]] auto clamp_timeout_ms(std::chrono::milliseconds value) noexcept -> DWORD {
            const auto count = std::max<std::int64_t>(value.count(), 0);
            const auto max_val = static_cast<std::int64_t>(std::numeric_limits<DWORD>::max());
            return static_cast<DWORD>(std::min<std::int64_t>(count, max_val));
        }

        [[nodiscard]] auto root_element(const std::shared_ptr<detail::automation_context_state>& state) -> ui_element {
            wil::com_ptr<IUIAutomationElement> root;
            detail::check_hr(state->automation->GetRootElement(root.put()), "GetRootElement failed");
            return ui_element(std::make_shared<detail::element_state>(state, std::move(root)));
        }

        // Coroutines take the shared state by value: the task may outlive the `automation_context` it came from.
        [[nodiscard]] auto find_from_desktop(std::shared_ptr<detail::automation_context_state> state, element_locator locator)
            -> execution::task<ui_element> {
            const auto root = co_await detail::async_on_mta([&state]() { return root_element(state); });
            co_return co_await root.async_find(std::move(locator));
        }

        [[nodiscard]] auto wait_from_desktop(std::shared_ptr<detail::automation_context_state> state,
                                             element_locator locator,
                                             std::chrono::milliseconds poll_interval) -> execution::task<ui_element> {
            const auto root = co_await detail::async_on_mta([&state]() { return root_element(state); });
            co_return co_await root.async_wait_for(std::move(locator), poll_interval);
        }
    } // namespace

    namespace detail {
        auto element_from_hwnd(const std::shared_ptr<automation_context_state>& context, std::uintptr_t hwnd) -> ui_element {
            wil::com_ptr<IUIAutomationElement> element;
            check_hr(context->automation->ElementFromHandle(reinterpret_cast<UIA_HWND>(hwnd), element.put()),
                     "ElementFromHandle failed");
            if (!element) {
                throw_error(errc::element_not_found, "no UI element for window handle");
            }
            return ui_element(std::make_shared<element_state>(context, std::move(element)));
        }
    } // namespace detail

    automation_context::automation_context(context_options options) :
        state_(std::make_shared<detail::automation_context_state>(options)) {
        if (state_->options.enable_per_monitor_v2_dpi) {
            state_->dpi_result = enable_per_monitor_v2_dpi_awareness();
        }

        detail::run_on_mta([this]() {
            HRESULT hr =
                ::CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(state_->automation.put()));
            if (FAILED(hr)) {
                hr = ::CoCreateInstance(
                    CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(state_->automation.put()));
                detail::check_hr(hr, "CoCreateInstance(CUIAutomation) failed");
            }

            if (state_->automation.try_query_to(state_->automation6.put())) {
                state_->uia_version = 6U;
            }
            else if (wil::com_ptr<IUIAutomation2> auto2; state_->automation.try_query_to(auto2.put())) {
                state_->uia_version = 2U;
            }

            if (wil::com_ptr<IUIAutomation2> auto2; state_->automation.try_query_to(auto2.put())) {
                (void)auto2->put_ConnectionTimeout(clamp_timeout_ms(state_->options.connection_timeout));
                (void)auto2->put_TransactionTimeout(clamp_timeout_ms(state_->options.transaction_timeout));
            }

            state_->remote_operations_available = probe_remote_operations_available();
        });
    }

    auto automation_context::options() const noexcept -> const context_options& {
        return state_->options;
    }

    auto automation_context::dpi_result() const noexcept -> dpi_awareness_result {
        return state_->dpi_result;
    }

    auto automation_context::uia_interface_version() const noexcept -> std::uint32_t {
        return state_->uia_version;
    }

    auto automation_context::is_remote_operations_available() const noexcept -> bool {
        return state_->remote_operations_available;
    }

    auto automation_context::scheduler() const -> execution::parallel_scheduler {
        return execution::get_parallel_scheduler();
    }

    auto automation_context::desktop() const -> ui_element {
        return detail::run_on_mta([this]() { return root_element(state_); });
    }

    auto automation_context::focused_element() const -> ui_element {
        return detail::run_on_mta([&state = state_]() {
            wil::com_ptr<IUIAutomationElement> focused;
            detail::check_hr(state->automation->GetFocusedElement(focused.put()), "GetFocusedElement failed");
            if (!focused) {
                throw_error(errc::element_not_found, "no element currently has keyboard focus");
            }
            return ui_element(std::make_shared<detail::element_state>(state, std::move(focused)));
        });
    }

    auto automation_context::element_from_point(point pt) const -> ui_element {
        return detail::run_on_mta([&state = state_, pt]() {
            const POINT native_pt{.x = pt.x, .y = pt.y};
            wil::com_ptr<IUIAutomationElement> element;
            detail::check_hr(state->automation->ElementFromPoint(native_pt, element.put()), "ElementFromPoint failed");
            if (!element) {
                throw_error(errc::element_not_found, "no UI element at specified point");
            }
            return ui_element(std::make_shared<detail::element_state>(state, std::move(element)));
        });
    }

    auto automation_context::element_from_hwnd(std::uintptr_t hwnd) const -> ui_element {
        return detail::run_on_mta([this, hwnd]() { return detail::element_from_hwnd(state_, hwnd); });
    }

    auto automation_context::find(const element_locator& locator) const -> ui_element {
        return desktop().find(locator);
    }

    auto automation_context::try_find(const element_locator& locator) const -> std::optional<ui_element> {
        return desktop().try_find(locator);
    }

    auto automation_context::find_all(const element_locator& locator, std::size_t limit) const -> std::vector<ui_element> {
        return desktop().find_all(locator, limit);
    }

    auto automation_context::wait_for(const element_locator& locator,
                                      std::chrono::milliseconds timeout,
                                      std::chrono::milliseconds poll_interval) const -> ui_element {
        return desktop().wait_for(locator, timeout, poll_interval);
    }

    auto automation_context::async_find(element_locator locator) const -> execution::task<ui_element> {
        return find_from_desktop(state_, std::move(locator));
    }

    auto automation_context::async_wait_for(element_locator locator, std::chrono::milliseconds poll_interval) const
        -> execution::task<ui_element> {
        return wait_from_desktop(state_, std::move(locator), poll_interval);
    }
} // namespace koyu
