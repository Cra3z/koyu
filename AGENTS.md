# AGENTS.md — `koyu` Engineering Guide

This repository contains **`koyu`**, a modern C++23 Windows UI Automation (UIA) and GUI control library (Apache-2.0) designed for Computer Use AI agents, with Python bindings via `pybind11`.

---

## 1. Project Architecture Summary

- **Namespace / Target / Package**: `koyu` (`koyu_core` static C++ library; `koyu._core` native `.pyd` + `koyu` Python package).
- **Hybrid UIA Engine**:
  - Base engine: Classic COM UIA (`IUIAutomation` / `IUIAutomation6` + `IUIAutomationCacheRequest` + iterative tree walking).
  - Accelerator: Self-contained bytecode builder/executor targeting Windows SDK native `Windows.UI.UIAutomation.Core.CoreAutomationRemoteOperation` (zero external WinRT DLLs).
  - Automatic fallback: Any unsupported opcode, missing WinRT interop, cross-process boundary, or execution failure MUST silently fall back to Classic COM UIA `CacheRequest`.
- **Dual-Track Element Model**:
  - Immutable `ui_snapshot` with numeric `ref_id`, configurable pruning, LLM-friendly JSON/text export, and `ref_id -> ui_element` action resolution (with `runtime_id` re-lookup fallback).
  - Live `ui_element` handles, fluent locators (`find`, `try_find`, `find_all`, `wait_for`), and full UIA Control Patterns.
- **Desktop Control**:
  - `SendInput`-based mouse & keyboard input (multi-monitor virtual desktop absolute coordinates, Unicode surrogate pairs, hotkey chords).
  - Window management, multi-monitor DPI queries, and UTF-8 clipboard utilities.
- **Explicit v1 Non-Goals**: No screenshot/WGC image capture and no COM UIA event sink subscriptions in v1.

---

## 2. Toolchain & Environment

- **OS / Platform**: Windows 10 (2004 / 19041+) / Windows 11, x64.
- **Compiler**: MSVC `14.51` (Visual Studio 18 BuildTools) with C++23 (`cxx_std_23`, `/utf-8`, `/Zc:__cplusplus`, `/W4`).
- **Windows SDK**: `10.0.26100.0` (headers for `UIAutomation.h` and `windows.ui.uiautomation.core.h`).
- **Build System**: CMake + Ninja (`CMakePresets.json`) with `CMAKE_EXPORT_COMPILE_COMMANDS=ON` so `clang-tidy` operates on `compile_commands.json`.
- **Dependencies (`vcpkg` manifest mode)**:
  - `vcpkg.json`: `beman-execution`, `wil`, `nlohmann-json`, `pybind11`, `catch2`.
  - `vcpkg-configuration.json`: registers the official Beman vcpkg registry (`https://github.com/bemanproject/vcpkg-registry.git`) for `beman-*` packages (`beman::execution` includes `beman::execution::task`).
- **Python Packaging**: Python 3.11+ (`requires-python = ">=3.11"`), `pyproject.toml` using `scikit-build-core`, `.pyi` stubs, tested with `pytest`.

---

## 3. Coding Standards & Static Analysis (Mandatory Gates)

All C++ code MUST conform cleanly to [`.clang-format`](.clang-format) and [`.clang-tidy`](.clang-tidy).

### Naming Conventions (Enforced by `.clang-tidy`)
- **C++ Identifiers**:
  - `lower_case` (`snake_case`): namespaces, classes, structs, concepts, functions, methods, variables, parameters, public members.
  - `lower_case_` (trailing underscore): private data members (e.g., `hwnd_`, `context_`).
  - `CamelCase`: template parameters (type, value, template-template, parameter packs).
  - `UPPER_CASE`: preprocessor macros.
- **Python Public API**: PEP 8 (`PascalCase` classes/exceptions/enums, `snake_case` methods/functions/attributes).

### Critical `.clang-tidy` Rules
- **NO RECURSION (`misc-no-recursion`)**: Never write recursive functions anywhere in C++ code. All UIA tree traversals, snapshot pruning, and JSON serialization MUST be iterative using explicit stacks/queues (`std::vector` / `std::deque`).
- **Exception Safety & Error Model (`cert-err60-cpp`, `hicpp-exception-baseclass`, `misc-throw-by-value-catch-by-reference`)**:
  - Throw standard `std::system_error` directly without custom C++ exception subclasses.
  - Reuse `std::errc` for standard OS/general error conditions (`timed_out`, `permission_denied`, `invalid_argument`, `operation_not_supported`, `operation_canceled`); reserve `koyu::errc` (`std::error_condition` enum) strictly for domain-specific UIA/desktop conditions (`element_not_found`, `element_stale`, `pattern_not_supported`, `property_not_supported`, `remote_operation_*`, `input_blocked`, etc.).
  - Map raw `HRESULT`, Win32 `DWORD`, and `koyu::errc` into `std::error_code` / `std::error_condition` via dedicated `std::error_category` singletons (`hresult_category`, `win32_category`, `koyu_category`).
  - **First-Class Cancellation**: `std::execution` treats cancellation as a first-class completion channel (`set_stopped()`), never as an error. Do not throw exceptions on cooperative `stop_token` cancellation in C++; translate `set_stopped()` into `asyncio.CancelledError` (`future.cancel()`) only at the Python `asyncio` boundary.
- **Formatted Output**: Prefer C++23 `std::print` / `std::println` (`<print>`) over `std::cout`/`printf` (enforced by `modernize-use-std-print` in `.clang-tidy`).
- **Modern C++ & Core Guidelines**:
  - Initialize all members (`cppcoreguidelines-pro-type-member-init`).
  - Avoid `const` or reference data members (`cppcoreguidelines-avoid-const-or-ref-data-members`).
  - Mark move constructors/assignments `noexcept` (`cppcoreguidelines-noexcept-move-operations`).
  - Never put default arguments on `virtual` functions (`google-default-arguments`).
  - Prefer `wil::com_ptr`, `wil::unique_bstr`, `wil::unique_handle` for all COM/Win32 resource ownership.

### Header, Include, and Class Layout Conventions
- **Header Guards**: Always use `#pragma once`.
- **Include Order** (unless platform dependencies require an exception, e.g., `<windows.h>` before Win32/COM headers):
  1. C++ Standard Library (`<algorithm>`, `<string>`, `<vector>`, ...)
  2. Third-party & Windows SDK headers (`<windows.h>`, `<UIAutomation.h>`, `<beman/execution/...>`, `<wil/...>`, `<nlohmann/json.hpp>`, `<pybind11/...>`, `<catch2/...>`)
  3. `koyu` project headers using angle brackets via `target_include_directories` (`<koyu/...>`, `<koyu/detail/...>`)
- **Trailing Return Types**: Prefer trailing return type syntax (`auto foo(...) -> return_type`) on function declarations and definitions (enforced by `modernize-use-trailing-return-type` in `.clang-tidy`). Do **not** use trailing return type syntax in function (pointer) types, `std::function<...>`, `execution::completion_signatures<...>`, type aliases, or `static_cast<...>`.
- **`struct` vs `class`**: Use `struct` **only** when every member is `public`; otherwise use `class`.
- **Strict 7-Section Class/Struct Member Order**:
  1. Member type aliases & nested types
  2. Static data members
  3. Constructors
  4. Destructor
  5. Overloaded operators (e.g., `operator=`, `operator==`, `operator bool`)
  6. Other member functions (related functions grouped together)
  7. Non-static data members
- **Access Specifiers & Blank Lines**:
  - A `struct` has only public members, so it contains **no** `public:` specifier; its sections (same 7-section order) are separated by a single blank line.
  - In a `class`, within each of the 7 sections, order access specifiers as `public:` -> `protected:` -> `private:`.
  - **Never share an access specifier across different sections** (`class` only): each section present in a class starts with its own access specifier (e.g., if both constructors and destructor are `public`, repeat `public:` before the destructor).
  - Always place one blank line before each `public:` / `protected:` / `private:` (except at the start of the class body, enforced by `EmptyLineBeforeAccessModifier: Always`).
  - Place one blank line between consecutive member functions; do not put blank lines between consecutive type aliases, static data members, or non-static data members.

### String Encoding
- All public C++ APIs use **UTF-8** (`std::string` / `std::string_view`).
- Convert between UTF-8 and UTF-16 (`std::wstring` / `BSTR` / `HSTRING`) exclusively at Win32/COM/WinRT boundaries via internal `koyu::detail::utf8` utilities.

---

## 4. Runtime & Architectural Invariants

1. **COM Threading & `beman.execution`**:
   - Never execute UIA COM calls on an STA/UI thread.
   - `koyu` owns no threads or pools: work runs on `koyu::execution::get_parallel_scheduler()` (`automation_context::scheduler()`). `automation_context` holds a `CoIncrementMTAUsage` cookie that keeps the process MTA alive, so pool threads are implicitly in the MTA without per-thread COM initialization. UIA `ConnectionTimeout` / `TransactionTimeout` guard provider calls.
   - Independent operations may run concurrently (`IUIAutomation` is free-threaded); never rely on UIA work being serialized.
   - Never create own thread pools or use `std::promise` + `std::future` for async work; use senders on the parallel scheduler.
   - Refer to beman as `koyu::execution` (`namespace koyu::execution = beman::execution`), not `ex`.
   - Async APIs return lazy `koyu::execution::task<T>` Senders (`co_await`) with `inplace_stop_token` cancellation. They have scheduler affinity: after every `co_await` the coroutine is back on its start scheduler. So `co_await schedule(sched)` never moves the coroutine to `sched`; work that must run there is part of the sender (`schedule(sched) | then(work)`, or `detail::async_on_mta` for UIA calls).
   - A `task` takes its start scheduler from `get_start_scheduler` of the receiver's environment. `sync_wait` and an awaiting `task` provide it; `spawn` does not, so add it with `write_env`. It must be infallible, which `parallel_scheduler` is not: `starts_on(get_parallel_scheduler(), task)` does not compile. The Python bridge uses `inline_scheduler`, as its operations have no thread to return to.
   - Use `inplace_stop_source` when one owner outlives the operation, `std::stop_source` when ownership is shared; never `std::shared_ptr<inplace_stop_source>`.
   - Async APIs take no timeout parameter; callers bound them with `koyu::with_timeout(sender, timeout)`. Sync and Python APIs may offer one. A timeout is an error (`std::errc::timed_out`), unlike a stop request from the caller (`set_stopped()`).
   - Race senders with `koyu::when_any`: the first completion of any kind wins, the others are requested to stop.
   - Sync APIs go through `detail::run_on_mta`: inline when the caller is already in the MTA, otherwise (STA) `sync_wait` on the parallel scheduler, so callers on STA threads cannot deadlock.
2. **Coordinate System & DPI**:
   - Canonical coordinate space across all C++ and Python APIs is **virtual desktop physical pixels** (`int32_t`), including negative multi-monitor coordinates.
   - Context initialization attempts `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` by default (configurable opt-out; `ERROR_ACCESS_DENIED` from a pre-configured host is ignored gracefully).
   - Provide explicit helper functions for DIP (logical), window-relative, and normalized `[0, 1]` conversions.
3. **Python GIL & `asyncio`**:
   - Every blocking C++ call exposed through `pybind11` MUST release the GIL (`py::gil_scoped_release`).
   - Never touch Python objects (`py::object`, `py::dict`, etc.) while the GIL is released.
   - Async Python methods bridge C++ Senders to `asyncio.Future` via `loop.call_soon_threadsafe`, wiring Python task cancellation to C++ `std::stop_source::request_stop()`.

---

## 5. Repository Layout

```text
koyu/
├── AGENTS.md
├── LICENSE                       # Apache-2.0
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
├── vcpkg-configuration.json
├── pyproject.toml
├── .clang-format
├── .clang-tidy
├── docs/
│   └── design/
│       └── architecture.md       # Full architecture & phased plan
├── include/koyu/                 # Public C++23 headers (UTF-8, lower_case) + detail/
├── src/                          # koyu_core implementation
├── bindings/python/              # pybind11 C++ module (koyu._core)
├── python/koyu/                  # PEP 8 Python package + _core.pyi stubs
└── tests/
    ├── cpp/                      # Catch2 unit tests + Win32 GUI test harness
    └── python/                   # pytest E2E & asyncio tests
```

---

## 6. Build, Lint & Test Workflow

> Commands below assume Windows PowerShell 5.1 with VS 18 BuildTools (MSVC 14.51) environment loaded via `vcvars64.bat` (or CLion/CMake preset toolchain).

```powershell
# Configure & build (Debug / Release presets using Ninja + vcpkg)
cmake --preset msvc-debug
cmake --build --preset msvc-debug

# Run C++ unit & Win32 GUI integration tests
ctest --preset msvc-debug --output-on-failure

# Check formatting
clang-format --dry-run --Werror include/koyu/*.hpp src/*.cpp bindings/python/*.cpp

# Run clang-tidy against compile_commands.json
cmake --build --preset msvc-debug --target koyu_tidy

# Run Python end-to-end tests
pytest tests/python
```

---

## 7. Git Commit Guidelines

- Keep commits atomic, scoped by module/milestone, using Conventional Commits (`build:`, `feat(core):`, `feat(uia):`, `feat(remote-ops):`, `feat(python):`, `test:`, `docs:`).
- Ensure builds, relevant tests, `clang-format`, and `clang-tidy` pass before committing.
