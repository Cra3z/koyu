#include <chrono>
#include <format>
#include <optional>
#include <string>

#include <pybind11/chrono.h>
#include <pybind11/operators.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <koyu/context.hpp>
#include <koyu/element.hpp>
#include <koyu/geometry.hpp>
#include <koyu/input.hpp>
#include <koyu/monitor.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>
#include <koyu/types.hpp>
#include <koyu/window.hpp>
#include <python/bindings.hpp>

namespace py = pybind11;

namespace koyu::pybind {
    auto bind_types(py::module_& m) -> void {
        py::enum_<control_type>(m, "ControlType")
            .value("UNKNOWN", control_type::unknown)
            .value("BUTTON", control_type::button)
            .value("CALENDAR", control_type::calendar)
            .value("CHECK_BOX", control_type::check_box)
            .value("COMBO_BOX", control_type::combo_box)
            .value("EDIT", control_type::edit)
            .value("HYPERLINK", control_type::hyperlink)
            .value("IMAGE", control_type::image)
            .value("LIST_ITEM", control_type::list_item)
            .value("LIST", control_type::list)
            .value("MENU", control_type::menu)
            .value("MENU_BAR", control_type::menu_bar)
            .value("MENU_ITEM", control_type::menu_item)
            .value("PROGRESS_BAR", control_type::progress_bar)
            .value("RADIO_BUTTON", control_type::radio_button)
            .value("SCROLL_BAR", control_type::scroll_bar)
            .value("SLIDER", control_type::slider)
            .value("SPINNER", control_type::spinner)
            .value("STATUS_BAR", control_type::status_bar)
            .value("TAB", control_type::tab)
            .value("TAB_ITEM", control_type::tab_item)
            .value("TEXT", control_type::text)
            .value("TOOL_BAR", control_type::tool_bar)
            .value("TOOL_TIP", control_type::tool_tip)
            .value("TREE", control_type::tree)
            .value("TREE_ITEM", control_type::tree_item)
            .value("CUSTOM", control_type::custom)
            .value("GROUP", control_type::group)
            .value("THUMB", control_type::thumb)
            .value("DATA_GRID", control_type::data_grid)
            .value("DATA_ITEM", control_type::data_item)
            .value("DOCUMENT", control_type::document)
            .value("SPLIT_BUTTON", control_type::split_button)
            .value("WINDOW", control_type::window)
            .value("PANE", control_type::pane)
            .value("HEADER", control_type::header)
            .value("HEADER_ITEM", control_type::header_item)
            .value("TABLE", control_type::table)
            .value("TITLE_BAR", control_type::title_bar)
            .value("SEPARATOR", control_type::separator)
            .value("SEMANTIC_ZOOM", control_type::semantic_zoom)
            .value("APP_BAR", control_type::app_bar);

        py::enum_<pattern_id>(m, "PatternId")
            .value("INVOKE", pattern_id::invoke)
            .value("SELECTION", pattern_id::selection)
            .value("VALUE", pattern_id::value)
            .value("RANGE_VALUE", pattern_id::range_value)
            .value("SCROLL", pattern_id::scroll)
            .value("EXPAND_COLLAPSE", pattern_id::expand_collapse)
            .value("GRID", pattern_id::grid)
            .value("GRID_ITEM", pattern_id::grid_item)
            .value("MULTIPLE_VIEW", pattern_id::multiple_view)
            .value("WINDOW", pattern_id::window)
            .value("SELECTION_ITEM", pattern_id::selection_item)
            .value("DOCK", pattern_id::dock)
            .value("TABLE", pattern_id::table)
            .value("TABLE_ITEM", pattern_id::table_item)
            .value("TEXT", pattern_id::text)
            .value("TOGGLE", pattern_id::toggle)
            .value("TRANSFORM", pattern_id::transform)
            .value("SCROLL_ITEM", pattern_id::scroll_item)
            .value("LEGACY_IACCESSIBLE", pattern_id::legacy_iaccessible)
            .value("ITEM_CONTAINER", pattern_id::item_container)
            .value("VIRTUALIZED_ITEM", pattern_id::virtualized_item)
            .value("SYNCHRONIZED_INPUT", pattern_id::synchronized_input)
            .value("TEXT2", pattern_id::text2)
            .value("TRANSFORM2", pattern_id::transform2)
            .value("DRAG", pattern_id::drag)
            .value("DROP_TARGET", pattern_id::drop_target);

        py::enum_<tree_view>(m, "TreeView")
            .value("CONTROL", tree_view::control)
            .value("RAW", tree_view::raw)
            .value("CONTENT", tree_view::content);

        py::enum_<toggle_state>(m, "ToggleState")
            .value("OFF", toggle_state::off)
            .value("ON", toggle_state::on)
            .value("INDETERMINATE", toggle_state::indeterminate);

        py::enum_<expand_collapse_state>(m, "ExpandCollapseState")
            .value("COLLAPSED", expand_collapse_state::collapsed)
            .value("EXPANDED", expand_collapse_state::expanded)
            .value("PARTIALLY_EXPANDED", expand_collapse_state::partially_expanded)
            .value("LEAF_NODE", expand_collapse_state::leaf_node);

        py::enum_<scroll_amount>(m, "ScrollAmount")
            .value("LARGE_DECREMENT", scroll_amount::large_decrement)
            .value("SMALL_DECREMENT", scroll_amount::small_decrement)
            .value("NO_AMOUNT", scroll_amount::no_amount)
            .value("LARGE_INCREMENT", scroll_amount::large_increment)
            .value("SMALL_INCREMENT", scroll_amount::small_increment);

        py::enum_<window_visual_state>(m, "WindowVisualState")
            .value("NORMAL", window_visual_state::normal)
            .value("MAXIMIZED", window_visual_state::maximized)
            .value("MINIMIZED", window_visual_state::minimized);

        py::enum_<window_interaction_state>(m, "WindowInteractionState")
            .value("RUNNING", window_interaction_state::running)
            .value("CLOSING", window_interaction_state::closing)
            .value("READY_FOR_USER_INTERACTION", window_interaction_state::ready_for_user_interaction)
            .value("BLOCKED_BY_MODAL_WINDOW", window_interaction_state::blocked_by_modal_window)
            .value("NOT_RESPONDING", window_interaction_state::not_responding);

        py::enum_<row_or_column_major>(m, "RowOrColumnMajor")
            .value("ROW_MAJOR", row_or_column_major::row_major)
            .value("COLUMN_MAJOR", row_or_column_major::column_major)
            .value("INDETERMINATE", row_or_column_major::indeterminate);

        py::enum_<supported_text_selection>(m, "SupportedTextSelection")
            .value("NONE", supported_text_selection::none)
            .value("SINGLE", supported_text_selection::single)
            .value("MULTIPLE", supported_text_selection::multiple);

        py::enum_<snapshot_engine>(m, "SnapshotEngine")
            .value("CLASSIC_UIA", snapshot_engine::classic_uia)
            .value("REMOTE_OPS", snapshot_engine::remote_ops)
            .value("HYBRID", snapshot_engine::hybrid);

        py::enum_<mouse_button>(m, "MouseButton")
            .value("LEFT", mouse_button::left)
            .value("RIGHT", mouse_button::right)
            .value("MIDDLE", mouse_button::middle)
            .value("X1", mouse_button::x1)
            .value("X2", mouse_button::x2);

        py::enum_<dpi_awareness_result>(m, "DpiAwarenessResult")
            .value("ENABLED", dpi_awareness_result::enabled)
            .value("ALREADY_CONFIGURED", dpi_awareness_result::already_configured)
            .value("UNSUPPORTED", dpi_awareness_result::unsupported)
            .value("FAILED", dpi_awareness_result::failed);

        py::class_<point>(m, "Point")
            .def(py::init([](std::int32_t x, std::int32_t y) { return point{.x = x, .y = y}; }),
                 py::arg("x") = 0,
                 py::arg("y") = 0)
            .def_readwrite("x", &point::x)
            .def_readwrite("y", &point::y)
            .def(py::self == py::self)
            .def("__repr__", [](const point& p) { return std::format("Point(x={}, y={})", p.x, p.y); });

        py::class_<point_f>(m, "PointF")
            .def(py::init([](double x, double y) { return point_f{.x = x, .y = y}; }), py::arg("x") = 0.0, py::arg("y") = 0.0)
            .def_readwrite("x", &point_f::x)
            .def_readwrite("y", &point_f::y)
            .def(py::self == py::self)
            .def("__repr__", [](const point_f& p) { return std::format("PointF(x={}, y={})", p.x, p.y); });

        py::class_<size>(m, "Size")
            .def(py::init([](std::int32_t width, std::int32_t height) { return size{.width = width, .height = height}; }),
                 py::arg("width") = 0,
                 py::arg("height") = 0)
            .def_readwrite("width", &size::width)
            .def_readwrite("height", &size::height)
            .def_property_readonly("empty", &size::empty)
            .def(py::self == py::self);

        py::class_<rect>(m, "Rect")
            .def(py::init([](std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom) {
                     return rect{.left = left, .top = top, .right = right, .bottom = bottom};
                 }),
                 py::arg("left") = 0,
                 py::arg("top") = 0,
                 py::arg("right") = 0,
                 py::arg("bottom") = 0)
            .def_readwrite("left", &rect::left)
            .def_readwrite("top", &rect::top)
            .def_readwrite("right", &rect::right)
            .def_readwrite("bottom", &rect::bottom)
            .def_property_readonly("width", &rect::width)
            .def_property_readonly("height", &rect::height)
            .def_property_readonly("size", &rect::size)
            .def_property_readonly("empty", &rect::empty)
            .def_property_readonly("center", &rect::center)
            .def("contains", &rect::contains, py::arg("point"))
            .def("intersects", &rect::intersects, py::arg("other"))
            .def("intersection", &rect::intersection, py::arg("other"))
            .def(py::self == py::self)
            .def("__repr__", [](const rect& r) {
                return std::format("Rect(left={}, top={}, right={}, bottom={})", r.left, r.top, r.right, r.bottom);
            });

        py::class_<rect_f>(m, "RectF")
            .def(py::init([](double left, double top, double right, double bottom) {
                     return rect_f{.left = left, .top = top, .right = right, .bottom = bottom};
                 }),
                 py::arg("left") = 0.0,
                 py::arg("top") = 0.0,
                 py::arg("right") = 0.0,
                 py::arg("bottom") = 0.0)
            .def_readwrite("left", &rect_f::left)
            .def_readwrite("top", &rect_f::top)
            .def_readwrite("right", &rect_f::right)
            .def_readwrite("bottom", &rect_f::bottom)
            .def_property_readonly("width", &rect_f::width)
            .def_property_readonly("height", &rect_f::height)
            .def(py::self == py::self);

        py::class_<monitor_info>(m, "MonitorInfo")
            .def_readonly("handle", &monitor_info::handle)
            .def_readonly("device_name", &monitor_info::device_name)
            .def_readonly("bounds", &monitor_info::bounds)
            .def_readonly("work_area", &monitor_info::work_area)
            .def_readonly("dpi_x", &monitor_info::dpi_x)
            .def_readonly("dpi_y", &monitor_info::dpi_y)
            .def_readonly("scale_factor", &monitor_info::scale_factor)
            .def_readonly("is_primary", &monitor_info::is_primary);

        py::class_<window_info>(m, "WindowInfo")
            .def_readonly("hwnd", &window_info::hwnd)
            .def_readonly("title", &window_info::title)
            .def_readonly("class_name", &window_info::class_name)
            .def_readonly("process_id", &window_info::process_id)
            .def_readonly("thread_id", &window_info::thread_id)
            .def_readonly("executable_path", &window_info::executable_path)
            .def_readonly("bounds", &window_info::bounds)
            .def_readonly("client_bounds", &window_info::client_bounds)
            .def_readonly("is_visible", &window_info::is_visible)
            .def_readonly("is_minimized", &window_info::is_minimized)
            .def_readonly("is_maximized", &window_info::is_maximized)
            .def_readonly("is_topmost", &window_info::is_topmost)
            .def_readonly("is_foreground", &window_info::is_foreground)
            .def_readonly("is_elevated", &window_info::is_elevated);

        py::class_<window_enum_options>(m, "WindowEnumOptions")
            .def(py::init([](bool visible_only,
                             bool titled_only,
                             std::optional<std::uint32_t> process_id,
                             std::optional<std::string> title_contains,
                             std::optional<std::string> class_name) {
                     return window_enum_options{
                         .visible_only = visible_only,
                         .titled_only = titled_only,
                         .process_id = process_id,
                         .title_contains = std::move(title_contains),
                         .class_name = std::move(class_name),
                     };
                 }),
                 py::arg("visible_only") = true,
                 py::arg("titled_only") = false,
                 py::arg("process_id") = std::nullopt,
                 py::arg("title_contains") = std::nullopt,
                 py::arg("class_name") = std::nullopt)
            .def_readwrite("visible_only", &window_enum_options::visible_only)
            .def_readwrite("titled_only", &window_enum_options::titled_only)
            .def_readwrite("process_id", &window_enum_options::process_id)
            .def_readwrite("title_contains", &window_enum_options::title_contains)
            .def_readwrite("class_name", &window_enum_options::class_name);

        py::class_<context_options>(m, "ContextOptions")
            .def(py::init([](bool enable_per_monitor_v2_dpi,
                             std::int64_t connection_timeout_ms,
                             std::int64_t transaction_timeout_ms,
                             bool prefer_remote_operations) {
                     return context_options{
                         .enable_per_monitor_v2_dpi = enable_per_monitor_v2_dpi,
                         .connection_timeout = std::chrono::milliseconds{connection_timeout_ms},
                         .transaction_timeout = std::chrono::milliseconds{transaction_timeout_ms},
                         .prefer_remote_operations = prefer_remote_operations,
                     };
                 }),
                 py::arg("enable_per_monitor_v2_dpi") = true,
                 py::arg("connection_timeout_ms") = 2000,
                 py::arg("transaction_timeout_ms") = 5000,
                 py::arg("prefer_remote_operations") = true)
            .def_readwrite("enable_per_monitor_v2_dpi", &context_options::enable_per_monitor_v2_dpi)
            .def_readwrite("prefer_remote_operations", &context_options::prefer_remote_operations);

        py::class_<element_locator>(m, "ElementLocator")
            .def(py::init([](std::optional<std::string> name,
                             std::optional<std::string> name_contains,
                             std::optional<std::string> automation_id,
                             std::optional<std::string> class_name,
                             std::optional<control_type> control_type_val,
                             std::optional<std::uint32_t> process_id,
                             std::size_t index,
                             std::size_t max_depth,
                             bool include_offscreen,
                             tree_view view) {
                     return element_locator{
                         .name = std::move(name),
                         .name_contains = std::move(name_contains),
                         .automation_id = std::move(automation_id),
                         .class_name = std::move(class_name),
                         .type = control_type_val,
                         .process_id = process_id,
                         .index = index,
                         .max_depth = max_depth,
                         .include_offscreen = include_offscreen,
                         .view = view,
                     };
                 }),
                 py::arg("name") = std::nullopt,
                 py::arg("name_contains") = std::nullopt,
                 py::arg("automation_id") = std::nullopt,
                 py::arg("class_name") = std::nullopt,
                 py::arg("control_type") = std::nullopt,
                 py::arg("process_id") = std::nullopt,
                 py::arg("index") = 0U,
                 py::arg("max_depth") = 16U,
                 py::arg("include_offscreen") = true,
                 py::arg("view") = tree_view::control)
            .def_readwrite("name", &element_locator::name)
            .def_readwrite("name_contains", &element_locator::name_contains)
            .def_readwrite("automation_id", &element_locator::automation_id)
            .def_readwrite("class_name", &element_locator::class_name)
            .def_readwrite("control_type", &element_locator::type)
            .def_readwrite("process_id", &element_locator::process_id)
            .def_readwrite("index", &element_locator::index)
            .def_readwrite("max_depth", &element_locator::max_depth)
            .def_readwrite("include_offscreen", &element_locator::include_offscreen)
            .def_readwrite("view", &element_locator::view);

        py::class_<element_properties>(m, "ElementProperties")
            .def_readonly("name", &element_properties::name)
            .def_readonly("automation_id", &element_properties::automation_id)
            .def_readonly("class_name", &element_properties::class_name)
            .def_readonly("localized_control_type", &element_properties::localized_control_type)
            .def_readonly("framework_id", &element_properties::framework_id)
            .def_readonly("help_text", &element_properties::help_text)
            .def_readonly("control_type", &element_properties::type)
            .def_readonly("bounds", &element_properties::bounds)
            .def_readonly("process_id", &element_properties::process_id)
            .def_readonly("native_window_handle", &element_properties::native_window_handle)
            .def_readonly("is_enabled", &element_properties::is_enabled)
            .def_readonly("is_offscreen", &element_properties::is_offscreen)
            .def_readonly("has_keyboard_focus", &element_properties::has_keyboard_focus)
            .def_readonly("is_keyboard_focusable", &element_properties::is_keyboard_focusable)
            .def_readonly("is_control_element", &element_properties::is_control_element)
            .def_readonly("is_content_element", &element_properties::is_content_element)
            .def_readonly("is_password", &element_properties::is_password)
            .def_readonly("runtime_id", &element_properties::runtime_id)
            .def_readonly("supported_patterns", &element_properties::supported_patterns);

        py::class_<snapshot_options>(m, "SnapshotOptions")
            .def(py::init([](std::size_t max_depth,
                             std::size_t max_nodes,
                             bool include_offscreen,
                             bool include_invisible,
                             bool interactive_only,
                             bool prune_empty_containers,
                             bool prefer_remote_ops,
                             bool include_value_preview,
                             std::size_t max_value_preview_chars,
                             tree_view view,
                             std::int64_t timeout_ms) {
                     return snapshot_options{
                         .max_depth = max_depth,
                         .max_nodes = max_nodes,
                         .include_offscreen = include_offscreen,
                         .include_invisible = include_invisible,
                         .interactive_only = interactive_only,
                         .prune_empty_containers = prune_empty_containers,
                         .prefer_remote_ops = prefer_remote_ops,
                         .include_value_preview = include_value_preview,
                         .max_value_preview_chars = max_value_preview_chars,
                         .view = view,
                         .timeout = std::chrono::milliseconds{timeout_ms},
                     };
                 }),
                 py::arg("max_depth") = 16U,
                 py::arg("max_nodes") = 1000U,
                 py::arg("include_offscreen") = false,
                 py::arg("include_invisible") = false,
                 py::arg("interactive_only") = false,
                 py::arg("prune_empty_containers") = true,
                 py::arg("prefer_remote_ops") = true,
                 py::arg("include_value_preview") = true,
                 py::arg("max_value_preview_chars") = 128U,
                 py::arg("view") = tree_view::control,
                 py::arg("timeout_ms") = 5000)
            .def_readwrite("max_depth", &snapshot_options::max_depth)
            .def_readwrite("max_nodes", &snapshot_options::max_nodes)
            .def_readwrite("include_offscreen", &snapshot_options::include_offscreen)
            .def_readwrite("include_invisible", &snapshot_options::include_invisible)
            .def_readwrite("interactive_only", &snapshot_options::interactive_only)
            .def_readwrite("prune_empty_containers", &snapshot_options::prune_empty_containers)
            .def_readwrite("prefer_remote_ops", &snapshot_options::prefer_remote_ops)
            .def_readwrite("include_value_preview", &snapshot_options::include_value_preview)
            .def_readwrite("max_value_preview_chars", &snapshot_options::max_value_preview_chars)
            .def_readwrite("view", &snapshot_options::view);

        py::class_<snapshot_node>(m, "SnapshotNode")
            .def_readonly("ref_id", &snapshot_node::ref_id)
            .def_readonly("parent_ref_id", &snapshot_node::parent_ref_id)
            .def_readonly("child_ref_ids", &snapshot_node::child_ref_ids)
            .def_readonly("control_type", &snapshot_node::type)
            .def_readonly("control_type_name", &snapshot_node::control_type_name)
            .def_readonly("name", &snapshot_node::name)
            .def_readonly("automation_id", &snapshot_node::automation_id)
            .def_readonly("class_name", &snapshot_node::class_name)
            .def_readonly("value_preview", &snapshot_node::value_preview)
            .def_readonly("bounds", &snapshot_node::bounds)
            .def_readonly("is_enabled", &snapshot_node::is_enabled)
            .def_readonly("is_offscreen", &snapshot_node::is_offscreen)
            .def_readonly("is_focused", &snapshot_node::is_focused)
            .def_readonly("is_keyboard_focusable", &snapshot_node::is_keyboard_focusable)
            .def_readonly("is_interactive", &snapshot_node::is_interactive)
            .def_readonly("supported_patterns", &snapshot_node::supported_patterns)
            .def_readonly("runtime_id", &snapshot_node::runtime_id);

        py::class_<snapshot_metadata>(m, "SnapshotMetadata")
            .def_readonly("engine_used", &snapshot_metadata::engine_used)
            .def_readonly("fallback_reason", &snapshot_metadata::fallback_reason)
            .def_readonly("truncated", &snapshot_metadata::truncated)
            .def_readonly("raw_node_count", &snapshot_metadata::raw_node_count)
            .def_readonly("node_count", &snapshot_metadata::node_count)
            .def_readonly("elapsed_ms", &snapshot_metadata::elapsed_ms)
            .def_readonly("root_hwnd", &snapshot_metadata::root_hwnd);

        py::class_<action_options>(m, "ActionOptions")
            .def(py::init([](bool auto_focus, bool auto_scroll, bool use_clickable_point, std::int64_t post_focus_delay_ms) {
                     return action_options{
                         .auto_focus = auto_focus,
                         .auto_scroll = auto_scroll,
                         .use_clickable_point = use_clickable_point,
                         .post_focus_delay = std::chrono::milliseconds{post_focus_delay_ms},
                     };
                 }),
                 py::arg("auto_focus") = true,
                 py::arg("auto_scroll") = true,
                 py::arg("use_clickable_point") = true,
                 py::arg("post_focus_delay_ms") = 30)
            .def_readwrite("auto_focus", &action_options::auto_focus)
            .def_readwrite("auto_scroll", &action_options::auto_scroll)
            .def_readwrite("use_clickable_point", &action_options::use_clickable_point);
    }
} // namespace koyu::pybind
