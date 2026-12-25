#include <catch2/catch_test_macros.hpp>

#include <koyu/koyu.hpp>

TEST_CASE("koyu version metadata", "[smoke]") {
    const auto ver = koyu::version();
    REQUIRE(ver.major == 0);
    REQUIRE(ver.minor == 1);
    REQUIRE(ver.patch == 0);
    REQUIRE(koyu::version_string() == "0.1.0");
}
