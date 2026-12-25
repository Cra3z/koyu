#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <exception>
#include <format>
#include <optional>
#include <ratio>
#include <system_error>
#include <type_traits>
#include <utility>

#include <windows.h>
#include <objbase.h>
#include <wil/resource.h>

#include <koyu/error.hpp>
#include <koyu/execution.hpp>

namespace koyu {
    namespace {
        // Completes on a Win32 thread-pool thread once the delay has elapsed or stop is requested.
        class timer_sender {
        public:
            using sender_concept = execution::sender_tag;
            using completion_signatures = execution::completion_signatures<execution::set_value_t(),
                                                                           execution::set_error_t(std::exception_ptr),
                                                                           execution::set_stopped_t()>;

            template<typename Receiver>
            class operation {
            public:
                using operation_state_concept = execution::operation_state_tag;

            private:
                struct stop_early {
                    auto operator()() const noexcept -> void {
                        self->on_stop();
                    }

                    operation* self = nullptr;
                };

                using stop_token_t = execution::stop_token_of_t<execution::env_of_t<Receiver>>;

            public:
                operation(std::chrono::milliseconds delay, Receiver receiver) noexcept :
                    delay_(delay), receiver_(std::move(receiver)) {
                }

                operation(const operation&) = delete;

                operation(operation&&) = delete;

            public:
                ~operation() noexcept = default;

            public:
                auto operator=(const operation&) -> operation& = delete;

                auto operator=(operation&&) -> operation& = delete;

            public:
                auto start() & noexcept -> void {
                    timer_.reset(::CreateThreadpoolTimer(&operation::on_expiry, this, nullptr));
                    stop_work_.reset(timer_ ? ::CreateThreadpoolWork(&operation::on_stop_work, this, nullptr) : nullptr);
                    if (!timer_ || !stop_work_) {
                        const std::error_code error = make_win32_error_code(::GetLastError());
                        execution::set_error(std::move(receiver_),
                                             std::make_exception_ptr(std::system_error(error, "creating a timer failed")));
                        return;
                    }
                    const auto stop = execution::get_stop_token(execution::get_env(receiver_));
                    on_stop_.emplace(stop, stop_early{.self = this});
                    // `inplace_stop_callback` can miss a request made while it is being registered.
                    if (stop.stop_requested()) {
                        on_stop();
                    }
                    // A negative FILETIME is a relative due time in 100 ns units.
                    using file_time_ticks = std::chrono::duration<std::int64_t, std::ratio<1, 10'000'000>>;
                    ULARGE_INTEGER due{};
                    due.QuadPart = static_cast<ULONGLONG>(-std::chrono::duration_cast<file_time_ticks>(delay_).count());
                    FILETIME due_time{.dwLowDateTime = due.LowPart, .dwHighDateTime = due.HighPart};
                    ::SetThreadpoolTimer(timer_.get(), &due_time, 0, 0);
                    if (arrive()) {
                        cancel_timer();
                        complete();
                    }
                }

            private:
                static auto CALLBACK on_expiry(PTP_CALLBACK_INSTANCE /*instance*/, void* context, PTP_TIMER /*timer*/) noexcept
                    -> void {
                    auto& self = *static_cast<operation*>(context);
                    if (self.claim() && self.arrive()) {
                        self.complete();
                    }
                }

                static auto CALLBACK on_stop_work(PTP_CALLBACK_INSTANCE /*instance*/, void* context, PTP_WORK /*work*/) noexcept
                    -> void {
                    auto& self = *static_cast<operation*>(context);
                    if (self.arrive()) {
                        self.cancel_timer();
                        self.complete();
                    }
                }

                // Completes on a pool thread, not here: completing could destroy the stop source that is calling this.
                auto on_stop() noexcept -> void {
                    if (claim()) {
                        ::SubmitThreadpoolWork(stop_work_.get());
                    }
                }

                // Expiry and stop request compete for the right to end the operation.
                [[nodiscard]] auto claim() noexcept -> bool {
                    return !claimed_.exchange(true, std::memory_order_acq_rel);
                }

                // Called by `start()` when it is done and by the callback that won the claim. True for the later of the two,
                // which has to complete the operation; so it cannot be destroyed while `start()` is still using it.
                [[nodiscard]] auto arrive() noexcept -> bool {
                    return arrived_.exchange(true, std::memory_order_acq_rel);
                }

                // Afterwards `on_expiry` is neither running nor going to run. Must not be called from `on_expiry` itself, which
                // does not need it since the timer fires only once.
                auto cancel_timer() noexcept -> void {
                    ::SetThreadpoolTimer(timer_.get(), nullptr, 0, 0);
                    ::WaitForThreadpoolTimerCallbacks(timer_.get(), TRUE);
                }

                auto complete() noexcept -> void {
                    // Waits for a concurrent `on_stop()`.
                    on_stop_.reset();
                    if (execution::get_stop_token(execution::get_env(receiver_)).stop_requested()) {
                        execution::set_stopped(std::move(receiver_));
                    }
                    else {
                        execution::set_value(std::move(receiver_));
                    }
                }

            private:
                std::chrono::milliseconds delay_;
                Receiver receiver_;
                // Closed without waiting, since the operation may be destroyed from within a callback of either.
                wil::unique_any<PTP_TIMER, decltype(&::CloseThreadpoolTimer), ::CloseThreadpoolTimer> timer_;
                wil::unique_any<PTP_WORK, decltype(&::CloseThreadpoolWork), ::CloseThreadpoolWork> stop_work_;
                std::atomic<bool> claimed_{false};
                std::atomic<bool> arrived_{false};
                std::optional<execution::stop_callback_for_t<stop_token_t, stop_early>> on_stop_;
            };

        public:
            explicit timer_sender(std::chrono::milliseconds delay) noexcept :
                delay_(std::max(delay, std::chrono::milliseconds{0})) {
            }

        public:
            template<typename...>
            static consteval auto get_completion_signatures() noexcept -> completion_signatures {
                return {};
            }

            template<execution::receiver Receiver>
            [[nodiscard]] auto connect(Receiver&& receiver) const noexcept -> operation<std::remove_cvref_t<Receiver>> {
                return {delay_, std::forward<Receiver>(receiver)};
            }

        private:
            std::chrono::milliseconds delay_;
        };
    } // namespace

    auto resume_after(std::chrono::milliseconds delay) -> execution::task<> {
        co_await timer_sender{delay};
    }

    namespace detail {
        auto is_mta_thread() noexcept -> bool {
            APTTYPE type = APTTYPE_CURRENT;
            APTTYPEQUALIFIER qualifier = APTTYPEQUALIFIER_NONE;
            return SUCCEEDED(::CoGetApartmentType(&type, &qualifier)) && type == APTTYPE_MTA;
        }

        auto timed_out_error(std::chrono::milliseconds timeout, std::string_view context) -> std::exception_ptr {
            const auto message = std::format("{} timed out after {} ms", context, timeout.count());
            return std::make_exception_ptr(std::system_error(std::make_error_code(std::errc::timed_out), message));
        }
    } // namespace detail
} // namespace koyu
