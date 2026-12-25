#include <cstring>

#include <windows.h>
#include <shellscalingapi.h>

#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>
#include <koyu/monitor.hpp>

namespace koyu::monitor {
    namespace {
        [[nodiscard]] auto query_monitor_info(HMONITOR hmon) -> monitor_info {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (::GetMonitorInfoW(hmon, &info) == FALSE) {
                throw_win32(::GetLastError(), "GetMonitorInfoW failed");
            }

            UINT dpi_x = standard_dpi;
            UINT dpi_y = standard_dpi;
            if (FAILED(::GetDpiForMonitor(hmon, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y))) {
                dpi_x = standard_dpi;
                dpi_y = standard_dpi;
            }

            monitor_info result{};
            result.handle = reinterpret_cast<std::uintptr_t>(hmon);
            result.device_name = detail::wide_to_utf8(info.szDevice);
            result.bounds = rect{
                .left = info.rcMonitor.left,
                .top = info.rcMonitor.top,
                .right = info.rcMonitor.right,
                .bottom = info.rcMonitor.bottom,
            };
            result.work_area = rect{
                .left = info.rcWork.left,
                .top = info.rcWork.top,
                .right = info.rcWork.right,
                .bottom = info.rcWork.bottom,
            };
            result.dpi_x = dpi_x;
            result.dpi_y = dpi_y;
            result.scale_factor = dpi_to_scale(dpi_x);
            result.is_primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0U;
            return result;
        }

        auto CALLBACK enum_monitors_proc(HMONITOR hmon, HDC /*hdc*/, LPRECT /*rect*/, LPARAM data) -> BOOL {
            auto* monitors = reinterpret_cast<std::vector<monitor_info>*>(data);
            if (monitors == nullptr) {
                return FALSE;
            }
            try {
                monitors->push_back(query_monitor_info(hmon));
            }
            catch (...) {
                return TRUE;
            }
            return TRUE;
        }
    } // namespace

    auto all() -> std::vector<monitor_info> {
        std::vector<monitor_info> monitors;
        if (::EnumDisplayMonitors(nullptr, nullptr, &enum_monitors_proc, reinterpret_cast<LPARAM>(&monitors)) == FALSE) {
            throw_win32(::GetLastError(), "EnumDisplayMonitors failed");
        }
        return monitors;
    }

    auto primary() -> monitor_info {
        const POINT origin{.x = 0, .y = 0};
        HMONITOR hmon = ::MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
        if (hmon == nullptr) {
            throw_error(errc::win32_error, "failed to locate primary monitor");
        }
        return query_monitor_info(hmon);
    }

    auto from_point(point pt) -> monitor_info {
        const POINT native_pt{.x = pt.x, .y = pt.y};
        HMONITOR hmon = ::MonitorFromPoint(native_pt, MONITOR_DEFAULTTONEAREST);
        if (hmon == nullptr) {
            throw_error(errc::win32_error, "failed to locate monitor from point");
        }
        return query_monitor_info(hmon);
    }

    auto from_window(std::uintptr_t hwnd) -> monitor_info {
        HMONITOR hmon = ::MonitorFromWindow(reinterpret_cast<HWND>(hwnd), MONITOR_DEFAULTTONEAREST);
        if (hmon == nullptr) {
            throw_error(errc::win32_error, "failed to locate monitor from window");
        }
        return query_monitor_info(hmon);
    }

    auto virtual_screen_bounds() noexcept -> rect {
        const std::int32_t left = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
        const std::int32_t top = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
        const std::int32_t width = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
        const std::int32_t height = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
        return rect{
            .left = left,
            .top = top,
            .right = left + width,
            .bottom = top + height,
        };
    }
} // namespace koyu::monitor
