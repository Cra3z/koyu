"""Asyncio bridge helpers connecting koyu C++ Senders to asyncio.Future."""

from __future__ import annotations

import asyncio
from collections.abc import Callable
from typing import Any, TypeVar

from koyu._core import AsyncOperationHandle

T = TypeVar("T")


async def await_sender(
    launcher: Callable[[asyncio.AbstractEventLoop, asyncio.Future[Any]], AsyncOperationHandle],
) -> Any:
    """Launch a C++ beman.execution Sender and await its result in asyncio.

    Cancelling the awaiting asyncio Task automatically forwards cancellation to
    the C++ ``std::stop_source`` via ``AsyncOperationHandle.cancel()``.
    """
    loop = asyncio.get_running_loop()
    future: asyncio.Future[Any] = loop.create_future()
    handle = launcher(loop, future)

    def _propagate_cancel(fut: asyncio.Future[Any]) -> None:
        if fut.cancelled():
            handle.cancel()

    future.add_done_callback(_propagate_cancel)
    return await future
