"""One native session per child, with no third-party event loop."""
import test_session
import unittest


class AsyncSessions(unittest.TestCase):
    setUp = test_session.Sessions.setUp
    child = test_session.Sessions.child

    def test_application_args(self):
        self.child("""
            import argparse, asyncio
            from opendoors import AsyncDoor, add_arguments
            parser = argparse.ArgumentParser()
            add_arguments(parser)
            args = parser.parse_args(["--local", "--silent", "--node", "4"])
            async def main():
                async with AsyncDoor.from_namespace(args) as d:
                    assert (await d.system()).node == 4
            asyncio.run(main())
        """)

    def test_async_door(self):
        self.child("""
            import asyncio, copy, threading
            from datetime import timedelta
            from opendoors import AsyncDoor, Inactivity, NotificationKind, OwnershipError
            main = threading.get_ident()
            ticks = []
            exits = []

            async def run():
                config = AsyncDoor(local=True, silent=True, notifications=True,
                    before_exit=lambda: exits.append(threading.get_ident()),
                    kernel=lambda: ticks.append(threading.get_ident()))
                async with config as d:
                    assert d.exit_info is None
                    await d.set_door_time_limit(timedelta(minutes=1))
                    await d.set_door_time_limit(timedelta())
                    await d.set_silent(False)
                    await d.set_silent(True)
                    owner = await d.call(lambda door: threading.get_ident())
                    assert owner != main
                    before = len(ticks)
                    await asyncio.sleep(0.2)
                    assert len(ticks) > before and set(ticks) == {owner}
                    timeout = timedelta(seconds=5)
                    await d.call(lambda door: setattr(door, "inactivity", Inactivity(timeout, timeout)))
                    await d.reset_inactivity()
                    await asyncio.sleep(1.3)
                    assert any(n.kind == NotificationKind.TIME_MESSAGE for n in await d.drain_notifications())
                    await d.println("hello")
                    assert isinstance((await d.user()).name, str)
                    await d.sleep(timedelta(milliseconds=1))
                    try:
                        await d.call(lambda door: 1 / 0)
                    except ZeroDivisionError:
                        pass
                    else:
                        assert False
                    await d.poll()
                    try:
                        copy.copy(d)
                    except TypeError:
                        pass
                    else:
                        assert False, "copied a live worker"
                assert exits == [owner]
                assert config.exit_info is not None
                assert AsyncDoor().exit_info is None
                try:
                    await d.poll()
                except OwnershipError:
                    pass
                else:
                    assert False
            asyncio.run(run())
        """)

    def test_async_input(self):
        self.child(r"""
            import asyncio, socket, time
            from datetime import timedelta as td
            from opendoors import AsyncDoor
            with socket.socket() as listener:
                listener.bind(("127.0.0.1", 0))
                listener.listen()
                peer = socket.create_connection(listener.getsockname())
                stream, _ = listener.accept()

            async def run():
                async with AsyncDoor(silent=True, socket=stream) as d:
                    try:
                        await asyncio.wait_for(d.read_key(), 0.05)
                    except TimeoutError:
                        pass
                    else:
                        assert False
                    peer.sendall(b"x")
                    assert (await d.read_key(td(seconds=1))).char == 'x'
                    peer.sendall(b"y")
                    pending = asyncio.create_task(d.read_key())
                    await asyncio.sleep(0)
                    # Keep the event loop busy while the worker dequeues y.
                    time.sleep(.08)
                    pending.cancel()
                    try:
                        await pending
                    except asyncio.CancelledError:
                        pass
                    assert (await d.read_key(td(seconds=1))).char == "y"
                    assert await d.poll_event() is None
                    assert await d.read_event(td(milliseconds=10)) is None
                    assert await d.read_event_until(td()) is None
                    pending = asyncio.create_task(d.read_line(20))
                    await asyncio.sleep(.05)
                    pending.cancel()
                    try:
                        await pending
                    except asyncio.CancelledError:
                        pass
                    peer.sendall(b"abc\x08d\r\nz")
                    assert await d.read_line(10) == "abd"
                    assert (await d.read_key()).char == "z"
                    await d.clear_input()
                    await d.hangup()
            asyncio.run(run())
        """)

    def test_unclosed_at_exit(self):
        result = self.child("""
            import asyncio, os
            from opendoors import AsyncDoor
            door = asyncio.run(AsyncDoor.open(local=True, silent=True,
                before_exit=lambda: os.write(1, b"shutdown")))
            # Deliberately retain it through interpreter shutdown.
        """)
        self.assertIn(b"shutdown", result.stdout)

    def test_async_errors(self):
        self.child("""
            import asyncio
            from opendoors import AsyncDoor

            def fail():
                raise ValueError("shutdown")

            async def run():
                try:
                    async with AsyncDoor.from_args(["--silent", "--local"], before_exit=fail):
                        raise RuntimeError("application")
                except ExceptionGroup as group:
                    assert [str(e) for e in group.exceptions] == ["application", "shutdown"]
                else:
                    assert False
            asyncio.run(run())
        """)
