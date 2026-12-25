#pragma once

#include <cstdint>
#include <string_view>

namespace koyu {
    enum class control_type : std::int32_t {
        unknown = 0,
        button = 50000,
        calendar = 50001,
        check_box = 50002,
        combo_box = 50003,
        edit = 50004,
        hyperlink = 50005,
        image = 50006,
        list_item = 50007,
        list = 50008,
        menu = 50009,
        menu_bar = 50010,
        menu_item = 50011,
        progress_bar = 50012,
        radio_button = 50013,
        scroll_bar = 50014,
        slider = 50015,
        spinner = 50016,
        status_bar = 50017,
        tab = 50018,
        tab_item = 50019,
        text = 50020,
        tool_bar = 50021,
        tool_tip = 50022,
        tree = 50023,
        tree_item = 50024,
        custom = 50025,
        group = 50026,
        thumb = 50027,
        data_grid = 50028,
        data_item = 50029,
        document = 50030,
        split_button = 50031,
        window = 50032,
        pane = 50033,
        header = 50034,
        header_item = 50035,
        table = 50036,
        title_bar = 50037,
        separator = 50038,
        semantic_zoom = 50039,
        app_bar = 50040
    };

    enum class pattern_id : std::int32_t {
        invoke = 10000,
        selection = 10001,
        value = 10002,
        range_value = 10003,
        scroll = 10004,
        expand_collapse = 10005,
        grid = 10006,
        grid_item = 10007,
        multiple_view = 10008,
        window = 10009,
        selection_item = 10010,
        dock = 10011,
        table = 10012,
        table_item = 10013,
        text = 10014,
        toggle = 10015,
        transform = 10016,
        scroll_item = 10017,
        legacy_iaccessible = 10018,
        item_container = 10019,
        virtualized_item = 10020,
        synchronized_input = 10021,
        text2 = 10024,
        transform2 = 10028,
        drag = 10030,
        drop_target = 10031
    };

    enum class tree_view : std::uint8_t { control = 0, raw = 1, content = 2 };

    enum class toggle_state : std::int32_t { off = 0, on = 1, indeterminate = 2 };

    enum class expand_collapse_state : std::int32_t { collapsed = 0, expanded = 1, partially_expanded = 2, leaf_node = 3 };

    enum class scroll_amount : std::int32_t {
        large_decrement = 0,
        small_decrement = 1,
        no_amount = 2,
        large_increment = 3,
        small_increment = 4
    };

    enum class window_visual_state : std::int32_t { normal = 0, maximized = 1, minimized = 2 };

    enum class window_interaction_state : std::int32_t {
        running = 0,
        closing = 1,
        ready_for_user_interaction = 2,
        blocked_by_modal_window = 3,
        not_responding = 4
    };

    enum class row_or_column_major : std::int32_t { row_major = 0, column_major = 1, indeterminate = 2 };

    [[nodiscard]] constexpr auto to_string(control_type type) noexcept -> std::string_view {
        switch (type) {
            case control_type::button:
                return "Button";
            case control_type::calendar:
                return "Calendar";
            case control_type::check_box:
                return "CheckBox";
            case control_type::combo_box:
                return "ComboBox";
            case control_type::edit:
                return "Edit";
            case control_type::hyperlink:
                return "Hyperlink";
            case control_type::image:
                return "Image";
            case control_type::list_item:
                return "ListItem";
            case control_type::list:
                return "List";
            case control_type::menu:
                return "Menu";
            case control_type::menu_bar:
                return "MenuBar";
            case control_type::menu_item:
                return "MenuItem";
            case control_type::progress_bar:
                return "ProgressBar";
            case control_type::radio_button:
                return "RadioButton";
            case control_type::scroll_bar:
                return "ScrollBar";
            case control_type::slider:
                return "Slider";
            case control_type::spinner:
                return "Spinner";
            case control_type::status_bar:
                return "StatusBar";
            case control_type::tab:
                return "Tab";
            case control_type::tab_item:
                return "TabItem";
            case control_type::text:
                return "Text";
            case control_type::tool_bar:
                return "ToolBar";
            case control_type::tool_tip:
                return "ToolTip";
            case control_type::tree:
                return "Tree";
            case control_type::tree_item:
                return "TreeItem";
            case control_type::custom:
                return "Custom";
            case control_type::group:
                return "Group";
            case control_type::thumb:
                return "Thumb";
            case control_type::data_grid:
                return "DataGrid";
            case control_type::data_item:
                return "DataItem";
            case control_type::document:
                return "Document";
            case control_type::split_button:
                return "SplitButton";
            case control_type::window:
                return "Window";
            case control_type::pane:
                return "Pane";
            case control_type::header:
                return "Header";
            case control_type::header_item:
                return "HeaderItem";
            case control_type::table:
                return "Table";
            case control_type::title_bar:
                return "TitleBar";
            case control_type::separator:
                return "Separator";
            case control_type::semantic_zoom:
                return "SemanticZoom";
            case control_type::app_bar:
                return "AppBar";
            case control_type::unknown:
                return "Unknown";
        }
        return "Unknown";
    }

    [[nodiscard]] constexpr auto is_interactive_control_type(control_type type) noexcept -> bool {
        switch (type) {
            case control_type::button:
            case control_type::calendar:
            case control_type::check_box:
            case control_type::combo_box:
            case control_type::edit:
            case control_type::hyperlink:
            case control_type::list_item:
            case control_type::menu_item:
            case control_type::radio_button:
            case control_type::scroll_bar:
            case control_type::slider:
            case control_type::spinner:
            case control_type::tab_item:
            case control_type::tree_item:
            case control_type::thumb:
            case control_type::data_item:
            case control_type::document:
            case control_type::split_button:
            case control_type::header_item:
                return true;
            default:
                return false;
        }
    }

    [[nodiscard]] constexpr auto to_string(pattern_id id) noexcept -> std::string_view {
        switch (id) {
            case pattern_id::invoke:
                return "invoke";
            case pattern_id::selection:
                return "selection";
            case pattern_id::value:
                return "value";
            case pattern_id::range_value:
                return "range_value";
            case pattern_id::scroll:
                return "scroll";
            case pattern_id::expand_collapse:
                return "expand_collapse";
            case pattern_id::grid:
                return "grid";
            case pattern_id::grid_item:
                return "grid_item";
            case pattern_id::multiple_view:
                return "multiple_view";
            case pattern_id::window:
                return "window";
            case pattern_id::selection_item:
                return "selection_item";
            case pattern_id::dock:
                return "dock";
            case pattern_id::table:
                return "table";
            case pattern_id::table_item:
                return "table_item";
            case pattern_id::text:
                return "text";
            case pattern_id::toggle:
                return "toggle";
            case pattern_id::transform:
                return "transform";
            case pattern_id::scroll_item:
                return "scroll_item";
            case pattern_id::legacy_iaccessible:
                return "legacy_iaccessible";
            case pattern_id::item_container:
                return "item_container";
            case pattern_id::virtualized_item:
                return "virtualized_item";
            case pattern_id::synchronized_input:
                return "synchronized_input";
            case pattern_id::text2:
                return "text2";
            case pattern_id::transform2:
                return "transform2";
            case pattern_id::drag:
                return "drag";
            case pattern_id::drop_target:
                return "drop_target";
        }
        return "unknown";
    }
} // namespace koyu
