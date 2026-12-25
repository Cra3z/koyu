#include <cstdio>
#include <iostream>
#include <print>
#include <string>

#include "win32_test_app.hpp"

auto main() -> int {
    koyu::test_support::win32_test_app app(L"koyu Python Fixture");
    std::println("{}", app.hwnd());
    (void)std::fflush(stdout);

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "quit") {
            break;
        }
        if (line == "delayed") {
            app.schedule_delayed_button(std::chrono::milliseconds{100});
        }
        else if (line == "clicks") {
            std::println("{}", app.click_count());
            (void)std::fflush(stdout);
        }
    }
    app.close();
    return 0;
}
