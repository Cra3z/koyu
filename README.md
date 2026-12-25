# koyu

Modern **C++23** Windows UI Automation (UIA) and desktop GUI control library designed for **Computer Use AI agents**, with native **Python 3.11+** bindings via `pybind11`.

Licensed under the [Apache License 2.0](LICENSE).

---

## Highlights

- **Hybrid UIA Engine**:
  - **Classic COM UIA Base**: `IUIAutomation` / `IUIAutomation6` + `IUIAutomationCacheRequest` + iterative (non-recursive) tree walking.
  - **Native Remote Operations Accelerator**: Self-contained bytecode builder and executor targeting the Windows SDK native `Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation` WinRT ABI (zero external WinRT runtime DLLs) for batched cross-process property extraction.
  - **Transparent Fallback**: Any unsupported opcode, missing WinRT interop, cross-process boundary, or remote execution error silently falls back to Classic COM UIA `CacheRequest`.
- **Dual-Track Element Model for AI Agents**:
  - **Immutable `ui_snapshot`**: Captures a pruned accessibility tree with stable numeric `ref_id`s, exports compact LLM-friendly text and structured JSON, and resolves `ref_id`s back to live controls (with `runtime_id` re-lookup fallback) for direct actions (`invoke`, `set_value`, `toggle`, `select`, `expand`, `collapse`, `click`, `type_text`).
  - **Live `ui_element` & Full Control Patterns**: Fluent `element_locator` (`find`, `try_find`, `find_all`, `wait_for`) and all 16 major UIA Control Patterns (`invoke`, `value`, `toggle`, `selection`, `selection_item`, `scroll`, `scroll_item`, `expand_collapse`, `window`, `text`, `range_value`, `grid`, `grid_item`, `table`, `table_item`, `transform`).
- **Modern C++23 Concurrency (`beman.execution`)**:
  - Work runs on the `beman::execution` parallel scheduler (the Win32 process thread pool on Windows) in the COM MTA, with cooperative `inplace_stop_token` cancellation and UIA connection/transaction timeout guards; `koyu` owns no threads.
  - Async APIs return lazy `koyu::execution::task<T>` Senders usable with `co_await`; they have scheduler affinity, so a coroutine continues on the scheduler it was started on (e.g. a UI thread); sync APIs run inline on MTA threads and hop to the parallel scheduler from STA threads, so STA/UI callers cannot deadlock.
- **Desktop Input, Windows, Multi-Monitor DPI & Clipboard**:
  - `SendInput` mouse & keyboard synthesis using **virtual desktop physical pixels** (`int32_t`, supporting negative multi-monitor coordinates), full Unicode UTF-8 / UTF-16 surrogate pair typing, and chorded hotkeys (`"ctrl+shift+s"`).
  - Top-level window enumeration & management, per-monitor DPI queries (enabling Per-Monitor V2 DPI awareness by default), and UTF-8 clipboard utilities.
- **Ergonomic Python 3.11+ Bindings**:
  - Native `koyu._core` extension + PEP 8 `koyu` wrapper + complete `.pyi` type stubs (`py.typed`).
  - Every blocking C++ operation releases the Python GIL.
  - Native `asyncio` bridge connecting C++ Senders to `asyncio.Future` with automatic `Task.cancel()` propagation to a C++ `std::stop_source`.

---

## Requirements

- **OS**: Windows 10 (2004 / Build 19041+) or Windows 11, x64
- **Compiler**: MSVC 14.51+ (C++23)
- **Windows SDK**: `10.0.26100.0` (or compatible SDK with `UIAutomation.h` and `windows.ui.uiautomation.core.h`)
- **Build Tools**: CMake 3.26+, Ninja, `vcpkg` (`VCPKG_ROOT` set in environment)
- **Python (optional, for bindings)**: Python 3.11+

---

## Building from Source

Dependencies (`beman-execution`, `wil`, `nlohmann-json`, `pybind11`, `catch2`) are managed automatically in `vcpkg` manifest mode via [`vcpkg.json`](vcpkg.json) and [`vcpkg-configuration.json`](vcpkg-configuration.json).

Open a Visual Studio x64 Native Tools command prompt (or load `vcvars64.bat`) and run:

```powershell
# Configure and build (Debug or Release)
cmake --preset msvc-debug
cmake --build --preset msvc-debug

# Release build
cmake --preset msvc-release
cmake --build --preset msvc-release
```

### Running Tests & Static Analysis

```powershell
# Run Catch2 C++ unit and live Win32 GUI integration tests
ctest --preset msvc-debug --output-on-failure

# Run Python end-to-end and asyncio tests
$env:PYTHONPATH = "$PWD\build\msvc-debug\python"
python -m unittest discover -v -s tests/python
# (or: pytest tests/python)

# Format check (clang-format)
cmake --build --preset msvc-debug --target koyu_format_check

# Static analysis (clang-tidy against compile_commands.json)
cmake --build --preset msvc-debug --target koyu_tidy
```

### Installing the Python Package

```powershell
pip install .
```

---

## C++23 Quickstart

### Agent Snapshot & `ref_id` Actions

```cpp
#include <print>

#include <koyu/koyu.hpp>

auto main() -> int {
    koyu::automation_context ctx;

    auto windows = koyu::window::enumerate({.visible_only = true, .title_contains = "Notepad"});
    if (windows.empty()) {
        return 0;
    }

    auto root = ctx.element_from_hwnd(windows.front().hwnd);
    auto snap = koyu::capture_snapshot(root, koyu::snapshot_options{
        .max_depth = 12,
        .max_nodes = 500,
        .prune_empty_containers = true,
        .prefer_remote_ops = true,
    });

    std::println("{}", snap.to_compact_text());

    // Execute actions directly by snapshot ref_id
    for (const auto& node : snap.nodes()) {
        if (node.type == koyu::control_type::edit) {
            koyu::input::type_into_ref(snap, node.ref_id, "Hello from koyu (C++23) 🚀", true);
            break;
        }
    }
    return 0;
}
```

### C++23 Coroutine (`koyu::execution::task`)

```cpp
#include <chrono>

#include <beman/execution/execution.hpp>

#include <koyu/koyu.hpp>

auto wait_and_click(koyu::automation_context& ctx, std::uintptr_t hwnd) -> koyu::execution::task<void> {
    auto win = ctx.element_from_hwnd(hwnd);
    // `async_wait_for` polls until it is stopped; `with_timeout` stops it and throws `std::errc::timed_out`
    auto btn = co_await koyu::with_timeout(
        win.async_wait_for(koyu::element_locator{.name = "Submit", .type = koyu::control_type::button}),
        std::chrono::seconds{5});
    btn.as<koyu::invoke_pattern>().invoke();
}
```

---

## Python Quickstart

### Synchronous Snapshot & Control

```python
import koyu

ctx = koyu.AutomationContext()
windows = koyu.window.enumerate(koyu.WindowEnumOptions(visible_only=True, titled_only=True))
target = windows[0]

snap = ctx.snapshot_window(target.hwnd, koyu.SnapshotOptions(prefer_remote_ops=True))
print(snap.to_compact_text())
payload = snap.to_dict()

for node in snap.nodes:
    if node.control_type == koyu.ControlType.BUTTON and node.name == "Save":
        snap.invoke(node.ref_id)
        break
```

### `asyncio` & Cancellation Forwarding

```python
import asyncio
import koyu


async def main(hwnd: int) -> None:
    ctx = koyu.AutomationContext()
    window = ctx.element_from_hwnd(hwnd)

    snap = await ctx.snapshot_window_async(hwnd)
    print(f"Captured {snap.metadata.node_count} nodes via {snap.metadata.engine_used.name}")

    # Cancelling this asyncio.Task automatically cancels the underlying C++ wait loop
    button = await asyncio.wait_for(
        window.wait_for_async(
            koyu.ElementLocator(name="Continue", control_type=koyu.ControlType.BUTTON),
            timeout_ms=10_000,
        ),
        timeout=3.0,
    )
    button.invoke_pattern().invoke()


asyncio.run(main(hwnd=0))
```

---

## Repository Structure

```text
koyu/
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
├── vcpkg-configuration.json
├── pyproject.toml
├── docs/design/architecture.md   # Architecture & implementation design
├── include/koyu/                 # Public C++23 UTF-8 headers (+ include/koyu/detail/)
├── src/                          # koyu_core implementation (UIA, Remote Ops, SendInput, execution)
├── bindings/python/              # pybind11 module (koyu._core) & asyncio Sender bridge
├── python/koyu/                  # Python 3.11+ package & _core.pyi stubs
└── tests/
    ├── cpp/                      # Catch2 unit & live Win32 GUI integration tests
    └── python/                   # unittest / pytest E2E & asyncio tests
```

See [docs/design/architecture.md](docs/design/architecture.md) for detailed design documentation.
