"""End-to-end Python tests for koyu (compatible with both unittest and pytest)."""

from __future__ import annotations

import asyncio
import os
from pathlib import Path
import subprocess
import sys
import time
import unittest

import koyu


def _locate_fixture_exe() -> Path:
    env_path = os.environ.get("KOYU_FIXTURE_EXE")
    if env_path:
        return Path(env_path)
    repo_root = Path(__file__).resolve().parents[2]
    for preset in ("msvc-debug", "msvc-release", "msvc-relwithdebinfo"):
        candidate = repo_root / "build" / preset / "koyu_test_fixture.exe"
        if candidate.exists():
            return candidate
    raise FileNotFoundError("koyu_test_fixture.exe not found; build koyu first")


class _FixtureProcess:
    def __init__(self) -> None:
        exe = _locate_fixture_exe()
        self.proc = subprocess.Popen(
            [str(exe)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            encoding="utf-8",
        )
        assert self.proc.stdout is not None
        line = self.proc.stdout.readline().strip()
        self.hwnd = int(line)

    def send_command(self, cmd: str) -> None:
        assert self.proc.stdin is not None
        self.proc.stdin.write(cmd + "\n")
        self.proc.stdin.flush()

    def click_count(self) -> int:
        assert self.proc.stdout is not None
        self.send_command("clicks")
        return int(self.proc.stdout.readline().strip())

    def close(self) -> None:
        try:
            self.send_command("quit")
            self.proc.wait(timeout=3)
        except Exception:
            self.proc.kill()
            self.proc.wait(timeout=3)
        finally:
            if self.proc.stdin is not None:
                self.proc.stdin.close()
            if self.proc.stdout is not None:
                self.proc.stdout.close()

    def __enter__(self) -> _FixtureProcess:
        return self

    def __exit__(self, *args: object) -> None:
        self.close()


class TestKoyuDesktopAndGeometry(unittest.TestCase):
    def test_version_and_geometry(self) -> None:
        self.assertEqual(koyu.__version__, "0.1.0")
        bounds = koyu.Rect(-1920, 0, 0, 1080)
        self.assertEqual(bounds.width, 1920)
        self.assertEqual(bounds.center, koyu.Point(-960, 540))
        self.assertAlmostEqual(koyu.geometry.dpi_to_scale(144), 1.5)
        self.assertEqual(koyu.input.parse_virtual_key("enter"), 0x0D)

    def test_monitors_and_clipboard(self) -> None:
        monitors = koyu.monitor.all()
        self.assertGreaterEqual(len(monitors), 1)
        primary = koyu.monitor.primary()
        self.assertTrue(primary.is_primary)

        had_text = koyu.clipboard.has_text()
        prev = koyu.clipboard.get_text()
        try:
            payload = "koyu python 剪贴板 🚀"
            koyu.clipboard.set_text(payload)
            self.assertEqual(koyu.clipboard.get_text(), payload)
        finally:
            if had_text and prev is not None:
                koyu.clipboard.set_text(prev)
            else:
                koyu.clipboard.clear()


class TestKoyuUiaSnapshotAndAsync(unittest.TestCase):
    def test_snapshot_patterns_and_exceptions(self) -> None:
        with _FixtureProcess() as fx:
            ctx = koyu.AutomationContext()
            self.assertGreaterEqual(ctx.uia_interface_version, 2)

            win_info = koyu.window.info(fx.hwnd)
            self.assertEqual(win_info.title, "koyu Python Fixture")

            window = ctx.element_from_hwnd(fx.hwnd)
            snap = window.snapshot(koyu.SnapshotOptions(prefer_remote_ops=True))
            self.assertFalse(snap.empty)
            self.assertIsNotNone(snap.root)

            data = snap.to_dict()
            self.assertIn("metadata", data)
            self.assertIn("nodes", data)
            self.assertEqual(len(data["nodes"]), len(snap.nodes))

            compact = snap.to_compact_text()
            self.assertIn("Click Me", compact)
            self.assertIn("Enable Feature", compact)

            btn_ref = next(n.ref_id for n in snap.nodes if n.automation_id == "1001")
            chk_ref = next(n.ref_id for n in snap.nodes if n.automation_id == "1002")
            edit_ref = next(n.ref_id for n in snap.nodes if n.automation_id == "1003")

            snap.invoke(btn_ref)
            time.sleep(0.05)
            self.assertEqual(fx.click_count(), 1)

            snap.toggle(chk_ref)
            # The check box may update only after the Toggle call has returned.
            deadline = time.monotonic() + 2
            while (
                snap.resolve(chk_ref).toggle_pattern().state != koyu.ToggleState.ON
                and time.monotonic() < deadline
            ):
                time.sleep(0.01)
            self.assertEqual(
                snap.resolve(chk_ref).toggle_pattern().state, koyu.ToggleState.ON
            )

            snap.set_value(edit_ref, "python utf8 世界 🚀")
            self.assertEqual(
                snap.resolve(edit_ref).value_pattern().value, "python utf8 世界 🚀"
            )

            with self.assertRaises(koyu.PatternNotSupportedError):
                snap.resolve(btn_ref).value_pattern()

            with self.assertRaises(koyu.ElementNotFoundError):
                window.find(koyu.ElementLocator(name="DefinitelyMissingControl"))

            with self.assertRaises(koyu.TimeoutError):
                window.wait_for(
                    koyu.ElementLocator(name="DefinitelyMissingControl"),
                    timeout_ms=100,
                    poll_interval_ms=25,
                )

    def test_asyncio_sender_bridge_and_cancellation(self) -> None:
        async def _run() -> None:
            with _FixtureProcess() as fx:
                ctx = koyu.AutomationContext()
                window = ctx.element_from_hwnd(fx.hwnd)

                # Async snapshot capture via beman.execution -> asyncio.Future bridge
                snap = await ctx.snapshot_window_async(fx.hwnd)
                self.assertFalse(snap.empty)

                # Async wait_for for dynamically spawned Win32 button
                fx.send_command("delayed")
                delayed = await window.wait_for_async(
                    koyu.ElementLocator(
                        name="Delayed Action", control_type=koyu.ControlType.BUTTON
                    ),
                    timeout_ms=3000,
                    poll_interval_ms=25,
                )
                self.assertEqual(delayed.automation_id, "1009")

                # Async cancellation propagates to C++ std::stop_source!
                task = asyncio.create_task(
                    window.wait_for_async(
                        koyu.ElementLocator(name="NeverAppearsAsyncControl"),
                        timeout_ms=5000,
                        poll_interval_ms=25,
                    )
                )
                await asyncio.sleep(0.08)
                task.cancel()
                with self.assertRaises(asyncio.CancelledError):
                    await task

        asyncio.run(_run())

    def test_interpreter_exits_with_pending_operation(self) -> None:
        script = """
import asyncio, koyu

async def main():
    root = koyu.AutomationContext().desktop()
    locator = koyu.ElementLocator(name="NeverAppearsAtExit", max_depth=1)
    loop = asyncio.get_running_loop()
    # Launched without awaiting, so only the exit hook can stop it.
    root._launch_wait_for_async(locator, 60_000, 25, loop, loop.create_future())
    await asyncio.sleep(0.1)

asyncio.run(main())
"""
        done = subprocess.run(
            [sys.executable, "-c", script],
            env={**os.environ, "PYTHONPATH": str(Path(koyu.__file__).resolve().parents[1])},
            capture_output=True,
            text=True,
            timeout=20,
        )
        self.assertEqual((done.returncode, done.stderr), (0, ""))

    def test_launch_during_interpreter_exit_is_rejected(self) -> None:
        script = """
import asyncio, atexit

async def late():
    await root.find_async(koyu.ElementLocator(name="TooLate", max_depth=1))

def run_late():
    try:
        asyncio.run(late())
    except koyu.KoyuError:
        print("rejected")

atexit.register(run_late)  # Exit hooks run in reverse order, so this one follows koyu's.
import koyu
root = koyu.AutomationContext().desktop()
"""
        done = subprocess.run(
            [sys.executable, "-c", script],
            env={**os.environ, "PYTHONPATH": str(Path(koyu.__file__).resolve().parents[1])},
            capture_output=True,
            text=True,
            timeout=20,
        )
        self.assertEqual((done.returncode, done.stdout.strip(), done.stderr), (0, "rejected", ""))


if __name__ == "__main__":
    unittest.main()
