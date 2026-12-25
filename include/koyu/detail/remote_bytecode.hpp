#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace koyu::detail {
    enum class remote_opcode : std::uint32_t {
        nop = 0x00U,
        set = 0x01U,
        fork_if_true = 0x02U,
        fork_if_false = 0x03U,
        fork = 0x04U,
        halt = 0x05U,
        new_loop_block = 0x06U,
        end_loop_block = 0x07U,
        break_loop = 0x08U,
        continue_loop = 0x09U,
        new_try_block = 0x0aU,
        end_try_block = 0x0bU,
        set_operation_status = 0x0cU,
        get_operation_status = 0x0dU,
        add = 0x0eU,
        subtract = 0x0fU,
        binary_add = 0x12U,
        binary_subtract = 0x13U,
        bool_not = 0x19U,
        bool_and = 0x1aU,
        bool_or = 0x1bU,
        compare = 0x1cU,
        new_int = 0x1dU,
        new_uint = 0x1eU,
        new_bool = 0x1fU,
        new_double = 0x20U,
        new_string = 0x22U,
        new_array = 0x25U,
        new_null = 0x27U,
        remote_array_append = 0x2aU,
        remote_array_set_at = 0x2bU,
        remote_array_remove_at = 0x2cU,
        remote_array_get_at = 0x2dU,
        remote_array_size = 0x2eU,
        get_property_value = 0x38U,
        navigate = 0x39U,
        is_null = 0x3aU,
        is_not_supported = 0x3bU,
        is_bool = 0x3dU,
        is_int = 0x3eU,
        is_string = 0x42U,
        is_rect = 0x44U,
        is_array = 0x45U,
        is_element = 0x47U,
        new_cache_request = 0x4cU,
        cache_request_add_property = 0x4eU,
        populate_cache = 0x50U
    };

    enum class remote_compare_type : std::int32_t {
        equal = 0,
        not_equal = 1,
        less_than = 2,
        less_than_or_equal = 3,
        greater_than = 4,
        greater_than_or_equal = 5
    };

    enum class remote_navigate_direction : std::int32_t {
        parent = 0,
        next_sibling = 1,
        previous_sibling = 2,
        first_child = 3,
        last_child = 4
    };

    struct remote_operand_id {
        [[nodiscard]] constexpr auto operator==(const remote_operand_id&) const noexcept -> bool = default;

        std::int32_t value = 0;
    };

    struct remote_instruction {
        remote_opcode opcode = remote_opcode::nop;
        std::int32_t arg0 = 0;
        std::int32_t arg1 = 0;
        std::int32_t arg2 = 0;
        std::int32_t arg3 = 0;
        bool bool_val = false;
        std::uint32_t uint_val = 0U;
        std::wstring str_val;
    };

    class remote_bytecode_builder {
    private:
        struct if_block {
            std::size_t fork_if_false_index = 0;
            std::size_t skip_false_fork_index = 0;
            bool has_else = false;
        };

        struct while_block {
            std::size_t new_loop_index = 0;
            std::size_t fork_if_false_index = 0;
            std::size_t update_start_index = 0;
            bool has_update = false;
        };

        struct try_block {
            std::size_t new_try_index = 0;
            std::size_t skip_catch_fork_index = 0;
            bool has_catch = false;
        };

    public:
        static constexpr std::uint32_t bytecode_version = 0U;

    public:
        [[nodiscard]] auto alloc_operand() noexcept -> remote_operand_id;

        auto emit_nop() -> void;

        auto emit_halt() -> void;

        auto emit_set(remote_operand_id target, remote_operand_id rhs) -> void;

        [[nodiscard]] auto emit_new_int(std::int32_t value) -> remote_operand_id;

        [[nodiscard]] auto emit_new_bool(bool value) -> remote_operand_id;

        [[nodiscard]] auto emit_new_string(std::wstring value) -> remote_operand_id;

        [[nodiscard]] auto emit_new_array() -> remote_operand_id;

        [[nodiscard]] auto emit_new_null() -> remote_operand_id;

        [[nodiscard]] auto emit_binary_add(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id;

        [[nodiscard]] auto emit_binary_subtract(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id;

        [[nodiscard]] auto emit_bool_not(remote_operand_id target) -> remote_operand_id;

        [[nodiscard]] auto emit_bool_and(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id;

        [[nodiscard]] auto emit_compare(remote_operand_id lhs, remote_operand_id rhs, remote_compare_type cmp)
            -> remote_operand_id;

        auto emit_array_append(remote_operand_id array_id, remote_operand_id item_id) -> void;

        [[nodiscard]] auto emit_array_remove_at(remote_operand_id array_id, remote_operand_id index_id) -> remote_operand_id;

        [[nodiscard]] auto emit_array_get_at(remote_operand_id array_id, remote_operand_id index_id) -> remote_operand_id;

        [[nodiscard]] auto emit_array_size(remote_operand_id array_id) -> remote_operand_id;

        [[nodiscard]] auto emit_get_property_value(remote_operand_id element_id,
                                                   remote_operand_id property_id_op,
                                                   remote_operand_id ignore_default_op) -> remote_operand_id;

        [[nodiscard]] auto emit_navigate(remote_operand_id element_id, remote_operand_id direction_op) -> remote_operand_id;

        [[nodiscard]] auto emit_is_null(remote_operand_id target_id) -> remote_operand_id;

        [[nodiscard]] auto emit_is_not_supported(remote_operand_id target_id) -> remote_operand_id;

        [[nodiscard]] auto emit_is_element(remote_operand_id target_id) -> remote_operand_id;

        auto begin_if(remote_operand_id condition_id) -> void;

        auto begin_else() -> void;

        auto end_if() -> void;

        auto begin_while(remote_operand_id condition_id) -> void;

        auto begin_while_update() -> void;

        auto end_while() -> void;

        auto begin_try() -> void;

        auto begin_catch() -> void;

        auto end_try() -> void;

        [[nodiscard]] auto instruction_count() const noexcept -> std::size_t {
            return instructions_.size();
        }

        [[nodiscard]] auto used_opcodes() const -> std::vector<std::uint32_t>;

        [[nodiscard]] auto serialize() const -> std::vector<std::uint8_t>;

    private:
        std::int32_t next_operand_id_ = 1;
        std::vector<remote_instruction> instructions_;
        std::vector<if_block> if_stack_;
        std::vector<while_block> while_stack_;
        std::vector<try_block> try_stack_;
    };
} // namespace koyu::detail
