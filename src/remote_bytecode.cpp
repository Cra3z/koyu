#include <algorithm>
#include <cstring>
#include <utility>

#include <koyu/detail/remote_bytecode.hpp>
#include <koyu/error.hpp>

namespace koyu::detail {
    namespace {
        auto write_u8(std::vector<std::uint8_t>& buf, std::uint8_t value) -> void {
            buf.push_back(value);
        }

        auto write_i32(std::vector<std::uint8_t>& buf, std::int32_t value) -> void {
            std::uint8_t bytes[sizeof(std::int32_t)]{};
            std::memcpy(bytes, &value, sizeof(value));
            buf.insert(buf.end(), bytes, bytes + sizeof(bytes));
        }

        auto write_u32(std::vector<std::uint8_t>& buf, std::uint32_t value) -> void {
            std::uint8_t bytes[sizeof(std::uint32_t)]{};
            std::memcpy(bytes, &value, sizeof(value));
            buf.insert(buf.end(), bytes, bytes + sizeof(bytes));
        }

        auto write_wstring(std::vector<std::uint8_t>& buf, const std::wstring& value) -> void {
            write_i32(buf, static_cast<std::int32_t>(value.size()));
            if (!value.empty()) {
                const auto* raw = reinterpret_cast<const std::uint8_t*>(value.data());
                buf.insert(buf.end(), raw, raw + (value.size() * sizeof(wchar_t)));
            }
        }
    } // namespace

    auto remote_bytecode_builder::alloc_operand() noexcept -> remote_operand_id {
        return remote_operand_id{.value = next_operand_id_++};
    }

    auto remote_bytecode_builder::emit_nop() -> void {
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::nop});
    }

    auto remote_bytecode_builder::emit_halt() -> void {
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::halt});
    }

    auto remote_bytecode_builder::emit_set(remote_operand_id target, remote_operand_id rhs) -> void {
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::set, .arg0 = target.value, .arg1 = rhs.value});
    }

    auto remote_bytecode_builder::emit_new_int(std::int32_t value) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_int, .arg0 = id.value, .arg1 = value});
        return id;
    }

    auto remote_bytecode_builder::emit_new_bool(bool value) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_bool, .arg0 = id.value, .bool_val = value});
        return id;
    }

    auto remote_bytecode_builder::emit_new_string(std::wstring value) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::new_string, .arg0 = id.value, .str_val = std::move(value)});
        return id;
    }

    auto remote_bytecode_builder::emit_new_array() -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_array, .arg0 = id.value});
        return id;
    }

    auto remote_bytecode_builder::emit_new_null() -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_null, .arg0 = id.value});
        return id;
    }

    auto remote_bytecode_builder::emit_binary_add(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::binary_add, .arg0 = id.value, .arg1 = lhs.value, .arg2 = rhs.value});
        return id;
    }

    auto remote_bytecode_builder::emit_binary_subtract(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::binary_subtract, .arg0 = id.value, .arg1 = lhs.value, .arg2 = rhs.value});
        return id;
    }

    auto remote_bytecode_builder::emit_bool_not(remote_operand_id target) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::bool_not, .arg0 = id.value, .arg1 = target.value});
        return id;
    }

    auto remote_bytecode_builder::emit_bool_and(remote_operand_id lhs, remote_operand_id rhs) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::bool_and, .arg0 = id.value, .arg1 = lhs.value, .arg2 = rhs.value});
        return id;
    }

    auto remote_bytecode_builder::emit_compare(remote_operand_id lhs, remote_operand_id rhs, remote_compare_type cmp)
        -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::compare,
            .arg0 = id.value,
            .arg1 = lhs.value,
            .arg2 = rhs.value,
            .arg3 = static_cast<std::int32_t>(cmp),
        });
        return id;
    }

    auto remote_bytecode_builder::emit_array_append(remote_operand_id array_id, remote_operand_id item_id) -> void {
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::remote_array_append,
            .arg0 = array_id.value,
            .arg1 = item_id.value,
        });
    }

    auto remote_bytecode_builder::emit_array_remove_at(remote_operand_id array_id, remote_operand_id index_id)
        -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::remote_array_remove_at,
            .arg0 = id.value,
            .arg1 = array_id.value,
            .arg2 = index_id.value,
        });
        return id;
    }

    auto remote_bytecode_builder::emit_array_get_at(remote_operand_id array_id, remote_operand_id index_id) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::remote_array_get_at,
            .arg0 = id.value,
            .arg1 = array_id.value,
            .arg2 = index_id.value,
        });
        return id;
    }

    auto remote_bytecode_builder::emit_array_size(remote_operand_id array_id) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::remote_array_size,
            .arg0 = id.value,
            .arg1 = array_id.value,
        });
        return id;
    }

    auto remote_bytecode_builder::emit_get_property_value(remote_operand_id element_id,
                                                          remote_operand_id property_id_op,
                                                          remote_operand_id ignore_default_op) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::get_property_value,
            .arg0 = id.value,
            .arg1 = element_id.value,
            .arg2 = property_id_op.value,
            .arg3 = ignore_default_op.value,
        });
        return id;
    }

    auto remote_bytecode_builder::emit_navigate(remote_operand_id element_id, remote_operand_id direction_op)
        -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::navigate,
            .arg0 = id.value,
            .arg1 = element_id.value,
            .arg2 = direction_op.value,
        });
        return id;
    }

    auto remote_bytecode_builder::emit_is_null(remote_operand_id target_id) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::is_null, .arg0 = id.value, .arg1 = target_id.value});
        return id;
    }

    auto remote_bytecode_builder::emit_is_not_supported(remote_operand_id target_id) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::is_not_supported, .arg0 = id.value, .arg1 = target_id.value});
        return id;
    }

    auto remote_bytecode_builder::emit_is_element(remote_operand_id target_id) -> remote_operand_id {
        const auto id = alloc_operand();
        instructions_.push_back(
            remote_instruction{.opcode = remote_opcode::is_element, .arg0 = id.value, .arg1 = target_id.value});
        return id;
    }

    auto remote_bytecode_builder::begin_if(remote_operand_id condition_id) -> void {
        const std::size_t idx = instructions_.size();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::fork_if_false,
            .arg0 = condition_id.value,
            .arg1 = 0,
        });
        if_stack_.push_back(if_block{.fork_if_false_index = idx, .skip_false_fork_index = 0, .has_else = false});
    }

    auto remote_bytecode_builder::begin_else() -> void {
        if (if_stack_.empty() || if_stack_.back().has_else) {
            throw_error(std::errc::invalid_argument, "mismatched begin_else in remote_bytecode_builder");
        }
        auto& blk = if_stack_.back();
        blk.skip_false_fork_index = instructions_.size();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::fork, .arg0 = 0});
        const std::size_t false_start = instructions_.size();
        instructions_[blk.fork_if_false_index].arg1 = static_cast<std::int32_t>(false_start - blk.fork_if_false_index);
        blk.has_else = true;
    }

    auto remote_bytecode_builder::end_if() -> void {
        if (if_stack_.empty()) {
            throw_error(std::errc::invalid_argument, "mismatched end_if in remote_bytecode_builder");
        }
        auto blk = if_stack_.back();
        if_stack_.pop_back();

        if (!blk.has_else) {
            blk.skip_false_fork_index = instructions_.size();
            instructions_.push_back(remote_instruction{.opcode = remote_opcode::fork, .arg0 = 2});
            const std::size_t false_start = instructions_.size();
            instructions_[blk.fork_if_false_index].arg1 = static_cast<std::int32_t>(false_start - blk.fork_if_false_index);
            emit_nop();
            return;
        }

        if (instructions_.size() == blk.skip_false_fork_index + 1U) {
            emit_nop();
        }
        const std::size_t after_false = instructions_.size();
        instructions_[blk.skip_false_fork_index].arg0 = static_cast<std::int32_t>(after_false - blk.skip_false_fork_index);
    }

    auto remote_bytecode_builder::begin_while(remote_operand_id condition_id) -> void {
        const std::size_t loop_idx = instructions_.size();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_loop_block, .arg0 = 0, .arg1 = 0});
        const std::size_t fork_idx = instructions_.size();
        instructions_.push_back(remote_instruction{
            .opcode = remote_opcode::fork_if_false,
            .arg0 = condition_id.value,
            .arg1 = 0,
        });
        while_stack_.push_back(while_block{
            .new_loop_index = loop_idx,
            .fork_if_false_index = fork_idx,
            .update_start_index = 0,
            .has_update = false,
        });
    }

    auto remote_bytecode_builder::begin_while_update() -> void {
        if (while_stack_.empty() || while_stack_.back().has_update) {
            throw_error(std::errc::invalid_argument, "mismatched begin_while_update in remote_bytecode_builder");
        }
        while_stack_.back().update_start_index = instructions_.size();
        while_stack_.back().has_update = true;
    }

    auto remote_bytecode_builder::end_while() -> void {
        if (while_stack_.empty()) {
            throw_error(std::errc::invalid_argument, "mismatched end_while in remote_bytecode_builder");
        }
        const auto blk = while_stack_.back();
        while_stack_.pop_back();

        const std::size_t update_start = blk.has_update ? blk.update_start_index : instructions_.size();
        const std::size_t back_jump_idx = instructions_.size();
        const auto back_offset = static_cast<std::int32_t>(static_cast<std::int64_t>(blk.fork_if_false_index)
                                                           - static_cast<std::int64_t>(back_jump_idx));
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::fork, .arg0 = back_offset});

        const std::size_t end_loop_idx = instructions_.size();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::end_loop_block});
        const std::size_t after_loop_idx = instructions_.size();

        instructions_[blk.new_loop_index].arg0 = static_cast<std::int32_t>(after_loop_idx - blk.new_loop_index);
        instructions_[blk.new_loop_index].arg1 = static_cast<std::int32_t>(update_start - blk.new_loop_index);
        instructions_[blk.fork_if_false_index].arg1 = static_cast<std::int32_t>(end_loop_idx - blk.fork_if_false_index);
    }

    auto remote_bytecode_builder::begin_try() -> void {
        const std::size_t try_idx = instructions_.size();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::new_try_block, .arg0 = 0});
        try_stack_.push_back(try_block{.new_try_index = try_idx, .skip_catch_fork_index = 0, .has_catch = false});
    }

    auto remote_bytecode_builder::begin_catch() -> void {
        if (try_stack_.empty() || try_stack_.back().has_catch) {
            throw_error(std::errc::invalid_argument, "mismatched begin_catch in remote_bytecode_builder");
        }
        auto& blk = try_stack_.back();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::end_try_block});
        blk.skip_catch_fork_index = instructions_.size();
        instructions_.push_back(remote_instruction{.opcode = remote_opcode::fork, .arg0 = 0});
        const std::size_t catch_start = instructions_.size();
        instructions_[blk.new_try_index].arg0 = static_cast<std::int32_t>(catch_start - blk.new_try_index);
        blk.has_catch = true;
    }

    auto remote_bytecode_builder::end_try() -> void {
        if (try_stack_.empty()) {
            throw_error(std::errc::invalid_argument, "mismatched end_try in remote_bytecode_builder");
        }
        auto blk = try_stack_.back();
        try_stack_.pop_back();

        if (!blk.has_catch) {
            instructions_.push_back(remote_instruction{.opcode = remote_opcode::end_try_block});
            blk.skip_catch_fork_index = instructions_.size();
            instructions_.push_back(remote_instruction{.opcode = remote_opcode::fork, .arg0 = 2});
            const std::size_t catch_start = instructions_.size();
            instructions_[blk.new_try_index].arg0 = static_cast<std::int32_t>(catch_start - blk.new_try_index);
            emit_nop();
            return;
        }

        if (instructions_.size() == blk.skip_catch_fork_index + 1U) {
            emit_nop();
        }
        const std::size_t after_catch = instructions_.size();
        instructions_[blk.skip_catch_fork_index].arg0 = static_cast<std::int32_t>(after_catch - blk.skip_catch_fork_index);
    }

    auto remote_bytecode_builder::used_opcodes() const -> std::vector<std::uint32_t> {
        std::vector<std::uint32_t> opcodes;
        opcodes.reserve(instructions_.size());
        for (const auto& inst : instructions_) {
            const auto raw = static_cast<std::uint32_t>(inst.opcode);
            if (std::ranges::find(opcodes, raw) == opcodes.end()) {
                opcodes.push_back(raw);
            }
        }
        return opcodes;
    }

    auto remote_bytecode_builder::serialize() const -> std::vector<std::uint8_t> {
        if (!if_stack_.empty() || !while_stack_.empty() || !try_stack_.empty()) {
            throw_error(std::errc::invalid_argument, "unclosed control-flow block in remote_bytecode_builder");
        }

        std::vector<std::uint8_t> buf;
        buf.reserve(4U + (instructions_.size() * 16U));
        write_u32(buf, bytecode_version);

        for (const auto& inst : instructions_) {
            write_i32(buf, static_cast<std::int32_t>(inst.opcode));
            switch (inst.opcode) {
                case remote_opcode::nop:
                case remote_opcode::halt:
                case remote_opcode::end_loop_block:
                case remote_opcode::break_loop:
                case remote_opcode::continue_loop:
                case remote_opcode::end_try_block:
                    break;
                case remote_opcode::fork:
                case remote_opcode::new_try_block:
                case remote_opcode::set_operation_status:
                case remote_opcode::get_operation_status:
                case remote_opcode::new_array:
                case remote_opcode::new_null:
                case remote_opcode::new_cache_request:
                    write_i32(buf, inst.arg0);
                    break;
                case remote_opcode::new_bool:
                    write_i32(buf, inst.arg0);
                    write_u8(buf, inst.bool_val ? 1U : 0U);
                    break;
                case remote_opcode::new_uint:
                    write_i32(buf, inst.arg0);
                    write_u32(buf, inst.uint_val);
                    break;
                case remote_opcode::new_string:
                    write_i32(buf, inst.arg0);
                    write_wstring(buf, inst.str_val);
                    break;
                case remote_opcode::set:
                case remote_opcode::fork_if_true:
                case remote_opcode::fork_if_false:
                case remote_opcode::new_loop_block:
                case remote_opcode::add:
                case remote_opcode::subtract:
                case remote_opcode::bool_not:
                case remote_opcode::new_int:
                case remote_opcode::remote_array_append:
                case remote_opcode::remote_array_size:
                case remote_opcode::is_null:
                case remote_opcode::is_not_supported:
                case remote_opcode::is_bool:
                case remote_opcode::is_int:
                case remote_opcode::is_string:
                case remote_opcode::is_rect:
                case remote_opcode::is_array:
                case remote_opcode::is_element:
                case remote_opcode::cache_request_add_property:
                case remote_opcode::populate_cache:
                    write_i32(buf, inst.arg0);
                    write_i32(buf, inst.arg1);
                    break;
                case remote_opcode::binary_add:
                case remote_opcode::binary_subtract:
                case remote_opcode::bool_and:
                case remote_opcode::bool_or:
                case remote_opcode::remote_array_set_at:
                case remote_opcode::remote_array_remove_at:
                case remote_opcode::remote_array_get_at:
                case remote_opcode::navigate:
                    write_i32(buf, inst.arg0);
                    write_i32(buf, inst.arg1);
                    write_i32(buf, inst.arg2);
                    break;
                case remote_opcode::compare:
                case remote_opcode::get_property_value:
                    write_i32(buf, inst.arg0);
                    write_i32(buf, inst.arg1);
                    write_i32(buf, inst.arg2);
                    write_i32(buf, inst.arg3);
                    break;
                case remote_opcode::new_double:
                    break;
            }
        }

        return buf;
    }
} // namespace koyu::detail
