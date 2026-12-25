#pragma once

#include <cstdint>

#include <koyu/detail/com_helpers.hpp>
#include <koyu/context.hpp>
#include <koyu/execution.hpp>

namespace koyu::detail {
    // Releases a COM pointer in the MTA; if that cannot be arranged it is left for its own destructor.
    template<typename Interface>
    auto release_on_mta(wil::com_ptr<Interface>& pointer) noexcept -> void {
        if (!pointer) {
            return;
        }
        try {
            run_on_mta([&pointer]() noexcept { pointer.reset(); });
        }
        catch (...) {
        }
    }

    struct automation_context_state {
        explicit automation_context_state(context_options opts) : options(opts) {
            check_hr(::CoIncrementMTAUsage(mta_usage.put()), "CoIncrementMTAUsage failed");
        }

        automation_context_state(const automation_context_state&) = delete;

        automation_context_state(automation_context_state&&) = delete;

        ~automation_context_state() noexcept {
            release_on_mta(automation6);
            release_on_mta(automation);
        }

        auto operator=(const automation_context_state&) -> automation_context_state& = delete;

        auto operator=(automation_context_state&&) -> automation_context_state& = delete;

        // Keeps the process MTA alive, which puts every thread that never initialized COM (such as the parallel scheduler's
        // threads) in it implicitly. Declared before the COM pointers so that it outlives them.
        wil::unique_mta_usage_cookie mta_usage;
        context_options options;
        dpi_awareness_result dpi_result = dpi_awareness_result::unsupported;
        wil::com_ptr<IUIAutomation> automation;
        wil::com_ptr<IUIAutomation6> automation6;
        std::uint32_t uia_version = 1;
        bool remote_operations_available = false;
    };
} // namespace koyu::detail
