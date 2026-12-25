#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <koyu/geometry.hpp>

namespace koyu {
    struct window_info {
        std::uintptr_t hwnd = 0;
        std::string title;
        std::string class_name;
        std::uint32_t process_id = 0;
        std::uint32_t thread_id = 0;
        std::string executable_path;
        rect bounds;
        rect client_bounds;
        bool is_visible = false;
        bool is_minimized = false;
        bool is_maximized = false;
        bool is_topmost = false;
        bool is_foreground = false;
        bool is_elevated = false;
    };

    struct window_enum_options {
        bool visible_only = true;
        bool titled_only = false;
        std::optional<std::uint32_t> process_id;
        std::optional<std::string> title_contains;
        std::optional<std::string> class_name;
    };

    namespace window {
        [[nodiscard]] auto enumerate(const window_enum_options& options = {}) -> std::vector<window_info>;

        [[nodiscard]] auto info(std::uintptr_t hwnd) -> window_info;

        [[nodiscard]] auto foreground() -> std::optional<window_info>;

        [[nodiscard]] auto exists(std::uintptr_t hwnd) noexcept -> bool;

        [[nodiscard]] auto is_elevated_process(std::uint32_t process_id) noexcept -> bool;

        auto activate(std::uintptr_t hwnd) -> void;

        auto minimize(std::uintptr_t hwnd) -> void;

        auto maximize(std::uintptr_t hwnd) -> void;

        auto restore(std::uintptr_t hwnd) -> void;

        auto close(std::uintptr_t hwnd) -> void;

        auto set_topmost(std::uintptr_t hwnd, bool topmost) -> void;

        auto move_resize(std::uintptr_t hwnd, rect bounds) -> void;
    } // namespace window
} // namespace koyu
