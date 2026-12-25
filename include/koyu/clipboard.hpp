#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace koyu::clipboard {
    [[nodiscard]] auto has_text() -> bool;

    [[nodiscard]] auto get_text(std::chrono::milliseconds retry_timeout = std::chrono::milliseconds{250})
        -> std::optional<std::string>;

    auto set_text(std::string_view utf8, std::chrono::milliseconds retry_timeout = std::chrono::milliseconds{250}) -> void;

    auto clear(std::chrono::milliseconds retry_timeout = std::chrono::milliseconds{250}) -> void;
} // namespace koyu::clipboard
