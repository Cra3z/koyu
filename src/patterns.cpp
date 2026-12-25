#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <utility>

#include <koyu/detail/com_helpers.hpp>
#include <koyu/detail/element_state.hpp>
#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>
#include <koyu/patterns.hpp>

namespace koyu {
    namespace detail {
        struct text_range_state {
            text_range_state(std::shared_ptr<automation_context_state> ctx, wil::com_ptr<IUIAutomationTextRange> rng) noexcept :
                context(std::move(ctx)), range(std::move(rng)) {
            }

            text_range_state(const text_range_state&) = delete;

            text_range_state(text_range_state&&) = delete;

            ~text_range_state() noexcept {
                release_on_mta(range);
            }

            auto operator=(const text_range_state&) -> text_range_state& = delete;

            auto operator=(text_range_state&&) -> text_range_state& = delete;

            std::shared_ptr<automation_context_state> context;
            wil::com_ptr<IUIAutomationTextRange> range;
        };
    } // namespace detail

    namespace {
        template<typename PatternInterface>
        [[nodiscard]] auto acquire_pattern(const std::shared_ptr<detail::element_state>& state, pattern_id id)
            -> wil::com_ptr<PatternInterface> {
            if (!state || !state->element) {
                throw_error(std::errc::invalid_argument, "pattern handle is bound to an empty element");
            }
            wil::com_ptr<IUnknown> raw;
            const HRESULT hr = state->element->GetCurrentPattern(static_cast<PATTERNID>(id), raw.put());
            if (FAILED(hr)) {
                detail::check_hr(hr, std::format("GetCurrentPattern({}) failed", to_string(id)));
            }
            if (!raw) {
                throw_error(errc::pattern_not_supported, std::format("control pattern '{}' is not supported", to_string(id)));
            }
            wil::com_ptr<PatternInterface> typed;
            if (!raw.try_query_to(typed.put()) || !typed) {
                throw_error(errc::pattern_not_supported, std::format("QueryInterface for pattern '{}' failed", to_string(id)));
            }
            return typed;
        }

        [[nodiscard]] auto element_array_to_vector(const std::shared_ptr<detail::automation_context_state>& ctx,
                                                   IUIAutomationElementArray* arr) -> std::vector<ui_element> {
            std::vector<ui_element> out;
            if (arr == nullptr) {
                return out;
            }
            int length = 0;
            if (FAILED(arr->get_Length(&length)) || length <= 0) {
                return out;
            }
            out.reserve(static_cast<std::size_t>(length));
            for (int i = 0; i < length; ++i) {
                wil::com_ptr<IUIAutomationElement> item;
                if (SUCCEEDED(arr->GetElement(i, item.put())) && item) {
                    out.emplace_back(std::make_shared<detail::element_state>(ctx, std::move(item)));
                }
            }
            return out;
        }

        [[nodiscard]] auto range_array_to_vector(const std::shared_ptr<detail::automation_context_state>& ctx,
                                                 IUIAutomationTextRangeArray* arr) -> std::vector<text_range> {
            std::vector<text_range> out;
            if (arr == nullptr) {
                return out;
            }
            int length = 0;
            if (FAILED(arr->get_Length(&length)) || length <= 0) {
                return out;
            }
            out.reserve(static_cast<std::size_t>(length));
            for (int i = 0; i < length; ++i) {
                wil::com_ptr<IUIAutomationTextRange> item;
                if (SUCCEEDED(arr->GetElement(i, item.put())) && item) {
                    out.emplace_back(std::make_shared<detail::text_range_state>(ctx, std::move(item)));
                }
            }
            return out;
        }
    } // namespace

    // --- invoke_pattern ---
    invoke_pattern::invoke_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto invoke_pattern::invoke() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationInvokePattern>(state, id);
            detail::check_hr(pat->Invoke(), "InvokePattern::Invoke failed");
        });
    }

    // --- value_pattern ---
    value_pattern::value_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto value_pattern::value() const -> std::string {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationValuePattern>(state, id);
            wil::unique_bstr bstr;
            detail::check_hr(pat->get_CurrentValue(bstr.put()), "ValuePattern::get_CurrentValue failed");
            return detail::bstr_to_utf8(bstr.get());
        });
    }

    auto value_pattern::set_value(std::string_view utf8) const -> void {
        detail::run_on_mta([&state = state_, utf8]() {
            auto pat = acquire_pattern<IUIAutomationValuePattern>(state, id);
            const wil::unique_bstr bstr = detail::utf8_to_bstr(utf8);
            detail::check_hr(pat->SetValue(bstr.get()), "ValuePattern::SetValue failed");
        });
    }

    auto value_pattern::is_read_only() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationValuePattern>(state, id);
            BOOL ro = FALSE;
            detail::check_hr(pat->get_CurrentIsReadOnly(&ro), "ValuePattern::get_CurrentIsReadOnly failed");
            return ro != FALSE;
        });
    }

    // --- toggle_pattern ---
    toggle_pattern::toggle_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto toggle_pattern::toggle() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTogglePattern>(state, id);
            detail::check_hr(pat->Toggle(), "TogglePattern::Toggle failed");
        });
    }

    auto toggle_pattern::state() const -> toggle_state {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTogglePattern>(state, id);
            ToggleState ts = ToggleState_Off;
            detail::check_hr(pat->get_CurrentToggleState(&ts), "TogglePattern::get_CurrentToggleState failed");
            return static_cast<toggle_state>(ts);
        });
    }

    // --- selection_pattern ---
    selection_pattern::selection_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto selection_pattern::selection() const -> std::vector<ui_element> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionPattern>(state, id);
            wil::com_ptr<IUIAutomationElementArray> arr;
            detail::check_hr(pat->GetCurrentSelection(arr.put()), "SelectionPattern::GetCurrentSelection failed");
            return element_array_to_vector(state->context, arr.get());
        });
    }

    auto selection_pattern::can_select_multiple() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanSelectMultiple(&value), "SelectionPattern::get_CurrentCanSelectMultiple failed");
            return value != FALSE;
        });
    }

    auto selection_pattern::is_selection_required() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentIsSelectionRequired(&value),
                             "SelectionPattern::get_CurrentIsSelectionRequired failed");
            return value != FALSE;
        });
    }

    // --- selection_item_pattern ---
    selection_item_pattern::selection_item_pattern(std::shared_ptr<detail::element_state> state) noexcept :
        state_(std::move(state)) {
    }

    auto selection_item_pattern::select() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionItemPattern>(state, id);
            detail::check_hr(pat->Select(), "SelectionItemPattern::Select failed");
        });
    }

    auto selection_item_pattern::add_to_selection() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionItemPattern>(state, id);
            detail::check_hr(pat->AddToSelection(), "SelectionItemPattern::AddToSelection failed");
        });
    }

    auto selection_item_pattern::remove_from_selection() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionItemPattern>(state, id);
            detail::check_hr(pat->RemoveFromSelection(), "SelectionItemPattern::RemoveFromSelection failed");
        });
    }

    auto selection_item_pattern::is_selected() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationSelectionItemPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentIsSelected(&value), "SelectionItemPattern::get_CurrentIsSelected failed");
            return value != FALSE;
        });
    }

    auto selection_item_pattern::selection_container() const -> std::optional<ui_element> {
        return detail::run_on_mta([&state = state_]() -> std::optional<ui_element> {
            auto pat = acquire_pattern<IUIAutomationSelectionItemPattern>(state, id);
            wil::com_ptr<IUIAutomationElement> container;
            detail::check_hr(pat->get_CurrentSelectionContainer(container.put()),
                             "SelectionItemPattern::get_CurrentSelectionContainer failed");
            if (!container) {
                return std::nullopt;
            }
            return ui_element(std::make_shared<detail::element_state>(state->context, std::move(container)));
        });
    }

    // --- scroll_pattern ---
    scroll_pattern::scroll_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto scroll_pattern::scroll(scroll_amount horizontal, scroll_amount vertical) const -> void {
        detail::run_on_mta([&state = state_, horizontal, vertical]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            detail::check_hr(pat->Scroll(static_cast<ScrollAmount>(horizontal), static_cast<ScrollAmount>(vertical)),
                             "ScrollPattern::Scroll failed");
        });
    }

    auto scroll_pattern::set_scroll_percent(double horizontal_percent, double vertical_percent) const -> void {
        detail::run_on_mta([&state = state_, horizontal_percent, vertical_percent]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            detail::check_hr(pat->SetScrollPercent(horizontal_percent, vertical_percent),
                             "ScrollPattern::SetScrollPercent failed");
        });
    }

    auto scroll_pattern::horizontal_scroll_percent() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            double value = 0.0;
            detail::check_hr(pat->get_CurrentHorizontalScrollPercent(&value),
                             "ScrollPattern::get_CurrentHorizontalScrollPercent failed");
            return value;
        });
    }

    auto scroll_pattern::vertical_scroll_percent() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            double value = 0.0;
            detail::check_hr(pat->get_CurrentVerticalScrollPercent(&value),
                             "ScrollPattern::get_CurrentVerticalScrollPercent failed");
            return value;
        });
    }

    auto scroll_pattern::horizontal_view_size() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            double value = 0.0;
            detail::check_hr(pat->get_CurrentHorizontalViewSize(&value), "ScrollPattern::get_CurrentHorizontalViewSize failed");
            return value;
        });
    }

    auto scroll_pattern::vertical_view_size() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            double value = 0.0;
            detail::check_hr(pat->get_CurrentVerticalViewSize(&value), "ScrollPattern::get_CurrentVerticalViewSize failed");
            return value;
        });
    }

    auto scroll_pattern::horizontally_scrollable() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentHorizontallyScrollable(&value),
                             "ScrollPattern::get_CurrentHorizontallyScrollable failed");
            return value != FALSE;
        });
    }

    auto scroll_pattern::vertically_scrollable() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentVerticallyScrollable(&value),
                             "ScrollPattern::get_CurrentVerticallyScrollable failed");
            return value != FALSE;
        });
    }

    // --- scroll_item_pattern ---
    scroll_item_pattern::scroll_item_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto scroll_item_pattern::scroll_into_view() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationScrollItemPattern>(state, id);
            detail::check_hr(pat->ScrollIntoView(), "ScrollItemPattern::ScrollIntoView failed");
        });
    }

    // --- expand_collapse_pattern ---
    expand_collapse_pattern::expand_collapse_pattern(std::shared_ptr<detail::element_state> state) noexcept :
        state_(std::move(state)) {
    }

    auto expand_collapse_pattern::expand() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationExpandCollapsePattern>(state, id);
            detail::check_hr(pat->Expand(), "ExpandCollapsePattern::Expand failed");
        });
    }

    auto expand_collapse_pattern::collapse() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationExpandCollapsePattern>(state, id);
            detail::check_hr(pat->Collapse(), "ExpandCollapsePattern::Collapse failed");
        });
    }

    auto expand_collapse_pattern::state() const -> expand_collapse_state {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationExpandCollapsePattern>(state, id);
            ExpandCollapseState value = ExpandCollapseState_Collapsed;
            detail::check_hr(pat->get_CurrentExpandCollapseState(&value),
                             "ExpandCollapsePattern::get_CurrentExpandCollapseState failed");
            return static_cast<expand_collapse_state>(value);
        });
    }

    // --- window_pattern ---
    window_pattern::window_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto window_pattern::close() const -> void {
        detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            detail::check_hr(pat->Close(), "WindowPattern::Close failed");
        });
    }

    auto window_pattern::set_visual_state(window_visual_state state) const -> void {
        detail::run_on_mta([&elem = state_, state]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(elem, id);
            detail::check_hr(pat->SetWindowVisualState(static_cast<WindowVisualState>(state)),
                             "WindowPattern::SetWindowVisualState failed");
        });
    }

    auto window_pattern::visual_state() const -> window_visual_state {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            WindowVisualState value = WindowVisualState_Normal;
            detail::check_hr(pat->get_CurrentWindowVisualState(&value), "WindowPattern::get_CurrentWindowVisualState failed");
            return static_cast<window_visual_state>(value);
        });
    }

    auto window_pattern::interaction_state() const -> window_interaction_state {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            WindowInteractionState value = WindowInteractionState_Running;
            detail::check_hr(pat->get_CurrentWindowInteractionState(&value),
                             "WindowPattern::get_CurrentWindowInteractionState failed");
            return static_cast<window_interaction_state>(value);
        });
    }

    auto window_pattern::wait_for_input_idle(std::chrono::milliseconds timeout) const -> bool {
        return detail::run_on_mta([&state = state_, timeout]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            const auto clamped = std::clamp<std::int64_t>(timeout.count(), 0, std::numeric_limits<int>::max());
            BOOL success = FALSE;
            detail::check_hr(pat->WaitForInputIdle(static_cast<int>(clamped), &success),
                             "WindowPattern::WaitForInputIdle failed");
            return success != FALSE;
        });
    }

    auto window_pattern::can_maximize() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanMaximize(&value), "WindowPattern::get_CurrentCanMaximize failed");
            return value != FALSE;
        });
    }

    auto window_pattern::can_minimize() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanMinimize(&value), "WindowPattern::get_CurrentCanMinimize failed");
            return value != FALSE;
        });
    }

    auto window_pattern::is_modal() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentIsModal(&value), "WindowPattern::get_CurrentIsModal failed");
            return value != FALSE;
        });
    }

    auto window_pattern::is_topmost() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationWindowPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentIsTopmost(&value), "WindowPattern::get_CurrentIsTopmost failed");
            return value != FALSE;
        });
    }

    // --- text_range ---
    text_range::text_range(std::shared_ptr<detail::text_range_state> state) noexcept : state_(std::move(state)) {
    }

    auto text_range::text(std::int32_t max_length) const -> std::string {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        return detail::run_on_mta([&state = state_, max_length]() {
            wil::unique_bstr bstr;
            detail::check_hr(state->range->GetText(max_length, bstr.put()), "TextRange::GetText failed");
            return detail::bstr_to_utf8(bstr.get());
        });
    }

    auto text_range::select() const -> void {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        detail::run_on_mta([&state = state_]() { detail::check_hr(state->range->Select(), "TextRange::Select failed"); });
    }

    auto text_range::add_to_selection() const -> void {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        detail::run_on_mta(
            [&state = state_]() { detail::check_hr(state->range->AddToSelection(), "TextRange::AddToSelection failed"); });
    }

    auto text_range::remove_from_selection() const -> void {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        detail::run_on_mta([&state = state_]() {
            detail::check_hr(state->range->RemoveFromSelection(), "TextRange::RemoveFromSelection failed");
        });
    }

    auto text_range::scroll_into_view(bool align_to_top) const -> void {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        detail::run_on_mta([&state = state_, align_to_top]() {
            detail::check_hr(state->range->ScrollIntoView(align_to_top ? TRUE : FALSE), "TextRange::ScrollIntoView failed");
        });
    }

    auto text_range::bounding_rects() const -> std::vector<rect> {
        if (!state_ || !state_->range) {
            throw_error(std::errc::invalid_argument, "text_range handle is empty");
        }
        return detail::run_on_mta([&state = state_]() {
            detail::unique_safearray arr;
            detail::check_hr(state->range->GetBoundingRectangles(arr.put()), "TextRange::GetBoundingRectangles failed");
            std::vector<rect> out;
            if (!arr) {
                return out;
            }
            LONG lbound = 0;
            LONG ubound = -1;
            if (FAILED(::SafeArrayGetLBound(arr.get(), 1, &lbound)) || FAILED(::SafeArrayGetUBound(arr.get(), 1, &ubound))
                || ubound < lbound) {
                return out;
            }
            const auto count =
                static_cast<std::size_t>(static_cast<std::int64_t>(ubound) - static_cast<std::int64_t>(lbound) + 1);
            void* raw = nullptr;
            if (SUCCEEDED(::SafeArrayAccessData(arr.get(), &raw)) && raw != nullptr) {
                const auto* coords = static_cast<const double*>(raw);
                for (std::size_t i = 0; i + 3U < count; i += 4U) {
                    const auto left = static_cast<std::int32_t>(std::llround(coords[i]));
                    const auto top = static_cast<std::int32_t>(std::llround(coords[i + 1U]));
                    const auto width = static_cast<std::int32_t>(std::llround(coords[i + 2U]));
                    const auto height = static_cast<std::int32_t>(std::llround(coords[i + 3U]));
                    out.push_back(rect{.left = left, .top = top, .right = left + width, .bottom = top + height});
                }
                ::SafeArrayUnaccessData(arr.get());
            }
            return out;
        });
    }

    // --- text_pattern ---
    text_pattern::text_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto text_pattern::document_range() const -> text_range {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTextPattern>(state, id);
            wil::com_ptr<IUIAutomationTextRange> range;
            detail::check_hr(pat->get_DocumentRange(range.put()), "TextPattern::get_DocumentRange failed");
            return text_range(std::make_shared<detail::text_range_state>(state->context, std::move(range)));
        });
    }

    auto text_pattern::selection() const -> std::vector<text_range> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTextPattern>(state, id);
            wil::com_ptr<IUIAutomationTextRangeArray> arr;
            detail::check_hr(pat->GetSelection(arr.put()), "TextPattern::GetSelection failed");
            return range_array_to_vector(state->context, arr.get());
        });
    }

    auto text_pattern::visible_ranges() const -> std::vector<text_range> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTextPattern>(state, id);
            wil::com_ptr<IUIAutomationTextRangeArray> arr;
            detail::check_hr(pat->GetVisibleRanges(arr.put()), "TextPattern::GetVisibleRanges failed");
            return range_array_to_vector(state->context, arr.get());
        });
    }

    auto text_pattern::text_selection_mode() const -> supported_text_selection {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTextPattern>(state, id);
            SupportedTextSelection mode = SupportedTextSelection_None;
            detail::check_hr(pat->get_SupportedTextSelection(&mode), "TextPattern::get_SupportedTextSelection failed");
            return static_cast<supported_text_selection>(mode);
        });
    }

    // --- range_value_pattern ---
    range_value_pattern::range_value_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto range_value_pattern::value() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            double val = 0.0;
            detail::check_hr(pat->get_CurrentValue(&val), "RangeValuePattern::get_CurrentValue failed");
            return val;
        });
    }

    auto range_value_pattern::set_value(double val) const -> void {
        detail::run_on_mta([&state = state_, val]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            detail::check_hr(pat->SetValue(val), "RangeValuePattern::SetValue failed");
        });
    }

    auto range_value_pattern::minimum() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            double val = 0.0;
            detail::check_hr(pat->get_CurrentMinimum(&val), "RangeValuePattern::get_CurrentMinimum failed");
            return val;
        });
    }

    auto range_value_pattern::maximum() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            double val = 0.0;
            detail::check_hr(pat->get_CurrentMaximum(&val), "RangeValuePattern::get_CurrentMaximum failed");
            return val;
        });
    }

    auto range_value_pattern::small_change() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            double val = 0.0;
            detail::check_hr(pat->get_CurrentSmallChange(&val), "RangeValuePattern::get_CurrentSmallChange failed");
            return val;
        });
    }

    auto range_value_pattern::large_change() const -> double {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            double val = 0.0;
            detail::check_hr(pat->get_CurrentLargeChange(&val), "RangeValuePattern::get_CurrentLargeChange failed");
            return val;
        });
    }

    auto range_value_pattern::is_read_only() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationRangeValuePattern>(state, id);
            BOOL ro = FALSE;
            detail::check_hr(pat->get_CurrentIsReadOnly(&ro), "RangeValuePattern::get_CurrentIsReadOnly failed");
            return ro != FALSE;
        });
    }

    // --- grid_pattern ---
    grid_pattern::grid_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto grid_pattern::row_count() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridPattern>(state, id);
            int val = 0;
            detail::check_hr(pat->get_CurrentRowCount(&val), "GridPattern::get_CurrentRowCount failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_pattern::column_count() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridPattern>(state, id);
            int val = 0;
            detail::check_hr(pat->get_CurrentColumnCount(&val), "GridPattern::get_CurrentColumnCount failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_pattern::get_item(std::int32_t row, std::int32_t column) const -> ui_element {
        return detail::run_on_mta([&state = state_, row, column]() {
            auto pat = acquire_pattern<IUIAutomationGridPattern>(state, id);
            wil::com_ptr<IUIAutomationElement> item;
            detail::check_hr(pat->GetItem(row, column, item.put()), "GridPattern::GetItem failed");
            if (!item) {
                throw_error(errc::element_not_found, "grid cell item not found");
            }
            return ui_element(std::make_shared<detail::element_state>(state->context, std::move(item)));
        });
    }

    // --- grid_item_pattern ---
    grid_item_pattern::grid_item_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto grid_item_pattern::row() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridItemPattern>(state, id);
            int val = 0;
            detail::check_hr(pat->get_CurrentRow(&val), "GridItemPattern::get_CurrentRow failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_item_pattern::column() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridItemPattern>(state, id);
            int val = 0;
            detail::check_hr(pat->get_CurrentColumn(&val), "GridItemPattern::get_CurrentColumn failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_item_pattern::row_span() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridItemPattern>(state, id);
            int val = 1;
            detail::check_hr(pat->get_CurrentRowSpan(&val), "GridItemPattern::get_CurrentRowSpan failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_item_pattern::column_span() const -> std::int32_t {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationGridItemPattern>(state, id);
            int val = 1;
            detail::check_hr(pat->get_CurrentColumnSpan(&val), "GridItemPattern::get_CurrentColumnSpan failed");
            return static_cast<std::int32_t>(val);
        });
    }

    auto grid_item_pattern::containing_grid() const -> std::optional<ui_element> {
        return detail::run_on_mta([&state = state_]() -> std::optional<ui_element> {
            auto pat = acquire_pattern<IUIAutomationGridItemPattern>(state, id);
            wil::com_ptr<IUIAutomationElement> grid;
            detail::check_hr(pat->get_CurrentContainingGrid(grid.put()), "GridItemPattern::get_CurrentContainingGrid failed");
            if (!grid) {
                return std::nullopt;
            }
            return ui_element(std::make_shared<detail::element_state>(state->context, std::move(grid)));
        });
    }

    // --- table_pattern ---
    table_pattern::table_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto table_pattern::row_headers() const -> std::vector<ui_element> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTablePattern>(state, id);
            wil::com_ptr<IUIAutomationElementArray> arr;
            detail::check_hr(pat->GetCurrentRowHeaders(arr.put()), "TablePattern::GetCurrentRowHeaders failed");
            return element_array_to_vector(state->context, arr.get());
        });
    }

    auto table_pattern::column_headers() const -> std::vector<ui_element> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTablePattern>(state, id);
            wil::com_ptr<IUIAutomationElementArray> arr;
            detail::check_hr(pat->GetCurrentColumnHeaders(arr.put()), "TablePattern::GetCurrentColumnHeaders failed");
            return element_array_to_vector(state->context, arr.get());
        });
    }

    auto table_pattern::major_order() const -> row_or_column_major {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTablePattern>(state, id);
            RowOrColumnMajor val = RowOrColumnMajor_Indeterminate;
            detail::check_hr(pat->get_CurrentRowOrColumnMajor(&val), "TablePattern::get_CurrentRowOrColumnMajor failed");
            return static_cast<row_or_column_major>(val);
        });
    }

    // --- table_item_pattern ---
    table_item_pattern::table_item_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto table_item_pattern::row_header_items() const -> std::vector<ui_element> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTableItemPattern>(state, id);
            wil::com_ptr<IUIAutomationElementArray> arr;
            detail::check_hr(pat->GetCurrentRowHeaderItems(arr.put()), "TableItemPattern::GetCurrentRowHeaderItems failed");
            return element_array_to_vector(state->context, arr.get());
        });
    }

    auto table_item_pattern::column_header_items() const -> std::vector<ui_element> {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTableItemPattern>(state, id);
            wil::com_ptr<IUIAutomationElementArray> arr;
            detail::check_hr(pat->GetCurrentColumnHeaderItems(arr.put()), "TableItemPattern::GetCurrentColumnHeaderItems failed");
            return element_array_to_vector(state->context, arr.get());
        });
    }

    // --- transform_pattern ---
    transform_pattern::transform_pattern(std::shared_ptr<detail::element_state> state) noexcept : state_(std::move(state)) {
    }

    auto transform_pattern::move(double x, double y) const -> void {
        detail::run_on_mta([&state = state_, x, y]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            detail::check_hr(pat->Move(x, y), "TransformPattern::Move failed");
        });
    }

    auto transform_pattern::resize(double width, double height) const -> void {
        detail::run_on_mta([&state = state_, width, height]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            detail::check_hr(pat->Resize(width, height), "TransformPattern::Resize failed");
        });
    }

    auto transform_pattern::rotate(double degrees) const -> void {
        detail::run_on_mta([&state = state_, degrees]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            detail::check_hr(pat->Rotate(degrees), "TransformPattern::Rotate failed");
        });
    }

    auto transform_pattern::can_move() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanMove(&value), "TransformPattern::get_CurrentCanMove failed");
            return value != FALSE;
        });
    }

    auto transform_pattern::can_resize() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanResize(&value), "TransformPattern::get_CurrentCanResize failed");
            return value != FALSE;
        });
    }

    auto transform_pattern::can_rotate() const -> bool {
        return detail::run_on_mta([&state = state_]() {
            auto pat = acquire_pattern<IUIAutomationTransformPattern>(state, id);
            BOOL value = FALSE;
            detail::check_hr(pat->get_CurrentCanRotate(&value), "TransformPattern::get_CurrentCanRotate failed");
            return value != FALSE;
        });
    }
} // namespace koyu
