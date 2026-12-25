#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <string_view>

#include <windows.h>
#include <objbase.h>
#include <windows.foundation.h>
#include <windows.foundation.collections.h>
#include <windows.ui.uiautomation.h>
#include <windows.ui.uiautomation.core.h>

#include <koyu/detail/classic_uia_engine.hpp>
#include <koyu/detail/remote_bytecode.hpp>
#include <koyu/detail/remote_ops_engine.hpp>
#include <koyu/detail/utf8.hpp>

namespace koyu::detail {
    namespace {
        using core_remote_op_t = ABI::Windows::UI::UIAutomation::Core::ICoreAutomationRemoteOperation;
        using remote_op_result_t = ABI::Windows::UI::UIAutomation::Core::IAutomationRemoteOperationResult;
        using remote_op_status_t = ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus;
        using operand_id_abi_t = ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationOperandId;
        using winrt_element_t = ABI::Windows::UI::UIAutomation::IAutomationElement;
        using prop_value_t = ABI::Windows::Foundation::IPropertyValue;
        using prop_type_t = ABI::Windows::Foundation::PropertyType;

        constexpr std::array<std::pair<PROPERTYID, pattern_id>, 11> k_remote_pattern_props{{
            {UIA_IsInvokePatternAvailablePropertyId, pattern_id::invoke},
            {UIA_IsValuePatternAvailablePropertyId, pattern_id::value},
            {UIA_IsTogglePatternAvailablePropertyId, pattern_id::toggle},
            {UIA_IsSelectionPatternAvailablePropertyId, pattern_id::selection},
            {UIA_IsSelectionItemPatternAvailablePropertyId, pattern_id::selection_item},
            {UIA_IsScrollPatternAvailablePropertyId, pattern_id::scroll},
            {UIA_IsExpandCollapsePatternAvailablePropertyId, pattern_id::expand_collapse},
            {UIA_IsRangeValuePatternAvailablePropertyId, pattern_id::range_value},
            {UIA_IsTextPatternAvailablePropertyId, pattern_id::text},
            {UIA_IsWindowPatternAvailablePropertyId, pattern_id::window},
            {UIA_IsTransformPatternAvailablePropertyId, pattern_id::transform},
        }};

        [[nodiscard]] auto activate_remote_operation(std::string& failure_reason) -> wil::com_ptr<core_remote_op_t> {
            constexpr std::wstring_view class_name = L"Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation";
            unique_hstring class_id;
            const HRESULT hstr_hr =
                ::WindowsCreateString(class_name.data(), static_cast<UINT32>(class_name.size()), class_id.put());
            if (FAILED(hstr_hr)) {
                failure_reason = std::format("WindowsCreateString failed (0x{:08X})", static_cast<std::uint32_t>(hstr_hr));
                return nullptr;
            }

            wil::com_ptr<IInspectable> inspectable;
            const HRESULT act_hr = ::RoActivateInstance(class_id.get(), inspectable.put());
            if (FAILED(act_hr) || !inspectable) {
                failure_reason =
                    std::format("CoreAutomationRemoteOperation activation failed (0x{:08X})", static_cast<std::uint32_t>(act_hr));
                return nullptr;
            }

            wil::com_ptr<core_remote_op_t> op;
            if (!inspectable.try_query_to(op.put()) || !op) {
                failure_reason = "ICoreAutomationRemoteOperation interface unavailable";
                return nullptr;
            }
            return op;
        }

        [[nodiscard]] auto
        verify_opcodes_supported(core_remote_op_t* op, const remote_bytecode_builder& builder, std::string& failure_reason)
            -> bool {
            for (const std::uint32_t opcode : builder.used_opcodes()) {
                boolean supported = 0;
                const HRESULT hr = op->IsOpcodeSupported(opcode, &supported);
                if (FAILED(hr) || supported == 0) {
                    failure_reason = std::format("remote opcode 0x{:02X} not supported", opcode);
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] auto inspectable_to_utf8(IInspectable* value) -> std::string {
            if (value == nullptr) {
                return {};
            }
            wil::com_ptr<prop_value_t> pv;
            if (FAILED(value->QueryInterface(IID_PPV_ARGS(pv.put()))) || !pv) {
                return {};
            }
            prop_type_t ptype = ABI::Windows::Foundation::PropertyType_Empty;
            if (FAILED(pv->get_Type(&ptype)) || ptype != ABI::Windows::Foundation::PropertyType_String) {
                return {};
            }
            unique_hstring hstr;
            if (FAILED(pv->GetString(hstr.put())) || !hstr) {
                return {};
            }
            UINT32 len = 0;
            const wchar_t* raw = ::WindowsGetStringRawBuffer(hstr.get(), &len);
            if (raw == nullptr || len == 0U) {
                return {};
            }
            return wide_to_utf8(std::wstring_view{raw, static_cast<std::size_t>(len)});
        }

        [[nodiscard]] auto inspectable_to_int32(IInspectable* value) noexcept -> std::optional<std::int32_t> {
            if (value == nullptr) {
                return std::nullopt;
            }
            wil::com_ptr<prop_value_t> pv;
            if (FAILED(value->QueryInterface(IID_PPV_ARGS(pv.put()))) || !pv) {
                return std::nullopt;
            }
            prop_type_t ptype = ABI::Windows::Foundation::PropertyType_Empty;
            if (FAILED(pv->get_Type(&ptype))) {
                return std::nullopt;
            }
            if (ptype == ABI::Windows::Foundation::PropertyType_Int32) {
                INT32 out = 0;
                if (SUCCEEDED(pv->GetInt32(&out))) {
                    return static_cast<std::int32_t>(out);
                }
            }
            else if (ptype == ABI::Windows::Foundation::PropertyType_UInt32) {
                UINT32 out = 0;
                if (SUCCEEDED(pv->GetUInt32(&out))) {
                    return static_cast<std::int32_t>(out);
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] auto inspectable_to_bool(IInspectable* value) noexcept -> std::optional<bool> {
            if (value == nullptr) {
                return std::nullopt;
            }
            wil::com_ptr<prop_value_t> pv;
            if (FAILED(value->QueryInterface(IID_PPV_ARGS(pv.put()))) || !pv) {
                return std::nullopt;
            }
            prop_type_t ptype = ABI::Windows::Foundation::PropertyType_Empty;
            if (FAILED(pv->get_Type(&ptype)) || ptype != ABI::Windows::Foundation::PropertyType_Boolean) {
                return std::nullopt;
            }
            boolean out = 0;
            if (SUCCEEDED(pv->GetBoolean(&out))) {
                return out != 0;
            }
            return std::nullopt;
        }

        [[nodiscard]] auto inspectable_to_rect(IInspectable* value) noexcept -> rect {
            if (value == nullptr) {
                return rect{};
            }
            wil::com_ptr<prop_value_t> pv;
            if (FAILED(value->QueryInterface(IID_PPV_ARGS(pv.put()))) || !pv) {
                return rect{};
            }
            prop_type_t ptype = ABI::Windows::Foundation::PropertyType_Empty;
            if (FAILED(pv->get_Type(&ptype))) {
                return rect{};
            }
            if (ptype == ABI::Windows::Foundation::PropertyType_Rect) {
                ABI::Windows::Foundation::Rect r{};
                if (SUCCEEDED(pv->GetRect(&r))) {
                    const auto left = static_cast<std::int32_t>(std::llround(r.X));
                    const auto top = static_cast<std::int32_t>(std::llround(r.Y));
                    const auto width = static_cast<std::int32_t>(std::llround(r.Width));
                    const auto height = static_cast<std::int32_t>(std::llround(r.Height));
                    return rect{.left = left, .top = top, .right = left + width, .bottom = top + height};
                }
            }
            return rect{};
        }

        [[nodiscard]] auto extract_inspectable_array(remote_op_result_t* result, remote_operand_id op_id)
            -> std::vector<wil::com_ptr<IInspectable>> {
            std::vector<wil::com_ptr<IInspectable>> out;
            boolean has = 0;
            if (FAILED(result->HasOperand(operand_id_abi_t{.Value = op_id.value}, &has)) || has == 0) {
                return out;
            }
            wil::com_ptr<IInspectable> container;
            if (FAILED(result->GetOperand(operand_id_abi_t{.Value = op_id.value}, container.put())) || !container) {
                return out;
            }

            // Try IPropertyValue::GetInspectableArray first (standard RemoteArray serialization in Windows 10/11).
            wil::com_ptr<prop_value_t> pv;
            if (SUCCEEDED(container->QueryInterface(IID_PPV_ARGS(pv.put()))) && pv) {
                UINT32 length = 0;
                IInspectable** raw_items = nullptr;
                if (SUCCEEDED(pv->GetInspectableArray(&length, &raw_items)) && raw_items != nullptr) {
                    out.reserve(static_cast<std::size_t>(length));
                    for (UINT32 i = 0; i < length; ++i) {
                        wil::com_ptr<IInspectable> ptr;
                        ptr.attach(raw_items[i]);
                        out.push_back(std::move(ptr));
                    }
                    ::CoTaskMemFree(raw_items);
                    return out;
                }
            }

            // Fallback: try WinRT IVectorView<IInspectable*> by parameterized IID {a6487363-b074-5c60-ab16-866dce4ee54d}.
            constexpr IID k_iid_vector_view_inspectable = {
                0xa6487363U, 0xb074U, 0x5c60U, {0xabU, 0x16U, 0x86U, 0x6dU, 0xceU, 0x4eU, 0xe5U, 0x4dU}};
            wil::com_ptr<ABI::Windows::Foundation::Collections::IVectorView_impl<IInspectable*>> view;
            if (SUCCEEDED(container->QueryInterface(k_iid_vector_view_inspectable, reinterpret_cast<void**>(view.put())))
                && view) {
                unsigned int size = 0;
                if (SUCCEEDED(view->get_Size(&size))) {
                    out.reserve(static_cast<std::size_t>(size));
                    for (unsigned int i = 0; i < size; ++i) {
                        wil::com_ptr<IInspectable> item;
                        (void)view->GetAt(i, item.put());
                        out.push_back(std::move(item));
                    }
                }
            }
            return out;
        }

        [[nodiscard]] auto get_single_operand(remote_op_result_t* result, remote_operand_id op_id) -> wil::com_ptr<IInspectable> {
            boolean has = 0;
            if (FAILED(result->HasOperand(operand_id_abi_t{.Value = op_id.value}, &has)) || has == 0) {
                return nullptr;
            }
            wil::com_ptr<IInspectable> value;
            if (FAILED(result->GetOperand(operand_id_abi_t{.Value = op_id.value}, value.put()))) {
                return nullptr;
            }
            return value;
        }

        [[nodiscard]] auto format_remote_status(remote_op_status_t status, HRESULT ext_hr, INT32 err_loc) -> std::string {
            std::string_view status_name = "unknown";
            switch (status) {
                case ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_Success:
                    status_name = "Success";
                    break;
                case ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_MalformedBytecode:
                    status_name = "MalformedBytecode";
                    break;
                case ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_InstructionLimitExceeded:
                    status_name = "InstructionLimitExceeded";
                    break;
                case ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_UnhandledException:
                    status_name = "UnhandledException";
                    break;
                case ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_ExecutionFailure:
                    status_name = "ExecutionFailure";
                    break;
            }
            return std::format("remote execution status={} extended_hr=0x{:08X} location={}",
                               status_name,
                               static_cast<std::uint32_t>(ext_hr),
                               err_loc);
        }

        auto emit_safe_append_property(remote_bytecode_builder& b,
                                       remote_operand_id elem_id,
                                       PROPERTYID prop_id,
                                       remote_operand_id ignore_default_id,
                                       remote_operand_id null_id,
                                       remote_operand_id target_array_id) -> void {
            const auto slot = b.emit_new_null();
            b.begin_try();
            const auto prop_const = b.emit_new_int(static_cast<std::int32_t>(prop_id));
            const auto fetched = b.emit_get_property_value(elem_id, prop_const, ignore_default_id);
            b.emit_set(slot, fetched);
            b.begin_catch();
            b.emit_set(slot, null_id);
            b.end_try();
            b.emit_array_append(target_array_id, slot);
        }
    } // namespace

    auto
    try_remote_fetch_element_properties(IUIAutomationElement* element, bool include_value_preview, std::string& failure_reason)
        -> std::optional<remote_batch_properties> {
        if (element == nullptr) {
            failure_reason = "element pointer is null";
            return std::nullopt;
        }

        wil::com_ptr<winrt_element_t> winrt_el;
        if (FAILED(element->QueryInterface(IID_PPV_ARGS(winrt_el.put()))) || !winrt_el) {
            failure_reason = "IUIAutomationElement does not expose Windows.UI.UIAutomation.IAutomationElement";
            return std::nullopt;
        }

        auto op = activate_remote_operation(failure_reason);
        if (!op) {
            return std::nullopt;
        }

        remote_bytecode_builder b;
        const auto root_id = b.alloc_operand();
        const HRESULT import_hr = op->ImportElement(operand_id_abi_t{.Value = root_id.value}, winrt_el.get());
        if (FAILED(import_hr)) {
            failure_reason = std::format("ImportElement failed (0x{:08X})", static_cast<std::uint32_t>(import_hr));
            return std::nullopt;
        }

        const auto ignore_default = b.emit_new_bool(false);
        const auto null_val = b.emit_new_null();

        auto fetch_safe = [&](PROPERTYID prop_id) -> remote_operand_id {
            const auto slot = b.emit_new_null();
            b.begin_try();
            const auto pid_op = b.emit_new_int(static_cast<std::int32_t>(prop_id));
            const auto val = b.emit_get_property_value(root_id, pid_op, ignore_default);
            b.emit_set(slot, val);
            b.begin_catch();
            b.emit_set(slot, null_val);
            b.end_try();
            return slot;
        };

        const auto name_op = fetch_safe(UIA_NamePropertyId);
        const auto auto_id_op = fetch_safe(UIA_AutomationIdPropertyId);
        const auto class_op = fetch_safe(UIA_ClassNamePropertyId);
        const auto type_op = fetch_safe(UIA_ControlTypePropertyId);
        const auto rect_op = fetch_safe(UIA_BoundingRectanglePropertyId);
        const auto enabled_op = fetch_safe(UIA_IsEnabledPropertyId);
        const auto offscreen_op = fetch_safe(UIA_IsOffscreenPropertyId);
        const auto focused_op = fetch_safe(UIA_HasKeyboardFocusPropertyId);
        const auto focusable_op = fetch_safe(UIA_IsKeyboardFocusablePropertyId);
        const auto is_ctrl_op = fetch_safe(UIA_IsControlElementPropertyId);
        remote_operand_id value_op{};
        if (include_value_preview) {
            value_op = fetch_safe(UIA_ValueValuePropertyId);
        }

        std::array<remote_operand_id, k_remote_pattern_props.size()> pat_ops{};
        for (std::size_t i = 0; i < k_remote_pattern_props.size(); ++i) {
            pat_ops[i] = fetch_safe(k_remote_pattern_props[i].first);
        }

        if (!verify_opcodes_supported(op.get(), b, failure_reason)) {
            return std::nullopt;
        }

        const std::array<remote_operand_id, 10> base_results{
            name_op, auto_id_op, class_op, type_op, rect_op, enabled_op, offscreen_op, focused_op, focusable_op, is_ctrl_op};
        for (const auto id : base_results) {
            (void)op->AddToResults(operand_id_abi_t{.Value = id.value});
        }
        if (include_value_preview) {
            (void)op->AddToResults(operand_id_abi_t{.Value = value_op.value});
        }
        for (const auto id : pat_ops) {
            (void)op->AddToResults(operand_id_abi_t{.Value = id.value});
        }

        auto bytecode = b.serialize();
        wil::com_ptr<remote_op_result_t> result;
        const HRESULT exec_hr = op->Execute(static_cast<UINT32>(bytecode.size()), bytecode.data(), result.put());
        if (FAILED(exec_hr) || !result) {
            failure_reason = std::format("Execute failed (0x{:08X})", static_cast<std::uint32_t>(exec_hr));
            return std::nullopt;
        }

        remote_op_status_t status = ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_ExecutionFailure;
        (void)result->get_Status(&status);
        if (status != ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_Success) {
            HRESULT ext_hr = S_OK;
            INT32 err_loc = -1;
            (void)result->get_ExtendedError(&ext_hr);
            (void)result->get_ErrorLocation(&err_loc);
            failure_reason = format_remote_status(status, ext_hr, err_loc);
            return std::nullopt;
        }

        remote_batch_properties out;
        out.name = inspectable_to_utf8(get_single_operand(result.get(), name_op).get());
        out.automation_id = inspectable_to_utf8(get_single_operand(result.get(), auto_id_op).get());
        out.class_name = inspectable_to_utf8(get_single_operand(result.get(), class_op).get());
        if (const auto ctype = inspectable_to_int32(get_single_operand(result.get(), type_op).get()); ctype.has_value()) {
            out.type = static_cast<control_type>(*ctype);
        }
        out.bounds = inspectable_to_rect(get_single_operand(result.get(), rect_op).get());
        out.is_enabled = inspectable_to_bool(get_single_operand(result.get(), enabled_op).get()).value_or(false);
        out.is_offscreen = inspectable_to_bool(get_single_operand(result.get(), offscreen_op).get()).value_or(false);
        out.is_focused = inspectable_to_bool(get_single_operand(result.get(), focused_op).get()).value_or(false);
        out.is_keyboard_focusable = inspectable_to_bool(get_single_operand(result.get(), focusable_op).get()).value_or(false);
        out.is_control_element = inspectable_to_bool(get_single_operand(result.get(), is_ctrl_op).get()).value_or(true);
        if (include_value_preview) {
            if (auto val_insp = get_single_operand(result.get(), value_op); val_insp) {
                std::string text = inspectable_to_utf8(val_insp.get());
                if (!text.empty()) {
                    out.value_preview = std::move(text);
                }
            }
        }
        for (std::size_t i = 0; i < k_remote_pattern_props.size(); ++i) {
            if (inspectable_to_bool(get_single_operand(result.get(), pat_ops[i]).get()).value_or(false)) {
                out.supported_patterns.push_back(k_remote_pattern_props[i].second);
            }
        }
        return out;
    }

    auto try_remote_capture_subtree(IUIAutomation* automation,
                                    IUIAutomationElement* root,
                                    const snapshot_options& options,
                                    std::string& fallback_reason) -> std::optional<raw_capture_result> {
        if (automation == nullptr || root == nullptr) {
            fallback_reason = "automation or root element is null";
            return std::nullopt;
        }

        // Desktop root spans multiple processes; Remote Operations operate inside a single provider process.
        wil::com_ptr<IUIAutomationElement> desktop_root;
        if (SUCCEEDED(automation->GetRootElement(desktop_root.put())) && desktop_root) {
            BOOL is_desktop = FALSE;
            if (SUCCEEDED(automation->CompareElements(root, desktop_root.get(), &is_desktop)) && is_desktop != FALSE) {
                fallback_reason = "desktop root spans multiple processes";
                return std::nullopt;
            }
        }

        wil::com_ptr<winrt_element_t> winrt_root;
        if (FAILED(root->QueryInterface(IID_PPV_ARGS(winrt_root.put()))) || !winrt_root) {
            fallback_reason = "root element does not support WinRT IAutomationElement interop";
            return std::nullopt;
        }

        auto op = activate_remote_operation(fallback_reason);
        if (!op) {
            return std::nullopt;
        }

        // Guard VM instruction budget (Windows enforces an instruction execution cap per Remote Operation).
        const auto max_nodes_cap = static_cast<std::int32_t>(std::min<std::size_t>(options.max_nodes, 250U));
        const auto max_depth_cap = static_cast<std::int32_t>(std::min<std::size_t>(options.max_depth, 32U));

        remote_bytecode_builder b;
        const auto root_id = b.alloc_operand();
        const HRESULT import_hr = op->ImportElement(operand_id_abi_t{.Value = root_id.value}, winrt_root.get());
        if (FAILED(import_hr)) {
            fallback_reason = std::format("ImportElement failed (0x{:08X})", static_cast<std::uint32_t>(import_hr));
            return std::nullopt;
        }

        const auto zero_i = b.emit_new_int(0);
        const auto one_i = b.emit_new_int(1);
        const auto neg_one_i = b.emit_new_int(-1);
        const auto max_nodes_op = b.emit_new_int(max_nodes_cap);
        const auto max_depth_op = b.emit_new_int(max_depth_cap);
        const auto ignore_default = b.emit_new_bool(false);
        const auto null_val = b.emit_new_null();
        const auto dir_first_child = b.emit_new_int(static_cast<std::int32_t>(remote_navigate_direction::first_child));
        const auto dir_next_sibling = b.emit_new_int(static_cast<std::int32_t>(remote_navigate_direction::next_sibling));

        // Explicit iterative DFS stack inside provider VM
        const auto stack_elems = b.emit_new_array();
        const auto stack_parents = b.emit_new_array();
        const auto stack_depths = b.emit_new_array();
        b.emit_array_append(stack_elems, root_id);
        b.emit_array_append(stack_parents, neg_one_i);
        b.emit_array_append(stack_depths, zero_i);

        // Output parallel arrays returned in one shot
        const auto out_elems = b.emit_new_array();
        const auto out_parents = b.emit_new_array();
        const auto out_names = b.emit_new_array();
        const auto out_auto_ids = b.emit_new_array();
        const auto out_classes = b.emit_new_array();
        const auto out_types = b.emit_new_array();
        const auto out_rects = b.emit_new_array();
        const auto out_enabled = b.emit_new_array();
        const auto out_offscreen = b.emit_new_array();
        const auto out_focused = b.emit_new_array();
        const auto out_focusable = b.emit_new_array();
        const auto out_is_ctrl = b.emit_new_array();
        const auto out_values = b.emit_new_array();
        const auto truncated_flag = b.emit_new_bool(false);
        const auto true_const = b.emit_new_bool(true);

        const auto loop_cond = b.emit_new_bool(true);
        const auto count_var = b.emit_new_int(0);

        b.begin_while(loop_cond);
        {
            const auto stk_sz = b.emit_array_size(stack_elems);
            const auto top_idx = b.emit_binary_subtract(stk_sz, one_i);
            const auto cur_el = b.emit_array_remove_at(stack_elems, top_idx);
            const auto cur_parent = b.emit_array_remove_at(stack_parents, top_idx);
            const auto cur_depth = b.emit_array_remove_at(stack_depths, top_idx);

            const auto cur_out_idx = b.emit_array_size(out_elems);
            b.emit_array_append(out_elems, cur_el);
            b.emit_array_append(out_parents, cur_parent);
            emit_safe_append_property(b, cur_el, UIA_NamePropertyId, ignore_default, null_val, out_names);
            emit_safe_append_property(b, cur_el, UIA_AutomationIdPropertyId, ignore_default, null_val, out_auto_ids);
            emit_safe_append_property(b, cur_el, UIA_ClassNamePropertyId, ignore_default, null_val, out_classes);
            emit_safe_append_property(b, cur_el, UIA_ControlTypePropertyId, ignore_default, null_val, out_types);
            emit_safe_append_property(b, cur_el, UIA_BoundingRectanglePropertyId, ignore_default, null_val, out_rects);
            emit_safe_append_property(b, cur_el, UIA_IsEnabledPropertyId, ignore_default, null_val, out_enabled);
            emit_safe_append_property(b, cur_el, UIA_IsOffscreenPropertyId, ignore_default, null_val, out_offscreen);
            emit_safe_append_property(b, cur_el, UIA_HasKeyboardFocusPropertyId, ignore_default, null_val, out_focused);
            emit_safe_append_property(b, cur_el, UIA_IsKeyboardFocusablePropertyId, ignore_default, null_val, out_focusable);
            emit_safe_append_property(b, cur_el, UIA_IsControlElementPropertyId, ignore_default, null_val, out_is_ctrl);
            if (options.include_value_preview) {
                emit_safe_append_property(b, cur_el, UIA_ValueValuePropertyId, ignore_default, null_val, out_values);
            }

            // Push NextSibling (only when depth > 0 so we don't escape root's siblings)
            const auto has_parent = b.emit_compare(cur_depth, zero_i, remote_compare_type::greater_than);
            b.begin_if(has_parent);
            {
                const auto sib_slot = b.emit_new_null();
                b.begin_try();
                const auto sib = b.emit_navigate(cur_el, dir_next_sibling);
                b.emit_set(sib_slot, sib);
                b.begin_catch();
                b.emit_set(sib_slot, null_val);
                b.end_try();

                const auto sib_is_el = b.emit_is_element(sib_slot);
                b.begin_if(sib_is_el);
                b.emit_array_append(stack_elems, sib_slot);
                b.emit_array_append(stack_parents, cur_parent);
                b.emit_array_append(stack_depths, cur_depth);
                b.end_if();
            }
            b.end_if();

            // Push FirstChild if depth < max_depth
            const auto can_descend = b.emit_compare(cur_depth, max_depth_op, remote_compare_type::less_than);
            b.begin_if(can_descend);
            {
                const auto child_slot = b.emit_new_null();
                b.begin_try();
                const auto child = b.emit_navigate(cur_el, dir_first_child);
                b.emit_set(child_slot, child);
                b.begin_catch();
                b.emit_set(child_slot, null_val);
                b.end_try();

                const auto child_is_el = b.emit_is_element(child_slot);
                b.begin_if(child_is_el);
                const auto next_depth = b.emit_binary_add(cur_depth, one_i);
                b.emit_array_append(stack_elems, child_slot);
                b.emit_array_append(stack_parents, cur_out_idx);
                b.emit_array_append(stack_depths, next_depth);
                b.end_if();
            }
            b.end_if();

            const auto new_count = b.emit_binary_add(count_var, one_i);
            b.emit_set(count_var, new_count);
        }
        b.begin_while_update();
        {
            const auto rem = b.emit_array_size(stack_elems);
            const auto has_more = b.emit_compare(rem, zero_i, remote_compare_type::greater_than);
            const auto under_cap = b.emit_compare(count_var, max_nodes_op, remote_compare_type::less_than);
            const auto hit_cap = b.emit_bool_and(has_more, b.emit_bool_not(under_cap));
            b.begin_if(hit_cap);
            b.emit_set(truncated_flag, true_const);
            b.end_if();
            const auto cont = b.emit_bool_and(has_more, under_cap);
            b.emit_set(loop_cond, cont);
        }
        b.end_while();

        if (!verify_opcodes_supported(op.get(), b, fallback_reason)) {
            return std::nullopt;
        }

        const std::array<remote_operand_id, 13> result_ops{
            out_elems,
            out_parents,
            out_names,
            out_auto_ids,
            out_classes,
            out_types,
            out_rects,
            out_enabled,
            out_offscreen,
            out_focused,
            out_focusable,
            out_is_ctrl,
            truncated_flag,
        };
        for (const auto id : result_ops) {
            (void)op->AddToResults(operand_id_abi_t{.Value = id.value});
        }
        if (options.include_value_preview) {
            (void)op->AddToResults(operand_id_abi_t{.Value = out_values.value});
        }

        auto bytecode = b.serialize();
        wil::com_ptr<remote_op_result_t> result;
        const HRESULT exec_hr = op->Execute(static_cast<UINT32>(bytecode.size()), bytecode.data(), result.put());
        if (FAILED(exec_hr) || !result) {
            fallback_reason = std::format("Remote Execute failed (0x{:08X})", static_cast<std::uint32_t>(exec_hr));
            return std::nullopt;
        }

        remote_op_status_t status = ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_ExecutionFailure;
        (void)result->get_Status(&status);
        if (status != ABI::Windows::UI::UIAutomation::Core::AutomationRemoteOperationStatus_Success) {
            HRESULT ext_hr = S_OK;
            INT32 err_loc = -1;
            (void)result->get_ExtendedError(&ext_hr);
            (void)result->get_ErrorLocation(&err_loc);
            fallback_reason = format_remote_status(status, ext_hr, err_loc);
            return std::nullopt;
        }

        auto elems = extract_inspectable_array(result.get(), out_elems);
        auto parents = extract_inspectable_array(result.get(), out_parents);
        auto names = extract_inspectable_array(result.get(), out_names);
        auto auto_ids = extract_inspectable_array(result.get(), out_auto_ids);
        auto classes = extract_inspectable_array(result.get(), out_classes);
        auto types = extract_inspectable_array(result.get(), out_types);
        auto rects = extract_inspectable_array(result.get(), out_rects);
        auto enableds = extract_inspectable_array(result.get(), out_enabled);
        auto offscreens = extract_inspectable_array(result.get(), out_offscreen);
        auto focuseds = extract_inspectable_array(result.get(), out_focused);
        auto focusables = extract_inspectable_array(result.get(), out_focusable);
        auto is_ctrls = extract_inspectable_array(result.get(), out_is_ctrl);
        auto values = options.include_value_preview ? extract_inspectable_array(result.get(), out_values)
                                                    : std::vector<wil::com_ptr<IInspectable>>{};

        if (elems.empty()) {
            fallback_reason = "remote subtree capture returned empty result set";
            return std::nullopt;
        }

        // Verify that Remote Ops Navigate did not miss child HWND fragments (e.g. Win32 HWND host proxies).
        if (elems.size() == 1U && options.max_depth > 0U) {
            auto walker = get_tree_walker(automation, options.view);
            wil::com_ptr<IUIAutomationElement> first_classic_child;
            if (SUCCEEDED(walker->GetFirstChildElement(root, first_classic_child.put())) && first_classic_child) {
                fallback_reason = "provider tree crosses child HWND/fragment boundaries not traversed by remote Navigate";
                return std::nullopt;
            }
        }

        raw_capture_result capture;
        capture.engine_used = snapshot_engine::remote_ops;
        capture.truncated = inspectable_to_bool(get_single_operand(result.get(), truncated_flag).get()).value_or(false);
        capture.nodes.reserve(elems.size());

        for (std::size_t i = 0; i < elems.size(); ++i) {
            raw_captured_node node;
            if (i < parents.size()) {
                node.parent_index = inspectable_to_int32(parents[i].get()).value_or(-1);
            }
            if (elems[i]) {
                (void)elems[i]->QueryInterface(IID_PPV_ARGS(node.element.put()));
            }
            if (i < names.size()) {
                node.name = inspectable_to_utf8(names[i].get());
            }
            if (i < auto_ids.size()) {
                node.automation_id = inspectable_to_utf8(auto_ids[i].get());
            }
            if (i < classes.size()) {
                node.class_name = inspectable_to_utf8(classes[i].get());
            }
            if (i < types.size()) {
                node.type = static_cast<control_type>(inspectable_to_int32(types[i].get()).value_or(0));
            }
            if (i < rects.size()) {
                node.bounds = inspectable_to_rect(rects[i].get());
            }
            if (i < enableds.size()) {
                node.is_enabled = inspectable_to_bool(enableds[i].get()).value_or(false);
            }
            if (i < offscreens.size()) {
                node.is_offscreen = inspectable_to_bool(offscreens[i].get()).value_or(false);
            }
            if (i < focuseds.size()) {
                node.is_focused = inspectable_to_bool(focuseds[i].get()).value_or(false);
            }
            if (i < focusables.size()) {
                node.is_keyboard_focusable = inspectable_to_bool(focusables[i].get()).value_or(false);
            }
            if (i < is_ctrls.size()) {
                node.is_control_element = inspectable_to_bool(is_ctrls[i].get()).value_or(true);
            }
            if (i < values.size()) {
                std::string text = inspectable_to_utf8(values[i].get());
                if (!text.empty()) {
                    node.value_preview = std::move(text);
                }
            }
            capture.nodes.push_back(std::move(node));
        }

        return capture;
    }
} // namespace koyu::detail
