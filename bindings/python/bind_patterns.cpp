#include <chrono>
#include <cstdint>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <koyu/patterns.hpp>
#include <python/bindings.hpp>

namespace py = pybind11;

namespace koyu::pybind {
    auto bind_patterns(py::module_& m) -> void {
        py::class_<invoke_pattern>(m, "InvokePattern")
            .def("invoke", &invoke_pattern::invoke, py::call_guard<py::gil_scoped_release>());

        py::class_<value_pattern>(m, "ValuePattern")
            .def_property_readonly("value", gil_free_getter(&value_pattern::value))
            .def("set_value", &value_pattern::set_value, py::arg("value"), py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("is_read_only", gil_free_getter(&value_pattern::is_read_only));

        py::class_<toggle_pattern>(m, "TogglePattern")
            .def("toggle", &toggle_pattern::toggle, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("state", gil_free_getter(&toggle_pattern::state));

        py::class_<selection_pattern>(m, "SelectionPattern")
            .def("selection", &selection_pattern::selection, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("can_select_multiple", gil_free_getter(&selection_pattern::can_select_multiple))
            .def_property_readonly("is_selection_required", gil_free_getter(&selection_pattern::is_selection_required));

        py::class_<selection_item_pattern>(m, "SelectionItemPattern")
            .def("select", &selection_item_pattern::select, py::call_guard<py::gil_scoped_release>())
            .def("add_to_selection", &selection_item_pattern::add_to_selection, py::call_guard<py::gil_scoped_release>())
            .def(
                "remove_from_selection", &selection_item_pattern::remove_from_selection, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("is_selected", gil_free_getter(&selection_item_pattern::is_selected))
            .def("selection_container", &selection_item_pattern::selection_container, py::call_guard<py::gil_scoped_release>());

        py::class_<scroll_pattern>(m, "ScrollPattern")
            .def("scroll",
                 &scroll_pattern::scroll,
                 py::arg("horizontal"),
                 py::arg("vertical"),
                 py::call_guard<py::gil_scoped_release>())
            .def("set_scroll_percent",
                 &scroll_pattern::set_scroll_percent,
                 py::arg("horizontal_percent"),
                 py::arg("vertical_percent"),
                 py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("horizontal_scroll_percent", gil_free_getter(&scroll_pattern::horizontal_scroll_percent))
            .def_property_readonly("vertical_scroll_percent", gil_free_getter(&scroll_pattern::vertical_scroll_percent))
            .def_property_readonly("horizontal_view_size", gil_free_getter(&scroll_pattern::horizontal_view_size))
            .def_property_readonly("vertical_view_size", gil_free_getter(&scroll_pattern::vertical_view_size))
            .def_property_readonly("horizontally_scrollable", gil_free_getter(&scroll_pattern::horizontally_scrollable))
            .def_property_readonly("vertically_scrollable", gil_free_getter(&scroll_pattern::vertically_scrollable));

        py::class_<scroll_item_pattern>(m, "ScrollItemPattern")
            .def("scroll_into_view", &scroll_item_pattern::scroll_into_view, py::call_guard<py::gil_scoped_release>());

        py::class_<expand_collapse_pattern>(m, "ExpandCollapsePattern")
            .def("expand", &expand_collapse_pattern::expand, py::call_guard<py::gil_scoped_release>())
            .def("collapse", &expand_collapse_pattern::collapse, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("state", gil_free_getter(&expand_collapse_pattern::state));

        py::class_<window_pattern>(m, "WindowPattern")
            .def("close", &window_pattern::close, py::call_guard<py::gil_scoped_release>())
            .def(
                "set_visual_state", &window_pattern::set_visual_state, py::arg("state"), py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("visual_state", gil_free_getter(&window_pattern::visual_state))
            .def_property_readonly("interaction_state", gil_free_getter(&window_pattern::interaction_state))
            .def(
                "wait_for_input_idle",
                [](const window_pattern& self, std::int64_t timeout_ms) {
                    return self.wait_for_input_idle(std::chrono::milliseconds{timeout_ms});
                },
                py::arg("timeout_ms") = 1000,
                py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("can_maximize", gil_free_getter(&window_pattern::can_maximize))
            .def_property_readonly("can_minimize", gil_free_getter(&window_pattern::can_minimize))
            .def_property_readonly("is_modal", gil_free_getter(&window_pattern::is_modal))
            .def_property_readonly("is_topmost", gil_free_getter(&window_pattern::is_topmost));

        py::class_<text_range>(m, "TextRange")
            .def("text", &text_range::text, py::arg("max_length") = -1, py::call_guard<py::gil_scoped_release>())
            .def("select", &text_range::select, py::call_guard<py::gil_scoped_release>())
            .def("add_to_selection", &text_range::add_to_selection, py::call_guard<py::gil_scoped_release>())
            .def("remove_from_selection", &text_range::remove_from_selection, py::call_guard<py::gil_scoped_release>())
            .def("scroll_into_view",
                 &text_range::scroll_into_view,
                 py::arg("align_to_top") = true,
                 py::call_guard<py::gil_scoped_release>())
            .def("bounding_rects", &text_range::bounding_rects, py::call_guard<py::gil_scoped_release>());

        py::class_<text_pattern>(m, "TextPattern")
            .def("document_range", &text_pattern::document_range, py::call_guard<py::gil_scoped_release>())
            .def("selection", &text_pattern::selection, py::call_guard<py::gil_scoped_release>())
            .def("visible_ranges", &text_pattern::visible_ranges, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("text_selection_mode", gil_free_getter(&text_pattern::text_selection_mode));

        py::class_<range_value_pattern>(m, "RangeValuePattern")
            .def_property_readonly("value", gil_free_getter(&range_value_pattern::value))
            .def("set_value", &range_value_pattern::set_value, py::arg("value"), py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("minimum", gil_free_getter(&range_value_pattern::minimum))
            .def_property_readonly("maximum", gil_free_getter(&range_value_pattern::maximum))
            .def_property_readonly("small_change", gil_free_getter(&range_value_pattern::small_change))
            .def_property_readonly("large_change", gil_free_getter(&range_value_pattern::large_change))
            .def_property_readonly("is_read_only", gil_free_getter(&range_value_pattern::is_read_only));

        py::class_<grid_pattern>(m, "GridPattern")
            .def_property_readonly("row_count", gil_free_getter(&grid_pattern::row_count))
            .def_property_readonly("column_count", gil_free_getter(&grid_pattern::column_count))
            .def(
                "get_item", &grid_pattern::get_item, py::arg("row"), py::arg("column"), py::call_guard<py::gil_scoped_release>());

        py::class_<grid_item_pattern>(m, "GridItemPattern")
            .def_property_readonly("row", gil_free_getter(&grid_item_pattern::row))
            .def_property_readonly("column", gil_free_getter(&grid_item_pattern::column))
            .def_property_readonly("row_span", gil_free_getter(&grid_item_pattern::row_span))
            .def_property_readonly("column_span", gil_free_getter(&grid_item_pattern::column_span))
            .def("containing_grid", &grid_item_pattern::containing_grid, py::call_guard<py::gil_scoped_release>());

        py::class_<table_pattern>(m, "TablePattern")
            .def("row_headers", &table_pattern::row_headers, py::call_guard<py::gil_scoped_release>())
            .def("column_headers", &table_pattern::column_headers, py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("major_order", gil_free_getter(&table_pattern::major_order));

        py::class_<table_item_pattern>(m, "TableItemPattern")
            .def("row_header_items", &table_item_pattern::row_header_items, py::call_guard<py::gil_scoped_release>())
            .def("column_header_items", &table_item_pattern::column_header_items, py::call_guard<py::gil_scoped_release>());

        py::class_<transform_pattern>(m, "TransformPattern")
            .def("move", &transform_pattern::move, py::arg("x"), py::arg("y"), py::call_guard<py::gil_scoped_release>())
            .def("resize",
                 &transform_pattern::resize,
                 py::arg("width"),
                 py::arg("height"),
                 py::call_guard<py::gil_scoped_release>())
            .def("rotate", &transform_pattern::rotate, py::arg("degrees"), py::call_guard<py::gil_scoped_release>())
            .def_property_readonly("can_move", gil_free_getter(&transform_pattern::can_move))
            .def_property_readonly("can_resize", gil_free_getter(&transform_pattern::can_resize))
            .def_property_readonly("can_rotate", gil_free_getter(&transform_pattern::can_rotate));
    }
} // namespace koyu::pybind
