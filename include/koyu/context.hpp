#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <koyu/element.hpp>
#include <koyu/execution.hpp>
#include <koyu/geometry.hpp>

namespace koyu {
    struct context_options {
        bool enable_per_monitor_v2_dpi = true;
        std::chrono::milliseconds connection_timeout{2000};
        std::chrono::milliseconds transaction_timeout{5000};
        bool prefer_remote_operations = true;
    };

    namespace detail {
        struct automation_context_state;
    } // namespace detail

    class automation_context {
    public:
        explicit automation_context(context_options options = {});

        automation_context(const automation_context&) = delete;

        automation_context(automation_context&&) noexcept = default;

    public:
        ~automation_context() noexcept = default;

    public:
        auto operator=(const automation_context&) -> automation_context& = delete;

        auto operator=(automation_context&&) noexcept -> automation_context& = default;

    public:
        [[nodiscard]] auto options() const noexcept -> const context_options&;

        [[nodiscard]] auto dpi_result() const noexcept -> dpi_awareness_result;

        [[nodiscard]] auto uia_interface_version() const noexcept -> std::uint32_t;

        [[nodiscard]] auto is_remote_operations_available() const noexcept -> bool;

        [[nodiscard]] auto scheduler() const -> execution::parallel_scheduler;

        [[nodiscard]] auto desktop() const -> ui_element;

        [[nodiscard]] auto focused_element() const -> ui_element;

        [[nodiscard]] auto element_from_point(point pt) const -> ui_element;

        [[nodiscard]] auto element_from_hwnd(std::uintptr_t hwnd) const -> ui_element;

        [[nodiscard]] auto find(const element_locator& locator) const -> ui_element;

        [[nodiscard]] auto try_find(const element_locator& locator) const -> std::optional<ui_element>;

        [[nodiscard]] auto find_all(const element_locator& locator, std::size_t limit = 0) const -> std::vector<ui_element>;

        [[nodiscard]] auto wait_for(const element_locator& locator,
                                    std::chrono::milliseconds timeout = std::chrono::milliseconds{5000},
                                    std::chrono::milliseconds poll_interval = std::chrono::milliseconds{50}) const -> ui_element;

        [[nodiscard]] auto async_find(element_locator locator) const -> execution::task<ui_element>;

        // Polls until the element appears or stop is requested; compose with `with_timeout` to bound the wait.
        [[nodiscard]] auto
        async_wait_for(element_locator locator, std::chrono::milliseconds poll_interval = std::chrono::milliseconds{50}) const
            -> execution::task<ui_element>;

        template<typename Fn>
        auto run_sync(Fn&& fn) const -> std::remove_cvref_t<std::invoke_result_t<Fn&>> {
            return detail::run_on_mta(std::forward<Fn>(fn));
        }

        // `fn` may take an `execution::inplace_stop_token` to observe cancellation.
        template<typename Fn>
        [[nodiscard]] auto async_run(Fn&& fn) const -> execution::task<detail::invoke_with_stop_result_t<std::decay_t<Fn>>> {
            return detail::async_on_mta(
                [state = state_, work = std::forward<Fn>(fn)](execution::inplace_stop_token stop) mutable -> decltype(auto) {
                    return detail::invoke_with_stop(work, stop);
                });
        }

        [[nodiscard]] auto internal_state() const noexcept -> const std::shared_ptr<detail::automation_context_state>& {
            return state_;
        }

    private:
        std::shared_ptr<detail::automation_context_state> state_;
    };
} // namespace koyu
