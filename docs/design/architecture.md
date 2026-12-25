# `koyu` Architecture & v1 Implementation Specification

- **Project**: `koyu` — Modern C++23 Windows UI Automation & GUI Control Library for Computer Use Agents
- **License**: Apache-2.0
- **Target Platform**: Windows 10 (2004 / Build 19041+) & Windows 11 (x64)
- **Toolchain**: MSVC 14.51 (`cxx_std_23`), Windows SDK `10.0.26100.0`, CMake + Ninja, `vcpkg` manifest mode, Python 3.11+ & `pybind11`

---

## 1. Vision & Scope

`koyu` bridges two complementary paradigms of Windows GUI automation for AI Computer Use agents:

1. **High-Throughput UIA Remote Operations** (inspired by `microsoft/Microsoft-UI-UIAutomation`): executing compact bytecode programs directly inside target UIA provider processes via Windows SDK's native `Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation` to eliminate cross-process COM round-trip bottlenecks during deep tree snapshots and batch property queries.
2. **Ergonomic Full-Stack Desktop Control** (inspired by `yinkaisheng/Python-UIAutomation-for-Windows`): rich live UIA element traversal, locator queries & waiting, complete UIA Control Patterns, `SendInput`-based mouse/keyboard synthesis, window/monitor/DPI management, and clipboard access.

### v1 Core Scope (In-Scope)

- **Hybrid Dual-Engine UIA Core**: Classic COM UIA (`IUIAutomation6` + `IUIAutomationCacheRequest`) as the universal full-featured foundation, transparently accelerated by a native `CoreAutomationRemoteOperation` bytecode engine for tree snapshots and batch queries with automatic fallback.
- **Dual-Track Element Addressing**:
  - **Agent Snapshot Track**: Immutable `ui_snapshot` with numeric `ref_id`, configurable pruning/compression, LLM-ready JSON & compact text export, and `ref_id -> ui_element` action resolution (with `runtime_id` re-lookup fallback).
  - **Live Handle Track**: `ui_element`, fluent `element_locator`, `find` / `try_find` / `find_all` / `wait_for`, and iterative tree navigation.
- **Complete UIA Control Patterns**: Invoke, Value, Toggle, Selection/SelectionItem, Scroll/ScrollItem, ExpandCollapse, Window, Text/TextRange, RangeValue, Grid/GridItem, Table/TableItem, Transform.
- **Modern C++23 Async & Coroutines**: Sender/receiver (P2300) execution on the `beman::execution` parallel scheduler in the COM MTA, with `inplace_stop_token` cancellation, UIA timeout guards, and native C++20 coroutine support (`koyu::execution::task<T>`).
- **Native Input Simulation**: `SendInput` mouse & keyboard (virtual desktop physical coordinates, multi-monitor negative coordinates, Unicode UTF-8/UTF-16 surrogate pairs, hotkey chords) + smart element-targeted actions (`auto_focus`, `auto_scroll`).
- **Window, Monitor & Clipboard Control**: Top-level window enumeration/activation/state/bounds, multi-monitor physical/work-area/DPI queries, Per-Monitor V2 DPI initialization, and UTF-8 clipboard read/write.
- **Python Dual-Layer Binding**: Native `koyu._core` (`.pyd` via `pybind11`) + PEP 8 `koyu` wrapper + complete `.pyi` type stubs, automatic GIL release, sync + `asyncio` Sender bridge with cancellation, `pyproject.toml` (`scikit-build-core`).

### v1 Explicit Non-Goals (Deferred to v2+)

- Screen / window / element visual screenshot capture and image codecs (WGC / DXGI / PNG / JPEG).
- COM UIA event sink subscriptions (`AddAutomationEventHandler` / `AddStructureChangedEventHandler`).
- Publicly exposed user-authored Remote Operation Builder DSL (internal bytecode builder is cleanly modularized in v1 to enable public exposure in v2).

---

## 2. Layered System Architecture

```mermaid
flowchart TD
    subgraph PY["Layer 6: Python Package (koyu)"]
        PY_API["koyu PEP 8 Facade + .pyi Stubs"]
        PY_ASYNC["asyncio Sender Bridge (call_soon_threadsafe + std::stop_source)"]
        PY_CORE["koyu._core (pybind11, GIL release)"]
        PY_API --> PY_ASYNC
        PY_API --> PY_CORE
        PY_ASYNC --> PY_CORE
    end

    subgraph AGENT["Layer 4 & 5: Agent Model & Desktop Control"]
        SNAP["ui_snapshot & snapshot_session (ref_id, pruning, JSON)"]
        LIVE["ui_element & element_locator (find / wait_for)"]
        PAT["UIA Control Patterns (Invoke, Value, Text, Scroll, ...)"]
        INPUT["input::mouse & input::keyboard (SendInput + DPI)"]
        DESK["window_manager, monitor_manager, clipboard"]
    end

    subgraph ENGINE["Layer 2: Hybrid UIA Engine"]
        DISPATCH["hybrid_uia_dispatcher (probe + auto-fallback)"]
        REMOTE["remote_ops_engine (CoreAutomationRemoteOperation bytecode VM)"]
        CLASSIC["classic_uia_engine (IUIAutomation6 + CacheRequest + iterative walker)"]
        DISPATCH --> REMOTE
        DISPATCH --> CLASSIC
        REMOTE -. fallback .-> CLASSIC
    end

    subgraph EXEC["Layer 1: COM MTA & beman.execution"]
        CTX["automation_context (MTA usage cookie + run_on_mta)"]
        SCHED["parallel_scheduler (koyu::execution + task<T> + inplace_stop_token)"]
        CTX --> SCHED
    end

    subgraph FOUND["Layer 0: Foundation"]
        ERR["error / std::system_error + error_category"]
        UTF8["UTF-8 <-> UTF-16/BSTR/HSTRING"]
        GEOM["geometry (physical rect/point) + Per-Monitor V2 DPI"]
        WIL["WIL COM/Win32 RAII"]
    end

    PY_CORE --> AGENT
    AGENT --> ENGINE
    AGENT --> EXEC
    ENGINE --> EXEC
    ENGINE --> FOUND
    EXEC --> FOUND
```

---

## 3. Detailed Subsystem Designs

### 3.1 Naming, Style & String Encoding

- C++ adheres strictly to [`.clang-format`](../../.clang-format) and [`.clang-tidy`](../../.clang-tidy):
  - `lower_case` for namespaces (`koyu`), classes, structs, functions, methods, variables, parameters; `lower_case_` for private members; `CamelCase` for template parameters; `UPPER_CASE` for macros.
  - Zero recursion (`misc-no-recursion`): all traversals, filters, and serializers are strictly iterative.
- **UTF-8 Everywhere**: Public C++ APIs accept `std::string_view` and return `std::string` encoded in UTF-8 (`/utf-8` enabled globally). Conversion to UTF-16 (`std::wstring`, `BSTR`, `HSTRING`) happens strictly inside `include/koyu/detail/utf8.hpp` (`#include <koyu/detail/utf8.hpp>`).

### 3.2 Error Handling (`std::system_error` + `std::errc` + `koyu::errc`)

All public C++ errors use standard `std::error_code` / `std::error_condition` and throw standard **`std::system_error`** directly (no custom C++ exception subclasses):

- **Reuse `std::errc`** for standard OS/general error conditions: `std::errc::timed_out`, `std::errc::permission_denied`, `std::errc::invalid_argument`, `std::errc::operation_not_supported`, `std::errc::operation_canceled` (for external OS errors only).
- **`koyu::errc`** (`enum class errc : int`, registered via `std::is_error_condition_enum<koyu::errc>`) is reserved strictly for domain-specific UIA/desktop conditions:
  - `ok = 0`
  - `element_not_found`, `element_stale`, `pattern_not_supported`, `property_not_supported`
  - `remote_operation_unsupported`, `remote_operation_failed`
  - `input_blocked`, `window_error`, `clipboard_error`
  - `com_error`, `win32_error`
- **Custom `std::error_category` singletons** (so `std::error_code` retains exact native `HRESULT`/`DWORD` codes while `e.code() == std::errc::...` / `e.code() == koyu::errc::...` matches semantically across all categories):
  - `koyu::koyu_category()` — semantic `koyu::errc` error conditions & fallback `std::error_code` when no native Win32/COM code exists; `equivalent()` also matches `pattern_not_supported`/`property_not_supported`/`remote_operation_unsupported` against `std::errc::operation_not_supported`.
  - `koyu::hresult_category()` — wraps raw COM `HRESULT` values with `FormatMessageW` UTF-8 descriptions and `default_error_condition` / `equivalent` mapping (e.g., `UIA_E_ELEMENTNOTAVAILABLE` → `koyu::errc::element_stale`, `E_ACCESSDENIED` → `std::errc::permission_denied`, `UIA_E_TIMEOUT` → `std::errc::timed_out`, `E_INVALIDARG` → `std::errc::invalid_argument`, `UIA_E_NOTSUPPORTED` → `koyu::errc::pattern_not_supported` / `std::errc::operation_not_supported`).
  - `koyu::win32_category()` — wraps raw Win32 `DWORD` errors (`GetLastError()`) and maps them to equivalent conditions (e.g., `ERROR_ACCESS_DENIED` → `std::errc::permission_denied`, `ERROR_TIMEOUT` → `std::errc::timed_out`, `ERROR_INVALID_PARAMETER` → `std::errc::invalid_argument`, `ERROR_CANCELLED` → `std::errc::operation_canceled`).
- **First-Class Cancellation (`std::execution`)**: Cooperative `stop_token` cancellation is NEVER treated as an error or exception in C++; senders complete on the `set_stopped()` channel. Only at the Python `asyncio` boundary does `set_stopped()` translate into `future.cancel()` (`asyncio.CancelledError`).
- **Python Exception Mapping**: `KoyuError(OSError)` with `error_code` and `category` attributes, plus semantic Python subclasses (`ElementNotFoundError`, `ElementStaleError`, `PatternNotSupportedError`, `TimeoutError`, `AccessDeniedError`) dispatched from `std::system_error::code()`.

### 3.3 COM MTA Threading & `beman.execution` + Coroutines

Microsoft recommends running UIA clients on **MTA** (`COINIT_MULTITHREADED`) threads to avoid cross-process deadlocks with STA message pumps. `koyu` refers to `beman::execution` as `koyu::execution` and owns no threads or pools.

- **Execution Resources**:
  - Work runs on `koyu::execution::get_parallel_scheduler()`, whose default backend on Windows is the Win32 process thread pool; `automation_context::scheduler()` returns `koyu::execution::parallel_scheduler`.
  - `automation_context` state holds a `CoIncrementMTAUsage` cookie that keeps the process MTA alive, so pool threads that never call `CoInitialize` are implicitly in the MTA (no per-thread `CoInitializeEx` / `RoInitialize`).
  - The state creates/shares an `IUIAutomation6` instance (`CLSID_CUIAutomation8`) configured with `put_ConnectionTimeout` and `put_TransactionTimeout` (defaults: 2000 ms / 5000 ms, configurable via `context_options`).
  - `IUIAutomation` is free-threaded, and independent operations may run concurrently.
- **C++20 Coroutines (`koyu::execution::task<T>`)**:
  - `koyu` uses the standard `task` with its scheduler affinity: after every `co_await` the coroutine is back on the scheduler it was started on, so a coroutine started on a UI thread stays there. So `co_await schedule(sched)` never moves the coroutine to `sched`; work that must run there is part of the sender (`schedule(sched) | then(work)`).
  - The start scheduler comes from `get_start_scheduler` of the receiver's environment, which `sync_wait` and an awaiting `task` provide. For `spawn` it is added with `write_env`. It must be infallible, so `parallel_scheduler`, whose `schedule` can fail, does not qualify. The Python bridge uses `inline_scheduler`: results are posted to the `asyncio` loop anyway, so its operations have no thread to return to.
  - Async methods (`ui_element::async_find` / `async_try_find` / `async_find_all` / `async_wait_for`, `async_capture_snapshot`, `async_capture_window_snapshot`, `automation_context::async_run`) return a lazy `koyu::execution::task<T>`, `co_await`-able or composable via `koyu::execution::then` / `when_all` / `sync_wait`.
  - Cancellation uses the `koyu::execution::inplace_stop_token` from the receiver environment and completes with `set_stopped()`; multi-step work such as iterative snapshot traversal polls `stop_requested()` between steps.
  - `async_wait_for` takes no timeout: it polls until the element appears or stop is requested. Between polls it awaits `koyu::resume_after(delay)` (a Win32 thread-pool timer), which blocks no pool thread and is cut short by a stop request.
  - `koyu::when_any(senders...)` races senders: it completes like the first of them to complete (value, error, or `set_stopped()`), requests stop on the others and waits for them. If the senders have different value types, `into_variant` combines them into one. A stop request from the caller is passed on to all of them.
  - `koyu::with_timeout(sender, timeout)` is `when_any(sender, resume_after(timeout) | let_value(just_error(timed_out)))`. A timeout is an error rather than `set_stopped()`: the caller still wants the result and can handle its absence, whereas `set_stopped()` answers a caller that no longer wants it. If the timer wins, a result the sender still produces while stopping is dropped.
- **Sync APIs**:
  - Sync methods (`snapshot`, `find`, `click`, etc.) go through `detail::run_on_mta(fn)`: if the calling thread is already in the MTA (explicit or implicit, checked with `CoGetApartmentType`) `fn` runs inline; otherwise (STA) it runs as `sync_wait(schedule(parallel_scheduler) | then(fn))`, making calls from STA GUI threads safe.
  - `wait_for` keeps its timeout parameter and is `sync_wait(with_timeout(async_wait_for(...), timeout))`; a timeout of zero looks the element up exactly once. Python `wait_for_async(timeout_ms=...)` behaves the same.

### 3.4 Hybrid UIA Engine & Native Remote Operations Bytecode VM

```mermaid
sequenceDiagram
    participant Caller
    participant Dispatcher as hybrid_uia_dispatcher
    participant Remote as remote_ops_engine
    participant Classic as classic_uia_engine

    Caller->>Dispatcher: capture_snapshot(root, options)
    alt options.prefer_remote_ops && root supports IAutomationElement
        Dispatcher->>Remote: try_capture(root, options)
        Remote->>Remote: Activate CoreAutomationRemoteOperation
        Remote->>Remote: Probe IsOpcodeSupported(...)
        Remote->>Remote: Build bytecode (iterative stack walk + prop fetch)
        Remote->>Remote: Execute(bytecode) inside target provider process
        alt Status == Success
            Remote-->>Dispatcher: raw_nodes (engine = remote_ops)
        else Unsupported / Cross-process / LimitExceeded / Error
            Remote-->>Dispatcher: fallback_reason
            Dispatcher->>Classic: capture_with_cache_request(root, options)
            Classic-->>Dispatcher: raw_nodes (engine = classic_uia)
        end
    else Classic path
        Dispatcher->>Classic: capture_with_cache_request(root, options)
        Classic-->>Dispatcher: raw_nodes (engine = classic_uia)
    end
    Dispatcher-->>Caller: pruned ui_snapshot
```

#### Native Remote Operations Implementation Details (Zero External WinRT DLLs)
- Uses Windows SDK `10.0.26100.0` raw WinRT ABI headers (`<windows.ui.uiautomation.core.h>`, `<windows.ui.uiautomation.h>`, `<roapi.h>`) with `wil::com_ptr` — avoiding heavy C++/WinRT projection headers and completely avoiding external `Microsoft.UI.UIAutomation.dll` / SxS manifest deployment issues in Python `.pyd` extensions.
- **Activation & Interop**:
  - Activate `Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation` via `RoActivateInstance` (probed once and cached per context; cleanly marks Remote Ops unavailable on older Windows builds).
  - Obtain `Windows::UI::UIAutomation::IAutomationElement` directly from `IUIAutomationElement::QueryInterface`.
- **Internal Bytecode Builder (`koyu::detail::remote_bytecode_builder`)**:
  - Modularized emitter supporting operand register allocation (`AutomationRemoteOperationOperandId`), version header, little-endian opcode + operand serialization, opcode availability probing (`IsOpcodeSupported`), and built-in bytecode programs:
    1. **Batch Property Fetch**: fetch Name, AutomationId, ClassName, ControlType, LocalizedControlType, BoundingRectangle, IsEnabled, IsOffscreen, HasKeyboardFocus, IsKeyboardFocusable, RuntimeId, Value, ToggleState, and supported Pattern availability in a single remote round-trip.
    2. **Bounded Subtree Traversal**: iterative remote loop walking children up to `max_depth` / `max_nodes` with instruction budget guard so complex trees never hit `InstructionLimitExceeded`.
  - Clean fallback triggers:
    - Target root spans multiple processes (e.g., desktop root or embedded out-of-process HWND such as browser/WebView2 host frames): Remote Ops runs per-process subtree or falls back smoothly to Classic COM UIA `CacheRequest` at process boundaries!
    - Provider returns `MalformedBytecode`, `InstructionLimitExceeded`, `UnhandledException`, `ExecutionFailure`, or missing required opcodes → automatic fallback to Classic `IUIAutomationCacheRequest`, recording `snapshot_metadata::engine_used` and optional `fallback_reason`.
- **Classic COM UIA Backend (`classic_uia_engine`)**:
  - Uses `IUIAutomationCacheRequest` pre-populating all required properties and common patterns (`TreeScope_Element` / `TreeScope_Children`) combined with iterative DFS/BFS via `ControlViewWalker` / `RawViewWalker` (respecting `max_depth`, `max_nodes`, `timeout`, and `inplace_stop_token`).

### 3.5 Dual-Track Element & Agent Snapshot Model

- **`snapshot_options`**:
  - `std::size_t max_depth = 16`
  - `std::size_t max_nodes = 1000`
  - `bool include_offscreen = false`
  - `bool include_invisible = false`
  - `bool interactive_only = false`
  - `bool prune_empty_containers = true` (collapses nameless non-interactive `Pane`/`Group`/`Custom` wrappers while preserving child hierarchy)
  - `bool prefer_remote_ops = true`
  - `bool include_value_preview = true` (capped length for LLM token hygiene)
  - `std::chrono::milliseconds timeout{5000}`
- **`snapshot_node`**:
  - `std::uint32_t ref_id` (1-based compact integer for LLM referencing, e.g. `[42] Button "Submit"`)
  - `std::uint32_t parent_ref_id` (`0` for root)
  - `std::vector<std::uint32_t> child_ref_ids`
  - `control_type type`, `std::string control_type_name`, `std::string name`, `std::string automation_id`, `std::string class_name`
  - `std::optional<std::string> value_preview`
  - `rect bounds` (physical virtual-screen pixels)
  - State flags: `is_enabled`, `is_offscreen`, `is_focused`, `is_keyboard_focusable`, `is_interactive`
  - `std::vector<pattern_id> supported_patterns`
  - `std::vector<std::int32_t> runtime_id`
- **`ui_snapshot`**:
  - Immutable flat node arena (`std::vector<snapshot_node>`) + metadata (`captured_at`, `engine_used`, `truncated`, `node_count`, `elapsed_ms`, `root_hwnd`).
  - `to_json()` (`nlohmann::json`) & `to_json_string(int indent = -1)`.
  - `to_compact_text()` — token-efficient indented accessibility tree for LLM prompts (e.g., `[12] Button "Save" id="btn_save" @(640,420,88x32) [invoke]`).
  - `resolve(std::uint32_t ref_id)` → returns live `ui_element`: checks cached `IUIAutomationElement` liveness first; if stale/uncached, attempts re-location under `root_hwnd` via `runtime_id`, throwing `std::system_error` (`koyu::errc::element_stale` / `koyu::errc::element_not_found`) if gone.
  - Direct convenience actions on snapshot: `click(ref_id, ...)`, `invoke(ref_id)`, `set_value(ref_id, text)`, `type_text(ref_id, text)`, etc.
- **Live `ui_element` & `element_locator`**:
  - Fluent locator criteria: `name`, `name_contains`, `automation_id`, `class_name`, `control_type`, `process_id`, `index`, `max_depth`, `include_offscreen`.
  - `find(locator)`, `try_find(locator)`, `find_all(locator)`, `wait_for(locator, timeout, poll_interval)` + `async_*` Sender equivalents.
  - Navigation: `parent()`, `children()`, `first_child()`, `next_sibling()`, `previous_sibling()`.

### 3.6 Full UIA Control Patterns

All pattern wrappers are lightweight handles created on demand via `el.as<Pattern>()` (throws `std::system_error` with `koyu::errc::pattern_not_supported`) or `el.try_as<Pattern>()` (returns `std::optional<Pattern>`):

| C++ Class (`koyu::`) | UIA Interface | Key Operations |
|---|---|---|
| `invoke_pattern` | `IUIAutomationInvokePattern` | `invoke()` |
| `value_pattern` | `IUIAutomationValuePattern` | `value()`, `set_value(utf8)`, `is_read_only()` |
| `toggle_pattern` | `IUIAutomationTogglePattern` | `toggle()`, `state()` (`off`/`on`/`indeterminate`) |
| `selection_pattern` | `IUIAutomationSelectionPattern` | `selection()`, `can_select_multiple()`, `is_selection_required()` |
| `selection_item_pattern` | `IUIAutomationSelectionItemPattern` | `select()`, `add_to_selection()`, `remove_from_selection()`, `is_selected()`, `container()` |
| `scroll_pattern` | `IUIAutomationScrollPattern` | `scroll(h, v)`, `set_scroll_percent(h, v)`, `horizontal_percent()`, `vertical_percent()`, `horizontally_scrollable()`, `vertically_scrollable()` |
| `scroll_item_pattern` | `IUIAutomationScrollItemPattern` | `scroll_into_view()` |
| `expand_collapse_pattern` | `IUIAutomationExpandCollapsePattern` | `expand()`, `collapse()`, `state()` |
| `window_pattern` | `IUIAutomationWindowPattern` | `close()`, `set_visual_state(...)`, `visual_state()`, `interaction_state()`, `wait_for_input_idle(ms)`, `can_maximize()`, `can_minimize()`, `is_modal()`, `is_topmost()` |
| `text_pattern` / `text_range` | `IUIAutomationTextPattern` / `TextRange` | `document_range()`, `selection()`, `visible_ranges()`, `get_text(max_len)`, `select()`, `scroll_into_view()` |
| `range_value_pattern` | `IUIAutomationRangeValuePattern` | `value()`, `set_value(double)`, `minimum()`, `maximum()`, `small_change()`, `large_change()`, `is_read_only()` |
| `grid_pattern` / `grid_item_pattern` | `IUIAutomationGridPattern` / `GridItem` | `row_count()`, `column_count()`, `get_item(r, c)`, `row()`, `column()`, `row_span()`, `column_span()` |
| `table_pattern` / `table_item_pattern` | `IUIAutomationTablePattern` / `TableItem` | `row_headers()`, `column_headers()`, `row_or_column_major()` |
| `transform_pattern` | `IUIAutomationTransformPattern` | `move(x, y)`, `resize(w, h)`, `rotate(deg)`, `can_move()`, `can_resize()`, `can_rotate()` |

### 3.7 DPI Awareness, Coordinates, Input Simulation & Desktop Utilities

- **Canonical Geometry (`koyu::point`, `koyu::size`, `koyu::rect`)**:
  - `int32_t` physical virtual-screen pixels (supports negative coordinates for left/top secondary monitors).
  - Context init calls `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` when `context_options::enable_per_monitor_v2_dpi == true` (ignoring `ERROR_ACCESS_DENIED`).
  - Conversion helpers: `physical_to_logical(rect, dpi)`, `logical_to_physical(rect, dpi)`, `to_window_relative(point, window_rect)`, `to_normalized(point, bounds)`.
- **`input` (SendInput)**:
  - Mouse: `move_to(pt)`, `move_relative(dx, dy)`, `click(pt, button)`, `double_click(pt)`, `mouse_down(button)`, `mouse_up(button)`, `drag(from, to, duration)`, `scroll(delta_y, delta_x)`.
  - Accurate virtual-desktop absolute mapping using `SM_XVIRTUALSCREEN`, `SM_YVIRTUALSCREEN`, `SM_CXVIRTUALSCREEN`, `SM_CYVIRTUALSCREEN` with `MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK | MOUSEEVENTF_MOVE`.
  - Keyboard: `type_text(utf8)` converting UTF-8 → UTF-16 code units and injecting `KEYEVENTF_UNICODE` down/up pairs (including supplementary-plane surrogate pairs / emoji); `key_down(vk)`, `key_up(vk)`, `press_key(vk)`, `hotkey("ctrl+shift+s")` with case-insensitive key parser.
  - Element smart actions (`action_options`): `auto_focus = true`, `auto_scroll = true`, `use_clickable_point = true` (falls back to `bounds.center()`).
- **`window_manager`**: enumerate top-level windows (filter visible/titled/process), `foreground_window()`, `from_hwnd()`, `activate()`, `minimize()`, `maximize()`, `restore()`, `close()`, `move_resize(rect)`, `title()`, `class_name()`, `process_id()`, `executable_path()`, `is_elevated()` (useful to diagnose UIPI `access_denied`).
- **`monitor_manager`**: enumerate monitors via `EnumDisplayMonitors` + `GetDpiForMonitor` (`physical_bounds`, `work_area`, `dpi_x`, `dpi_y`, `scale_factor`, `is_primary`, `device_name`), `primary_monitor()`, `monitor_from_point(pt)`, `virtual_screen_bounds()`.
- **`clipboard`**: RAII lock with retry backoff (handles transient clipboard lock by other apps), `get_text()`, `set_text(utf8)`, `clear()`, `has_text()`.

### 3.8 Python Bindings (`pybind11`), `asyncio` Bridge & Packaging

- **Dual-Layer Structure**:
  - `bindings/python/` compiles into `koyu._core.<cp313-win_amd64>.pyd` statically linking `koyu_core`.
  - `python/koyu/` provides PEP 8 facade, `asyncio` helpers, and complete `_core.pyi` / `__init__.pyi` stubs.
- **GIL & `asyncio` Sender Bridge**:
  - Sync methods wrap native calls in `py::gil_scoped_release`.
  - Async methods bridge the C++ Sender to an `asyncio.Future` (`bindings/python/async_bridge.hpp`):
    1. Python side creates `fut = asyncio.get_running_loop().create_future()`.
    2. C++ pipes the Sender through `then` / `upon_error` / `upon_stopped`, starts it with `koyu::execution::spawn` into the `simple_counting_scope` of the module's `async_operations` with the token of a `std::stop_source`, and returns that source as the cancellation handle.
    3. Python registers `fut.add_done_callback(...)`: if `fut.cancelled()`, calls `std::stop_source::request_stop()`.
    4. When the Sender completes (`set_value` / `set_error` / `set_stopped`), the continuation acquires GIL briefly only to schedule `loop.call_soon_threadsafe(...)` resolving `fut` with the converted result or typed `KoyuError` subclass (or `asyncio.CancelledError`).
    5. An `atexit` hook requests stop and joins the scope; launching after that raises `KoyuError`.
- **Build & Distribution**:
  - `pyproject.toml` with `scikit-build-core` (`requires-python = ">=3.11"`) supporting `pip install -e .` and wheel builds, plus direct CMake preset build for C++ development.

---

## 4. Directory Layout & Build System

```text
koyu/
├── AGENTS.md
├── LICENSE                          # Apache-2.0
├── README.md
├── CMakeLists.txt
├── CMakePresets.json                # Ninja + MSVC 14.51 + vcpkg + compile_commands.json
├── vcpkg.json                       # beman-execution, wil, nlohmann-json, pybind11, catch2
├── vcpkg-configuration.json         # Beman vcpkg git registry + default vcpkg baseline
├── pyproject.toml                   # scikit-build-core
├── cmake/
│   ├── CompilerWarnings.cmake
│   └── ClangTools.cmake             # koyu_format / koyu_tidy targets
├── docs/design/architecture.md
├── include/koyu/
│   ├── koyu.hpp                     # Umbrella header
│   ├── error.hpp                    # errc, categories, std::system_error hierarchy
│   ├── geometry.hpp                 # point, size, rect, DPI conversion helpers
│   ├── execution.hpp                # execution alias, resume_after, with_timeout
│   ├── when_any.hpp                 # when_any sender algorithm
│   ├── context.hpp                  # automation_context, context_options
│   ├── types.hpp                    # control_type, pattern_id, enums
│   ├── element.hpp                  # ui_element, element_locator, action_options
│   ├── patterns.hpp                 # All v1 UIA Control Pattern wrappers
│   ├── snapshot.hpp                 # snapshot_options, snapshot_node, ui_snapshot
│   ├── input.hpp                    # mouse & keyboard SendInput APIs
│   ├── window.hpp                   # window_info, window_manager
│   ├── monitor.hpp                  # monitor_info, monitor_manager
│   ├── clipboard.hpp                # clipboard APIs
│   └── detail/
│       ├── utf8.hpp                 # UTF-8 <-> UTF-16/BSTR/HSTRING
│       ├── com_helpers.hpp          # HRESULT checks, VARIANT/SAFEARRAY helpers
│       ├── remote_bytecode.hpp      # CoreAutomationRemoteOperation bytecode builder/VM
│       ├── remote_ops_engine.hpp    # Remote Ops tree/batch capture + probe
│       └── classic_uia_engine.hpp   # CacheRequest + iterative walker fallback
├── src/
│   ├── error.cpp
│   ├── geometry.cpp
│   ├── execution.cpp
│   ├── context.cpp
│   ├── element.cpp
│   ├── patterns.cpp
│   ├── snapshot.cpp
│   ├── remote_bytecode.cpp
│   ├── remote_ops_engine.cpp
│   ├── classic_uia_engine.cpp
│   ├── input.cpp
│   ├── window.cpp
│   ├── monitor.cpp
│   └── clipboard.cpp
├── bindings/python/
│   ├── module.cpp                   # pybind11 entry & exception translation
│   ├── async_bridge.hpp             # beman::execution Sender -> asyncio.Future bridge
│   ├── async_bridge.cpp
│   ├── bind_types.cpp
│   ├── bind_context.cpp
│   ├── bind_element.cpp
│   ├── bind_patterns.cpp
│   ├── bind_snapshot.cpp
│   └── bind_desktop.cpp             # input, window, monitor, clipboard
├── python/koyu/
│   ├── __init__.py
│   ├── _async.py
│   ├── _core.pyi
│   └── py.typed
└── tests/
    ├── cpp/
    │   ├── test_error.cpp
    │   ├── test_utf8_geometry.cpp
    │   ├── test_execution.cpp       # parallel scheduler, inplace_stop_token, scheduler affinity
    │   ├── test_remote_bytecode.cpp # opcode serialization & fallback logic
    │   ├── test_desktop.cpp         # monitor, clipboard, window
    │   ├── win32_test_app.hpp       # Lightweight self-hosted Win32 GUI fixture
    │   └── test_uia_integration.cpp # Live UIA, patterns, snapshot, remote-ops, input
    └── python/
        ├── conftest.py
        ├── test_snapshot_and_patterns.py
        └── test_asyncio_and_desktop.py
```

---

## 5. Phased Implementation Plan & Commit Roadmap

Every phase ends with a clean build (MSVC 14.51, C++23), zero `clang-tidy` warnings, `clang-format` compliance, passing tests, and an atomic Conventional Commit.

| Phase | Milestone | Key Deliverables | Verification Gate |
|---|---|---|---|
| **Phase 0** | Scaffolding & Toolchain | `LICENSE` (Apache-2.0), `vcpkg.json`, `vcpkg-configuration.json` (Beman registry), `CMakeLists.txt`, `CMakePresets.json`, `cmake/ClangTools.cmake`, commit `AGENTS.md` + `docs/design/architecture.md` | `cmake --preset msvc-debug` resolves all vcpkg deps (`beman-execution`, `wil`, `nlohmann-json`, `pybind11`, `catch2`) and compiles empty `koyu_core` + `compile_commands.json` |
| **Phase 1** | Foundation Layer | `error` (`std::system_error` + categories), `detail/utf8`, `geometry` + Per-Monitor V2 DPI helpers, `monitor_manager`, `clipboard` | Catch2 unit tests (`test_error`, `test_utf8_geometry`, `test_desktop`) + `clang-tidy` clean |
| **Phase 2** | MTA & `beman.execution` | `run_on_mta`, parallel scheduler, `inplace_stop_token` cancellation, `koyu::execution::task<T>` integration, `automation_context` skeleton | Catch2 async/coroutine tests (STA-caller safety, cancellation, `co_await`, timeout) + `clang-tidy` clean |
| **Phase 3** | Classic COM UIA Core | `ui_element`, `element_locator`, iterative `CacheRequest` tree walker, `find`/`try_find`/`find_all`/`wait_for` + `async_*` Senders | Win32 self-hosted GUI fixture + Catch2 live UIA search/navigation tests |
| **Phase 4** | Control Patterns | All v1 Control Pattern wrappers (`invoke`, `value`, `toggle`, `selection`, `scroll`, `expand_collapse`, `window`, `text`, `range_value`, `grid`, `table`, `transform`) | Catch2 integration tests against Win32 controls (Button, Edit, CheckBox, ComboBox, ListBox, TrackBar, ScrollBar) |
| **Phase 5** | Remote Operations & Agent Snapshot | Native `CoreAutomationRemoteOperation` bytecode builder/executor, opcode probe, hybrid auto-fallback, `ui_snapshot`, iterative pruning, JSON/compact-text export, `ref_id` resolution | Unit tests for bytecode encoding + fallback simulation + live snapshot & `ref_id` round-trip tests verifying both Remote Ops and fallback paths |
| **Phase 6** | Input & Window Manager | `SendInput` mouse/keyboard (virtual desktop scaling, Unicode, hotkey chords), `window_manager`, smart element actions (`auto_focus`, `auto_scroll`) | Catch2 integration tests on Win32 fixture (focus, click, type Unicode, hotkey, window move/resize/state) |
| **Phase 7** | Python Bindings & `asyncio` Bridge | `koyu._core` (`pybind11` + GIL release + `asyncio.Future` Sender bridge), `python/koyu` PEP 8 facade, `.pyi` stubs, `pyproject.toml` (`scikit-build-core`) | `pytest` E2E suite (sync + `asyncio` + cancellation + exception hierarchy + JSON snapshot) + `mypy`/stub check |
| **Phase 8** | Final Audit & Docs | Full `clang-format` & `clang-tidy` audit across all headers/sources, `README.md` with C++23 & Python examples, full test suite green | All C++ Catch2 + Python `pytest` + `clang-format --dry-run --Werror` + `clang-tidy` zero errors |
