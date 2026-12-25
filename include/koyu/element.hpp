#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <koyu/execution.hpp>
#include <koyu/geometry.hpp>
#include <koyu/types.hpp>

namespace koyu {
    namespace detail {
        struct element_state;
    } // namespace detail

    struct element_locator {
        [[nodiscard]] auto with_name(std::string value) & -> element_locator& {
            name = std::move(value);
            return *this;
        }

        [[nodiscard]] auto with_name(std::string value) && -> element_locator&& {
            name = std::move(value);
            return std::move(*this);
        }

        [[nodiscard]] auto with_name_contains(std::string value) & -> element_locator& {
            name_contains = std::move(value);
            return *this;
        }

        [[nodiscard]] auto with_name_contains(std::string value) && -> element_locator&& {
            name_contains = std::move(value);
            return std::move(*this);
        }

        [[nodiscard]] auto with_automation_id(std::string value) & -> element_locator& {
            automation_id = std::move(value);
            return *this;
        }

        [[nodiscard]] auto with_automation_id(std::string value) && -> element_locator&& {
            automation_id = std::move(value);
            return std::move(*this);
        }

        [[nodiscard]] auto with_class_name(std::string value) & -> element_locator& {
            class_name = std::move(value);
            return *this;
        }

        [[nodiscard]] auto with_class_name(std::string value) && -> element_locator&& {
            class_name = std::move(value);
            return std::move(*this);
        }

        [[nodiscard]] auto with_control_type(control_type value) & noexcept -> element_locator& {
            type = value;
            return *this;
        }

        [[nodiscard]] auto with_control_type(control_type value) && noexcept -> element_locator&& {
            type = value;
            return std::move(*this);
        }

        [[nodiscard]] auto with_process_id(std::uint32_t value) & noexcept -> element_locator& {
            process_id = value;
            return *this;
        }

        [[nodiscard]] auto with_process_id(std::uint32_t value) && noexcept -> element_locator&& {
            process_id = value;
            return std::move(*this);
        }

        [[nodiscard]] auto with_index(std::size_t value) & noexcept -> element_locator& {
            index = value;
            return *this;
        }

        [[nodiscard]] auto with_index(std::size_t value) && noexcept -> element_locator&& {
            index = value;
            return std::move(*this);
        }

        [[nodiscard]] auto with_max_depth(std::size_t value) & noexcept -> element_locator& {
            max_depth = value;
            return *this;
        }

        [[nodiscard]] auto with_max_depth(std::size_t value) && noexcept -> element_locator&& {
            max_depth = value;
            return std::move(*this);
        }

        [[nodiscard]] auto with_include_offscreen(bool value) & noexcept -> element_locator& {
            include_offscreen = value;
            return *this;
        }

        [[nodiscard]] auto with_include_offscreen(bool value) && noexcept -> element_locator&& {
            include_offscreen = value;
            return std::move(*this);
        }

        [[nodiscard]] auto with_tree_view(tree_view value) & noexcept -> element_locator& {
            view = value;
            return *this;
        }

        [[nodiscard]] auto with_tree_view(tree_view value) && noexcept -> element_locator&& {
            view = value;
            return std::move(*this);
        }

        std::optional<std::string> name;
        std::optional<std::string> name_contains;
        std::optional<std::string> automation_id;
        std::optional<std::string> class_name;
        std::optional<control_type> type;
        std::optional<std::uint32_t> process_id;
        std::size_t index = 0;
        std::size_t max_depth = 16;
        bool include_offscreen = true;
        tree_view view = tree_view::control;
    };

    struct element_properties {
        std::string name;
        std::string automation_id;
        std::string class_name;
        std::string localized_control_type;
        std::string framework_id;
        std::string help_text;
        control_type type = control_type::unknown;
        rect bounds;
        std::uint32_t process_id = 0;
        std::uintptr_t native_window_handle = 0;
        bool is_enabled = false;
        bool is_offscreen = false;
        bool has_keyboard_focus = false;
        bool is_keyboard_focusable = false;
        bool is_control_element = true;
        bool is_content_element = true;
        bool is_password = false;
        std::vector<std::int32_t> runtime_id;
        std::vector<pattern_id> supported_patterns;
    };

    class ui_element {
    public:
        ui_element() noexcept = default;

        explicit ui_element(std::shared_ptr<detail::element_state> state) noexcept;

        ui_element(const ui_element&) noexcept = default;

        ui_element(ui_element&&) noexcept = default;

    public:
        ~ui_element() noexcept = default;

    public:
        auto operator=(const ui_element&) noexcept -> ui_element& = default;

        auto operator=(ui_element&&) noexcept -> ui_element& = default;

        [[nodiscard]] explicit operator bool() const noexcept {
            return valid();
        }

    public:
        [[nodiscard]] auto valid() const noexcept -> bool {
            return static_cast<bool>(state_);
        }

        [[nodiscard]] auto properties() const -> element_properties;

        [[nodiscard]] auto name() const -> std::string;

        [[nodiscard]] auto automation_id() const -> std::string;

        [[nodiscard]] auto class_name() const -> std::string;

        [[nodiscard]] auto type() const -> control_type;

        [[nodiscard]] auto bounding_rect() const -> rect;

        [[nodiscard]] auto clickable_point() const -> std::optional<point>;

        [[nodiscard]] auto process_id() const -> std::uint32_t;

        [[nodiscard]] auto native_window_handle() const -> std::uintptr_t;

        [[nodiscard]] auto is_enabled() const -> bool;

        [[nodiscard]] auto is_offscreen() const -> bool;

        [[nodiscard]] auto has_keyboard_focus() const -> bool;

        [[nodiscard]] auto is_keyboard_focusable() const -> bool;

        [[nodiscard]] auto runtime_id() const -> std::vector<std::int32_t>;

        [[nodiscard]] auto supported_patterns() const -> std::vector<pattern_id>;

        [[nodiscard]] auto supports_pattern(pattern_id id) const -> bool;

        [[nodiscard]] auto is_alive() const noexcept -> bool;

        [[nodiscard]] auto same_as(const ui_element& other) const -> bool;

        auto set_focus() const -> void;

        [[nodiscard]] auto parent(tree_view view = tree_view::control) const -> std::optional<ui_element>;

        [[nodiscard]] auto children(tree_view view = tree_view::control) const -> std::vector<ui_element>;

        [[nodiscard]] auto first_child(tree_view view = tree_view::control) const -> std::optional<ui_element>;

        [[nodiscard]] auto next_sibling(tree_view view = tree_view::control) const -> std::optional<ui_element>;

        [[nodiscard]] auto previous_sibling(tree_view view = tree_view::control) const -> std::optional<ui_element>;

        [[nodiscard]] auto find(const element_locator& locator) const -> ui_element;

        [[nodiscard]] auto try_find(const element_locator& locator) const -> std::optional<ui_element>;

        [[nodiscard]] auto find_all(const element_locator& locator, std::size_t limit = 0) const -> std::vector<ui_element>;

        [[nodiscard]] auto wait_for(const element_locator& locator,
                                    std::chrono::milliseconds timeout = std::chrono::milliseconds{5000},
                                    std::chrono::milliseconds poll_interval = std::chrono::milliseconds{50}) const -> ui_element;

        // The async functions return lazy tasks that share ownership of the element, so they may outlive this handle.
        [[nodiscard]] auto async_find(element_locator locator) const -> execution::task<ui_element>;

        [[nodiscard]] auto async_try_find(element_locator locator) const -> execution::task<std::optional<ui_element>>;

        [[nodiscard]] auto async_find_all(element_locator locator, std::size_t limit = 0) const
            -> execution::task<std::vector<ui_element>>;

        // Polls until the element appears or stop is requested; compose with `with_timeout` to bound the wait.
        [[nodiscard]] auto
        async_wait_for(element_locator locator, std::chrono::milliseconds poll_interval = std::chrono::milliseconds{50}) const
            -> execution::task<ui_element>;

        template<typename Pattern>
        [[nodiscard]] auto as() const -> Pattern;

        template<typename Pattern>
        [[nodiscard]] auto try_as() const -> std::optional<Pattern>;

        [[nodiscard]] auto internal_state() const noexcept -> const std::shared_ptr<detail::element_state>& {
            return state_;
        }

    private:
        std::shared_ptr<detail::element_state> state_;
    };

    namespace detail {
        // `async_wait_for` bounded by a timeout. With a timeout of zero the element is looked up exactly once.
        [[nodiscard]] auto wait_for_within(ui_element root,
                                           element_locator locator,
                                           std::chrono::milliseconds timeout,
                                           std::chrono::milliseconds poll_interval) -> execution::task<ui_element>;
    } // namespace detail
} // namespace koyu
