#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include <koyu/context.hpp>
#include <koyu/element.hpp>
#include <koyu/execution.hpp>
#include <koyu/geometry.hpp>
#include <koyu/types.hpp>

namespace koyu {
    enum class snapshot_engine : std::uint8_t { classic_uia = 0, remote_ops = 1, hybrid = 2 };

    [[nodiscard]] constexpr auto to_string(snapshot_engine engine) noexcept -> std::string_view {
        switch (engine) {
            case snapshot_engine::classic_uia:
                return "classic_uia";
            case snapshot_engine::remote_ops:
                return "remote_ops";
            case snapshot_engine::hybrid:
                return "hybrid";
        }
        return "classic_uia";
    }

    struct snapshot_options {
        std::size_t max_depth = 16;
        std::size_t max_nodes = 1000;
        bool include_offscreen = false;
        bool include_invisible = false;
        bool interactive_only = false;
        bool prune_empty_containers = true;
        bool prefer_remote_ops = true;
        bool include_value_preview = true;
        std::size_t max_value_preview_chars = 128;
        tree_view view = tree_view::control;
        std::chrono::milliseconds timeout{5000};
    };

    struct snapshot_node {
        std::uint32_t ref_id = 0;
        std::uint32_t parent_ref_id = 0;
        std::vector<std::uint32_t> child_ref_ids;
        control_type type = control_type::unknown;
        std::string control_type_name;
        std::string name;
        std::string automation_id;
        std::string class_name;
        std::optional<std::string> value_preview;
        rect bounds;
        bool is_enabled = false;
        bool is_offscreen = false;
        bool is_focused = false;
        bool is_keyboard_focusable = false;
        bool is_interactive = false;
        std::vector<pattern_id> supported_patterns;
        std::vector<std::int32_t> runtime_id;
    };

    struct snapshot_metadata {
        snapshot_engine engine_used = snapshot_engine::classic_uia;
        std::string fallback_reason;
        bool truncated = false;
        std::size_t raw_node_count = 0;
        std::size_t node_count = 0;
        std::int64_t elapsed_ms = 0;
        std::uintptr_t root_hwnd = 0;
    };

    namespace detail {
        struct snapshot_state;
    } // namespace detail

    class ui_snapshot {
    public:
        ui_snapshot() noexcept = default;

        explicit ui_snapshot(std::shared_ptr<detail::snapshot_state> state) noexcept;

    public:
        [[nodiscard]] auto empty() const noexcept -> bool;

        [[nodiscard]] auto metadata() const -> const snapshot_metadata&;

        [[nodiscard]] auto nodes() const -> const std::vector<snapshot_node>&;

        [[nodiscard]] auto root() const noexcept -> const snapshot_node*;

        [[nodiscard]] auto find_node(std::uint32_t ref_id) const noexcept -> const snapshot_node*;

        [[nodiscard]] auto to_json() const -> nlohmann::json;

        [[nodiscard]] auto to_json_string(int indent = -1) const -> std::string;

        [[nodiscard]] auto to_compact_text() const -> std::string;

        [[nodiscard]] auto resolve(std::uint32_t ref_id) const -> ui_element;

        auto invoke(std::uint32_t ref_id) const -> void;

        auto set_value(std::uint32_t ref_id, std::string_view utf8) const -> void;

        auto toggle(std::uint32_t ref_id) const -> void;

        auto select(std::uint32_t ref_id) const -> void;

        auto expand(std::uint32_t ref_id) const -> void;

        auto collapse(std::uint32_t ref_id) const -> void;

        auto set_focus(std::uint32_t ref_id) const -> void;

    private:
        std::shared_ptr<detail::snapshot_state> state_;
    };

    [[nodiscard]] auto capture_snapshot(const ui_element& root, const snapshot_options& options = {}) -> ui_snapshot;

    [[nodiscard]] auto async_capture_snapshot(const automation_context& context, ui_element root, snapshot_options options = {})
        -> execution::task<ui_snapshot>;

    [[nodiscard]] auto
    async_capture_window_snapshot(const automation_context& context, std::uintptr_t hwnd, snapshot_options options = {})
        -> execution::task<ui_snapshot>;
} // namespace koyu
