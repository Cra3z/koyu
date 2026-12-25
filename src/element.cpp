#include <algorithm>
#include <chrono>
#include <exception>
#include <format>
#include <tuple>
#include <utility>

#include <koyu/detail/classic_uia_engine.hpp>
#include <koyu/detail/com_helpers.hpp>
#include <koyu/detail/element_state.hpp>
#include <koyu/detail/utf8.hpp>
#include <koyu/element.hpp>
#include <koyu/error.hpp>

namespace koyu {
    namespace {
        auto require_valid(const std::shared_ptr<detail::element_state>& state) -> void {
            if (!state || !state->context || !state->element) {
                throw_error(std::errc::invalid_argument, "ui_element handle is empty");
            }
        }

        [[nodiscard]] auto wrap_element(const std::shared_ptr<detail::automation_context_state>& ctx,
                                        wil::com_ptr<IUIAutomationElement> raw) -> ui_element {
            return ui_element(std::make_shared<detail::element_state>(ctx, std::move(raw)));
        }

        [[nodiscard]] auto describe_locator(const element_locator& locator) -> std::string {
            std::string desc = "locator{";
            bool first = true;
            auto append = [&](std::string_view key, std::string_view val) {
                if (!first) {
                    desc += ", ";
                }
                first = false;
                desc += std::format("{}=\"{}\"", key, val);
            };
            if (locator.name.has_value()) {
                append("name", *locator.name);
            }
            if (locator.name_contains.has_value()) {
                append("name_contains", *locator.name_contains);
            }
            if (locator.automation_id.has_value()) {
                append("automation_id", *locator.automation_id);
            }
            if (locator.class_name.has_value()) {
                append("class_name", *locator.class_name);
            }
            if (locator.type.has_value()) {
                append("type", to_string(*locator.type));
            }
            if (locator.process_id.has_value()) {
                append("process_id", std::to_string(*locator.process_id));
            }
            desc += "}";
            return desc;
        }

        // The search helpers below must be called in the MTA. On a stop request they return early with no matches.
        [[nodiscard]] auto find_matches(const std::shared_ptr<detail::element_state>& state,
                                        const element_locator& locator,
                                        std::size_t limit,
                                        execution::inplace_stop_token stop) -> std::vector<ui_element> {
            require_valid(state);
            auto raw_matches =
                detail::find_elements_iterative(state->context->automation.get(), state->element.get(), locator, limit, stop);
            std::vector<ui_element> out;
            out.reserve(raw_matches.size());
            for (auto& raw : raw_matches) {
                out.push_back(wrap_element(state->context, std::move(raw)));
            }
            return out;
        }

        [[nodiscard]] auto try_find_first(const std::shared_ptr<detail::element_state>& state,
                                          const element_locator& locator,
                                          execution::inplace_stop_token stop) -> std::optional<ui_element> {
            auto matches = find_matches(state, locator, locator.index + 1U, stop);
            if (matches.size() <= locator.index) {
                return std::nullopt;
            }
            return std::move(matches[locator.index]);
        }

        [[nodiscard]] auto find_first(const std::shared_ptr<detail::element_state>& state,
                                      const element_locator& locator,
                                      execution::inplace_stop_token stop) -> ui_element {
            auto found = try_find_first(state, locator, stop);
            if (!found.has_value()) {
                throw_error(errc::element_not_found, std::format("element not found for {}", describe_locator(locator)));
            }
            return *std::move(found);
        }

        [[nodiscard]] auto poll_until_found(std::shared_ptr<detail::element_state> state,
                                            element_locator locator,
                                            std::chrono::milliseconds poll_interval) -> execution::task<ui_element> {
            while (true) {
                auto found = co_await detail::async_on_mta(
                    [&](execution::inplace_stop_token stop) { return try_find_first(state, locator, stop); });
                if (found.has_value()) {
                    co_return *std::move(found);
                }
                co_await resume_after(std::max(poll_interval, std::chrono::milliseconds{10}));
            }
        }
    } // namespace

    ui_element::ui_element(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto ui_element::properties() const -> element_properties {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            return detail::read_live_properties(state->context->automation.get(), state->element.get(), true);
        });
    }

    auto ui_element::name() const -> std::string {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            wil::unique_bstr bstr;
            detail::check_hr(state->element->get_CurrentName(bstr.put()), "get_CurrentName failed");
            return detail::bstr_to_utf8(bstr.get());
        });
    }

    auto ui_element::automation_id() const -> std::string {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            wil::unique_bstr bstr;
            detail::check_hr(state->element->get_CurrentAutomationId(bstr.put()), "get_CurrentAutomationId failed");
            return detail::bstr_to_utf8(bstr.get());
        });
    }

    auto ui_element::class_name() const -> std::string {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            wil::unique_bstr bstr;
            detail::check_hr(state->element->get_CurrentClassName(bstr.put()), "get_CurrentClassName failed");
            return detail::bstr_to_utf8(bstr.get());
        });
    }

    auto ui_element::type() const -> control_type {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            CONTROLTYPEID ctype = 0;
            detail::check_hr(state->element->get_CurrentControlType(&ctype), "get_CurrentControlType failed");
            return static_cast<control_type>(ctype);
        });
    }

    auto ui_element::bounding_rect() const -> rect {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            RECT native_rect{};
            detail::check_hr(state->element->get_CurrentBoundingRectangle(&native_rect), "get_CurrentBoundingRectangle failed");
            return rect{
                .left = native_rect.left,
                .top = native_rect.top,
                .right = native_rect.right,
                .bottom = native_rect.bottom,
            };
        });
    }

    auto ui_element::clickable_point() const -> std::optional<point> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() -> std::optional<point> {
            POINT pt{};
            BOOL got_clickable = FALSE;
            const HRESULT hr = state->element->GetClickablePoint(&pt, &got_clickable);
            if (FAILED(hr)) {
                detail::check_hr(hr, "GetClickablePoint failed");
            }
            if (got_clickable == FALSE) {
                return std::nullopt;
            }
            return point{.x = pt.x, .y = pt.y};
        });
    }

    auto ui_element::process_id() const -> std::uint32_t {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            int pid = 0;
            detail::check_hr(state->element->get_CurrentProcessId(&pid), "get_CurrentProcessId failed");
            return pid > 0 ? static_cast<std::uint32_t>(pid) : 0U;
        });
    }

    auto ui_element::native_window_handle() const -> std::uintptr_t {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            UIA_HWND hwnd = nullptr;
            detail::check_hr(state->element->get_CurrentNativeWindowHandle(&hwnd), "get_CurrentNativeWindowHandle failed");
            return reinterpret_cast<std::uintptr_t>(hwnd);
        });
    }

    auto ui_element::is_enabled() const -> bool {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            BOOL value = FALSE;
            detail::check_hr(state->element->get_CurrentIsEnabled(&value), "get_CurrentIsEnabled failed");
            return value != FALSE;
        });
    }

    auto ui_element::is_offscreen() const -> bool {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            BOOL value = FALSE;
            detail::check_hr(state->element->get_CurrentIsOffscreen(&value), "get_CurrentIsOffscreen failed");
            return value != FALSE;
        });
    }

    auto ui_element::has_keyboard_focus() const -> bool {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            BOOL value = FALSE;
            detail::check_hr(state->element->get_CurrentHasKeyboardFocus(&value), "get_CurrentHasKeyboardFocus failed");
            return value != FALSE;
        });
    }

    auto ui_element::is_keyboard_focusable() const -> bool {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() {
            BOOL value = FALSE;
            detail::check_hr(state->element->get_CurrentIsKeyboardFocusable(&value), "get_CurrentIsKeyboardFocusable failed");
            return value != FALSE;
        });
    }

    auto ui_element::runtime_id() const -> std::vector<std::int32_t> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_]() { return detail::read_runtime_id(state->element.get()); });
    }

    auto ui_element::supported_patterns() const -> std::vector<pattern_id> {
        return properties().supported_patterns;
    }

    auto ui_element::supports_pattern(pattern_id id) const -> bool {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, id]() {
            wil::com_ptr<IUnknown> pat;
            const HRESULT hr = state->element->GetCurrentPattern(static_cast<PATTERNID>(id), pat.put());
            return SUCCEEDED(hr) && static_cast<bool>(pat);
        });
    }

    auto ui_element::is_alive() const noexcept -> bool {
        if (!state_ || !state_->context || !state_->element) {
            return false;
        }
        try {
            return detail::run_on_mta([&state = state_]() noexcept {
                int pid = 0;
                return SUCCEEDED(state->element->get_CurrentProcessId(&pid));
            });
        }
        catch (...) {
            return false;
        }
    }

    auto ui_element::same_as(const ui_element& other) const -> bool {
        if (!valid() || !other.valid()) {
            return valid() == other.valid();
        }
        return detail::run_on_mta([&left = state_, &right = other.state_]() {
            BOOL same = FALSE;
            detail::check_hr(left->context->automation->CompareElements(left->element.get(), right->element.get(), &same),
                             "CompareElements failed");
            return same != FALSE;
        });
    }

    auto ui_element::set_focus() const -> void {
        require_valid(state_);
        detail::run_on_mta([&state = state_]() { detail::check_hr(state->element->SetFocus(), "SetFocus failed"); });
    }

    auto ui_element::parent(tree_view view) const -> std::optional<ui_element> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, view]() -> std::optional<ui_element> {
            auto walker = detail::get_tree_walker(state->context->automation.get(), view);
            wil::com_ptr<IUIAutomationElement> res;
            detail::check_hr(walker->GetParentElement(state->element.get(), res.put()), "GetParentElement failed");
            if (!res) {
                return std::nullopt;
            }
            return wrap_element(state->context, std::move(res));
        });
    }

    auto ui_element::children(tree_view view) const -> std::vector<ui_element> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, view]() {
            auto walker = detail::get_tree_walker(state->context->automation.get(), view);
            std::vector<ui_element> result;
            wil::com_ptr<IUIAutomationElement> child;
            if (FAILED(walker->GetFirstChildElement(state->element.get(), child.put())) || !child) {
                return result;
            }
            while (child) {
                wil::com_ptr<IUIAutomationElement> next;
                (void)walker->GetNextSiblingElement(child.get(), next.put());
                result.push_back(wrap_element(state->context, std::move(child)));
                child = std::move(next);
            }
            return result;
        });
    }

    auto ui_element::first_child(tree_view view) const -> std::optional<ui_element> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, view]() -> std::optional<ui_element> {
            auto walker = detail::get_tree_walker(state->context->automation.get(), view);
            wil::com_ptr<IUIAutomationElement> res;
            detail::check_hr(walker->GetFirstChildElement(state->element.get(), res.put()), "GetFirstChildElement failed");
            if (!res) {
                return std::nullopt;
            }
            return wrap_element(state->context, std::move(res));
        });
    }

    auto ui_element::next_sibling(tree_view view) const -> std::optional<ui_element> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, view]() -> std::optional<ui_element> {
            auto walker = detail::get_tree_walker(state->context->automation.get(), view);
            wil::com_ptr<IUIAutomationElement> res;
            detail::check_hr(walker->GetNextSiblingElement(state->element.get(), res.put()), "GetNextSiblingElement failed");
            if (!res) {
                return std::nullopt;
            }
            return wrap_element(state->context, std::move(res));
        });
    }

    auto ui_element::previous_sibling(tree_view view) const -> std::optional<ui_element> {
        require_valid(state_);
        return detail::run_on_mta([&state = state_, view]() -> std::optional<ui_element> {
            auto walker = detail::get_tree_walker(state->context->automation.get(), view);
            wil::com_ptr<IUIAutomationElement> res;
            detail::check_hr(walker->GetPreviousSiblingElement(state->element.get(), res.put()),
                             "GetPreviousSiblingElement failed");
            if (!res) {
                return std::nullopt;
            }
            return wrap_element(state->context, std::move(res));
        });
    }

    auto ui_element::find(const element_locator& locator) const -> ui_element {
        return detail::run_on_mta([&]() { return find_first(state_, locator, {}); });
    }

    auto ui_element::try_find(const element_locator& locator) const -> std::optional<ui_element> {
        return detail::run_on_mta([&]() { return try_find_first(state_, locator, {}); });
    }

    auto ui_element::find_all(const element_locator& locator, std::size_t limit) const -> std::vector<ui_element> {
        return detail::run_on_mta([&]() { return find_matches(state_, locator, limit, {}); });
    }

    auto ui_element::wait_for(const element_locator& locator,
                              std::chrono::milliseconds timeout,
                              std::chrono::milliseconds poll_interval) const -> ui_element {
        // `sync_wait` provides no stop token, so the result is always engaged.
        return std::get<0>(*execution::sync_wait(detail::wait_for_within(*this, locator, timeout, poll_interval)));
    }

    auto ui_element::async_find(element_locator locator) const -> execution::task<ui_element> {
        return detail::async_on_mta([state = state_, loc = std::move(locator)](execution::inplace_stop_token stop) {
            return find_first(state, loc, stop);
        });
    }

    auto ui_element::async_try_find(element_locator locator) const -> execution::task<std::optional<ui_element>> {
        return detail::async_on_mta([state = state_, loc = std::move(locator)](execution::inplace_stop_token stop) {
            return try_find_first(state, loc, stop);
        });
    }

    auto ui_element::async_find_all(element_locator locator, std::size_t limit) const
        -> execution::task<std::vector<ui_element>> {
        return detail::async_on_mta([state = state_, loc = std::move(locator), limit](execution::inplace_stop_token stop) {
            return find_matches(state, loc, limit, stop);
        });
    }

    auto ui_element::async_wait_for(element_locator locator, std::chrono::milliseconds poll_interval) const
        -> execution::task<ui_element> {
        return poll_until_found(state_, std::move(locator), poll_interval);
    }

    namespace detail {
        auto wait_for_within(ui_element root,
                             element_locator locator,
                             std::chrono::milliseconds timeout,
                             std::chrono::milliseconds poll_interval) -> execution::task<ui_element> {
            auto context = std::format("waiting for {}", describe_locator(locator));
            if (timeout <= std::chrono::milliseconds{0}) {
                auto found = co_await root.async_try_find(std::move(locator));
                if (!found.has_value()) {
                    std::rethrow_exception(timed_out_error(timeout, context));
                }
                co_return *std::move(found);
            }
            co_return co_await with_timeout(root.async_wait_for(std::move(locator), poll_interval), timeout, std::move(context));
        }
    } // namespace detail
} // namespace koyu
