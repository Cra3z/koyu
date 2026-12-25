#include <cmath>

#include <windows.h>

#include <koyu/geometry.hpp>

namespace koyu {
    auto enable_per_monitor_v2_dpi_awareness() noexcept -> dpi_awareness_result {
        if (::SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != FALSE) {
            return dpi_awareness_result::enabled;
        }
        const DWORD last_error = ::GetLastError();
        if (last_error == ERROR_ACCESS_DENIED) {
            return dpi_awareness_result::already_configured;
        }
        return dpi_awareness_result::failed;
    }

    auto dpi_to_scale(std::uint32_t dpi) noexcept -> double {
        if (dpi == 0U) {
            return 1.0;
        }
        return static_cast<double>(dpi) / static_cast<double>(standard_dpi);
    }

    auto physical_to_logical(point pt, std::uint32_t dpi) noexcept -> point_f {
        const double scale = dpi_to_scale(dpi);
        return point_f{
            .x = static_cast<double>(pt.x) / scale,
            .y = static_cast<double>(pt.y) / scale,
        };
    }

    auto logical_to_physical(point_f pt, std::uint32_t dpi) noexcept -> point {
        const double scale = dpi_to_scale(dpi);
        return point{
            .x = static_cast<std::int32_t>(std::llround(pt.x * scale)),
            .y = static_cast<std::int32_t>(std::llround(pt.y * scale)),
        };
    }

    auto physical_to_logical(rect bounds, std::uint32_t dpi) noexcept -> rect_f {
        const double scale = dpi_to_scale(dpi);
        return rect_f{
            .left = static_cast<double>(bounds.left) / scale,
            .top = static_cast<double>(bounds.top) / scale,
            .right = static_cast<double>(bounds.right) / scale,
            .bottom = static_cast<double>(bounds.bottom) / scale,
        };
    }

    auto logical_to_physical(rect_f bounds, std::uint32_t dpi) noexcept -> rect {
        const double scale = dpi_to_scale(dpi);
        return rect{
            .left = static_cast<std::int32_t>(std::llround(bounds.left * scale)),
            .top = static_cast<std::int32_t>(std::llround(bounds.top * scale)),
            .right = static_cast<std::int32_t>(std::llround(bounds.right * scale)),
            .bottom = static_cast<std::int32_t>(std::llround(bounds.bottom * scale)),
        };
    }

    auto to_window_relative(point physical_pt, rect window_bounds) noexcept -> point {
        return point{
            .x = physical_pt.x - window_bounds.left,
            .y = physical_pt.y - window_bounds.top,
        };
    }

    auto from_window_relative(point relative_pt, rect window_bounds) noexcept -> point {
        return point{
            .x = relative_pt.x + window_bounds.left,
            .y = relative_pt.y + window_bounds.top,
        };
    }

    auto to_normalized(point physical_pt, rect reference_bounds) noexcept -> point_f {
        const std::int32_t w = reference_bounds.width();
        const std::int32_t h = reference_bounds.height();
        if (w <= 0 || h <= 0) {
            return point_f{};
        }
        return point_f{
            .x = static_cast<double>(physical_pt.x - reference_bounds.left) / static_cast<double>(w),
            .y = static_cast<double>(physical_pt.y - reference_bounds.top) / static_cast<double>(h),
        };
    }

    auto from_normalized(point_f normalized_pt, rect reference_bounds) noexcept -> point {
        const std::int32_t w = reference_bounds.width();
        const std::int32_t h = reference_bounds.height();
        return point{
            .x = reference_bounds.left + static_cast<std::int32_t>(std::llround(normalized_pt.x * static_cast<double>(w))),
            .y = reference_bounds.top + static_cast<std::int32_t>(std::llround(normalized_pt.y * static_cast<double>(h))),
        };
    }
} // namespace koyu
