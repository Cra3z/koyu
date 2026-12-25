#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace koyu {
    struct point {
        [[nodiscard]] constexpr auto operator==(const point&) const noexcept -> bool = default;

        std::int32_t x = 0;
        std::int32_t y = 0;
    };

    struct point_f {
        [[nodiscard]] constexpr auto operator==(const point_f&) const noexcept -> bool = default;

        double x = 0.0;
        double y = 0.0;
    };

    struct size {
        [[nodiscard]] constexpr auto operator==(const size&) const noexcept -> bool = default;

        [[nodiscard]] constexpr auto empty() const noexcept -> bool {
            return width <= 0 || height <= 0;
        }

        std::int32_t width = 0;
        std::int32_t height = 0;
    };

    struct rect {
        [[nodiscard]] constexpr auto operator==(const rect&) const noexcept -> bool = default;

        [[nodiscard]] constexpr auto width() const noexcept -> std::int32_t {
            return right - left;
        }

        [[nodiscard]] constexpr auto height() const noexcept -> std::int32_t {
            return bottom - top;
        }

        [[nodiscard]] constexpr auto size() const noexcept -> koyu::size {
            return koyu::size{.width = width(), .height = height()};
        }

        [[nodiscard]] constexpr auto empty() const noexcept -> bool {
            return width() <= 0 || height() <= 0;
        }

        [[nodiscard]] constexpr auto center() const noexcept -> point {
            return point{
                .x = left + (width() / 2),
                .y = top + (height() / 2),
            };
        }

        [[nodiscard]] constexpr auto contains(point pt) const noexcept -> bool {
            return pt.x >= left && pt.x < right && pt.y >= top && pt.y < bottom;
        }

        [[nodiscard]] constexpr auto intersects(const rect& other) const noexcept -> bool {
            return !empty() && !other.empty() && left < other.right && right > other.left && top < other.bottom
                   && bottom > other.top;
        }

        [[nodiscard]] constexpr auto intersection(const rect& other) const noexcept -> rect {
            const rect clipped{
                .left = std::max(left, other.left),
                .top = std::max(top, other.top),
                .right = std::min(right, other.right),
                .bottom = std::min(bottom, other.bottom),
            };
            return clipped.empty() ? rect{} : clipped;
        }

        std::int32_t left = 0;
        std::int32_t top = 0;
        std::int32_t right = 0;
        std::int32_t bottom = 0;
    };

    struct rect_f {
        [[nodiscard]] constexpr auto operator==(const rect_f&) const noexcept -> bool = default;

        [[nodiscard]] constexpr auto width() const noexcept -> double {
            return right - left;
        }

        [[nodiscard]] constexpr auto height() const noexcept -> double {
            return bottom - top;
        }

        double left = 0.0;
        double top = 0.0;
        double right = 0.0;
        double bottom = 0.0;
    };

    enum class dpi_awareness_result : std::uint8_t { enabled, already_configured, unsupported, failed };

    inline constexpr std::uint32_t standard_dpi = 96U;

    [[nodiscard]] auto enable_per_monitor_v2_dpi_awareness() noexcept -> dpi_awareness_result;
    [[nodiscard]] auto dpi_to_scale(std::uint32_t dpi) noexcept -> double;

    [[nodiscard]] auto physical_to_logical(point pt, std::uint32_t dpi) noexcept -> point_f;
    [[nodiscard]] auto logical_to_physical(point_f pt, std::uint32_t dpi) noexcept -> point;
    [[nodiscard]] auto physical_to_logical(rect bounds, std::uint32_t dpi) noexcept -> rect_f;
    [[nodiscard]] auto logical_to_physical(rect_f bounds, std::uint32_t dpi) noexcept -> rect;

    [[nodiscard]] auto to_window_relative(point physical_pt, rect window_bounds) noexcept -> point;
    [[nodiscard]] auto from_window_relative(point relative_pt, rect window_bounds) noexcept -> point;

    [[nodiscard]] auto to_normalized(point physical_pt, rect reference_bounds) noexcept -> point_f;
    [[nodiscard]] auto from_normalized(point_f normalized_pt, rect reference_bounds) noexcept -> point;
} // namespace koyu
