#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <koyu/clipboard.hpp>
#include <koyu/geometry.hpp>
#include <koyu/input.hpp>
#include <koyu/monitor.hpp>
#include <koyu/window.hpp>
#include <python/bindings.hpp>

namespace py = pybind11;

namespace koyu::pybind {
    auto bind_desktop(py::module_& m) -> void {
        auto geom = m.def_submodule("geometry", "DPI awareness and coordinate conversion utilities");
        geom.def("enable_per_monitor_v2_dpi_awareness", &enable_per_monitor_v2_dpi_awareness);
        geom.def("dpi_to_scale", &dpi_to_scale, py::arg("dpi"));
        geom.def("physical_to_logical_point",
                 static_cast<point_f (*)(point, std::uint32_t) noexcept>(&physical_to_logical),
                 py::arg("point"),
                 py::arg("dpi"));
        geom.def("logical_to_physical_point",
                 static_cast<point (*)(point_f, std::uint32_t) noexcept>(&logical_to_physical),
                 py::arg("point"),
                 py::arg("dpi"));
        geom.def("physical_to_logical_rect",
                 static_cast<rect_f (*)(rect, std::uint32_t) noexcept>(&physical_to_logical),
                 py::arg("bounds"),
                 py::arg("dpi"));
        geom.def("logical_to_physical_rect",
                 static_cast<rect (*)(rect_f, std::uint32_t) noexcept>(&logical_to_physical),
                 py::arg("bounds"),
                 py::arg("dpi"));
        geom.def("to_window_relative", &to_window_relative, py::arg("physical_pt"), py::arg("window_bounds"));
        geom.def("from_window_relative", &from_window_relative, py::arg("relative_pt"), py::arg("window_bounds"));
        geom.def("to_normalized", &to_normalized, py::arg("physical_pt"), py::arg("reference_bounds"));
        geom.def("from_normalized", &from_normalized, py::arg("normalized_pt"), py::arg("reference_bounds"));

        auto mon = m.def_submodule("monitor", "Multi-monitor physical bounds and DPI queries");
        mon.def("all", &monitor::all, py::call_guard<py::gil_scoped_release>());
        mon.def("primary", &monitor::primary, py::call_guard<py::gil_scoped_release>());
        mon.def("from_point", &monitor::from_point, py::arg("point"), py::call_guard<py::gil_scoped_release>());
        mon.def("from_window", &monitor::from_window, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        mon.def("virtual_screen_bounds", &monitor::virtual_screen_bounds, py::call_guard<py::gil_scoped_release>());

        auto clip = m.def_submodule("clipboard", "UTF-8 Windows clipboard utilities");
        clip.def("has_text", &clipboard::has_text, py::call_guard<py::gil_scoped_release>());
        clip.def(
            "get_text",
            [](std::int64_t retry_timeout_ms) { return clipboard::get_text(std::chrono::milliseconds{retry_timeout_ms}); },
            py::arg("retry_timeout_ms") = 250,
            py::call_guard<py::gil_scoped_release>());
        clip.def(
            "set_text",
            [](std::string_view utf8, std::int64_t retry_timeout_ms) {
                clipboard::set_text(utf8, std::chrono::milliseconds{retry_timeout_ms});
            },
            py::arg("text"),
            py::arg("retry_timeout_ms") = 250,
            py::call_guard<py::gil_scoped_release>());
        clip.def(
            "clear",
            [](std::int64_t retry_timeout_ms) { clipboard::clear(std::chrono::milliseconds{retry_timeout_ms}); },
            py::arg("retry_timeout_ms") = 250,
            py::call_guard<py::gil_scoped_release>());

        auto win = m.def_submodule("window", "Top-level window enumeration and control");
        win.def("enumerate",
                &window::enumerate,
                py::arg("options") = window_enum_options{},
                py::call_guard<py::gil_scoped_release>());
        win.def("info", &window::info, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def("foreground", &window::foreground, py::call_guard<py::gil_scoped_release>());
        win.def("exists", &window::exists, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def(
            "is_elevated_process", &window::is_elevated_process, py::arg("process_id"), py::call_guard<py::gil_scoped_release>());
        win.def("activate", &window::activate, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def("minimize", &window::minimize, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def("maximize", &window::maximize, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def("restore", &window::restore, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def("close", &window::close, py::arg("hwnd"), py::call_guard<py::gil_scoped_release>());
        win.def(
            "set_topmost", &window::set_topmost, py::arg("hwnd"), py::arg("topmost"), py::call_guard<py::gil_scoped_release>());
        win.def(
            "move_resize", &window::move_resize, py::arg("hwnd"), py::arg("bounds"), py::call_guard<py::gil_scoped_release>());

        auto inp = m.def_submodule("input", "SendInput-based mouse, keyboard, and element input synthesis");
        inp.def("cursor_position", &input::cursor_position, py::call_guard<py::gil_scoped_release>());
        inp.def("move_to", &input::move_to, py::arg("point"), py::call_guard<py::gil_scoped_release>());
        inp.def("move_relative", &input::move_relative, py::arg("dx"), py::arg("dy"), py::call_guard<py::gil_scoped_release>());
        inp.def(
            "mouse_down", &input::mouse_down, py::arg("button") = mouse_button::left, py::call_guard<py::gil_scoped_release>());
        inp.def("mouse_up", &input::mouse_up, py::arg("button") = mouse_button::left, py::call_guard<py::gil_scoped_release>());
        inp.def("click",
                &input::click,
                py::arg("point"),
                py::arg("button") = mouse_button::left,
                py::call_guard<py::gil_scoped_release>());
        inp.def("double_click",
                &input::double_click,
                py::arg("point"),
                py::arg("button") = mouse_button::left,
                py::call_guard<py::gil_scoped_release>());
        inp.def(
            "drag",
            [](point from, point to, mouse_button button, std::int64_t duration_ms, std::size_t steps) {
                input::drag(from, to, button, std::chrono::milliseconds{duration_ms}, steps);
            },
            py::arg("start"),
            py::arg("end"),
            py::arg("button") = mouse_button::left,
            py::arg("duration_ms") = 150,
            py::arg("steps") = 12U,
            py::call_guard<py::gil_scoped_release>());
        inp.def("scroll",
                &input::scroll,
                py::arg("vertical_notches"),
                py::arg("horizontal_notches") = 0,
                py::call_guard<py::gil_scoped_release>());
        inp.def("parse_virtual_key", &input::parse_virtual_key, py::arg("key_name"));
        inp.def("key_down", &input::key_down, py::arg("vk"), py::call_guard<py::gil_scoped_release>());
        inp.def("key_up", &input::key_up, py::arg("vk"), py::call_guard<py::gil_scoped_release>());
        inp.def("press_key", &input::press_key, py::arg("vk"), py::call_guard<py::gil_scoped_release>());
        inp.def("hotkey", &input::hotkey, py::arg("chord"), py::call_guard<py::gil_scoped_release>());
        inp.def(
            "type_text",
            [](std::string_view utf8, std::int64_t per_char_delay_ms) {
                input::type_text(utf8, std::chrono::milliseconds{per_char_delay_ms});
            },
            py::arg("text"),
            py::arg("per_char_delay_ms") = 0,
            py::call_guard<py::gil_scoped_release>());
        inp.def("click_element",
                &input::click_element,
                py::arg("element"),
                py::arg("button") = mouse_button::left,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());
        inp.def("double_click_element",
                &input::double_click_element,
                py::arg("element"),
                py::arg("button") = mouse_button::left,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());
        inp.def("type_into_element",
                &input::type_into_element,
                py::arg("element"),
                py::arg("text"),
                py::arg("clear_first") = false,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());
        inp.def("click_ref",
                &input::click_ref,
                py::arg("snapshot"),
                py::arg("ref_id"),
                py::arg("button") = mouse_button::left,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());
        inp.def("type_into_ref",
                &input::type_into_ref,
                py::arg("snapshot"),
                py::arg("ref_id"),
                py::arg("text"),
                py::arg("clear_first") = false,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());
    }
} // namespace koyu::pybind
