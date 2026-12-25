#pragma once

#include <chrono>
#include <concepts>
#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include <beman/execution/execution.hpp>

#include <koyu/when_any.hpp>

namespace koyu {
    namespace execution = beman::execution;

    // Async operations are `execution::task`s, which have scheduler affinity: after every `co_await` they are back on the
    // scheduler they were started on. That one comes from `get_start_scheduler` of the receiver's environment, which
    // `sync_wait` and an awaiting `execution::task` provide; for `spawn` etc. add it with `write_env`.
    // `with_timeout` and `when_any` are plain sender algorithms: they complete on the thread of their last child to complete.

    // Completes once `delay` has elapsed, or with `set_stopped()` as soon as stop is requested. Blocks no thread meanwhile.
    [[nodiscard]] auto resume_after(std::chrono::milliseconds delay) -> execution::task<>;

    namespace detail {
        // True when the calling thread is in the COM MTA, either explicitly or implicitly (a thread that never initialized
        // COM while something in the process, e.g. an `automation_context`, keeps the MTA alive).
        [[nodiscard]] auto is_mta_thread() noexcept -> bool;

        // Runs `fn` in the MTA and waits for it: inline if already there, otherwise on the parallel scheduler.
        // The caller must keep the MTA alive (see `automation_context_state::mta_usage`).
        template<typename Fn>
        auto run_on_mta(Fn&& fn) -> std::remove_cvref_t<std::invoke_result_t<Fn&>> {
            if (is_mta_thread()) {
                return std::invoke(fn);
            }
            // `sync_wait` provides no stop token, so the result is always engaged.
            auto result = execution::sync_wait(execution::schedule(execution::get_parallel_scheduler())
                                               | execution::then([&fn]() { return std::invoke(fn); }));
            if constexpr (!std::is_void_v<std::invoke_result_t<Fn&>>) {
                return std::get<0>(*std::move(result));
            }
        }

        template<typename Fn>
        auto invoke_with_stop(Fn& fn, execution::inplace_stop_token stop) -> decltype(auto) {
            if constexpr (std::invocable<Fn&, execution::inplace_stop_token>) {
                return std::invoke(fn, stop);
            }
            else {
                return std::invoke(fn);
            }
        }

        template<typename Fn>
        using invoke_with_stop_result_t =
            std::remove_cvref_t<decltype(invoke_with_stop(std::declval<Fn&>(), std::declval<execution::inplace_stop_token>()))>;

        // Runs `fn` on the parallel scheduler, passing it the receiver's stop token if it accepts one. If stop was requested by
        // the time `fn` returns or throws, that outcome is dropped and the task completes with `set_stopped()`.
        // `fn` must own whatever keeps the MTA alive while the task is running.
        template<typename Fn>
        [[nodiscard]] auto async_on_mta(Fn fn) -> execution::task<invoke_with_stop_result_t<Fn>> {
            using result_t = invoke_with_stop_result_t<Fn>;

            const auto stop = co_await execution::read_env(execution::get_stop_token);
            std::optional<std::conditional_t<std::is_void_v<result_t>, std::monostate, result_t>> result;
            const auto work = [&]() {
                if (stop.stop_requested()) {
                    return;
                }
                if constexpr (std::is_void_v<result_t>) {
                    invoke_with_stop(fn, stop);
                    result.emplace();
                }
                else {
                    result.emplace(invoke_with_stop(fn, stop));
                }
            };
            try {
                // `work` has to be part of the sender: after the `co_await` the task is back on its start scheduler.
                co_await (execution::schedule(execution::get_parallel_scheduler()) | execution::then(work));
            }
            catch (...) {
                if (!stop.stop_requested()) {
                    throw;
                }
            }
            if (stop.stop_requested()) {
                co_await execution::just_stopped();
            }

            if constexpr (!std::is_void_v<result_t>) {
                co_return *std::move(result);
            }
        }

        [[nodiscard]] auto timed_out_error(std::chrono::milliseconds timeout, std::string_view context) -> std::exception_ptr;
    } // namespace detail

    // Completes like `work` unless `timeout` elapses first: then `work` is requested to stop and, once it has, the result is
    // the error `std::errc::timed_out`. A stop request from the caller is not a timeout and completes with `set_stopped()`.
    template<execution::sender Sender>
    [[nodiscard]] auto with_timeout(Sender&& work, std::chrono::milliseconds timeout, std::string context = "operation")
        -> execution::sender auto {
        // `let_value` rather than a throwing `then`, which would add a `set_value_t()` completion to those of `work`.
        return when_any(std::forward<Sender>(work),
                        resume_after(timeout) | execution::let_value([timeout, context = std::move(context)]() {
                            return execution::just_error(detail::timed_out_error(timeout, context));
                        }));
    }
} // namespace koyu
