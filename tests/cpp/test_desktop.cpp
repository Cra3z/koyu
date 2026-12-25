#include <optional>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include <koyu/clipboard.hpp>
#include <koyu/geometry.hpp>
#include <koyu/monitor.hpp>

namespace {
    class clipboard_restorer {
    public:
        clipboard_restorer() : had_text_(koyu::clipboard::has_text()), previous_(koyu::clipboard::get_text()) {}

        clipboard_restorer(const clipboard_restorer&) = delete;

        clipboard_restorer(clipboard_restorer&&) = delete;

    public:
        ~clipboard_restorer() noexcept {
            try {
                if (had_text_ && previous_.has_value()) {
                    koyu::clipboard::set_text(*previous_);
                }
                else {
                    koyu::clipboard::clear();
                }
            }
            catch (...) {
            }
        }

    public:
        auto operator=(const clipboard_restorer&) -> clipboard_restorer& = delete;

        auto operator=(clipboard_restorer&&) -> clipboard_restorer& = delete;

    private:
        bool had_text_ = false;
        std::optional<std::string> previous_;
    };
} // namespace

TEST_CASE("monitor enumeration and virtual screen bounds", "[desktop][monitor]") {
    const auto dpi_res = koyu::enable_per_monitor_v2_dpi_awareness();
    REQUIRE(
        (dpi_res == koyu::dpi_awareness_result::enabled || dpi_res == koyu::dpi_awareness_result::already_configured)
    );

    const auto monitors = koyu::monitor::all();
    REQUIRE(!monitors.empty());

    const auto prim = koyu::monitor::primary();
    REQUIRE(prim.is_primary);
    REQUIRE(!prim.bounds.empty());
    REQUIRE(prim.dpi_x >= 96U);
    REQUIRE(prim.scale_factor >= 1.0);

    const auto from_center = koyu::monitor::from_point(prim.bounds.center());
    REQUIRE(from_center.handle == prim.handle);

    const auto vscreen = koyu::monitor::virtual_screen_bounds();
    REQUIRE(vscreen.width() >= prim.bounds.width());
    REQUIRE(vscreen.height() >= prim.bounds.height());
}

TEST_CASE("clipboard UTF-8 round-trip preserves unicode text", "[desktop][clipboard]") {
    const clipboard_restorer restore_guard;

    const std::string payload = "koyu clipboard 剪贴板测试 🚀 line1\r\nline2";
    koyu::clipboard::set_text(payload);
    REQUIRE(koyu::clipboard::has_text());
    const auto read_back = koyu::clipboard::get_text();
    REQUIRE(read_back.has_value());
    REQUIRE(*read_back == payload);

    koyu::clipboard::clear();
    REQUIRE(!koyu::clipboard::has_text());
    REQUIRE(!koyu::clipboard::get_text().has_value());
}
