#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <system_error>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include <koyu/context.hpp>
#include <koyu/detail/element_state.hpp>
#include <koyu/detail/remote_bytecode.hpp>
#include <koyu/detail/remote_ops_engine.hpp>
#include <koyu/error.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>
#include "win32_test_app.hpp"

namespace {
    auto read_i32_le(const std::vector<std::uint8_t>& buf, std::size_t offset) -> std::int32_t {
        std::int32_t val = 0;
        std::memcpy(&val, buf.data() + offset, sizeof(val));
        return val;
    }
} // namespace

TEST_CASE("remote_bytecode_builder encodes header, opcodes, and structured control-flow offsets", "[remote-ops]") {
    koyu::detail::remote_bytecode_builder b;
    const auto x = b.emit_new_int(10);
    const auto y = b.emit_new_int(20);
    const auto cond = b.emit_compare(x, y, koyu::detail::remote_compare_type::less_than);

    b.begin_if(cond);
    const auto sum = b.emit_binary_add(x, y);
    b.emit_set(x, sum);
    b.begin_else();
    b.emit_nop();
    b.end_if();

    b.begin_try();
    b.emit_nop();
    b.begin_catch();
    b.emit_nop();
    b.end_try();

    const auto opcodes = b.used_opcodes();
    REQUIRE(std::find(opcodes.begin(), opcodes.end(), static_cast<std::uint32_t>(koyu::detail::remote_opcode::new_int))
            != opcodes.end());
    REQUIRE(std::find(opcodes.begin(), opcodes.end(), static_cast<std::uint32_t>(koyu::detail::remote_opcode::fork_if_false))
            != opcodes.end());
    REQUIRE(std::find(opcodes.begin(), opcodes.end(), static_cast<std::uint32_t>(koyu::detail::remote_opcode::new_try_block))
            != opcodes.end());

    const auto bytes = b.serialize();
    REQUIRE(bytes.size() >= 16U);
    // First 4 bytes are bytecode version == 0.
    REQUIRE(read_i32_le(bytes, 0U) == 0);
    // First instruction opcode is NewInt (0x1d).
    REQUIRE(read_i32_le(bytes, 4U) == static_cast<std::int32_t>(koyu::detail::remote_opcode::new_int));
    REQUIRE(read_i32_le(bytes, 8U) == x.value);
    REQUIRE(read_i32_le(bytes, 12U) == 10);

    // Unclosed block must throw invalid_argument.
    koyu::detail::remote_bytecode_builder bad;
    const auto flag = bad.emit_new_bool(true);
    bad.begin_if(flag);
    try {
        (void)bad.serialize();
        FAIL("expected invalid_argument");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == std::errc::invalid_argument);
    }
}

TEST_CASE("native CoreAutomationRemoteOperation batch property fetch executes live on Windows", "[remote-ops][integration]") {
    koyu::test_support::win32_test_app app(L"koyu RemoteOps Live Test");
    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());
    const auto edit = window.find(koyu::element_locator{}.with_automation_id("1003"));

    if (ctx.is_remote_operations_available()) {
        std::string failure;
        const auto batch = ctx.run_sync([&]() {
            return koyu::detail::try_remote_fetch_element_properties(edit.internal_state()->element.get(), true, failure);
        });
        INFO("Remote Ops failure reason: " << failure);
        REQUIRE(batch.has_value());
        REQUIRE(batch->automation_id == "1003");
        REQUIRE(batch->type == koyu::control_type::edit);
        REQUIRE(batch->is_enabled);
        REQUIRE(batch->value_preview.has_value());
        REQUIRE(*batch->value_preview == "hello koyu");
        REQUIRE(std::find(batch->supported_patterns.begin(), batch->supported_patterns.end(), koyu::pattern_id::value)
                != batch->supported_patterns.end());
    }
}

TEST_CASE("ui_snapshot captures pruned tree, exports JSON/compact text, and executes ref_id actions", "[snapshot][integration]") {
    koyu::test_support::win32_test_app app(L"koyu Snapshot Agent Test");
    koyu::automation_context ctx;
    const auto window = ctx.element_from_hwnd(app.hwnd());

    // Capture with hybrid auto-fallback enabled
    koyu::snapshot_options opts;
    opts.prefer_remote_ops = true;
    opts.prune_empty_containers = true;
    opts.include_value_preview = true;

    const auto snap = koyu::capture_snapshot(window, opts);
    REQUIRE_FALSE(snap.empty());
    REQUIRE(snap.root() != nullptr);
    REQUIRE(snap.root()->ref_id == 1U);
    REQUIRE(snap.root()->name == "koyu Snapshot Agent Test");
    REQUIRE(snap.metadata().root_hwnd == app.hwnd());

    const auto json = snap.to_json();
    REQUIRE(json.contains("metadata"));
    REQUIRE(json.contains("nodes"));
    REQUIRE(json["nodes"].is_array());
    REQUIRE(json["nodes"].size() == snap.nodes().size());

    const std::string compact = snap.to_compact_text();
    REQUIRE(compact.find("Click Me") != std::string::npos);
    REQUIRE(compact.find("Enable Feature") != std::string::npos);
    REQUIRE(compact.find("hello koyu") != std::string::npos);

    // Find button & edit ref_ids from snapshot and act directly via ref_id!
    std::uint32_t btn_ref = 0U;
    std::uint32_t chk_ref = 0U;
    std::uint32_t edit_ref = 0U;
    for (const auto& node : snap.nodes()) {
        if (node.automation_id == "1001") {
            btn_ref = node.ref_id;
        }
        else if (node.automation_id == "1002") {
            chk_ref = node.ref_id;
        }
        else if (node.automation_id == "1003") {
            edit_ref = node.ref_id;
        }
    }
    REQUIRE(btn_ref != 0U);
    REQUIRE(chk_ref != 0U);
    REQUIRE(edit_ref != 0U);

    snap.invoke(btn_ref);
    std::this_thread::sleep_for(std::chrono::milliseconds{30});
    REQUIRE(app.click_count() == 1);

    snap.toggle(chk_ref);
    REQUIRE(snap.resolve(chk_ref).as<koyu::toggle_pattern>().state() == koyu::toggle_state::on);

    snap.set_value(edit_ref, "agent ref_id write");
    REQUIRE(snap.resolve(edit_ref).as<koyu::value_pattern>().value() == "agent ref_id write");

    // Invalid ref_id throws element_not_found
    try {
        (void)snap.resolve(999999U);
        FAIL("expected element_not_found");
    }
    catch (const std::system_error& ex) {
        REQUIRE(ex.code() == koyu::errc::element_not_found);
    }

    // Explicit classic-only capture + async sender capture + max_nodes truncation
    koyu::snapshot_options classic_opts;
    classic_opts.prefer_remote_ops = false;
    classic_opts.max_nodes = 3;
    const auto async_res = koyu::execution::sync_wait(koyu::async_capture_window_snapshot(ctx, app.hwnd(), classic_opts));
    REQUIRE(async_res.has_value());
    const auto& truncated_snap = std::get<0>(*async_res);
    REQUIRE(truncated_snap.metadata().engine_used == koyu::snapshot_engine::classic_uia);
    REQUIRE(truncated_snap.metadata().truncated);
    REQUIRE(truncated_snap.nodes().size() <= 3U);
}
