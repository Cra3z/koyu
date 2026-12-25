#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <koyu/detail/com_helpers.hpp>
#include <koyu/snapshot.hpp>

namespace koyu::detail {
    struct raw_captured_node {
        std::int32_t parent_index = -1;
        wil::com_ptr<IUIAutomationElement> element;
        control_type type = control_type::unknown;
        std::string name;
        std::string automation_id;
        std::string class_name;
        std::optional<std::string> value_preview;
        rect bounds;
        bool is_enabled = false;
        bool is_offscreen = false;
        bool is_focused = false;
        bool is_keyboard_focusable = false;
        bool is_control_element = true;
        std::vector<pattern_id> supported_patterns;
        std::vector<std::int32_t> runtime_id;
    };

    struct raw_capture_result {
        std::vector<raw_captured_node> nodes;
        bool truncated = false;
        snapshot_engine engine_used = snapshot_engine::classic_uia;
        std::string fallback_reason;
    };

    struct remote_batch_properties {
        std::string name;
        std::string automation_id;
        std::string class_name;
        control_type type = control_type::unknown;
        rect bounds;
        bool is_enabled = false;
        bool is_offscreen = false;
        bool is_focused = false;
        bool is_keyboard_focusable = false;
        bool is_control_element = true;
        std::optional<std::string> value_preview;
        std::vector<pattern_id> supported_patterns;
    };

    [[nodiscard]] auto
    try_remote_fetch_element_properties(IUIAutomationElement* element, bool include_value_preview, std::string& failure_reason)
        -> std::optional<remote_batch_properties>;

    [[nodiscard]] auto try_remote_capture_subtree(IUIAutomation* automation,
                                                  IUIAutomationElement* root,
                                                  const snapshot_options& options,
                                                  std::string& fallback_reason) -> std::optional<raw_capture_result>;
} // namespace koyu::detail
