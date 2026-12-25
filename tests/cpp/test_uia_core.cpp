#include <chrono>
#include <system_error>

#include <catch2/catch_test_macros.hpp>

#include <koyu/context.hpp>
#include <koyu/element.hpp>
#include <koyu/error.hpp>
#include "win32_test_app.hpp"

TEST_CASE("classic UIA element lookup, properties, and iterative navigation", "[uia][integration]") {
    koyu::test_support::win32_test_app app(L"koyu UIA Core Test");
    REQUIRE(app.hwnd() != 0U);

    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());
    REQUIRE(window.valid());
    REQUIRE(window.is_alive());
    REQUIRE(window.name() == "koyu UIA Core Test");
    REQUIRE(window.type() == koyu::control_type::window);
    REQUIRE(!window.bounding_rect().empty());
    REQUIRE(!window.runtime_id().empty());

    const auto props = window.properties();
    REQUIRE(props.name == "koyu UIA Core Test");
    REQUIRE(props.type == koyu::control_type::window);
    REQUIRE(props.native_window_handle == app.hwnd());

    const auto click_btn =
        window.find(koyu::element_locator{}.with_control_type(koyu::control_type::button).with_name("Click Me"));
    REQUIRE(click_btn.valid());
    REQUIRE(click_btn.automation_id() == "1001");
    REQUIRE(click_btn.is_enabled());
    REQUIRE(click_btn.supports_pattern(koyu::pattern_id::invoke));

    const auto parent = click_btn.parent();
    REQUIRE(parent.has_value());
    REQUIRE(parent->same_as(window));

    const auto edits = window.find_all(koyu::element_locator{}.with_control_type(koyu::control_type::edit));
    REQUIRE(edits.size() == 1U);
    REQUIRE(edits.front().automation_id() == "1003");

    const auto doc = window.find(koyu::element_locator{}.with_control_type(koyu::control_type::document));
    REQUIRE(doc.automation_id() == "1007");

    const auto all_edit_classes = window.find_all(koyu::element_locator{}.with_class_name("Edit"));
    REQUIRE(all_edit_classes.size() == 2U);

    const auto missing = window.try_find(koyu::element_locator{}.with_name("NonExistentControlXYZ"));
    REQUIRE(!missing.has_value());
    try {
        (void)window.find(koyu::element_locator{}.with_name("NonExistentControlXYZ"));
        FAIL("expected element_not_found");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == koyu::errc::element_not_found);
    }
}

TEST_CASE("wait_for and async_wait_for locate dynamically created controls and support cancellation", "[uia][async][integration]") {
    koyu::test_support::win32_test_app app(L"koyu UIA Wait Test");
    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());

    app.schedule_delayed_button(std::chrono::milliseconds{120});
    const auto delayed_res = koyu::execution::sync_wait(koyu::with_timeout(
        window.async_wait_for(
            koyu::element_locator{}.with_name("Delayed Action").with_control_type(koyu::control_type::button),
            std::chrono::milliseconds{25}
        ),
        std::chrono::milliseconds{3000}
    ));
    REQUIRE(delayed_res.has_value());
    const auto& delayed_btn = std::get<0>(*delayed_res);
    REQUIRE(delayed_btn.automation_id() == "1009");

    // Timeout on absent element
    try {
        (void)window.wait_for(
            koyu::element_locator{}.with_name("NeverAppearsControl"),
            std::chrono::milliseconds{120},
            std::chrono::milliseconds{25}
        );
        FAIL("expected timed_out");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == std::errc::timed_out);
    }

    // A zero timeout looks the element up exactly once
    REQUIRE(window.wait_for(koyu::element_locator{}.with_name("Click Me"), std::chrono::milliseconds{0}).valid());

    // Cooperative stop_token cancellation on async_wait_for
    koyu::execution::inplace_stop_source stop_source;
    auto cancel_sender = koyu::execution::write_env(
        window.async_wait_for(
            koyu::element_locator{}.with_name("NeverAppearsControl"),
            std::chrono::milliseconds{25}
        ),
        koyu::execution::prop{koyu::execution::get_stop_token, stop_source.get_token()}
    );
    std::thread canceller([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds{80});
        stop_source.request_stop();
    });
    const auto cancelled_res = koyu::execution::sync_wait(std::move(cancel_sender));
    canceller.join();
    REQUIRE(!cancelled_res.has_value());
}
