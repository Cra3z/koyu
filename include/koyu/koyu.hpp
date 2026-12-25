#pragma once

#include <string_view>

#include <koyu/clipboard.hpp>
#include <koyu/context.hpp>
#include <koyu/element.hpp>
#include <koyu/error.hpp>
#include <koyu/execution.hpp>
#include <koyu/geometry.hpp>
#include <koyu/input.hpp>
#include <koyu/monitor.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>
#include <koyu/types.hpp>
#include <koyu/when_any.hpp>
#include <koyu/window.hpp>

namespace koyu {
    struct library_version {
        int major = 0;
        int minor = 1;
        int patch = 0;
    };

    [[nodiscard]] auto version() noexcept -> library_version;
    [[nodiscard]] auto version_string() noexcept -> std::string_view;
} // namespace koyu
