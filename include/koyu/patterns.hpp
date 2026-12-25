#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <koyu/element.hpp>
#include <koyu/error.hpp>

namespace koyu {
    namespace detail {
        struct text_range_state;
    } // namespace detail

    enum class supported_text_selection : std::int32_t { none = 0, single = 1, multiple = 2 };

    class invoke_pattern {
    public:
        static constexpr pattern_id id = pattern_id::invoke;

    public:
        explicit invoke_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto invoke() const -> void;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class value_pattern {
    public:
        static constexpr pattern_id id = pattern_id::value;

    public:
        explicit value_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto value() const -> std::string;

        auto set_value(std::string_view utf8) const -> void;

        [[nodiscard]] auto is_read_only() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class toggle_pattern {
    public:
        static constexpr pattern_id id = pattern_id::toggle;

    public:
        explicit toggle_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto toggle() const -> void;

        [[nodiscard]] auto state() const -> toggle_state;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class selection_pattern {
    public:
        static constexpr pattern_id id = pattern_id::selection;

    public:
        explicit selection_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto selection() const -> std::vector<ui_element>;

        [[nodiscard]] auto can_select_multiple() const -> bool;

        [[nodiscard]] auto is_selection_required() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class selection_item_pattern {
    public:
        static constexpr pattern_id id = pattern_id::selection_item;

    public:
        explicit selection_item_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto select() const -> void;

        auto add_to_selection() const -> void;

        auto remove_from_selection() const -> void;

        [[nodiscard]] auto is_selected() const -> bool;

        [[nodiscard]] auto selection_container() const -> std::optional<ui_element>;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class scroll_pattern {
    public:
        static constexpr pattern_id id = pattern_id::scroll;

    public:
        explicit scroll_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto scroll(scroll_amount horizontal, scroll_amount vertical) const -> void;

        auto set_scroll_percent(double horizontal_percent, double vertical_percent) const -> void;

        [[nodiscard]] auto horizontal_scroll_percent() const -> double;

        [[nodiscard]] auto vertical_scroll_percent() const -> double;

        [[nodiscard]] auto horizontal_view_size() const -> double;

        [[nodiscard]] auto vertical_view_size() const -> double;

        [[nodiscard]] auto horizontally_scrollable() const -> bool;

        [[nodiscard]] auto vertically_scrollable() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class scroll_item_pattern {
    public:
        static constexpr pattern_id id = pattern_id::scroll_item;

    public:
        explicit scroll_item_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto scroll_into_view() const -> void;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class expand_collapse_pattern {
    public:
        static constexpr pattern_id id = pattern_id::expand_collapse;

    public:
        explicit expand_collapse_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto expand() const -> void;

        auto collapse() const -> void;

        [[nodiscard]] auto state() const -> expand_collapse_state;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class window_pattern {
    public:
        static constexpr pattern_id id = pattern_id::window;

    public:
        explicit window_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto close() const -> void;

        auto set_visual_state(window_visual_state state) const -> void;

        [[nodiscard]] auto visual_state() const -> window_visual_state;

        [[nodiscard]] auto interaction_state() const -> window_interaction_state;

        [[nodiscard]] auto wait_for_input_idle(std::chrono::milliseconds timeout) const -> bool;

        [[nodiscard]] auto can_maximize() const -> bool;

        [[nodiscard]] auto can_minimize() const -> bool;

        [[nodiscard]] auto is_modal() const -> bool;

        [[nodiscard]] auto is_topmost() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class text_range {
    public:
        text_range() noexcept = default;

        explicit text_range(std::shared_ptr<detail::text_range_state> state) noexcept;

    public:
        [[nodiscard]] auto text(std::int32_t max_length = -1) const -> std::string;

        auto select() const -> void;

        auto add_to_selection() const -> void;

        auto remove_from_selection() const -> void;

        auto scroll_into_view(bool align_to_top = true) const -> void;

        [[nodiscard]] auto bounding_rects() const -> std::vector<rect>;

    private:
        std::shared_ptr<detail::text_range_state> state_;
    };

    class text_pattern {
    public:
        static constexpr pattern_id id = pattern_id::text;

    public:
        explicit text_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto document_range() const -> text_range;

        [[nodiscard]] auto selection() const -> std::vector<text_range>;

        [[nodiscard]] auto visible_ranges() const -> std::vector<text_range>;

        [[nodiscard]] auto text_selection_mode() const -> supported_text_selection;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class range_value_pattern {
    public:
        static constexpr pattern_id id = pattern_id::range_value;

    public:
        explicit range_value_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto value() const -> double;

        auto set_value(double val) const -> void;

        [[nodiscard]] auto minimum() const -> double;

        [[nodiscard]] auto maximum() const -> double;

        [[nodiscard]] auto small_change() const -> double;

        [[nodiscard]] auto large_change() const -> double;

        [[nodiscard]] auto is_read_only() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class grid_pattern {
    public:
        static constexpr pattern_id id = pattern_id::grid;

    public:
        explicit grid_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto row_count() const -> std::int32_t;

        [[nodiscard]] auto column_count() const -> std::int32_t;

        [[nodiscard]] auto get_item(std::int32_t row, std::int32_t column) const -> ui_element;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class grid_item_pattern {
    public:
        static constexpr pattern_id id = pattern_id::grid_item;

    public:
        explicit grid_item_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto row() const -> std::int32_t;

        [[nodiscard]] auto column() const -> std::int32_t;

        [[nodiscard]] auto row_span() const -> std::int32_t;

        [[nodiscard]] auto column_span() const -> std::int32_t;

        [[nodiscard]] auto containing_grid() const -> std::optional<ui_element>;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class table_pattern {
    public:
        static constexpr pattern_id id = pattern_id::table;

    public:
        explicit table_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto row_headers() const -> std::vector<ui_element>;

        [[nodiscard]] auto column_headers() const -> std::vector<ui_element>;

        [[nodiscard]] auto major_order() const -> row_or_column_major;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class table_item_pattern {
    public:
        static constexpr pattern_id id = pattern_id::table_item;

    public:
        explicit table_item_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        [[nodiscard]] auto row_header_items() const -> std::vector<ui_element>;

        [[nodiscard]] auto column_header_items() const -> std::vector<ui_element>;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    class transform_pattern {
    public:
        static constexpr pattern_id id = pattern_id::transform;

    public:
        explicit transform_pattern(std::shared_ptr<detail::element_state> state) noexcept;

    public:
        auto move(double x, double y) const -> void;

        auto resize(double width, double height) const -> void;

        auto rotate(double degrees) const -> void;

        [[nodiscard]] auto can_move() const -> bool;

        [[nodiscard]] auto can_resize() const -> bool;

        [[nodiscard]] auto can_rotate() const -> bool;

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    template<typename Pattern>
    [[nodiscard]] auto ui_element::as() const -> Pattern {
        if (!supports_pattern(Pattern::id)) {
            throw_error(errc::pattern_not_supported, "UI element does not support requested control pattern");
        }
        return Pattern(state_);
    }

    template<typename Pattern>
    [[nodiscard]] auto ui_element::try_as() const -> std::optional<Pattern> {
        if (!valid() || !supports_pattern(Pattern::id)) {
            return std::nullopt;
        }
        return Pattern(state_);
    }
} // namespace koyu
