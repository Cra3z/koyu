"""koyu — Modern C++23 Windows UI Automation & GUI control library for Computer Use agents."""

from __future__ import annotations

import json
from typing import Any

from koyu import _core
from koyu._async import await_sender
from koyu._core import (
    AccessDeniedError,
    ActionOptions,
    AsyncOperationHandle,
    AutomationContext,
    ContextOptions,
    ControlType,
    DpiAwarenessResult,
    ElementLocator,
    ElementNotFoundError,
    ElementProperties,
    ElementStaleError,
    ExpandCollapsePattern,
    ExpandCollapseState,
    GridItemPattern,
    GridPattern,
    InvokePattern,
    KoyuError,
    MonitorInfo,
    MouseButton,
    PatternId,
    PatternNotSupportedError,
    Point,
    PointF,
    RangeValuePattern,
    Rect,
    RectF,
    RowOrColumnMajor,
    ScrollAmount,
    ScrollItemPattern,
    ScrollPattern,
    SelectionItemPattern,
    SelectionPattern,
    Size,
    SnapshotEngine,
    SnapshotMetadata,
    SnapshotNode,
    SnapshotOptions,
    SupportedTextSelection,
    TableItemPattern,
    TablePattern,
    TextPattern,
    TextRange,
    TimeoutError,
    TogglePattern,
    ToggleState,
    TransformPattern,
    TreeView,
    UiElement,
    UiSnapshot,
    ValuePattern,
    WindowEnumOptions,
    WindowInfo,
    WindowInteractionState,
    WindowPattern,
    WindowVisualState,
    __version__,
    clipboard,
    geometry,
    input,
    monitor,
    window,
)


def _snapshot_to_dict(self: UiSnapshot) -> dict[str, Any]:
    return json.loads(self.to_json_string())


async def _element_find_async(self: UiElement, locator: ElementLocator) -> UiElement:
    return await await_sender(lambda loop, fut: self._launch_find_async(locator, loop, fut))


async def _element_try_find_async(self: UiElement, locator: ElementLocator) -> UiElement | None:
    return await await_sender(lambda loop, fut: self._launch_try_find_async(locator, loop, fut))


async def _element_find_all_async(
    self: UiElement, locator: ElementLocator, limit: int = 0
) -> list[UiElement]:
    return await await_sender(
        lambda loop, fut: self._launch_find_all_async(locator, limit, loop, fut)
    )


async def _element_wait_for_async(
    self: UiElement,
    locator: ElementLocator,
    timeout_ms: int = 5000,
    poll_interval_ms: int = 50,
) -> UiElement:
    return await await_sender(
        lambda loop, fut: self._launch_wait_for_async(
            locator, timeout_ms, poll_interval_ms, loop, fut
        )
    )


async def _context_find_async(self: AutomationContext, locator: ElementLocator) -> UiElement:
    return await _element_find_async(self.desktop(), locator)


async def _context_wait_for_async(
    self: AutomationContext,
    locator: ElementLocator,
    timeout_ms: int = 5000,
    poll_interval_ms: int = 50,
) -> UiElement:
    return await _element_wait_for_async(self.desktop(), locator, timeout_ms, poll_interval_ms)


async def _context_snapshot_async(
    self: AutomationContext,
    root: UiElement,
    options: SnapshotOptions | None = None,
) -> UiSnapshot:
    opts = options if options is not None else SnapshotOptions()
    return await await_sender(lambda loop, fut: self._launch_snapshot_async(root, opts, loop, fut))


async def _context_snapshot_window_async(
    self: AutomationContext,
    hwnd: int,
    options: SnapshotOptions | None = None,
) -> UiSnapshot:
    opts = options if options is not None else SnapshotOptions()
    return await await_sender(
        lambda loop, fut: self._launch_snapshot_window_async(hwnd, opts, loop, fut)
    )


# Attach ergonomic Pythonic async & dict helpers directly onto the bound classes.
UiSnapshot.to_dict = _snapshot_to_dict  # type: ignore[attr-defined]
UiElement.find_async = _element_find_async  # type: ignore[attr-defined]
UiElement.try_find_async = _element_try_find_async  # type: ignore[attr-defined]
UiElement.find_all_async = _element_find_all_async  # type: ignore[attr-defined]
UiElement.wait_for_async = _element_wait_for_async  # type: ignore[attr-defined]
AutomationContext.find_async = _context_find_async  # type: ignore[attr-defined]
AutomationContext.wait_for_async = _context_wait_for_async  # type: ignore[attr-defined]
AutomationContext.snapshot_async = _context_snapshot_async  # type: ignore[attr-defined]
AutomationContext.snapshot_window_async = _context_snapshot_window_async  # type: ignore[attr-defined]

__all__ = [
    "__version__",
    "_core",
    "AccessDeniedError",
    "ActionOptions",
    "AsyncOperationHandle",
    "AutomationContext",
    "ContextOptions",
    "ControlType",
    "DpiAwarenessResult",
    "ElementLocator",
    "ElementNotFoundError",
    "ElementProperties",
    "ElementStaleError",
    "ExpandCollapsePattern",
    "ExpandCollapseState",
    "GridItemPattern",
    "GridPattern",
    "InvokePattern",
    "KoyuError",
    "MonitorInfo",
    "MouseButton",
    "PatternId",
    "PatternNotSupportedError",
    "Point",
    "PointF",
    "RangeValuePattern",
    "Rect",
    "RectF",
    "RowOrColumnMajor",
    "ScrollAmount",
    "ScrollItemPattern",
    "ScrollPattern",
    "SelectionItemPattern",
    "SelectionPattern",
    "Size",
    "SnapshotEngine",
    "SnapshotMetadata",
    "SnapshotNode",
    "SnapshotOptions",
    "SupportedTextSelection",
    "TableItemPattern",
    "TablePattern",
    "TextPattern",
    "TextRange",
    "TimeoutError",
    "TogglePattern",
    "ToggleState",
    "TransformPattern",
    "TreeView",
    "UiElement",
    "UiSnapshot",
    "ValuePattern",
    "WindowEnumOptions",
    "WindowInfo",
    "WindowInteractionState",
    "WindowPattern",
    "WindowVisualState",
    "clipboard",
    "geometry",
    "input",
    "monitor",
    "window",
]
