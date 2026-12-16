"""Tests for relay.py. Run from the repo root: python -m unittest discover server"""

import asyncio
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import relay  # noqa: E402


class RelayTest(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.relay = relay.Relay()
        self.server = await asyncio.start_server(self.relay.handle, "127.0.0.1", 0)
        self.port = self.server.sockets[0].getsockname()[1]
        self.clients = []

    async def asyncTearDown(self):
        for _, writer in self.clients:
            writer.close()
        self.server.close()
        await self.server.wait_closed()

    async def connect(self, join=None):
        reader, writer = await asyncio.open_connection("127.0.0.1", self.port)
        self.clients.append((reader, writer))
        if join is not None:
            writer.write(join)
            await writer.drain()
        return reader, writer

    async def read4(self, reader):
        return await asyncio.wait_for(reader.readexactly(4), 2)

    async def assert_silent(self, reader):
        with self.assertRaises(asyncio.TimeoutError):
            await asyncio.wait_for(reader.read(1), 0.2)

    async def test_two_players_get_seats_in_join_order(self):
        r0, _ = await self.connect(b"JOIN abc 2\n")
        await self.assert_silent(r0)
        r1, _ = await self.connect(b"JOIN ABC 2\r\n")
        self.assertEqual(await self.read4(r0), b"S02\n")
        self.assertEqual(await self.read4(r1), b"S12\n")

    async def test_actions_go_to_everyone_else_only(self):
        readers = []
        for _ in range(4):
            reader, writer = await self.connect(b"JOIN R4 4\n")
            readers.append((reader, writer))
        for seat, (reader, _) in enumerate(readers):
            self.assertEqual(await self.read4(reader), b"S%d4\n" % seat)
        readers[1][1].write(b"M31\nH34\n")
        await readers[1][1].drain()
        for seat, (reader, _) in enumerate(readers):
            if seat == 1:
                await self.assert_silent(reader)
            else:
                self.assertEqual(await self.read4(reader), b"M31\n")
                self.assertEqual(await self.read4(reader), b"H34\n")

    async def test_wrong_length_lines_are_dropped(self):
        r0, w0 = await self.connect(b"JOIN X 2\n")
        r1, _ = await self.connect(b"JOIN X 2\n")
        await self.read4(r0)
        await self.read4(r1)
        w0.write(b"hello\nV07\n")
        await w0.drain()
        self.assertEqual(await self.read4(r1), b"V07\n")

    async def test_bad_join_is_refused(self):
        for line in (b"HELLO\n", b"JOIN toolongroom 2\n", b"JOIN A 3\n", b"JOIN a-b 2\n"):
            reader, _ = await self.connect(line)
            self.assertEqual(await self.read4(reader), b"EB_\n")
            self.assertEqual(await asyncio.wait_for(reader.read(), 2), b"")

    async def test_full_room_and_count_mismatch(self):
        await self.connect(b"JOIN F 2\n")
        await self.connect(b"JOIN F 2\n")
        r2, _ = await self.connect(b"JOIN F 2\n")
        self.assertEqual(await self.read4(r2), b"EF_\n")
        await self.connect(b"JOIN G 4\n")
        r3, _ = await self.connect(b"JOIN G 2\n")
        self.assertEqual(await self.read4(r3), b"EN_\n")

    async def test_leaving_ends_the_game_for_others(self):
        r0, w0 = await self.connect(b"JOIN L 2\n")
        r1, _ = await self.connect(b"JOIN L 2\n")
        await self.read4(r0)
        await self.read4(r1)
        w0.close()
        self.assertEqual(await self.read4(r1), b"Q__\n")
        self.assertEqual(await asyncio.wait_for(r1.read(), 2), b"")
        # the room code is free again
        r2, _ = await self.connect(b"JOIN L 2\n")
        r3, _ = await self.connect(b"JOIN L 2\n")
        self.assertEqual(await self.read4(r2), b"S02\n")

    async def test_leaving_before_start_frees_the_seat(self):
        _, w0 = await self.connect(b"JOIN W 2\n")
        await asyncio.sleep(0.05)
        w0.close()
        await asyncio.sleep(0.05)
        r1, _ = await self.connect(b"JOIN W 2\n")
        r2, _ = await self.connect(b"JOIN W 2\n")
        self.assertEqual(await self.read4(r1), b"S02\n")
        self.assertEqual(await self.read4(r2), b"S12\n")


if __name__ == "__main__":
    unittest.main()
