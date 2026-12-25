#include <chrono>
#include <string>
#include <system_error>
#include <thread>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <koyu/context.hpp>
#include <koyu/error.hpp>
#include <koyu/patterns.hpp>
#include "win32_test_app.hpp"

TEST_CASE("UIA Control Patterns drive real Win32 controls", "[patterns][integration]") {
    koyu::test_support::win32_test_app app(L"koyu Patterns Test");
    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());

    // InvokePattern on button
    const auto button = window.find(koyu::element_locator{}.with_automation_id("1001"));
    REQUIRE_FALSE(button.try_as<koyu::value_pattern>().has_value());
    try {
        (void)button.as<koyu::value_pattern>();
        FAIL("expected pattern_not_supported");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == koyu::errc::pattern_not_supported);
        REQUIRE(ex.code() == std::errc::operation_not_supported);
    }

    button.as<koyu::invoke_pattern>().invoke();
    std::this_thread::sleep_for(std::chrono::milliseconds{30});
    REQUIRE(app.click_count() == 1);

    const auto status = window.find(koyu::element_locator{}.with_automation_id("1008"));
    REQUIRE(status.name() == "Status: Clicked 1");

    // TogglePattern on checkbox
    const auto checkbox = window.find(koyu::element_locator{}.with_automation_id("1002"));
    const auto toggle = checkbox.as<koyu::toggle_pattern>();
    REQUIRE(toggle.state() == koyu::toggle_state::off);
    // The check box may update only after the Toggle call has returned.
    const auto reaches = [&toggle](koyu::toggle_state expected) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
        while (toggle.state() != expected && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds{10});
        }
        return toggle.state() == expected;
    };
    toggle.toggle();
    REQUIRE(reaches(koyu::toggle_state::on));
    toggle.toggle();
    REQUIRE(reaches(koyu::toggle_state::off));

    // ValuePattern on single-line Edit
    const auto edit = window.find(koyu::element_locator{}.with_automation_id("1003"));
    const auto val = edit.as<koyu::value_pattern>();
    REQUIRE_FALSE(val.is_read_only());
    REQUIRE(val.value() == "hello koyu");
    const std::string utf8_text = "koyu 世界 🚀";
    val.set_value(utf8_text);
    REQUIRE(val.value() == utf8_text);

    // SelectionPattern + SelectionItemPattern on ListBox
    const auto listbox = window.find(koyu::element_locator{}.with_automation_id("1005"));
    const auto sel = listbox.as<koyu::selection_pattern>();
    (void)sel.can_select_multiple();
    (void)sel.is_selection_required();
    const auto item2 = listbox.find(koyu::element_locator{}.with_name("Item 2"));
    const auto item2_sel = item2.as<koyu::selection_item_pattern>();
    item2_sel.select();
    REQUIRE(item2_sel.is_selected());
    const auto container = item2_sel.selection_container();
    REQUIRE(container.has_value());
    REQUIRE(container->same_as(listbox));
    const auto selected = sel.selection();
    REQUIRE(selected.size() == 1U);
    REQUIRE(selected.front().name() == "Item 2");

    // ExpandCollapsePattern on ComboBox
    const auto combo = window.find(koyu::element_locator{}.with_automation_id("1004"));
    const auto expand = combo.as<koyu::expand_collapse_pattern>();
    REQUIRE(expand.state() == koyu::expand_collapse_state::collapsed);
    expand.expand();
    REQUIRE(expand.state() == koyu::expand_collapse_state::expanded);
    expand.collapse();
    REQUIRE(expand.state() == koyu::expand_collapse_state::collapsed);

    // RangeValuePattern on TrackBar slider
    const auto slider = window.find(koyu::element_locator{}.with_automation_id("1006"));
    const auto range = slider.as<koyu::range_value_pattern>();
    REQUIRE(range.minimum() == Catch::Approx(0.0));
    REQUIRE(range.maximum() == Catch::Approx(100.0));
    REQUIRE(range.value() == Catch::Approx(25.0));
    range.set_value(75.0);
    REQUIRE(range.value() == Catch::Approx(75.0));

    // TextPattern + ScrollPattern on multiline Document
    const auto doc = window.find(koyu::element_locator{}.with_automation_id("1007"));
    const auto text_pat = doc.as<koyu::text_pattern>();
    const auto full_text = text_pat.document_range().text();
    REQUIRE(full_text.find("Line 1") != std::string::npos);
    REQUIRE(full_text.find("Line 40") != std::string::npos);

    if (const auto scroll_pat = doc.try_as<koyu::scroll_pattern>(); scroll_pat.has_value()) {
        REQUIRE(scroll_pat->vertically_scrollable());
        scroll_pat->set_scroll_percent(-1.0, 50.0);
        REQUIRE(scroll_pat->vertical_scroll_percent() > 0.0);
    }

    // WindowPattern + TransformPattern on top-level window
    const auto win_pat = window.as<koyu::window_pattern>();
    REQUIRE(win_pat.can_maximize());
    REQUIRE(win_pat.can_minimize());
    REQUIRE_FALSE(win_pat.is_modal());
    REQUIRE_FALSE(win_pat.is_topmost());
    REQUIRE(win_pat.visual_state() == koyu::window_visual_state::normal);
    REQUIRE(win_pat.interaction_state() == koyu::window_interaction_state::ready_for_user_interaction);

    const auto xform = window.as<koyu::transform_pattern>();
    REQUIRE(xform.can_move());
    REQUIRE(xform.can_resize());
    xform.move(140.0, 140.0);
    const auto moved = window.bounding_rect();
    REQUIRE(moved.left == 140);
    REQUIRE(moved.top == 140);
}
