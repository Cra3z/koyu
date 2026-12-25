#include <koyu/koyu.hpp>

namespace koyu {
    auto version() noexcept -> library_version {
        return library_version{.major = 0, .minor = 1, .patch = 0};
    }

    auto version_string() noexcept -> std::string_view {
        return "0.1.0";
    }
} // namespace koyu
