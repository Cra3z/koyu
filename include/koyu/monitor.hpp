#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <koyu/geometry.hpp>

namespace koyu {
    struct monitor_info {
        std::uintptr_t handle = 0;
        std::string device_name;
        rect bounds;
        rect work_area;
        std::uint32_t dpi_x = standard_dpi;
        std::uint32_t dpi_y = standard_dpi;
        double scale_factor = 1.0;
        bool is_primary = false;
    };

    namespace monitor {
        [[nodiscard]] auto all() -> std::vector<monitor_info>;
        [[nodiscard]] auto primary() -> monitor_info;
        [[nodiscard]] auto from_point(point pt) -> monitor_info;
        [[nodiscard]] auto from_window(std::uintptr_t hwnd) -> monitor_info;
        [[nodiscard]] auto virtual_screen_bounds() noexcept -> rect;
    } // namespace monitor
} // namespace koyu
