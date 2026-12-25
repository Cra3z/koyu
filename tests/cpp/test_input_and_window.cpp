#include <chrono>
#include <string>
#include <system_error>
#include <thread>

#include <windows.h>
#include <catch2/catch_test_macros.hpp>

#include <koyu/context.hpp>
#include <koyu/error.hpp>
#include <koyu/input.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>
#include <koyu/window.hpp>

#include "win32_test_app.hpp"

namespace {
    class cursor_restorer {
    public:
        cursor_restorer() : saved_(koyu::input::cursor_position()) {}

        cursor_restorer(const cursor_restorer&) = delete;

        cursor_restorer(cursor_restorer&&) = delete;

    public:
        ~cursor_restorer() noexcept {
            try {
                koyu::input::move_to(saved_);
            }
            catch (...) {
            }
        }

    public:
        auto operator=(const cursor_restorer&) -> cursor_restorer& = delete;

        auto operator=(cursor_restorer&&) -> cursor_restorer& = delete;

    private:
        koyu::point saved_;
    };
} // namespace

TEST_CASE("input::parse_virtual_key parses modifiers, function keys, and alphanumerics", "[input]") {
    REQUIRE(koyu::input::parse_virtual_key("ctrl") == VK_CONTROL);
    REQUIRE(koyu::input::parse_virtual_key("SHIFT") == VK_SHIFT);
    REQUIRE(koyu::input::parse_virtual_key("Alt") == VK_MENU);
    REQUIRE(koyu::input::parse_virtual_key("Enter") == VK_RETURN);
    REQUIRE(koyu::input::parse_virtual_key("a") == 'A');
    REQUIRE(koyu::input::parse_virtual_key("9") == '9');
    REQUIRE(koyu::input::parse_virtual_key("f12") == VK_F12);
    try {
        (void)koyu::input::parse_virtual_key("unknown_key_xyz");
        FAIL("expected invalid_argument");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == std::errc::invalid_argument);
    }
}

TEST_CASE("window manager enumerates, inspects, and controls Win32 test window", "[window][integration]") {
    koyu::test_support::win32_test_app app(L"koyu Window Manager Test");
    REQUIRE(koyu::window::exists(app.hwnd()));

    const auto info = koyu::window::info(app.hwnd());
    REQUIRE(info.title == "koyu Window Manager Test");
    REQUIRE(info.is_visible);
    REQUIRE_FALSE(info.is_minimized);
    REQUIRE(info.process_id == ::GetCurrentProcessId());
    REQUIRE_FALSE(info.executable_path.empty());

    koyu::window_enum_options enum_opts;
    enum_opts.title_contains = "koyu Window Manager Test";
    const auto matched = koyu::window::enumerate(enum_opts);
    REQUIRE_FALSE(matched.empty());

    koyu::window::move_resize(app.hwnd(), koyu::rect{.left = 150, .top = 120, .right = 710, .bottom = 580});
    const auto resized = koyu::window::info(app.hwnd());
    REQUIRE(resized.bounds.left == 150);
    REQUIRE(resized.bounds.top == 120);
    REQUIRE(resized.bounds.width() == 560);
    REQUIRE(resized.bounds.height() == 460);

    koyu::window::minimize(app.hwnd());
    std::this_thread::sleep_for(std::chrono::milliseconds{40});
    REQUIRE(koyu::window::info(app.hwnd()).is_minimized);

    koyu::window::restore(app.hwnd());
    std::this_thread::sleep_for(std::chrono::milliseconds{40});
    REQUIRE_FALSE(koyu::window::info(app.hwnd()).is_minimized);
}

TEST_CASE("SendInput clicks button and types Unicode text into Win32 Edit control", "[input][integration]") {
    const cursor_restorer restore_cursor;
    koyu::test_support::win32_test_app app(L"koyu SendInput Test");
    koyu::window::set_topmost(app.hwnd(), true);
    koyu::window::activate(app.hwnd());
    std::this_thread::sleep_for(std::chrono::milliseconds{60});

    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());
    const auto snap = koyu::capture_snapshot(window);

    std::uint32_t btn_ref = 0U;
    std::uint32_t edit_ref = 0U;
    for (const auto& node : snap.nodes()) {
        if (node.automation_id == "1001") {
            btn_ref = node.ref_id;
        }
        else if (node.automation_id == "1003") {
            edit_ref = node.ref_id;
        }
    }
    REQUIRE(btn_ref != 0U);
    REQUIRE(edit_ref != 0U);

    koyu::input::click_ref(snap, btn_ref);
    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    REQUIRE(app.click_count() == 1);

    const std::string payload = "koyu 输入 🚀";
    koyu::input::type_into_ref(snap, edit_ref, payload, true);
    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    REQUIRE(snap.resolve(edit_ref).as<koyu::value_pattern>().value() == payload);
}
