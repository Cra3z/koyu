#include <algorithm>
#include <chrono>
#include <format>
#include <sstream>
#include <unordered_map>
#include <utility>

#include <koyu/detail/classic_uia_engine.hpp>
#include <koyu/detail/com_helpers.hpp>
#include <koyu/detail/element_state.hpp>
#include <koyu/detail/remote_ops_engine.hpp>
#include <koyu/detail/utf8.hpp>
#include <koyu/error.hpp>
#include <koyu/patterns.hpp>
#include <koyu/snapshot.hpp>

namespace koyu {
    namespace detail {
        struct snapshot_state {
            std::shared_ptr<automation_context_state> context;
            snapshot_metadata metadata;
            std::vector<snapshot_node> nodes;
            std::unordered_map<std::uint32_t, std::size_t> ref_to_index;
            std::unordered_map<std::uint32_t, std::shared_ptr<element_state>> ref_to_element;
        };
    } // namespace detail

    namespace {
        [[nodiscard]] auto truncate_utf8_preview(std::string text, std::size_t max_chars) -> std::string {
            if (max_chars == 0U || text.size() <= max_chars) {
                return text;
            }
            std::size_t cut = max_chars;
            while (cut > 0U && (static_cast<unsigned char>(text[cut]) & 0xC0U) == 0x80U) {
                --cut;
            }
            text.resize(cut);
            text += "...";
            return text;
        }

        [[nodiscard]] auto is_node_interactive(const detail::raw_captured_node& raw) noexcept -> bool {
            if (is_interactive_control_type(raw.type)) {
                return true;
            }
            if (raw.is_keyboard_focusable) {
                return true;
            }
            for (const pattern_id pat : raw.supported_patterns) {
                switch (pat) {
                    case pattern_id::invoke:
                    case pattern_id::value:
                    case pattern_id::toggle:
                    case pattern_id::selection_item:
                    case pattern_id::expand_collapse:
                    case pattern_id::range_value:
                        return true;
                    default:
                        break;
                }
            }
            return false;
        }

        [[nodiscard]] auto is_prunable_empty_container(const detail::raw_captured_node& raw, bool is_root) noexcept -> bool {
            if (is_root) {
                return false;
            }
            if (is_node_interactive(raw)) {
                return false;
            }
            if (!raw.name.empty() || !raw.automation_id.empty()) {
                return false;
            }
            if (raw.value_preview.has_value() && !raw.value_preview->empty()) {
                return false;
            }
            switch (raw.type) {
                case control_type::pane:
                case control_type::group:
                case control_type::custom:
                case control_type::separator:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] auto capture_classic_iterative(IUIAutomation* automation,
                                                     IUIAutomationElement* root,
                                                     const snapshot_options& options,
                                                     execution::inplace_stop_token stop,
                                                     std::string fallback_reason) -> detail::raw_capture_result {
            detail::raw_capture_result result;
            result.engine_used = snapshot_engine::classic_uia;
            result.fallback_reason = std::move(fallback_reason);

            auto walker = detail::get_tree_walker(automation, options.view);
            auto cache_req = detail::create_properties_cache_request(automation, true);
            if (options.include_value_preview) {
                (void)cache_req->AddProperty(UIA_ValueValuePropertyId);
            }

            wil::com_ptr<IUIAutomationElement> cached_root;
            detail::check_hr(root->BuildUpdatedCache(cache_req.get(), cached_root.put()), "BuildUpdatedCache(root) failed");

            const auto deadline = std::chrono::steady_clock::now() + std::max(options.timeout, std::chrono::milliseconds{100});

            struct stack_item {
                wil::com_ptr<IUIAutomationElement> elem;
                std::int32_t parent_index = -1;
                std::size_t depth = 0;
            };

            std::vector<stack_item> stack;
            stack.reserve(128);
            stack.push_back(stack_item{.elem = std::move(cached_root), .parent_index = -1, .depth = 0});

            while (!stack.empty()) {
                if (stop.stop_requested()) {
                    return {};
                }
                if (std::chrono::steady_clock::now() >= deadline) {
                    result.truncated = true;
                    break;
                }
                if (result.nodes.size() >= options.max_nodes) {
                    result.truncated = true;
                    break;
                }

                stack_item current = std::move(stack.back());
                stack.pop_back();

                // Push next sibling (for non-root nodes) before children to maintain DFS pre-order.
                if (current.depth > 0U) {
                    wil::com_ptr<IUIAutomationElement> sibling;
                    if (SUCCEEDED(walker->GetNextSiblingElementBuildCache(current.elem.get(), cache_req.get(), sibling.put()))
                        && sibling) {
                        stack.push_back(stack_item{
                            .elem = std::move(sibling),
                            .parent_index = current.parent_index,
                            .depth = current.depth,
                        });
                    }
                }

                const auto props = detail::read_cached_properties(current.elem.get(), true);
                detail::raw_captured_node node;
                node.parent_index = current.parent_index;
                node.element = current.elem;
                node.type = props.type;
                node.name = props.name;
                node.automation_id = props.automation_id;
                node.class_name = props.class_name;
                node.bounds = props.bounds;
                node.is_enabled = props.is_enabled;
                node.is_offscreen = props.is_offscreen;
                node.is_focused = props.has_keyboard_focus;
                node.is_keyboard_focusable = props.is_keyboard_focusable;
                node.is_control_element = props.is_control_element;
                node.supported_patterns = props.supported_patterns;
                node.runtime_id = props.runtime_id;

                if (options.include_value_preview) {
                    detail::unique_variant val_var;
                    if (SUCCEEDED(current.elem->GetCachedPropertyValue(UIA_ValueValuePropertyId, val_var.put()))
                        && val_var.get().vt == VT_BSTR && val_var.get().bstrVal != nullptr) {
                        std::string text = detail::bstr_to_utf8(val_var.get().bstrVal);
                        if (!text.empty()) {
                            node.value_preview = truncate_utf8_preview(std::move(text), options.max_value_preview_chars);
                        }
                    }
                }

                const auto cur_idx = static_cast<std::int32_t>(result.nodes.size());
                result.nodes.push_back(std::move(node));

                if (current.depth < options.max_depth) {
                    wil::com_ptr<IUIAutomationElement> child;
                    if (SUCCEEDED(walker->GetFirstChildElementBuildCache(current.elem.get(), cache_req.get(), child.put()))
                        && child) {
                        stack.push_back(stack_item{
                            .elem = std::move(child),
                            .parent_index = cur_idx,
                            .depth = current.depth + 1U,
                        });
                    }
                }
            }

            return result;
        }

        [[nodiscard]] auto build_pruned_snapshot(const std::shared_ptr<detail::automation_context_state>& ctx,
                                                 detail::raw_capture_result raw_capture,
                                                 const snapshot_options& options,
                                                 std::int64_t elapsed_ms,
                                                 std::uintptr_t root_hwnd) -> std::shared_ptr<detail::snapshot_state> {
            auto state = std::make_shared<detail::snapshot_state>();
            state->context = ctx;
            state->metadata.engine_used = raw_capture.engine_used;
            state->metadata.fallback_reason = std::move(raw_capture.fallback_reason);
            state->metadata.truncated = raw_capture.truncated;
            state->metadata.raw_node_count = raw_capture.nodes.size();
            state->metadata.elapsed_ms = elapsed_ms;
            state->metadata.root_hwnd = root_hwnd;

            const std::size_t raw_count = raw_capture.nodes.size();
            if (raw_count == 0U) {
                return state;
            }

            // Decide which raw indices to keep (iterative pass, zero recursion).
            std::vector<bool> keep(raw_count, true);
            for (std::size_t i = 0; i < raw_count; ++i) {
                const bool is_root = (i == 0U);
                const auto& raw = raw_capture.nodes[i];
                if (is_root) {
                    keep[i] = true;
                    continue;
                }
                if (options.view == tree_view::control && !raw.is_control_element) {
                    keep[i] = false;
                    continue;
                }
                if (!options.include_offscreen && raw.is_offscreen) {
                    keep[i] = false;
                    continue;
                }
                if (!options.include_invisible && raw.bounds.empty()) {
                    keep[i] = false;
                    continue;
                }
                if (options.interactive_only && !is_node_interactive(raw)) {
                    keep[i] = false;
                    continue;
                }
                if (options.prune_empty_containers && is_prunable_empty_container(raw, false)) {
                    keep[i] = false;
                    continue;
                }
            }

            // Re-wire kept nodes to their nearest kept ancestor (strictly iterative).
            std::vector<std::uint32_t> raw_to_ref(raw_count, 0U);
            std::uint32_t next_ref = 1U;
            state->nodes.reserve(raw_count);

            for (std::size_t i = 0; i < raw_count; ++i) {
                if (!keep[i]) {
                    continue;
                }
                auto& raw = raw_capture.nodes[i];
                const std::uint32_t ref_id = next_ref++;
                raw_to_ref[i] = ref_id;

                std::uint32_t parent_ref = 0U;
                std::int32_t anc = raw.parent_index;
                while (anc >= 0 && std::cmp_less(anc, raw_count)) {
                    if (raw_to_ref[static_cast<std::size_t>(anc)] != 0U) {
                        parent_ref = raw_to_ref[static_cast<std::size_t>(anc)];
                        break;
                    }
                    anc = raw_capture.nodes[static_cast<std::size_t>(anc)].parent_index;
                }

                snapshot_node node;
                node.ref_id = ref_id;
                node.parent_ref_id = parent_ref;
                node.type = raw.type;
                node.control_type_name = std::string(to_string(raw.type));
                node.name = std::move(raw.name);
                node.automation_id = std::move(raw.automation_id);
                node.class_name = std::move(raw.class_name);
                if (raw.value_preview.has_value()) {
                    node.value_preview = truncate_utf8_preview(std::move(*raw.value_preview), options.max_value_preview_chars);
                }
                node.bounds = raw.bounds;
                node.is_enabled = raw.is_enabled;
                node.is_offscreen = raw.is_offscreen;
                node.is_focused = raw.is_focused;
                node.is_keyboard_focusable = raw.is_keyboard_focusable;
                node.is_interactive = is_node_interactive(raw);
                node.supported_patterns = std::move(raw.supported_patterns);
                node.runtime_id = std::move(raw.runtime_id);

                const std::size_t node_idx = state->nodes.size();
                state->ref_to_index.emplace(ref_id, node_idx);
                if (raw.element) {
                    state->ref_to_element.emplace(ref_id, std::make_shared<detail::element_state>(ctx, std::move(raw.element)));
                }
                state->nodes.push_back(std::move(node));

                if (parent_ref != 0U) {
                    const auto it = state->ref_to_index.find(parent_ref);
                    if (it != state->ref_to_index.end()) {
                        state->nodes[it->second].child_ref_ids.push_back(ref_id);
                    }
                }
            }

            state->metadata.node_count = state->nodes.size();
            return state;
        }

        [[nodiscard]] auto node_to_flat_json(const snapshot_node& node) -> nlohmann::json {
            nlohmann::json obj = {
                {"ref_id", node.ref_id},
                {"parent_ref_id", node.parent_ref_id},
                {"children", node.child_ref_ids},
                {"control_type", node.control_type_name},
                {"control_type_id", static_cast<std::int32_t>(node.type)},
                {"name", node.name},
                {"automation_id", node.automation_id},
                {"class_name", node.class_name},
                {"bounds",
                 {
                     {"left", node.bounds.left},
                     {"top", node.bounds.top},
                     {"right", node.bounds.right},
                     {"bottom", node.bounds.bottom},
                     {"width", node.bounds.width()},
                     {"height", node.bounds.height()},
                 }},
                {"enabled", node.is_enabled},
                {"offscreen", node.is_offscreen},
                {"focused", node.is_focused},
                {"focusable", node.is_keyboard_focusable},
                {"interactive", node.is_interactive},
            };
            if (node.value_preview.has_value()) {
                obj["value"] = *node.value_preview;
            }
            if (!node.supported_patterns.empty()) {
                nlohmann::json pats = nlohmann::json::array();
                for (const pattern_id p : node.supported_patterns) {
                    pats.push_back(to_string(p));
                }
                obj["patterns"] = std::move(pats);
            }
            if (!node.runtime_id.empty()) {
                obj["runtime_id"] = node.runtime_id;
            }
            return obj;
        }

        // Must be called in the MTA. Returns an empty or partial snapshot if stop is requested.
        [[nodiscard]] auto
        capture_in_mta(const ui_element& root, const snapshot_options& options, execution::inplace_stop_token stop)
            -> ui_snapshot {
            const auto& state = root.internal_state();
            if (!state || !state->context || !state->element) {
                throw_error(std::errc::invalid_argument, "cannot capture snapshot from empty ui_element");
            }

            const auto start_tp = std::chrono::steady_clock::now();
            UIA_HWND raw_hwnd = nullptr;
            (void)state->element->get_CurrentNativeWindowHandle(&raw_hwnd);
            const auto root_hwnd = reinterpret_cast<std::uintptr_t>(raw_hwnd);

            std::string fallback_reason;
            std::optional<detail::raw_capture_result> raw;

            const bool use_remote = options.prefer_remote_ops && state->context->options.prefer_remote_operations
                                    && state->context->remote_operations_available;

            if (use_remote) {
                raw = detail::try_remote_capture_subtree(
                    state->context->automation.get(), state->element.get(), options, fallback_reason);
            }
            else if (!options.prefer_remote_ops) {
                fallback_reason = "remote operations disabled by snapshot_options";
            }

            if (stop.stop_requested()) {
                return ui_snapshot{};
            }

            if (!raw.has_value()) {
                raw = capture_classic_iterative(
                    state->context->automation.get(), state->element.get(), options, stop, std::move(fallback_reason));
            }

            const auto elapsed_ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_tp).count();

            auto snap_state = build_pruned_snapshot(state->context, std::move(*raw), options, elapsed_ms, root_hwnd);
            return ui_snapshot(std::move(snap_state));
        }
    } // namespace

    ui_snapshot::ui_snapshot(std::shared_ptr<detail::snapshot_state> state) noexcept : state_(std::move(state)) {
    }

    auto ui_snapshot::empty() const noexcept -> bool {
        return !state_ || state_->nodes.empty();
    }

    auto ui_snapshot::metadata() const -> const snapshot_metadata& {
        if (!state_) {
            static const snapshot_metadata k_empty_meta{};
            return k_empty_meta;
        }
        return state_->metadata;
    }

    auto ui_snapshot::nodes() const -> const std::vector<snapshot_node>& {
        if (!state_) {
            static const std::vector<snapshot_node> k_empty_nodes;
            return k_empty_nodes;
        }
        return state_->nodes;
    }

    auto ui_snapshot::root() const noexcept -> const snapshot_node* {
        if (!state_ || state_->nodes.empty()) {
            return nullptr;
        }
        return &state_->nodes.front();
    }

    auto ui_snapshot::find_node(std::uint32_t ref_id) const noexcept -> const snapshot_node* {
        if (!state_) {
            return nullptr;
        }
        const auto it = state_->ref_to_index.find(ref_id);
        if (it == state_->ref_to_index.end()) {
            return nullptr;
        }
        return &state_->nodes[it->second];
    }

    auto ui_snapshot::to_json() const -> nlohmann::json {
        const auto& meta = metadata();
        nlohmann::json nodes_arr = nlohmann::json::array();
        for (const auto& node : nodes()) {
            nodes_arr.push_back(node_to_flat_json(node));
        }

        nlohmann::json root_obj = {
            {"metadata",
             {
                 {"engine_used", to_string(meta.engine_used)},
                 {"fallback_reason", meta.fallback_reason},
                 {"truncated", meta.truncated},
                 {"raw_node_count", meta.raw_node_count},
                 {"node_count", meta.node_count},
                 {"elapsed_ms", meta.elapsed_ms},
                 {"root_hwnd", meta.root_hwnd},
             }},
            {"nodes", std::move(nodes_arr)},
        };
        return root_obj;
    }

    auto ui_snapshot::to_json_string(int indent) const -> std::string {
        return to_json().dump(indent);
    }

    auto ui_snapshot::to_compact_text() const -> std::string {
        if (empty()) {
            return {};
        }

        std::ostringstream oss;

        struct frame {
            std::uint32_t ref_id = 0;
            std::size_t depth = 0;
        };

        std::vector<frame> stack;
        stack.reserve(state_->nodes.size());
        stack.push_back(frame{.ref_id = state_->nodes.front().ref_id, .depth = 0});

        while (!stack.empty()) {
            const frame cur = stack.back();
            stack.pop_back();

            const snapshot_node* node = find_node(cur.ref_id);
            if (node == nullptr) {
                continue;
            }

            for (std::size_t d = 0; d < cur.depth; ++d) {
                oss << "  ";
            }
            oss << '[' << node->ref_id << "] " << node->control_type_name;
            if (!node->name.empty()) {
                oss << " \"" << node->name << '"';
            }
            if (!node->automation_id.empty()) {
                oss << " id=\"" << node->automation_id << '"';
            }
            if (node->value_preview.has_value() && !node->value_preview->empty()) {
                oss << " val=\"" << *node->value_preview << '"';
            }
            oss << " @(" << node->bounds.left << ',' << node->bounds.top << ',' << node->bounds.width() << 'x'
                << node->bounds.height() << ')';
            if (!node->is_enabled) {
                oss << " [disabled]";
            }
            if (node->is_focused) {
                oss << " [focused]";
            }
            if (!node->supported_patterns.empty()) {
                oss << " [";
                for (std::size_t i = 0; i < node->supported_patterns.size(); ++i) {
                    if (i > 0U) {
                        oss << ',';
                    }
                    oss << to_string(node->supported_patterns[i]);
                }
                oss << ']';
            }
            oss << '\n';

            for (auto it = node->child_ref_ids.rbegin(); it != node->child_ref_ids.rend(); ++it) {
                stack.push_back(frame{.ref_id = *it, .depth = cur.depth + 1U});
            }
        }

        return oss.str();
    }

    auto ui_snapshot::resolve(std::uint32_t ref_id) const -> ui_element {
        if (!state_ || !state_->context) {
            throw_error(errc::element_not_found, "snapshot is empty");
        }
        const snapshot_node* node = find_node(ref_id);
        if (node == nullptr) {
            throw_error(errc::element_not_found, std::format("ref_id {} does not exist in snapshot", ref_id));
        }

        if (const auto it = state_->ref_to_element.find(ref_id); it != state_->ref_to_element.end() && it->second) {
            ui_element cached(it->second);
            if (cached.is_alive()) {
                return cached;
            }
        }

        // Fallback: re-lookup via runtime_id under root_hwnd if available.
        if (!node->runtime_id.empty() && state_->metadata.root_hwnd != 0U) {
            auto found = detail::run_on_mta([&ctx = state_->context,
                                             hwnd = state_->metadata.root_hwnd,
                                             &rid = node->runtime_id]() -> std::optional<ui_element> {
                wil::com_ptr<IUIAutomationElement> root_el;
                if (FAILED(ctx->automation->ElementFromHandle(reinterpret_cast<UIA_HWND>(hwnd), root_el.put())) || !root_el) {
                    return std::nullopt;
                }

                SAFEARRAY* sa = ::SafeArrayCreateVector(VT_I4, 0, static_cast<ULONG>(rid.size()));
                if (sa == nullptr) {
                    return std::nullopt;
                }
                void* data = nullptr;
                if (SUCCEEDED(::SafeArrayAccessData(sa, &data)) && data != nullptr) {
                    std::memcpy(data, rid.data(), rid.size() * sizeof(std::int32_t));
                    ::SafeArrayUnaccessData(sa);
                }
                detail::unique_variant var;
                var.get().vt = VT_ARRAY | VT_I4;
                var.get().parray = sa;

                wil::com_ptr<IUIAutomationCondition> cond;
                if (FAILED(ctx->automation->CreatePropertyCondition(UIA_RuntimeIdPropertyId, var.get(), cond.put())) || !cond) {
                    return std::nullopt;
                }
                wil::com_ptr<IUIAutomationElement> match;
                if (FAILED(root_el->FindFirst(TreeScope_Subtree, cond.get(), match.put())) || !match) {
                    return std::nullopt;
                }
                return ui_element(std::make_shared<detail::element_state>(ctx, std::move(match)));
            });
            if (found.has_value()) {
                return std::move(*found);
            }
        }

        throw_error(errc::element_stale, std::format("element for ref_id {} is no longer available", ref_id));
    }

    auto ui_snapshot::invoke(std::uint32_t ref_id) const -> void {
        resolve(ref_id).as<invoke_pattern>().invoke();
    }

    auto ui_snapshot::set_value(std::uint32_t ref_id, std::string_view utf8) const -> void {
        resolve(ref_id).as<value_pattern>().set_value(utf8);
    }

    auto ui_snapshot::toggle(std::uint32_t ref_id) const -> void {
        resolve(ref_id).as<toggle_pattern>().toggle();
    }

    auto ui_snapshot::select(std::uint32_t ref_id) const -> void {
        resolve(ref_id).as<selection_item_pattern>().select();
    }

    auto ui_snapshot::expand(std::uint32_t ref_id) const -> void {
        resolve(ref_id).as<expand_collapse_pattern>().expand();
    }

    auto ui_snapshot::collapse(std::uint32_t ref_id) const -> void {
        resolve(ref_id).as<expand_collapse_pattern>().collapse();
    }

    auto ui_snapshot::set_focus(std::uint32_t ref_id) const -> void {
        resolve(ref_id).set_focus();
    }

    auto capture_snapshot(const ui_element& root, const snapshot_options& options) -> ui_snapshot {
        return detail::run_on_mta([&]() { return capture_in_mta(root, options, {}); });
    }

    auto async_capture_snapshot(const automation_context& context, ui_element root, snapshot_options options)
        -> execution::task<ui_snapshot> {
        return detail::async_on_mta([state = context.internal_state(), el = std::move(root), options](
                                        execution::inplace_stop_token stop) { return capture_in_mta(el, options, stop); });
    }

    auto async_capture_window_snapshot(const automation_context& context, std::uintptr_t hwnd, snapshot_options options)
        -> execution::task<ui_snapshot> {
        return detail::async_on_mta([state = context.internal_state(), hwnd, options](execution::inplace_stop_token stop) {
            return capture_in_mta(detail::element_from_hwnd(state, hwnd), options, stop);
        });
    }
} // namespace koyu
