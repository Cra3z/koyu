#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include <koyu/detail/classic_uia_engine.hpp>
#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>

namespace koyu::detail {
    namespace {
        struct pattern_availability_entry {
            PROPERTYID prop_id;
            pattern_id id;
        };

        constexpr std::array<pattern_availability_entry, 19> k_pattern_availability_map{{
            {UIA_IsInvokePatternAvailablePropertyId, pattern_id::invoke},
            {UIA_IsSelectionPatternAvailablePropertyId, pattern_id::selection},
            {UIA_IsValuePatternAvailablePropertyId, pattern_id::value},
            {UIA_IsRangeValuePatternAvailablePropertyId, pattern_id::range_value},
            {UIA_IsScrollPatternAvailablePropertyId, pattern_id::scroll},
            {UIA_IsExpandCollapsePatternAvailablePropertyId, pattern_id::expand_collapse},
            {UIA_IsGridPatternAvailablePropertyId, pattern_id::grid},
            {UIA_IsGridItemPatternAvailablePropertyId, pattern_id::grid_item},
            {UIA_IsMultipleViewPatternAvailablePropertyId, pattern_id::multiple_view},
            {UIA_IsWindowPatternAvailablePropertyId, pattern_id::window},
            {UIA_IsSelectionItemPatternAvailablePropertyId, pattern_id::selection_item},
            {UIA_IsDockPatternAvailablePropertyId, pattern_id::dock},
            {UIA_IsTablePatternAvailablePropertyId, pattern_id::table},
            {UIA_IsTableItemPatternAvailablePropertyId, pattern_id::table_item},
            {UIA_IsTextPatternAvailablePropertyId, pattern_id::text},
            {UIA_IsTogglePatternAvailablePropertyId, pattern_id::toggle},
            {UIA_IsTransformPatternAvailablePropertyId, pattern_id::transform},
            {UIA_IsScrollItemPatternAvailablePropertyId, pattern_id::scroll_item},
            {UIA_IsLegacyIAccessiblePatternAvailablePropertyId, pattern_id::legacy_iaccessible},
        }};

        [[nodiscard]] auto from_uia_rect(const RECT& native_rect) noexcept -> rect {
            return rect{
                .left = native_rect.left,
                .top = native_rect.top,
                .right = native_rect.right,
                .bottom = native_rect.bottom,
            };
        }

        [[nodiscard]] auto safearray_to_int32_vec(SAFEARRAY* arr) -> std::vector<std::int32_t> {
            std::vector<std::int32_t> out;
            if (arr == nullptr) {
                return out;
            }
            LONG lbound = 0;
            LONG ubound = -1;
            if (FAILED(::SafeArrayGetLBound(arr, 1, &lbound)) || FAILED(::SafeArrayGetUBound(arr, 1, &ubound))) {
                return out;
            }
            if (ubound < lbound) {
                return out;
            }
            const auto count =
                static_cast<std::size_t>(static_cast<std::int64_t>(ubound) - static_cast<std::int64_t>(lbound) + 1);
            out.reserve(count);

            void* raw_data = nullptr;
            if (SUCCEEDED(::SafeArrayAccessData(arr, &raw_data)) && raw_data != nullptr) {
                const auto* ints = static_cast<const std::int32_t*>(raw_data);
                out.assign(ints, ints + count);
                ::SafeArrayUnaccessData(arr);
            }
            return out;
        }

        [[nodiscard]] auto read_cached_string_prop(IUIAutomationElement* el, PROPERTYID prop_id) -> std::string {
            unique_variant var;
            if (FAILED(el->GetCachedPropertyValue(prop_id, var.put()))) {
                return {};
            }
            if (var.get().vt == VT_BSTR && var.get().bstrVal != nullptr) {
                return bstr_to_utf8(var.get().bstrVal);
            }
            return {};
        }

        [[nodiscard]] auto read_cached_bool_prop(IUIAutomationElement* el, PROPERTYID prop_id, bool fallback = false) noexcept
            -> bool {
            unique_variant var;
            if (FAILED(el->GetCachedPropertyValue(prop_id, var.put()))) {
                return fallback;
            }
            if (var.get().vt == VT_BOOL) {
                return var.get().boolVal != VARIANT_FALSE;
            }
            return fallback;
        }

        [[nodiscard]] auto create_search_cache_request(IUIAutomation* automation, const element_locator& locator)
            -> wil::com_ptr<IUIAutomationCacheRequest> {
            wil::com_ptr<IUIAutomationCacheRequest> req;
            check_hr(automation->CreateCacheRequest(req.put()), "CreateCacheRequest failed");
            if (locator.name.has_value() || locator.name_contains.has_value()) {
                check_hr(req->AddProperty(UIA_NamePropertyId), "AddProperty(Name) failed");
            }
            if (locator.automation_id.has_value()) {
                check_hr(req->AddProperty(UIA_AutomationIdPropertyId), "AddProperty(AutomationId) failed");
            }
            if (locator.class_name.has_value()) {
                check_hr(req->AddProperty(UIA_ClassNamePropertyId), "AddProperty(ClassName) failed");
            }
            if (locator.type.has_value()) {
                check_hr(req->AddProperty(UIA_ControlTypePropertyId), "AddProperty(ControlType) failed");
            }
            if (locator.process_id.has_value()) {
                check_hr(req->AddProperty(UIA_ProcessIdPropertyId), "AddProperty(ProcessId) failed");
            }
            if (!locator.include_offscreen) {
                check_hr(req->AddProperty(UIA_IsOffscreenPropertyId), "AddProperty(IsOffscreen) failed");
            }
            return req;
        }

        [[nodiscard]] auto matches_locator_cached(IUIAutomationElement* el, const element_locator& locator) -> bool {
            if (!locator.include_offscreen) {
                BOOL offscreen = FALSE;
                if (SUCCEEDED(el->get_CachedIsOffscreen(&offscreen)) && offscreen != FALSE) {
                    return false;
                }
            }
            if (locator.type.has_value()) {
                CONTROLTYPEID ctype = 0;
                if (FAILED(el->get_CachedControlType(&ctype)) || static_cast<control_type>(ctype) != *locator.type) {
                    return false;
                }
            }
            if (locator.process_id.has_value()) {
                int pid = 0;
                if (FAILED(el->get_CachedProcessId(&pid)) || std::cmp_not_equal(pid, *locator.process_id)) {
                    return false;
                }
            }
            if (locator.automation_id.has_value()) {
                wil::unique_bstr bstr;
                if (FAILED(el->get_CachedAutomationId(bstr.put()))) {
                    return false;
                }
                if (bstr_to_utf8(bstr.get()) != *locator.automation_id) {
                    return false;
                }
            }
            if (locator.class_name.has_value()) {
                wil::unique_bstr bstr;
                if (FAILED(el->get_CachedClassName(bstr.put()))) {
                    return false;
                }
                if (bstr_to_utf8(bstr.get()) != *locator.class_name) {
                    return false;
                }
            }
            if (locator.name.has_value() || locator.name_contains.has_value()) {
                wil::unique_bstr bstr;
                if (FAILED(el->get_CachedName(bstr.put()))) {
                    return false;
                }
                const std::string el_name = bstr_to_utf8(bstr.get());
                if (locator.name.has_value() && el_name != *locator.name) {
                    return false;
                }
                if (locator.name_contains.has_value() && el_name.find(*locator.name_contains) == std::string::npos) {
                    return false;
                }
            }
            return true;
        }
    } // namespace

    auto get_tree_walker(IUIAutomation* automation, tree_view view) -> wil::com_ptr<IUIAutomationTreeWalker> {
        wil::com_ptr<IUIAutomationTreeWalker> walker;
        switch (view) {
            case tree_view::raw:
                check_hr(automation->get_RawViewWalker(walker.put()), "get_RawViewWalker failed");
                break;
            case tree_view::content:
                check_hr(automation->get_ContentViewWalker(walker.put()), "get_ContentViewWalker failed");
                break;
            case tree_view::control:
                check_hr(automation->get_ControlViewWalker(walker.put()), "get_ControlViewWalker failed");
                break;
        }
        return walker;
    }

    auto create_properties_cache_request(IUIAutomation* automation, bool include_patterns)
        -> wil::com_ptr<IUIAutomationCacheRequest> {
        wil::com_ptr<IUIAutomationCacheRequest> req;
        check_hr(automation->CreateCacheRequest(req.put()), "CreateCacheRequest failed");

        constexpr std::array<PROPERTYID, 17> k_core_props{{
            UIA_NamePropertyId,
            UIA_AutomationIdPropertyId,
            UIA_ClassNamePropertyId,
            UIA_LocalizedControlTypePropertyId,
            UIA_FrameworkIdPropertyId,
            UIA_HelpTextPropertyId,
            UIA_ControlTypePropertyId,
            UIA_BoundingRectanglePropertyId,
            UIA_ProcessIdPropertyId,
            UIA_NativeWindowHandlePropertyId,
            UIA_IsEnabledPropertyId,
            UIA_IsOffscreenPropertyId,
            UIA_HasKeyboardFocusPropertyId,
            UIA_IsKeyboardFocusablePropertyId,
            UIA_IsControlElementPropertyId,
            UIA_IsContentElementPropertyId,
            UIA_IsPasswordPropertyId,
        }};

        for (const PROPERTYID prop : k_core_props) {
            (void)req->AddProperty(prop);
        }
        (void)req->AddProperty(UIA_RuntimeIdPropertyId);

        if (include_patterns) {
            for (const auto& entry : k_pattern_availability_map) {
                (void)req->AddProperty(entry.prop_id);
            }
        }
        return req;
    }

    auto read_supported_patterns_cached(IUIAutomationElement* cached_element) -> std::vector<pattern_id> {
        std::vector<pattern_id> patterns;
        if (cached_element == nullptr) {
            return patterns;
        }
        for (const auto& entry : k_pattern_availability_map) {
            if (read_cached_bool_prop(cached_element, entry.prop_id, false)) {
                patterns.push_back(entry.id);
            }
        }
        return patterns;
    }

    auto read_cached_properties(IUIAutomationElement* cached_element, bool include_patterns) -> element_properties {
        element_properties props;
        if (cached_element == nullptr) {
            return props;
        }

        wil::unique_bstr bstr;
        if (SUCCEEDED(cached_element->get_CachedName(bstr.put()))) {
            props.name = bstr_to_utf8(bstr.get());
        }
        bstr.reset();
        if (SUCCEEDED(cached_element->get_CachedAutomationId(bstr.put()))) {
            props.automation_id = bstr_to_utf8(bstr.get());
        }
        bstr.reset();
        if (SUCCEEDED(cached_element->get_CachedClassName(bstr.put()))) {
            props.class_name = bstr_to_utf8(bstr.get());
        }
        bstr.reset();
        if (SUCCEEDED(cached_element->get_CachedLocalizedControlType(bstr.put()))) {
            props.localized_control_type = bstr_to_utf8(bstr.get());
        }
        bstr.reset();
        if (SUCCEEDED(cached_element->get_CachedFrameworkId(bstr.put()))) {
            props.framework_id = bstr_to_utf8(bstr.get());
        }
        props.help_text = read_cached_string_prop(cached_element, UIA_HelpTextPropertyId);

        CONTROLTYPEID ctype = 0;
        if (SUCCEEDED(cached_element->get_CachedControlType(&ctype))) {
            props.type = static_cast<control_type>(ctype);
        }

        RECT native_rect{};
        if (SUCCEEDED(cached_element->get_CachedBoundingRectangle(&native_rect))) {
            props.bounds = from_uia_rect(native_rect);
        }

        int pid = 0;
        if (SUCCEEDED(cached_element->get_CachedProcessId(&pid)) && pid > 0) {
            props.process_id = static_cast<std::uint32_t>(pid);
        }

        UIA_HWND hwnd = nullptr;
        if (SUCCEEDED(cached_element->get_CachedNativeWindowHandle(&hwnd))) {
            props.native_window_handle = reinterpret_cast<std::uintptr_t>(hwnd);
        }

        BOOL flag = FALSE;
        if (SUCCEEDED(cached_element->get_CachedIsEnabled(&flag))) {
            props.is_enabled = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedIsOffscreen(&flag))) {
            props.is_offscreen = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedHasKeyboardFocus(&flag))) {
            props.has_keyboard_focus = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedIsKeyboardFocusable(&flag))) {
            props.is_keyboard_focusable = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedIsControlElement(&flag))) {
            props.is_control_element = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedIsContentElement(&flag))) {
            props.is_content_element = flag != FALSE;
        }
        if (SUCCEEDED(cached_element->get_CachedIsPassword(&flag))) {
            props.is_password = flag != FALSE;
        }

        unique_variant runtime_var;
        if (SUCCEEDED(cached_element->GetCachedPropertyValue(UIA_RuntimeIdPropertyId, runtime_var.put()))
            && runtime_var.get().vt == (VT_ARRAY | VT_I4)) {
            props.runtime_id = safearray_to_int32_vec(runtime_var.get().parray);
        }

        if (include_patterns) {
            props.supported_patterns = read_supported_patterns_cached(cached_element);
        }
        return props;
    }

    auto read_live_properties(IUIAutomation* automation, IUIAutomationElement* element, bool include_patterns)
        -> element_properties {
        auto req = create_properties_cache_request(automation, include_patterns);
        wil::com_ptr<IUIAutomationElement> cached;
        check_hr(element->BuildUpdatedCache(req.get(), cached.put()), "BuildUpdatedCache failed");
        return read_cached_properties(cached.get(), include_patterns);
    }

    auto read_runtime_id(IUIAutomationElement* element) -> std::vector<std::int32_t> {
        unique_safearray arr;
        check_hr(element->GetRuntimeId(arr.put()), "GetRuntimeId failed");
        return safearray_to_int32_vec(arr.get());
    }

    auto find_elements_iterative(IUIAutomation* automation,
                                 IUIAutomationElement* root,
                                 const element_locator& locator,
                                 std::size_t limit,
                                 execution::inplace_stop_token stop) -> std::vector<wil::com_ptr<IUIAutomationElement>> {
        std::vector<wil::com_ptr<IUIAutomationElement>> results;
        auto walker = get_tree_walker(automation, locator.view);
        auto cache_req = create_search_cache_request(automation, locator);

        struct stack_frame {
            wil::com_ptr<IUIAutomationElement> node;
            std::size_t depth = 0;
        };

        std::vector<stack_frame> stack;
        stack.reserve(64);

        // Start from children of root (or depth 1), walking iteratively in DFS pre-order.
        wil::com_ptr<IUIAutomationElement> first_child;
        if (SUCCEEDED(walker->GetFirstChildElementBuildCache(root, cache_req.get(), first_child.put())) && first_child) {
            stack.push_back(stack_frame{.node = std::move(first_child), .depth = 1});
        }

        while (!stack.empty()) {
            if (stop.stop_requested()) {
                return {};
            }

            stack_frame current = std::move(stack.back());
            stack.pop_back();

            // Push next sibling first so child is visited before sibling (standard DFS pre-order).
            wil::com_ptr<IUIAutomationElement> sibling;
            if (SUCCEEDED(walker->GetNextSiblingElementBuildCache(current.node.get(), cache_req.get(), sibling.put()))
                && sibling) {
                stack.push_back(stack_frame{.node = std::move(sibling), .depth = current.depth});
            }

            if (matches_locator_cached(current.node.get(), locator)) {
                results.push_back(current.node);
                if (limit > 0U && results.size() >= limit) {
                    break;
                }
            }

            if (current.depth < locator.max_depth) {
                wil::com_ptr<IUIAutomationElement> child;
                if (SUCCEEDED(walker->GetFirstChildElementBuildCache(current.node.get(), cache_req.get(), child.put()))
                    && child) {
                    stack.push_back(stack_frame{.node = std::move(child), .depth = current.depth + 1U});
                }
            }
        }

        return results;
    }
} // namespace koyu::detail
