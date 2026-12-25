#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include <koyu/detail/com_helpers.hpp>
#include <koyu/detail/context_state.hpp>
#include <koyu/element.hpp>

namespace koyu::detail {
    struct element_state {
        element_state(std::shared_ptr<automation_context_state> ctx, wil::com_ptr<IUIAutomationElement> el) noexcept :
            context(std::move(ctx)), element(std::move(el)) {
        }

        element_state(const element_state&) = delete;

        element_state(element_state&&) = delete;

        ~element_state() noexcept {
            release_on_mta(element);
        }

        auto operator=(const element_state&) -> element_state& = delete;

        auto operator=(element_state&&) -> element_state& = delete;

        std::shared_ptr<automation_context_state> context;
        wil::com_ptr<IUIAutomationElement> element;
    };

    // Must be called in the MTA.
    [[nodiscard]] auto element_from_hwnd(const std::shared_ptr<automation_context_state>& context, std::uintptr_t hwnd)
        -> ui_element;
} // namespace koyu::detail
