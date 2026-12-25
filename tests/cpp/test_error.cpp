#include <string>
#include <system_error>

#include <windows.h>
#include <objbase.h>
#include <UIAutomation.h>
#include <catch2/catch_test_macros.hpp>

#include <koyu/error.hpp>

TEST_CASE("koyu::errc integrates with std::error_code and std::errc", "[error]") {
    const std::error_code ec = koyu::make_error_code(koyu::errc::element_not_found);
    REQUIRE(ec == koyu::errc::element_not_found);
    REQUIRE(ec != std::errc::timed_out);
    REQUIRE(std::string(ec.category().name()) == "koyu");
    REQUIRE(!ec.message().empty());

    const std::error_code unsupported = koyu::make_error_code(koyu::errc::pattern_not_supported);
    REQUIRE(unsupported == koyu::errc::pattern_not_supported);
    REQUIRE(unsupported == std::errc::operation_not_supported);
}

TEST_CASE("HRESULT error_code maps semantically to std::errc and koyu::errc", "[error]") {
    const std::error_code stale = koyu::make_hresult_error_code(static_cast<std::int32_t>(UIA_E_ELEMENTNOTAVAILABLE));
    REQUIRE(stale == koyu::errc::element_stale);
    REQUIRE(std::string(stale.category().name()) == "koyu.hresult");

    const std::error_code denied = koyu::make_hresult_error_code(static_cast<std::int32_t>(E_ACCESSDENIED));
    REQUIRE(denied == std::errc::permission_denied);

    const std::error_code timed_out = koyu::make_hresult_error_code(static_cast<std::int32_t>(UIA_E_TIMEOUT));
    REQUIRE(timed_out == std::errc::timed_out);

    const std::error_code unsupported = koyu::make_hresult_error_code(static_cast<std::int32_t>(UIA_E_NOTSUPPORTED));
    REQUIRE(unsupported == koyu::errc::pattern_not_supported);
    REQUIRE(unsupported == std::errc::operation_not_supported);
}

TEST_CASE("Win32 error_code maps semantically to std::errc and koyu::errc", "[error]") {
    const std::error_code denied = koyu::make_win32_error_code(ERROR_ACCESS_DENIED);
    REQUIRE(denied == std::errc::permission_denied);
    REQUIRE(std::string(denied.category().name()) == "koyu.win32");

    const std::error_code timed_out = koyu::make_win32_error_code(ERROR_TIMEOUT);
    REQUIRE(timed_out == std::errc::timed_out);

    const std::error_code canceled = koyu::make_win32_error_code(ERROR_CANCELLED);
    REQUIRE(canceled == std::errc::operation_canceled);
}

TEST_CASE("throw helpers raise std::system_error with semantic error_code", "[error]") {
    bool caught = false;
    try {
        koyu::throw_error(koyu::errc::element_not_found, "missing");
    }
    catch (const std::system_error& ex) {
        caught = true;
        REQUIRE(ex.code() == koyu::errc::element_not_found);
    }
    REQUIRE(caught);

    caught = false;
    try {
        koyu::throw_error(std::errc::invalid_argument, "bad arg");
    }
    catch (const std::system_error& ex) {
        caught = true;
        REQUIRE(ex.code() == std::errc::invalid_argument);
    }
    REQUIRE(caught);

    caught = false;
    try {
        koyu::throw_hresult(static_cast<std::int32_t>(UIA_E_ELEMENTNOTAVAILABLE), "stale");
    }
    catch (const std::system_error& ex) {
        caught = true;
        REQUIRE(ex.code() == koyu::errc::element_stale);
    }
    REQUIRE(caught);

    caught = false;
    try {
        koyu::throw_win32(ERROR_ACCESS_DENIED, "uipi");
    }
    catch (const std::system_error& ex) {
        caught = true;
        REQUIRE(ex.code() == std::errc::permission_denied);
    }
    REQUIRE(caught);

    caught = false;
    try {
        koyu::throw_hresult(static_cast<std::int32_t>(UIA_E_TIMEOUT), "query");
    }
    catch (const std::system_error& ex) {
        caught = true;
        REQUIRE(ex.code() == std::errc::timed_out);
        REQUIRE(std::string(ex.what()).find("query") != std::string::npos);
    }
    REQUIRE(caught);
}
