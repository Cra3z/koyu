#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <koyu/detail/com_helpers.hpp>
#include <koyu/detail/context_state.hpp>
#include <koyu/element.hpp>

namespace koyu::detail {
    [[nodiscard]] auto get_tree_walker(IUIAutomation* automation, tree_view view) -> wil::com_ptr<IUIAutomationTreeWalker>;

    [[nodiscard]] auto create_properties_cache_request(IUIAutomation* automation, bool include_patterns)
        -> wil::com_ptr<IUIAutomationCacheRequest>;

    [[nodiscard]] auto read_cached_properties(IUIAutomationElement* cached_element, bool include_patterns) -> element_properties;

    [[nodiscard]] auto read_live_properties(IUIAutomation* automation, IUIAutomationElement* element, bool include_patterns)
        -> element_properties;

    [[nodiscard]] auto read_runtime_id(IUIAutomationElement* element) -> std::vector<std::int32_t>;

    [[nodiscard]] auto read_supported_patterns_cached(IUIAutomationElement* cached_element) -> std::vector<pattern_id>;

    [[nodiscard]] auto find_elements_iterative(IUIAutomation* automation,
                                               IUIAutomationElement* root,
                                               const element_locator& locator,
                                               std::size_t limit,
                                               execution::inplace_stop_token stop)
        -> std::vector<wil::com_ptr<IUIAutomationElement>>;
} // namespace koyu::detail
