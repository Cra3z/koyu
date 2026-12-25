#include <python/async_bridge.hpp>

namespace koyu::pybind {
    auto asyncio_completion::set_exception(const std::exception_ptr& error) const noexcept -> void {
        try {
            post("set_exception", pybind11::make_tuple(translate_exception_to_py_object(error)));
        }
        catch (...) {
            // The event loop is already closed, so nothing is waiting for the future.
        }
    }

    auto asyncio_completion::cancel() const noexcept -> void {
        try {
            post("cancel", pybind11::tuple());
        }
        catch (...) {
            // The event loop is already closed, so nothing is waiting for the future.
        }
    }

    auto asyncio_completion::post(const char* method, pybind11::tuple args) const -> void {
        loop_.attr("call_soon_threadsafe")(pybind11::cpp_function([future = future_, method, args = std::move(args)]() {
            if (!future.attr("done")().cast<bool>()) {
                future.attr(method)(*args);
            }
        }));
    }

    auto async_operations::join() -> void {
        // Launching also requires the GIL, so no operation can miss this request.
        (void)shutdown_.request_stop();
        const pybind11::gil_scoped_release release;
        (void)execution::sync_wait(scope_.join());
    }
} // namespace koyu::pybind
