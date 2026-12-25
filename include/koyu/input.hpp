#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include <koyu/element.hpp>
#include <koyu/geometry.hpp>
#include <koyu/snapshot.hpp>

namespace koyu {
    enum class mouse_button : std::uint8_t { left = 0, right = 1, middle = 2, x1 = 3, x2 = 4 };

    struct action_options {
        bool auto_focus = true;
        bool auto_scroll = true;
        bool use_clickable_point = true;
        std::chrono::milliseconds post_focus_delay{30};
    };

    namespace input {
        [[nodiscard]] auto cursor_position() -> point;

        auto move_to(point physical_pt) -> void;

        auto move_relative(std::int32_t dx, std::int32_t dy) -> void;

        auto mouse_down(mouse_button button = mouse_button::left) -> void;

        auto mouse_up(mouse_button button = mouse_button::left) -> void;

        auto click(point physical_pt, mouse_button button = mouse_button::left) -> void;

        auto double_click(point physical_pt, mouse_button button = mouse_button::left) -> void;

        auto drag(point from,
                  point to,
                  mouse_button button = mouse_button::left,
                  std::chrono::milliseconds duration = std::chrono::milliseconds{150},
                  std::size_t steps = 12) -> void;

        auto scroll(std::int32_t vertical_notches, std::int32_t horizontal_notches = 0) -> void;

        [[nodiscard]] auto parse_virtual_key(std::string_view key_name) -> std::uint16_t;

        auto key_down(std::uint16_t vk) -> void;

        auto key_up(std::uint16_t vk) -> void;

        auto press_key(std::uint16_t vk) -> void;

        auto hotkey(std::string_view chord) -> void;

        auto type_text(std::string_view utf8, std::chrono::milliseconds per_char_delay = std::chrono::milliseconds{0}) -> void;

        auto
        click_element(const ui_element& element, mouse_button button = mouse_button::left, const action_options& options = {})
            -> void;

        auto double_click_element(const ui_element& element,
                                  mouse_button button = mouse_button::left,
                                  const action_options& options = {}) -> void;

        auto type_into_element(const ui_element& element,
                               std::string_view utf8,
                               bool clear_first = false,
                               const action_options& options = {}) -> void;

        auto click_ref(const ui_snapshot& snapshot,
                       std::uint32_t ref_id,
                       mouse_button button = mouse_button::left,
                       const action_options& options = {}) -> void;

        auto type_into_ref(const ui_snapshot& snapshot,
                           std::uint32_t ref_id,
                           std::string_view utf8,
                           bool clear_first = false,
                           const action_options& options = {}) -> void;
    } // namespace input
} // namespace koyu
