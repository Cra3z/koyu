#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <windows.h>

#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>
#include <koyu/input.hpp>
#include <koyu/monitor.hpp>
#include <koyu/patterns.hpp>
#include <koyu/window.hpp>

namespace koyu::input {
    namespace {
        auto send_inputs(const std::vector<INPUT>& inputs) -> void {
            if (inputs.empty()) {
                return;
            }
            const UINT expected = static_cast<UINT>(inputs.size());
            const UINT sent = ::SendInput(expected, const_cast<INPUT*>(inputs.data()), sizeof(INPUT));
            if (sent != expected) {
                const DWORD err = ::GetLastError();
                if (err != ERROR_SUCCESS) {
                    throw_win32(err, "SendInput failed");
                }
                throw_error(errc::input_blocked, "SendInput was partially or completely blocked (UIPI)");
            }
        }

        auto send_single_input(const INPUT& input) -> void {
            INPUT copy = input;
            if (::SendInput(1U, &copy, sizeof(INPUT)) != 1U) {
                const DWORD err = ::GetLastError();
                if (err != ERROR_SUCCESS) {
                    throw_win32(err, "SendInput failed");
                }
                throw_error(errc::input_blocked, "SendInput was blocked by the system or UIPI");
            }
        }

        [[nodiscard]] auto to_virtual_desktop_abs(point physical_pt) noexcept -> POINT {
            const rect vscreen = monitor::virtual_screen_bounds();
            const std::int32_t width = std::max<std::int32_t>(vscreen.width(), 2);
            const std::int32_t height = std::max<std::int32_t>(vscreen.height(), 2);

            const double norm_x = static_cast<double>(physical_pt.x - vscreen.left) / static_cast<double>(width - 1);
            const double norm_y = static_cast<double>(physical_pt.y - vscreen.top) / static_cast<double>(height - 1);

            const auto abs_x = static_cast<LONG>(std::llround(std::clamp(norm_x, 0.0, 1.0) * 65535.0));
            const auto abs_y = static_cast<LONG>(std::llround(std::clamp(norm_y, 0.0, 1.0) * 65535.0));
            return POINT{.x = abs_x, .y = abs_y};
        }

        [[nodiscard]] auto make_mouse_move_input(point physical_pt) noexcept -> INPUT {
            const POINT abs = to_virtual_desktop_abs(physical_pt);
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dx = abs.x;
            in.mi.dy = abs.y;
            in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
            return in;
        }

        [[nodiscard]] auto make_mouse_button_input(mouse_button button, bool down) noexcept -> INPUT {
            INPUT in{};
            in.type = INPUT_MOUSE;
            switch (button) {
                case mouse_button::left:
                    in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
                    break;
                case mouse_button::right:
                    in.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
                    break;
                case mouse_button::middle:
                    in.mi.dwFlags = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
                    break;
                case mouse_button::x1:
                    in.mi.dwFlags = down ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP;
                    in.mi.mouseData = XBUTTON1;
                    break;
                case mouse_button::x2:
                    in.mi.dwFlags = down ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP;
                    in.mi.mouseData = XBUTTON2;
                    break;
            }
            return in;
        }

        [[nodiscard]] auto is_extended_vk(std::uint16_t vk) noexcept -> bool {
            switch (vk) {
                case VK_INSERT:
                case VK_DELETE:
                case VK_HOME:
                case VK_END:
                case VK_PRIOR:
                case VK_NEXT:
                case VK_LEFT:
                case VK_UP:
                case VK_RIGHT:
                case VK_DOWN:
                case VK_RCONTROL:
                case VK_RMENU:
                case VK_LWIN:
                case VK_RWIN:
                case VK_APPS:
                case VK_DIVIDE:
                case VK_NUMLOCK:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] auto make_vk_input(std::uint16_t vk, bool down) noexcept -> INPUT {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wVk = vk;
            in.ki.wScan = static_cast<WORD>(::MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
            in.ki.dwFlags = down ? 0U : KEYEVENTF_KEYUP;
            if (is_extended_vk(vk)) {
                in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
            }
            return in;
        }

        [[nodiscard]] auto to_lower_ascii(std::string_view input) -> std::string {
            std::string out;
            out.reserve(input.size());
            for (const char ch : input) {
                out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            }
            return out;
        }

        [[nodiscard]] auto trim_ascii(std::string_view s) noexcept -> std::string_view {
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())) != 0) {
                s.remove_prefix(1U);
            }
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())) != 0) {
                s.remove_suffix(1U);
            }
            return s;
        }

        [[nodiscard]] auto prepare_element_target_point(const ui_element& element, const action_options& options) -> point {
            if (options.auto_scroll) {
                if (const auto scroll_item = element.try_as<scroll_item_pattern>(); scroll_item.has_value()) {
                    try {
                        scroll_item->scroll_into_view();
                    }
                    catch (...) {
                    }
                }
            }

            if (options.auto_focus) {
                std::uintptr_t hwnd = element.native_window_handle();
                if (hwnd != 0U) {
                    HWND top_hwnd = ::GetAncestor(reinterpret_cast<HWND>(hwnd), GA_ROOT);
                    if (top_hwnd != nullptr) {
                        window::activate(reinterpret_cast<std::uintptr_t>(top_hwnd));
                    }
                }
                else {
                    try {
                        element.set_focus();
                    }
                    catch (...) {
                    }
                }
                if (options.post_focus_delay.count() > 0) {
                    std::this_thread::sleep_for(options.post_focus_delay);
                }
            }

            if (options.use_clickable_point) {
                if (const auto pt = element.clickable_point(); pt.has_value()) {
                    return *pt;
                }
            }

            const rect bounds = element.bounding_rect();
            if (bounds.empty()) {
                throw_error(std::errc::invalid_argument, "target UI element has empty bounding rectangle");
            }
            return bounds.center();
        }
    } // namespace

    auto cursor_position() -> point {
        POINT pt{};
        if (::GetCursorPos(&pt) == FALSE) {
            throw_win32(::GetLastError(), "GetCursorPos failed");
        }
        return point{.x = pt.x, .y = pt.y};
    }

    auto move_to(point physical_pt) -> void {
        send_single_input(make_mouse_move_input(physical_pt));
    }

    auto move_relative(std::int32_t dx, std::int32_t dy) -> void {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        send_single_input(in);
    }

    auto mouse_down(mouse_button button) -> void {
        send_single_input(make_mouse_button_input(button, true));
    }

    auto mouse_up(mouse_button button) -> void {
        send_single_input(make_mouse_button_input(button, false));
    }

    auto click(point physical_pt, mouse_button button) -> void {
        const std::vector<INPUT> seq{
            make_mouse_move_input(physical_pt),
            make_mouse_button_input(button, true),
            make_mouse_button_input(button, false),
        };
        send_inputs(seq);
    }

    auto double_click(point physical_pt, mouse_button button) -> void {
        click(physical_pt, button);
        std::this_thread::sleep_for(std::chrono::milliseconds{25});
        click(physical_pt, button);
    }

    auto drag(point from, point to, mouse_button button, std::chrono::milliseconds duration, std::size_t steps) -> void {
        const std::size_t clamped_steps = std::max<std::size_t>(steps, 1U);
        move_to(from);
        mouse_down(button);

        const auto step_delay = duration.count() > 0
                                    ? std::chrono::milliseconds{duration.count() / static_cast<std::int64_t>(clamped_steps)}
                                    : std::chrono::milliseconds{0};

        for (std::size_t i = 1U; i <= clamped_steps; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(clamped_steps);
            const point pt{
                .x = from.x + static_cast<std::int32_t>(std::llround(static_cast<double>(to.x - from.x) * t)),
                .y = from.y + static_cast<std::int32_t>(std::llround(static_cast<double>(to.y - from.y) * t)),
            };
            move_to(pt);
            if (step_delay.count() > 0) {
                std::this_thread::sleep_for(step_delay);
            }
        }
        mouse_up(button);
    }

    auto scroll(std::int32_t vertical_notches, std::int32_t horizontal_notches) -> void {
        std::vector<INPUT> seq;
        if (vertical_notches != 0) {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dwFlags = MOUSEEVENTF_WHEEL;
            const std::int64_t delta = static_cast<std::int64_t>(vertical_notches) * WHEEL_DELTA;
            in.mi.mouseData = static_cast<DWORD>(delta);
            seq.push_back(in);
        }
        if (horizontal_notches != 0) {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dwFlags = MOUSEEVENTF_HWHEEL;
            const std::int64_t delta = static_cast<std::int64_t>(horizontal_notches) * WHEEL_DELTA;
            in.mi.mouseData = static_cast<DWORD>(delta);
            seq.push_back(in);
        }
        send_inputs(seq);
    }

    auto parse_virtual_key(std::string_view key_name) -> std::uint16_t {
        const std::string key = to_lower_ascii(trim_ascii(key_name));
        if (key.empty()) {
            throw_error(std::errc::invalid_argument, "empty key name");
        }

        if (key.size() == 1U) {
            const char c = key[0];
            if (c >= 'a' && c <= 'z') {
                return static_cast<std::uint16_t>('A' + (c - 'a'));
            }
            if (c >= '0' && c <= '9') {
                return static_cast<std::uint16_t>(c);
            }
        }

        if (key.size() >= 2U && key[0] == 'f') {
            bool all_digits = true;
            for (std::size_t i = 1U; i < key.size(); ++i) {
                if (std::isdigit(static_cast<unsigned char>(key[i])) == 0) {
                    all_digits = false;
                    break;
                }
            }
            if (all_digits) {
                const int fnum = std::stoi(key.substr(1U));
                if (fnum >= 1 && fnum <= 24) {
                    return static_cast<std::uint16_t>(VK_F1 + (fnum - 1));
                }
            }
        }

        struct vk_entry {
            std::string_view name;
            std::uint16_t vk;
        };

        constexpr std::array<vk_entry, 38> k_table{{
            {"ctrl", VK_CONTROL},   {"control", VK_CONTROL},  {"lctrl", VK_LCONTROL},
            {"rctrl", VK_RCONTROL}, {"alt", VK_MENU},         {"menu", VK_MENU},
            {"lalt", VK_LMENU},     {"ralt", VK_RMENU},       {"shift", VK_SHIFT},
            {"lshift", VK_LSHIFT},  {"rshift", VK_RSHIFT},    {"win", VK_LWIN},
            {"lwin", VK_LWIN},      {"rwin", VK_RWIN},        {"meta", VK_LWIN},
            {"enter", VK_RETURN},   {"return", VK_RETURN},    {"tab", VK_TAB},
            {"esc", VK_ESCAPE},     {"escape", VK_ESCAPE},    {"space", VK_SPACE},
            {"backspace", VK_BACK}, {"back", VK_BACK},        {"delete", VK_DELETE},
            {"del", VK_DELETE},     {"insert", VK_INSERT},    {"ins", VK_INSERT},
            {"home", VK_HOME},      {"end", VK_END},          {"pageup", VK_PRIOR},
            {"pgup", VK_PRIOR},     {"pagedown", VK_NEXT},    {"pgdn", VK_NEXT},
            {"up", VK_UP},          {"down", VK_DOWN},        {"left", VK_LEFT},
            {"right", VK_RIGHT},    {"capslock", VK_CAPITAL},
        }};

        for (const auto& entry : k_table) {
            if (entry.name == key) {
                return entry.vk;
            }
        }

        throw_error(std::errc::invalid_argument, std::format("unrecognized virtual key name '{}'", key_name));
    }

    auto key_down(std::uint16_t vk) -> void {
        send_single_input(make_vk_input(vk, true));
    }

    auto key_up(std::uint16_t vk) -> void {
        send_single_input(make_vk_input(vk, false));
    }

    auto press_key(std::uint16_t vk) -> void {
        const std::vector<INPUT> seq{make_vk_input(vk, true), make_vk_input(vk, false)};
        send_inputs(seq);
    }

    auto hotkey(std::string_view chord) -> void {
        std::vector<std::uint16_t> keys;
        std::size_t start = 0U;
        while (start <= chord.size()) {
            const std::size_t plus = chord.find('+', start);
            const std::string_view token =
                plus == std::string_view::npos ? chord.substr(start) : chord.substr(start, plus - start);
            const std::string_view trimmed = trim_ascii(token);
            if (!trimmed.empty()) {
                keys.push_back(parse_virtual_key(trimmed));
            }
            if (plus == std::string_view::npos) {
                break;
            }
            start = plus + 1U;
        }

        if (keys.empty()) {
            throw_error(std::errc::invalid_argument, "hotkey chord is empty");
        }

        std::vector<INPUT> seq;
        seq.reserve(keys.size() * 2U);
        for (const std::uint16_t vk : keys) {
            seq.push_back(make_vk_input(vk, true));
        }
        for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
            seq.push_back(make_vk_input(*it, false));
        }
        send_inputs(seq);
    }

    auto type_text(std::string_view utf8, std::chrono::milliseconds per_char_delay) -> void {
        if (utf8.empty()) {
            return;
        }
        const std::wstring wide = detail::utf8_to_wide(utf8);
        if (wide.empty()) {
            return;
        }

        if (per_char_delay.count() <= 0) {
            std::vector<INPUT> seq;
            seq.reserve(wide.size() * 2U);
            for (const wchar_t ch : wide) {
                if (ch == L'\r') {
                    continue;
                }
                if (ch == L'\n') {
                    seq.push_back(make_vk_input(VK_RETURN, true));
                    seq.push_back(make_vk_input(VK_RETURN, false));
                    continue;
                }
                if (ch == L'\t') {
                    seq.push_back(make_vk_input(VK_TAB, true));
                    seq.push_back(make_vk_input(VK_TAB, false));
                    continue;
                }
                INPUT down{};
                down.type = INPUT_KEYBOARD;
                down.ki.wScan = static_cast<WORD>(ch);
                down.ki.dwFlags = KEYEVENTF_UNICODE;
                INPUT up = down;
                up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
                seq.push_back(down);
                seq.push_back(up);
            }
            send_inputs(seq);
            return;
        }

        for (const wchar_t ch : wide) {
            if (ch == L'\r') {
                continue;
            }
            if (ch == L'\n') {
                press_key(VK_RETURN);
            }
            else if (ch == L'\t') {
                press_key(VK_TAB);
            }
            else {
                INPUT down{};
                down.type = INPUT_KEYBOARD;
                down.ki.wScan = static_cast<WORD>(ch);
                down.ki.dwFlags = KEYEVENTF_UNICODE;
                INPUT up = down;
                up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
                send_inputs(std::vector<INPUT>{down, up});
            }
            std::this_thread::sleep_for(per_char_delay);
        }
    }

    auto click_element(const ui_element& element, mouse_button button, const action_options& options) -> void {
        const point target = prepare_element_target_point(element, options);
        click(target, button);
    }

    auto double_click_element(const ui_element& element, mouse_button button, const action_options& options) -> void {
        const point target = prepare_element_target_point(element, options);
        double_click(target, button);
    }

    auto type_into_element(const ui_element& element, std::string_view utf8, bool clear_first, const action_options& options)
        -> void {
        click_element(element, mouse_button::left, options);
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
        if (clear_first) {
            bool cleared_via_pattern = false;
            if (const auto val_pat = element.try_as<value_pattern>(); val_pat.has_value()) {
                try {
                    if (!val_pat->is_read_only()) {
                        val_pat->set_value("");
                        cleared_via_pattern = true;
                    }
                }
                catch (...) {
                }
            }
            if (!cleared_via_pattern) {
                hotkey("ctrl+a");
                press_key(VK_BACK);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{15});
        }
        type_text(utf8);
    }

    auto click_ref(const ui_snapshot& snapshot, std::uint32_t ref_id, mouse_button button, const action_options& options)
        -> void {
        click_element(snapshot.resolve(ref_id), button, options);
    }

    auto type_into_ref(const ui_snapshot& snapshot,
                       std::uint32_t ref_id,
                       std::string_view utf8,
                       bool clear_first,
                       const action_options& options) -> void {
        type_into_element(snapshot.resolve(ref_id), utf8, clear_first, options);
    }
} // namespace koyu::input
