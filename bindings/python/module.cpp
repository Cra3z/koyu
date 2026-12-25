#include <exception>
#include <memory>
#include <string>
#include <system_error>

#include <pybind11/pybind11.h>

#include <koyu/error.hpp>
#include <koyu/koyu.hpp>
#include <python/async_bridge.hpp>
#include <python/bindings.hpp>

namespace py = pybind11;

namespace koyu::pybind {
    namespace {
        [[nodiscard]] auto make_py_exception_type(py::module_& m, const char* name, const py::tuple& bases) -> py::object {
            py::object builtins = py::module_::import("builtins");
            py::object type_fn = builtins.attr("type");
            py::dict ns;
            ns["__module__"] = py::str("koyu");
            py::object cls = type_fn(py::str(name), bases, ns);
            m.attr(name) = cls;
            return cls;
        }

        [[nodiscard]] auto resolve_py_exception_type(const std::error_code& ec, const python_exceptions& types)
            -> const py::object& {
            if (ec == koyu::errc::element_not_found) {
                return types.element_not_found;
            }
            if (ec == koyu::errc::element_stale) {
                return types.element_stale;
            }
            if (ec == koyu::errc::pattern_not_supported) {
                return types.pattern_not_supported;
            }
            if (ec == std::errc::timed_out) {
                return types.timeout;
            }
            if (ec == std::errc::permission_denied) {
                return types.access_denied;
            }
            return types.koyu_error;
        }

        [[nodiscard]] auto build_py_error_from_system_error(const std::system_error& ex, const python_exceptions& types)
            -> py::object {
            const py::object& exc_type = resolve_py_exception_type(ex.code(), types);
            py::object instance = exc_type(ex.what());
            instance.attr("error_code") = py::int_(ex.code().value());
            instance.attr("category") = py::str(ex.code().category().name());
            return instance;
        }

        auto set_py_error_from_system_error(const std::system_error& ex, const python_exceptions& types) -> void {
            const py::object& exc_type = resolve_py_exception_type(ex.code(), types);
            py::object instance = build_py_error_from_system_error(ex, types);
            ::PyErr_SetObject(exc_type.ptr(), instance.ptr());
        }
    } // namespace

    auto exception_types() -> python_exceptions& {
        static python_exceptions types;
        return types;
    }

    auto translate_exception_to_py_object(const std::exception_ptr& eptr) -> py::object {
        const auto& excs = exception_types();
        try {
            if (eptr) {
                std::rethrow_exception(eptr);
            }
        }
        catch (const std::system_error& ex) {
            return build_py_error_from_system_error(ex, excs);
        }
        catch (const std::exception& ex) {
            return py::module_::import("builtins").attr("RuntimeError")(ex.what());
        }
        catch (...) {
            return py::module_::import("builtins").attr("RuntimeError")("unknown C++ exception in koyu");
        }
        return py::module_::import("builtins").attr("RuntimeError")("empty exception_ptr");
    }
} // namespace koyu::pybind

PYBIND11_MODULE(_core, m) {
    m.doc() = "koyu native C++23 Windows UI Automation and GUI control module";
    m.attr("__version__") = std::string(koyu::version_string());

    py::object builtins = py::module_::import("builtins");
    auto& excs = koyu::pybind::exception_types();
    excs.koyu_error = koyu::pybind::make_py_exception_type(m, "KoyuError", py::make_tuple(builtins.attr("OSError")));
    excs.element_not_found = koyu::pybind::make_py_exception_type(m, "ElementNotFoundError", py::make_tuple(excs.koyu_error));
    excs.element_stale = koyu::pybind::make_py_exception_type(m, "ElementStaleError", py::make_tuple(excs.koyu_error));
    excs.pattern_not_supported =
        koyu::pybind::make_py_exception_type(m, "PatternNotSupportedError", py::make_tuple(excs.koyu_error));
    excs.timeout =
        koyu::pybind::make_py_exception_type(m, "TimeoutError", py::make_tuple(excs.koyu_error, builtins.attr("TimeoutError")));
    excs.access_denied = koyu::pybind::make_py_exception_type(
        m, "AccessDeniedError", py::make_tuple(excs.koyu_error, builtins.attr("PermissionError")));

    // pybind11::ExceptionTranslator requires exact signature void(*)(std::exception_ptr).
    py::register_exception_translator([](std::exception_ptr p) { // NOLINT(performance-unnecessary-value-param)
        const auto& types = koyu::pybind::exception_types();
        try {
            if (p) {
                std::rethrow_exception(p);
            }
        }
        catch (const std::system_error& ex) {
            koyu::pybind::set_py_error_from_system_error(ex, types);
        }
    });

    koyu::pybind::bind_types(m);
    koyu::pybind::bind_desktop(m);
    koyu::pybind::bind_patterns(m);

    const auto operations = std::make_shared<koyu::pybind::async_operations>();
    koyu::pybind::bind_uia(m, operations);

    py::module_::import("atexit").attr("register")(py::cpp_function([operations]() { operations->join(); }));
}
