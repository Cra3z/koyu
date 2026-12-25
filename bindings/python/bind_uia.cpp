#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <koyu/context.hpp>
#include <koyu/element.hpp>
#include <koyu/input.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>
#include <python/async_bridge.hpp>
#include <python/bindings.hpp>

namespace py = pybind11;

namespace koyu::pybind {
    auto bind_uia(py::module_& m, const std::shared_ptr<async_operations>& operations) -> void {
        py::class_<std::stop_source>(m, "AsyncOperationHandle")
            .def("cancel", [](std::stop_source& self) { (void)self.request_stop(); })
            .def_property_readonly("stop_requested", &std::stop_source::stop_requested);

        py::class_<ui_element>(m, "UiElement")
            .def_property_readonly("valid", &ui_element::valid)
            .def("__bool__", &ui_element::valid)
            .def("properties", &ui_element::properties, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("name", gil_free_getter(&ui_element::name))
            .def_property_readonly("automation_id", gil_free_getter(&ui_element::automation_id))
            .def_property_readonly("class_name", gil_free_getter(&ui_element::class_name))
            .def_property_readonly("control_type", gil_free_getter(&ui_element::type))
            .def_property_readonly("bounding_rect", gil_free_getter(&ui_element::bounding_rect))
            .def_property_readonly("clickable_point", gil_free_getter(&ui_element::clickable_point))
            .def_property_readonly("process_id", gil_free_getter(&ui_element::process_id))
            .def_property_readonly("native_window_handle", gil_free_getter(&ui_element::native_window_handle))
            .def_property_readonly("is_enabled", gil_free_getter(&ui_element::is_enabled))
            .def_property_readonly("is_offscreen", gil_free_getter(&ui_element::is_offscreen))
            .def_property_readonly("has_keyboard_focus", gil_free_getter(&ui_element::has_keyboard_focus))
            .def_property_readonly("is_keyboard_focusable", gil_free_getter(&ui_element::is_keyboard_focusable))
            .def("runtime_id", &ui_element::runtime_id, py::call_guard<py::gil_scoped_release>())
            .def("supported_patterns", &ui_element::supported_patterns, py::call_guard<py::gil_scoped_release>())
            .def("supports_pattern",
                 &ui_element::supports_pattern,
                 py::arg("pattern_id"),
                 py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("is_alive", gil_free_getter(&ui_element::is_alive))
            .def("same_as", &ui_element::same_as, py::arg("other"), py::call_guard<py::gil_scoped_release>())
            .def("set_focus", &ui_element::set_focus, py::call_guard<py::gil_scoped_release>())
            .def("parent", &ui_element::parent, py::arg("view") = tree_view::control, py::call_guard<py::gil_scoped_release>())
            .def(
                "children", &ui_element::children, py::arg("view") = tree_view::control, py::call_guard<py::gil_scoped_release>())
            .def("first_child",
                 &ui_element::first_child,
                 py::arg("view") = tree_view::control,
                 py::call_guard<py::gil_scoped_release>())
            .def("next_sibling",
                 &ui_element::next_sibling,
                 py::arg("view") = tree_view::control,
                 py::call_guard<py::gil_scoped_release>())
            .def("previous_sibling",
                 &ui_element::previous_sibling,
                 py::arg("view") = tree_view::control,
                 py::call_guard<py::gil_scoped_release>())
            .def("find", &ui_element::find, py::arg("locator"), py::call_guard<py::gil_scoped_release>())
            .def("try_find", &ui_element::try_find, py::arg("locator"), py::call_guard<py::gil_scoped_release>())
            .def("find_all",
                 &ui_element::find_all,
                 py::arg("locator"),
                 py::arg("limit") = 0U,
                 py::call_guard<py::gil_scoped_release>())
            .def(
                "wait_for",
                [](const ui_element& self,
                   const element_locator& locator,
                   std::int64_t timeout_ms,
                   std::int64_t poll_interval_ms) {
                    return self.wait_for(
                        locator, std::chrono::milliseconds{timeout_ms}, std::chrono::milliseconds{poll_interval_ms});
                },
                py::arg("locator"),
                py::arg("timeout_ms") = 5000,
                py::arg("poll_interval_ms") = 50,
                py::call_guard<py::gil_scoped_release>())
            .def(
                "snapshot",
                [](const ui_element& self, const snapshot_options& options) { return capture_snapshot(self, options); },
                py::arg("options") = snapshot_options{},
                py::call_guard<py::gil_scoped_release>())
            .def(
                "click",
                [](const ui_element& self, mouse_button button, const action_options& options) {
                    input::click_element(self, button, options);
                },
                py::arg("button") = mouse_button::left,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>())
            .def(
                "type_text",
                [](const ui_element& self, std::string_view utf8, bool clear_first, const action_options& options) {
                    input::type_into_element(self, utf8, clear_first, options);
                },
                py::arg("text"),
                py::arg("clear_first") = false,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>())
            // Typed pattern getters (throwing / optional)
            .def(
                "invoke_pattern",
                [](const ui_element& self) { return self.as<invoke_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "value_pattern",
                [](const ui_element& self) { return self.as<value_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "toggle_pattern",
                [](const ui_element& self) { return self.as<toggle_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "selection_pattern",
                [](const ui_element& self) { return self.as<selection_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "selection_item_pattern",
                [](const ui_element& self) { return self.as<selection_item_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "scroll_pattern",
                [](const ui_element& self) { return self.as<scroll_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "scroll_item_pattern",
                [](const ui_element& self) { return self.as<scroll_item_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "expand_collapse_pattern",
                [](const ui_element& self) { return self.as<expand_collapse_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "window_pattern",
                [](const ui_element& self) { return self.as<window_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "text_pattern",
                [](const ui_element& self) { return self.as<text_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "range_value_pattern",
                [](const ui_element& self) { return self.as<range_value_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "grid_pattern",
                [](const ui_element& self) { return self.as<grid_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "grid_item_pattern",
                [](const ui_element& self) { return self.as<grid_item_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "table_pattern",
                [](const ui_element& self) { return self.as<table_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "table_item_pattern",
                [](const ui_element& self) { return self.as<table_item_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            .def(
                "transform_pattern",
                [](const ui_element& self) { return self.as<transform_pattern>(); },
                py::call_guard<py::gil_scoped_release>())
            // Internal asyncio bridge launchers
            .def("_launch_find_async",
                 [operations](const ui_element& self, element_locator locator, py::object loop, py::object future) {
                     return operations->launch(self.async_find(std::move(locator)), std::move(loop), std::move(future));
                 })
            .def("_launch_try_find_async",
                 [operations](const ui_element& self, element_locator locator, py::object loop, py::object future) {
                     return operations->launch(self.async_try_find(std::move(locator)), std::move(loop), std::move(future));
                 })
            .def("_launch_find_all_async",
                 [operations](
                     const ui_element& self, element_locator locator, std::size_t limit, py::object loop, py::object future) {
                     return operations->launch(
                         self.async_find_all(std::move(locator), limit), std::move(loop), std::move(future));
                 })
            .def("_launch_wait_for_async",
                 [operations](const ui_element& self,
                              element_locator locator,
                              std::int64_t timeout_ms,
                              std::int64_t poll_interval_ms,
                              py::object loop,
                              py::object future) {
                     return operations->launch(detail::wait_for_within(self,
                                                                       std::move(locator),
                                                                       std::chrono::milliseconds{timeout_ms},
                                                                       std::chrono::milliseconds{poll_interval_ms}),
                                               std::move(loop),
                                               std::move(future));
                 });

        py::class_<ui_snapshot>(m, "UiSnapshot")
            .def_property_readonly("empty", &ui_snapshot::empty)
            .def_property_readonly("metadata", &ui_snapshot::metadata, py::return_value_policy::reference_internal)
            .def_property_readonly("nodes", &ui_snapshot::nodes, py::return_value_policy::reference_internal)
            .def_property_readonly("root", &ui_snapshot::root, py::return_value_policy::reference_internal)
            .def("find_node", &ui_snapshot::find_node, py::arg("ref_id"), py::return_value_policy::reference_internal)
            .def("to_json_string", &ui_snapshot::to_json_string, py::arg("indent") = -1, py::call_guard<py::gil_scoped_release>())
            .def("to_compact_text", &ui_snapshot::to_compact_text, py::call_guard<py::gil_scoped_release>())
            .def("resolve", &ui_snapshot::resolve, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("invoke", &ui_snapshot::invoke, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("set_value",
                 &ui_snapshot::set_value,
                 py::arg("ref_id"),
                 py::arg("value"),
                 py::call_guard<py::gil_scoped_release>())
            .def("toggle", &ui_snapshot::toggle, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("select", &ui_snapshot::select, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("expand", &ui_snapshot::expand, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("collapse", &ui_snapshot::collapse, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def("set_focus", &ui_snapshot::set_focus, py::arg("ref_id"), py::call_guard<py::gil_scoped_release>())
            .def(
                "click",
                [](const ui_snapshot& self, std::uint32_t ref_id, mouse_button button, const action_options& options) {
                    input::click_ref(self, ref_id, button, options);
                },
                py::arg("ref_id"),
                py::arg("button") = mouse_button::left,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>())
            .def(
                "type_text",
                [](const ui_snapshot& self,
                   std::uint32_t ref_id,
                   std::string_view utf8,
                   bool clear_first,
                   const action_options& options) { input::type_into_ref(self, ref_id, utf8, clear_first, options); },
                py::arg("ref_id"),
                py::arg("text"),
                py::arg("clear_first") = false,
                py::arg("options") = action_options{},
                py::call_guard<py::gil_scoped_release>());

        py::class_<automation_context>(m, "AutomationContext")
            .def(py::init<context_options>(), py::arg("options") = context_options{}, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("dpi_result", &automation_context::dpi_result)
            .def_property_readonly("uia_interface_version", &automation_context::uia_interface_version)
            .def_property_readonly("is_remote_operations_available", &automation_context::is_remote_operations_available)
            .def("desktop", &automation_context::desktop, py::call_guard<py::gil_scoped_release>())
            .def("focused_element", &automation_context::focused_element, py::call_guard<py::gil_scoped_release>())
            .def("element_from_point",
                 &automation_context::element_from_point,
                 py::arg("point"),
                 py::call_guard<py::gil_scoped_release>())
            .def("element_from_hwnd",
                 &automation_context::element_from_hwnd,
                 py::arg("hwnd"),
                 py::call_guard<py::gil_scoped_release>())
            .def("find", &automation_context::find, py::arg("locator"), py::call_guard<py::gil_scoped_release>())
            .def("try_find", &automation_context::try_find, py::arg("locator"), py::call_guard<py::gil_scoped_release>())
            .def("find_all",
                 &automation_context::find_all,
                 py::arg("locator"),
                 py::arg("limit") = 0U,
                 py::call_guard<py::gil_scoped_release>())
            .def(
                "wait_for",
                [](const automation_context& self,
                   const element_locator& locator,
                   std::int64_t timeout_ms,
                   std::int64_t poll_interval_ms) {
                    return self.wait_for(
                        locator, std::chrono::milliseconds{timeout_ms}, std::chrono::milliseconds{poll_interval_ms});
                },
                py::arg("locator"),
                py::arg("timeout_ms") = 5000,
                py::arg("poll_interval_ms") = 50,
                py::call_guard<py::gil_scoped_release>())
            .def(
                "snapshot_window",
                [](const automation_context& self, std::uintptr_t hwnd, const snapshot_options& options) {
                    return capture_snapshot(self.element_from_hwnd(hwnd), options);
                },
                py::arg("hwnd"),
                py::arg("options") = snapshot_options{},
                py::call_guard<py::gil_scoped_release>())
            .def("_launch_snapshot_async",
                 [operations](const automation_context& self,
                              ui_element root,
                              snapshot_options options,
                              py::object loop,
                              py::object future) {
                     return operations->launch(
                         async_capture_snapshot(self, std::move(root), options), std::move(loop), std::move(future));
                 })
            .def("_launch_snapshot_window_async",
                 [operations](const automation_context& self,
                              std::uintptr_t hwnd,
                              snapshot_options options,
                              py::object loop,
                              py::object future) {
                     return operations->launch(
                         async_capture_window_snapshot(self, hwnd, options), std::move(loop), std::move(future));
                 });
    }
} // namespace koyu::pybind
