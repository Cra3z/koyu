#pragma once

#include <exception>
#include <memory>
#include <utility>

#include <pybind11/pybind11.h>

namespace koyu::pybind {
    class async_operations;

    struct python_exceptions {
        pybind11::object koyu_error;
        pybind11::object element_not_found;
        pybind11::object element_stale;
        pybind11::object pattern_not_supported;
        pybind11::object timeout;
        pybind11::object access_denied;
    };

    template<typename Getter>
    [[nodiscard]] auto gil_free_getter(Getter&& getter) -> pybind11::cpp_function {
        return pybind11::cpp_function(std::forward<Getter>(getter), pybind11::call_guard<pybind11::gil_scoped_release>());
    }

    [[nodiscard]] auto exception_types() -> python_exceptions&;

    [[nodiscard]] auto translate_exception_to_py_object(const std::exception_ptr& eptr) -> pybind11::object;

    auto bind_types(pybind11::module_& m) -> void;

    auto bind_desktop(pybind11::module_& m) -> void;

    auto bind_patterns(pybind11::module_& m) -> void;

    auto bind_uia(pybind11::module_& m, const std::shared_ptr<async_operations>& operations) -> void;
} // namespace koyu::pybind
