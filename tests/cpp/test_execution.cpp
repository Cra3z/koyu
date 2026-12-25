#include <atomic>
#include <chrono>
#include <concepts>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>

#include <windows.h>
#include <objbase.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <koyu/context.hpp>
#include <koyu/error.hpp>
#include <koyu/execution.hpp>
#include <koyu/when_any.hpp>

namespace {
    [[nodiscard]] auto current_apartment() -> APTTYPE {
        APTTYPE type = APTTYPE_CURRENT;
        APTTYPEQUALIFIER qualifier = APTTYPEQUALIFIER_NONE;
        return SUCCEEDED(::CoGetApartmentType(&type, &qualifier)) ? type : APTTYPE_CURRENT;
    }

    template<typename Fn>
    auto run_in_sta(Fn fn) -> void {
        std::thread([&fn]() {
            const HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            fn();
            if (SUCCEEDED(hr)) {
                ::CoUninitialize();
            }
        }).join();
    }

    auto coroutine_pipeline(const koyu::automation_context& ctx) -> koyu::execution::task<int> {
        const int a = co_await ctx.async_run([]() { return 20; });
        const int b = co_await ctx.async_run([a]() { return a + 22; });
        co_return b;
    }

    auto coroutine_error_flow(const koyu::automation_context& ctx) -> koyu::execution::task<void> {
        co_await ctx.async_run([]() { koyu::throw_error(std::errc::timed_out, "simulated async timeout"); });
    }

    // Counts the `co_await`s after which the coroutine is not on the thread it was started on.
    auto count_strays(const koyu::automation_context& ctx) -> koyu::execution::task<int> {
        using namespace std::chrono_literals;
        const auto start = std::this_thread::get_id();
        int strays = 0;
        const auto check = [&]() { strays += std::this_thread::get_id() != start ? 1 : 0; };

        co_await koyu::execution::schedule(ctx.scheduler());
        check();
        const auto worker = co_await ctx.async_run([]() { return std::this_thread::get_id(); });
        check();
        strays += worker == start ? 1 : 0;
        co_await koyu::resume_after(1ms);
        check();
        co_await koyu::with_timeout(ctx.async_run([]() { return 0; }), 30s);
        check();
        try {
            co_await ctx.async_run([]() { koyu::throw_error(std::errc::timed_out, "simulated"); });
        }
        catch (const std::system_error&) {
            check();
        }
        co_return strays;
    }

    // Completes with `set_stopped()` from within the stop callback, that is, on the thread requesting stop.
    struct stop_waiter {
        using sender_concept = koyu::execution::sender_tag;

        template<typename Receiver>
        struct operation {
            using operation_state_concept = koyu::execution::operation_state_tag;

            struct on_stop {
                auto operator()() const noexcept -> void {
                    auto& op = *self;
                    op.callback.reset(); // Destroys `*this`.
                    koyu::execution::set_stopped(std::move(op.receiver));
                }

                operation* self;
            };

            auto start() & noexcept -> void {
                callback.emplace(koyu::execution::get_stop_token(koyu::execution::get_env(receiver)), on_stop{this});
                started->fetch_add(1);
            }

            std::atomic<int>* started;
            Receiver receiver;
            std::optional<koyu::execution::inplace_stop_callback<on_stop>> callback;
        };

        template<typename...>
        static consteval auto get_completion_signatures() noexcept
            -> koyu::execution::completion_signatures<koyu::execution::set_value_t(), koyu::execution::set_stopped_t()> {
            return {};
        }

        template<koyu::execution::receiver Receiver>
        auto connect(Receiver receiver) const noexcept -> operation<Receiver> {
            return {started, std::move(receiver), std::nullopt};
        }

        std::atomic<int>* started;
    };
} // namespace

TEST_CASE("run_sync runs work in the COM MTA even from an STA caller", "[execution]") {
    const koyu::automation_context ctx;

    APTTYPE caller = APTTYPE_CURRENT;
    APTTYPE callee = APTTYPE_CURRENT;
    bool nested_inline = false;
    bool error_propagated = false;
    run_in_sta([&]() {
        caller = current_apartment();
        ctx.run_sync([&]() {
            callee = current_apartment();
            const auto outer = std::this_thread::get_id();
            nested_inline = ctx.run_sync([]() { return std::this_thread::get_id(); }) == outer;
        });
        try {
            ctx.run_sync([]() { koyu::throw_error(std::errc::timed_out, "simulated"); });
        }
        catch (const std::system_error& ex) {
            error_propagated = ex.code() == std::errc::timed_out;
        }
    });

    REQUIRE(caller != APTTYPE_MTA);
    REQUIRE(callee == APTTYPE_MTA);
    REQUIRE(nested_inline);
    REQUIRE(error_propagated);
}

TEST_CASE("UI elements can be used and released from an STA thread", "[execution][integration]") {
    bool alive = false;
    run_in_sta([&]() {
        const koyu::automation_context ctx;
        const auto desktop = ctx.desktop();
        alive = desktop.is_alive();
    });
    REQUIRE(alive);
}

TEST_CASE("async_run composes with beman::execution algorithms on the parallel scheduler", "[execution]") {
    const koyu::automation_context ctx;
    REQUIRE(ctx.scheduler() == koyu::execution::get_parallel_scheduler());

    auto apartment = koyu::execution::schedule(ctx.scheduler()) | koyu::execution::then([]() { return current_apartment(); });
    const auto result = koyu::execution::sync_wait(std::move(apartment));
    REQUIRE(result.has_value());
    REQUIRE(std::get<0>(*result) == APTTYPE_MTA);

    auto both = koyu::execution::when_all(ctx.async_run([]() { return 10; }), ctx.async_run([]() { return 32; }));
    const auto pair_res = koyu::execution::sync_wait(std::move(both));
    REQUIRE(pair_res.has_value());
    REQUIRE(std::get<0>(*pair_res) + std::get<1>(*pair_res) == 42);
}

TEST_CASE("a coroutine awaits async operations and propagates their errors", "[execution][coroutine]") {
    const koyu::automation_context ctx;

    const auto ok_res = koyu::execution::sync_wait(coroutine_pipeline(ctx));
    REQUIRE(ok_res.has_value());
    REQUIRE(std::get<0>(*ok_res) == 42);

    try {
        (void)koyu::execution::sync_wait(coroutine_error_flow(ctx));
        FAIL("expected std::system_error");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == std::errc::timed_out);
    }
}

TEST_CASE("async operations have scheduler affinity", "[execution][coroutine]") {
    using namespace std::chrono_literals;
    namespace ex = koyu::execution;
    const koyu::automation_context ctx;
    // `sync_wait` runs its scheduler on the calling thread.
    const auto caller = std::this_thread::get_id();

    SECTION("for the coroutine awaiting them") {
        for (int i = 0; i < 200; ++i) {
            const auto strays = ex::sync_wait(count_strays(ctx));
            REQUIRE(strays.has_value());
            REQUIRE(std::get<0>(*strays) == 0);
        }
    }

    SECTION("for the sender algorithms they are composed with, however they complete") {
        const auto here = [caller](auto&&...) noexcept { return std::this_thread::get_id() == caller; };
        const auto completes_here = [&here](auto sender, ex::inplace_stop_token stop = {}) {
            auto adapted = std::move(sender) | ex::then(here) | ex::upon_error(here) | ex::upon_stopped(here);
            return std::get<0>(*ex::sync_wait(ex::write_env(std::move(adapted), ex::prop{ex::get_stop_token, stop})));
        };
        for (int i = 0; i < 200; ++i) {
            REQUIRE(completes_here(ctx.async_run([]() { return 0; })));
            REQUIRE(completes_here(ctx.async_run([]() { koyu::throw_error(std::errc::timed_out, "simulated"); })));
            REQUIRE(completes_here(koyu::resume_after(0ms)));
            REQUIRE(completes_here(koyu::with_timeout(ctx.async_run([]() { return 0; }), 30s)));

            ex::inplace_stop_source stop_source;
            std::thread canceller([&]() { stop_source.request_stop(); });
            const bool stopped_here = completes_here(koyu::resume_after(30s), stop_source.get_token());
            canceller.join();
            REQUIRE(stopped_here);
        }
    }
}

TEST_CASE("async_run never runs its work on the awaiting thread", "[execution][coroutine]") {
    const koyu::automation_context ctx;
    int on_caller = 0;
    int outside_mta = 0;
    // Repeated because a fast completion can beat the suspension of the awaiting coroutine.
    run_in_sta([&]() {
        for (int i = 0; i < 3000; ++i) {
            const auto caller = std::this_thread::get_id();
            const auto result = koyu::execution::sync_wait(ctx.async_run([&]() {
                outside_mta += current_apartment() != APTTYPE_MTA ? 1 : 0;
                return std::this_thread::get_id();
            }));
            on_caller += std::get<0>(*result) == caller ? 1 : 0;
        }
    });
    REQUIRE(on_caller == 0);
    REQUIRE(outside_mta == 0);
}

TEST_CASE("async_run completes with set_stopped when stop is requested", "[execution][cancellation]") {
    const koyu::automation_context ctx;
    koyu::execution::inplace_stop_source stop_source;
    const auto with_stop = [&stop_source](auto sender) {
        return koyu::execution::write_env(
            std::move(sender), koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
        );
    };

    SECTION("while running, even if the work then throws") {
        const bool throws = GENERATE(false, true);
        std::atomic<bool> started{false};
        auto work = with_stop(ctx.async_run([&, throws](koyu::execution::inplace_stop_token stop) {
            started.store(true);
            started.notify_one();
            while (!stop.stop_requested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds{1});
            }
            if (throws) {
                throw std::runtime_error("interrupted");
            }
        }));
        std::thread canceller([&]() {
            started.wait(false);
            stop_source.request_stop();
        });
        const auto result = koyu::execution::sync_wait(std::move(work));
        canceller.join();
        REQUIRE(!result.has_value());
    }

    SECTION("before starting, without running the work") {
        std::atomic<bool> ran{false};
        stop_source.request_stop();
        REQUIRE(!koyu::execution::sync_wait(with_stop(ctx.async_run([&]() { ran.store(true); }))).has_value());
        REQUIRE(!ran.load());
    }
}

TEST_CASE("an async operation keeps the automation context state alive", "[execution][context]") {
    auto ctx = std::make_unique<koyu::automation_context>();
    auto work = ctx->async_run([]() { return current_apartment(); });
    ctx.reset();
    const auto result = koyu::execution::sync_wait(std::move(work));
    REQUIRE(result.has_value());
    REQUIRE(std::get<0>(*result) == APTTYPE_MTA);
}

TEST_CASE("resume_after waits for the delay and is cut short by a stop request", "[execution][timer]") {
    using namespace std::chrono_literals;
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&start]() { return std::chrono::steady_clock::now() - start; };

    SECTION("elapses") {
        REQUIRE(koyu::execution::sync_wait(koyu::resume_after(50ms)).has_value());
        REQUIRE(elapsed() >= 45ms);
        REQUIRE(koyu::execution::sync_wait(koyu::resume_after(0ms)).has_value());
    }

    SECTION("stops, whenever the request arrives") {
        for (const auto request_after : {0us, 1us, 20us, 100us, 1000us, 20'000us}) {
            koyu::execution::inplace_stop_source stop_source;
            std::thread canceller([&]() {
                const auto until = std::chrono::steady_clock::now() + request_after;
                while (std::chrono::steady_clock::now() < until) {
                }
                stop_source.request_stop();
            });
            const auto result = koyu::execution::sync_wait(koyu::execution::write_env(
                koyu::resume_after(30s), koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
            ));
            canceller.join();
            REQUIRE(!result.has_value());
        }
        REQUIRE(elapsed() < 10s);
    }

    SECTION("completes exactly once when stop races with expiry") {
        for (int i = 0; i < 400; ++i) {
            // Spinning, unlike sleeping, spreads the requests evenly around the expiry.
            const auto request_after = std::chrono::microseconds{(i * 37) % 2500};
            koyu::execution::inplace_stop_source stop_source;
            std::thread canceller([&]() {
                const auto until = std::chrono::steady_clock::now() + request_after;
                while (std::chrono::steady_clock::now() < until) {
                }
                stop_source.request_stop();
            });
            (void)koyu::execution::sync_wait(koyu::execution::write_env(
                koyu::resume_after(std::chrono::milliseconds{i % 2}),
                koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
            ));
            canceller.join();
        }
        REQUIRE(elapsed() < 30s);
    }
}

TEST_CASE("when_any completes like its first child to complete", "[execution][when_any]") {
    using namespace std::chrono_literals;
    namespace ex = koyu::execution;
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&start]() { return std::chrono::steady_clock::now() - start; };
    const auto never = []() { return koyu::resume_after(30s); };

    SECTION("with its value, stopping the others") {
        const auto result = ex::sync_wait(koyu::when_any(never() | ex::then([]() { return 1; }), ex::just(42), never() | ex::then([]() {
                                                             return 3;
                                                         })));
        REQUIRE(result.has_value());
        REQUIRE(std::get<0>(*result) == 42);
    }

    SECTION("with its value, of any type") {
        const auto text = ex::sync_wait(
            ex::into_variant(koyu::when_any(never() | ex::then([]() { return 1; }), ex::just(std::string("text"), 'c')))
        );
        REQUIRE(text.has_value());
        REQUIRE(std::get<0>(*text) == decltype(std::get<0>(*text)){std::tuple{std::string("text"), 'c'}});

        const auto moved = ex::sync_wait(koyu::when_any(ex::just(std::make_unique<int>(7))));
        REQUIRE(*std::get<0>(*moved) == 7);
    }

    SECTION("with its error") {
        REQUIRE_THROWS_AS(ex::sync_wait(koyu::when_any(never(), ex::just() | ex::then([]() { throw std::runtime_error("first"); }))),
                          std::runtime_error);
        // An error of a child that has already lost is dropped.
        const auto result = ex::sync_wait(koyu::when_any(ex::just(1), ex::just(2) | ex::then([](int) -> int {
                                                             throw std::runtime_error("late");
                                                         })));
        REQUIRE(std::get<0>(*result) == 1);
    }

    SECTION("with set_stopped") {
        REQUIRE(!ex::sync_wait(koyu::when_any(never(), ex::just_stopped())).has_value());
    }

    SECTION("with an error if storing its value throws") {
        struct throwing_copy {
            throwing_copy() = default;

            throwing_copy(const throwing_copy&) {
                throw std::runtime_error("copy");
            }

            throwing_copy(throwing_copy&&) noexcept(false) {
                throw std::runtime_error("move");
            }
        };
        auto child = ex::just() | ex::then([]() { return throwing_copy(); });
        REQUIRE_THROWS_AS(ex::sync_wait(koyu::when_any(std::move(child)) | ex::then([](auto&&) {})), std::runtime_error);
    }

    REQUIRE(elapsed() < 10s);
}

TEST_CASE("when_any only completes once all its children have", "[execution][when_any]") {
    namespace ex = koyu::execution;
    const koyu::automation_context ctx;
    for (int i = 0; i < 100; ++i) {
        std::atomic<bool> loser_started{false};
        std::atomic<bool> loser_done{false};
        const auto result = ex::sync_wait(koyu::when_any(
            ex::schedule(ctx.scheduler()) | ex::then([&loser_started]() {
                loser_started.wait(false);
                return 1;
            }),
            ctx.async_run([&](ex::inplace_stop_token stop) {
                loser_started.store(true);
                loser_started.notify_one();
                while (!stop.stop_requested()) {
                    std::this_thread::yield();
                }
                std::this_thread::sleep_for(std::chrono::microseconds{100});
                loser_done.store(true);
                return 2;
            })
        ));
        REQUIRE(std::get<0>(*result) == 1);
        REQUIRE(loser_done.load());
    }
}

TEST_CASE("when_any passes a stop request of the caller on", "[execution][when_any][cancellation]") {
    using namespace std::chrono_literals;
    namespace ex = koyu::execution;
    const auto start = std::chrono::steady_clock::now();
    const auto stoppable = [](auto sender, ex::inplace_stop_token stop) {
        return ex::write_env(std::move(sender), ex::prop{ex::get_stop_token, stop});
    };

    SECTION("made before it starts") {
        ex::inplace_stop_source stop_source;
        stop_source.request_stop();
        auto work = koyu::when_any(koyu::resume_after(30s), koyu::resume_after(30s));
        REQUIRE(!ex::sync_wait(stoppable(std::move(work), stop_source.get_token())).has_value());
    }

    SECTION("to children that complete within the request, nested too") {
        // Completes with `set_stopped()` on the thread requesting stop, from within the stop callback.
        for (int i = 0; i < 300; ++i) {
            ex::inplace_stop_source stop_source;
            std::atomic<int> started{0};
            const auto child = [&started]() { return stop_waiter{&started}; };
            std::thread canceller([&]() {
                while (started.load() < 3) {
                    std::this_thread::yield();
                }
                stop_source.request_stop();
            });
            auto work = koyu::when_any(child(), koyu::when_any(child(), child()));
            const auto result = ex::sync_wait(stoppable(std::move(work), stop_source.get_token()));
            canceller.join();
            REQUIRE(!result.has_value());
        }
    }

    SECTION("racing with a completion") {
        for (int i = 0; i < 400; ++i) {
            const auto request_after = std::chrono::microseconds{(i * 37) % 2500};
            ex::inplace_stop_source stop_source;
            std::thread canceller([&]() {
                const auto until = std::chrono::steady_clock::now() + request_after;
                while (std::chrono::steady_clock::now() < until) {
                }
                stop_source.request_stop();
            });
            auto work = koyu::when_any(
                koyu::resume_after(std::chrono::milliseconds{i % 3}), koyu::when_any(koyu::resume_after(1ms), koyu::resume_after(30s))
            );
            (void)ex::sync_wait(stoppable(std::move(work), stop_source.get_token()));
            canceller.join();
        }
    }

    REQUIRE(std::chrono::steady_clock::now() - start < 25s);
}

TEST_CASE("with_timeout bounds a sender", "[execution][timer]") {
    using namespace std::chrono_literals;
    const koyu::automation_context ctx;
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&start]() { return std::chrono::steady_clock::now() - start; };
    const auto until_stopped = [&ctx]() {
        return ctx.async_run([](koyu::execution::inplace_stop_token stop) {
            while (!stop.stop_requested()) {
                std::this_thread::sleep_for(1ms);
            }
            return 0;
        });
    };
    const auto error_code_of = [](auto sender) {
        try {
            (void)koyu::execution::sync_wait(std::move(sender));
        }
        catch (const std::system_error& ex) {
            return ex.code();
        }
        return std::error_code{};
    };

    SECTION("passing its value on without waiting for the timeout") {
        const auto result = koyu::execution::sync_wait(koyu::with_timeout(ctx.async_run([]() { return 42; }), 30s));
        REQUIRE(result.has_value());
        REQUIRE(std::get<0>(*result) == 42);
        REQUIRE(elapsed() < 10s);
    }

    SECTION("passing its error on") {
        auto work = ctx.async_run([]() -> int { koyu::throw_error(koyu::errc::element_stale, "simulated"); });
        REQUIRE(error_code_of(koyu::with_timeout(std::move(work), 30s)) == koyu::errc::element_stale);
        REQUIRE(elapsed() < 10s);
    }

    SECTION("failing with timed_out when it expires") {
        REQUIRE(error_code_of(koyu::with_timeout(until_stopped(), 30ms)) == std::errc::timed_out);
    }

    SECTION("completing with set_stopped when the caller requests stop") {
        koyu::execution::inplace_stop_source stop_source;
        std::thread canceller([&]() {
            std::this_thread::sleep_for(20ms);
            stop_source.request_stop();
        });
        const auto result = koyu::execution::sync_wait(koyu::execution::write_env(
            koyu::with_timeout(until_stopped(), 30s),
            koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
        ));
        canceller.join();
        REQUIRE(!result.has_value());
        REQUIRE(elapsed() < 10s);
    }

    SECTION("noticing a stop request made while it is starting") {
        for (int i = 0; i < 100; ++i) {
            koyu::execution::inplace_stop_source stop_source;
            std::thread canceller([&]() { stop_source.request_stop(); });
            const auto result = koyu::execution::sync_wait(koyu::execution::write_env(
                koyu::with_timeout(until_stopped(), 30s),
                koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
            ));
            canceller.join();
            REQUIRE(!result.has_value());
        }
        REQUIRE(elapsed() < 20s);
    }
}

TEST_CASE("automation_context initializes IUIAutomation on MTA and probes Remote Operations", "[execution][context]") {
    const koyu::automation_context ctx;
    REQUIRE(ctx.uia_interface_version() >= 2U);
    REQUIRE(
        (ctx.dpi_result() == koyu::dpi_awareness_result::enabled
         || ctx.dpi_result() == koyu::dpi_awareness_result::already_configured)
    );
}
