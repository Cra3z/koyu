#pragma once

#include <concepts>
#include <exception>
#include <functional>
#include <memory>
#include <stop_token>
#include <system_error>
#include <utility>

#include <pybind11/pybind11.h>

#include <koyu/error.hpp>
#include <koyu/execution.hpp>
#include <python/bindings.hpp>

namespace koyu::pybind {
    // The asyncio side of a launched sender. Every member function, and the destructor, requires the GIL.
    class asyncio_completion {
    private:
        struct forward_stop {
            auto operator()() noexcept -> void {
                (void)target.request_stop();
            }

            std::stop_source target;
        };

    public:
        asyncio_completion(pybind11::object loop,
                           pybind11::object future,
                           std::stop_source stop_source,
                           std::stop_token shutdown) :
            loop_(std::move(loop)), future_(std::move(future)),
            on_shutdown_(std::move(shutdown), forward_stop{.target = std::move(stop_source)}) {
        }

        asyncio_completion(const asyncio_completion&) = delete;

        asyncio_completion(asyncio_completion&&) = delete;

    public:
        ~asyncio_completion() noexcept = default;

    public:
        auto operator=(const asyncio_completion&) -> asyncio_completion& = delete;

        auto operator=(asyncio_completion&&) -> asyncio_completion& = delete;

    public:
        // Settles the future with the object returned by `make_result`, or with the exception it throws.
        template<std::invocable MakeResult>
        auto set_result(MakeResult&& make_result) const noexcept -> void {
            try {
                post("set_result", pybind11::make_tuple(std::invoke(std::forward<MakeResult>(make_result))));
            }
            catch (...) {
                set_exception(std::current_exception());
            }
        }

        auto set_exception(const std::exception_ptr& error) const noexcept -> void;

        auto cancel() const noexcept -> void;

    private:
        // Calls `future.<method>(*args)` on the event loop thread, unless the future is done by then.
        auto post(const char* method, pybind11::tuple args) const -> void;

    private:
        pybind11::object loop_;
        pybind11::object future_;
        std::stop_callback<forward_stop> on_shutdown_;
    };

    // The senders launched from Python. Owned by the module's functions; `join()` must run before it is destroyed.
    // Every member function requires the GIL.
    class async_operations {
    public:
        // Starts `sender` and settles `future` with its completion. Requesting stop on the returned source cancels the operation.
        template<execution::sender Sender>
        [[nodiscard]] auto launch(Sender&& sender, pybind11::object loop, pybind11::object future) -> std::stop_source {
            if (shutdown_.stop_requested()) {
                // The scope would drop the sender, and the future would never be settled.
                throw_error(std::errc::operation_not_permitted, "cannot start an async operation while the interpreter exits");
            }
            std::stop_source stop_source;
            // The last reference may be dropped on a scheduler thread, which does not hold the GIL.
            const std::shared_ptr<const asyncio_completion> completion(
                new asyncio_completion(std::move(loop), std::move(future), stop_source, shutdown_.get_token()),
                [](const asyncio_completion* ptr) {
                    const pybind11::gil_scoped_acquire gil;
                    delete ptr;
                });

            auto work =
                std::forward<Sender>(sender) | execution::then([completion]<typename Value>(Value&& value) noexcept {
                    const pybind11::gil_scoped_acquire gil;
                    completion->set_result([&]() -> pybind11::object { return pybind11::cast(std::forward<Value>(value)); });
                })
                | execution::upon_error([completion](const std::exception_ptr& error) noexcept {
                      const pybind11::gil_scoped_acquire gil;
                      completion->set_exception(error);
                  })
                | execution::upon_stopped([completion]() noexcept {
                      const pybind11::gil_scoped_acquire gil;
                      completion->cancel();
                  });
            // The operation has no thread to return to (`completion` posts to the event loop), so its tasks may resume anywhere.
            execution::spawn(execution::write_env(
                                 std::move(work),
                                 execution::env{execution::prop{execution::get_stop_token, stop_source.get_token()},
                                                execution::prop{execution::get_start_scheduler, execution::inline_scheduler{}}}),
                             scope_.get_token());
            return stop_source;
        }

        // Requests stop on all operations and waits for them, releasing the GIL meanwhile. Has to happen before the interpreter
        // is finalized, since an operation completing later could not acquire the GIL.
        auto join() -> void;

    private:
        execution::simple_counting_scope scope_;
        std::stop_source shutdown_;
    };
} // namespace koyu::pybind
