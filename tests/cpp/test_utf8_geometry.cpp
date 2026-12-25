#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <koyu/detail/utf8.hpp>
#include <koyu/geometry.hpp>

TEST_CASE("UTF-8 and UTF-16 round-trip with CJK and emoji surrogate pairs", "[utf8]") {
    const std::string original = "Hello 世界 🚀 koyu Windows UIA — 日本語";
    const std::wstring wide = koyu::detail::utf8_to_wide(original);
    REQUIRE(!wide.empty());
    REQUIRE(koyu::detail::wide_to_utf8(wide) == original);

    auto bstr = koyu::detail::utf8_to_bstr(original);
    REQUIRE(bstr != nullptr);
    REQUIRE(koyu::detail::bstr_to_utf8(bstr.get()) == original);
    REQUIRE(koyu::detail::bstr_to_utf8(nullptr).empty());
    REQUIRE(koyu::detail::utf8_to_wide("").empty());
    REQUIRE(koyu::detail::wide_to_utf8(L"").empty());
}

TEST_CASE("geometry rect and DPI / coordinate conversions", "[geometry]") {
    const koyu::rect bounds{.left = -1920, .top = 0, .right = 0, .bottom = 1080};
    REQUIRE(bounds.width() == 1920);
    REQUIRE(bounds.height() == 1080);
    REQUIRE(!bounds.empty());
    REQUIRE(bounds.center() == koyu::point{.x = -960, .y = 540});
    REQUIRE(bounds.contains(koyu::point{.x = -100, .y = 100}));
    REQUIRE(!bounds.contains(koyu::point{.x = 0, .y = 100}));

    const koyu::rect overlap{.left = -500, .top = 100, .right = 500, .bottom = 600};
    REQUIRE(bounds.intersects(overlap));
    REQUIRE(bounds.intersection(overlap) == koyu::rect{.left = -500, .top = 100, .right = 0, .bottom = 600});

    REQUIRE(koyu::dpi_to_scale(96U) == Catch::Approx(1.0));
    REQUIRE(koyu::dpi_to_scale(144U) == Catch::Approx(1.5));
    REQUIRE(koyu::dpi_to_scale(192U) == Catch::Approx(2.0));

    const koyu::point physical{.x = 300, .y = 150};
    const koyu::point_f logical = koyu::physical_to_logical(physical, 144U);
    REQUIRE(logical.x == Catch::Approx(200.0));
    REQUIRE(logical.y == Catch::Approx(100.0));
    REQUIRE(koyu::logical_to_physical(logical, 144U) == physical);

    const koyu::point rel = koyu::to_window_relative(koyu::point{.x = -1800, .y = 200}, bounds);
    REQUIRE(rel == koyu::point{.x = 120, .y = 200});
    REQUIRE(koyu::from_window_relative(rel, bounds) == koyu::point{.x = -1800, .y = 200});

    const koyu::point_f norm = koyu::to_normalized(koyu::point{.x = -960, .y = 540}, bounds);
    REQUIRE(norm.x == Catch::Approx(0.5));
    REQUIRE(norm.y == Catch::Approx(0.5));
    REQUIRE(koyu::from_normalized(norm, bounds) == koyu::point{.x = -960, .y = 540});
}
