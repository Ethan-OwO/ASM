#!/usr/bin/env python3
"""CROSSGRID relay: pairs players by room code and forwards their moves.

The relay knows nothing about the game rules. Every client runs the same
rules on its own copy of the board (lockstep), so the relay only has to
deliver each player's action to everyone else in the room, in order.

Protocol (ASCII, see docs/ARCHITECTURE.md section 7):
  client -> relay   JOIN <room> <players>\\n   once, right after connecting
  relay  -> client  S<seat><players>\\n        room is full, the game starts
                    E<code>_\\n                join refused, then the relay closes
                    Q__\\n                     another player left, room closed
  client -> relay   any 3-character line      forwarded to every other player
                                              in the room, e.g. M40 / H34 / Q__

Every message the game sends or receives is exactly 4 bytes, so the
assembly client can read fixed-size frames instead of searching for '\\n'.
"""

import argparse
import asyncio
import logging
import re
import socket

DEFAULT_PORT = 7777
ROOM_PATTERN = re.compile(r"^[A-Z0-9]{1,8}$")
VALID_PLAYER_COUNTS = (2, 4)
JOIN_TIMEOUT = 30          # seconds to send JOIN after connecting
MAX_LINE = 64              # longer lines are a broken or hostile client
MESSAGE_BODY = 3           # forwarded lines are 3 characters + '\n'

ERR_BAD_JOIN = b"EB_\n"    # JOIN line malformed
ERR_ROOM_FULL = b"EF_\n"   # room already playing
ERR_COUNT = b"EN_\n"       # room waits for a different player count
PLAYER_LEFT = b"Q__\n"

log = logging.getLogger("relay")


class Room:
    def __init__(self, code, size):
        self.code = code
        self.size = size
        self.members = []   # StreamWriter list; seat = index once started
        self.started = False


class Relay:
    def __init__(self):
        self.rooms = {}

    async def handle(self, reader, writer):
        peer = writer.get_extra_info("peername")
        enable_keepalive(writer.get_extra_info("socket"))
        room = None
        try:
            room = await self.join(reader, writer, peer)
            if room is None:
                return
            await self.forward(reader, writer, room)
        except (ConnectionError, asyncio.IncompleteReadError, asyncio.LimitOverrunError, ValueError):
            pass
        finally:
            if room is not None:
                await self.leave(room, writer, peer)
            writer.close()

    async def join(self, reader, writer, peer):
        try:
            line = await asyncio.wait_for(reader.readline(), JOIN_TIMEOUT)
        except asyncio.TimeoutError:
            return None
        parts = line.decode("ascii", "replace").strip().split()
        if (len(parts) != 3 or parts[0].upper() != "JOIN"
                or not ROOM_PATTERN.match(parts[1].upper())
                or parts[2] not in ("2", "4")):
            await send(writer, ERR_BAD_JOIN)
            return None
        code, size = parts[1].upper(), int(parts[2])

        room = self.rooms.get(code)
        if room is None:
            room = self.rooms[code] = Room(code, size)
        elif room.started:
            await send(writer, ERR_ROOM_FULL)
            return None
        elif room.size != size:
            await send(writer, ERR_COUNT)
            return None

        room.members.append(writer)
        log.info("%s joined room %s (%d/%d)", peer, code, len(room.members), size)
        if len(room.members) == size:
            # Seats follow the join order. Seat 1 (P2) moves first in the game.
            room.started = True
            for seat, member in enumerate(room.members):
                await send(member, b"S%d%d\n" % (seat, size))
            log.info("room %s started", code)
        return room

    async def forward(self, reader, writer, room):
        while True:
            line = await reader.readline()
            if not line:
                return                          # client closed the connection
            if len(line) > MAX_LINE:
                return
            body = line.rstrip(b"\r\n")
            if not room.started or len(body) != MESSAGE_BODY:
                continue                        # keep the 4-byte framing intact
            for member in list(room.members):
                if member is not writer:
                    await send(member, body + b"\n")

    async def leave(self, room, writer, peer):
        if writer in room.members:
            room.members.remove(writer)
        log.info("%s left room %s", peer, room.code)
        if not room.started:
            if not room.members:
                self.rooms.pop(room.code, None)
            return
        # Lockstep cannot go on without every seat: end the game for the others.
        others, room.members = room.members, []
        if self.rooms.get(room.code) is room:
            del self.rooms[room.code]
        for member in others:
            await send(member, PLAYER_LEFT)
            member.close()


async def send(writer, data):
    try:
        writer.write(data)
        await writer.drain()
    except ConnectionError:
        pass


def enable_keepalive(sock):
    """Send TCP keepalives so idle games survive NAT and cloud firewalls.

    GCP drops idle TCP connections after 10 minutes, and home routers
    often forget them sooner. A keepalive probe every minute keeps the
    connection-tracking entry alive while a player is thinking.
    """
    if sock is None:
        return
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
    for name, value in (("TCP_KEEPIDLE", 60), ("TCP_KEEPINTVL", 30), ("TCP_KEEPCNT", 4)):
        if hasattr(socket, name):
            sock.setsockopt(socket.IPPROTO_TCP, getattr(socket, name), value)


async def serve(host, port):
    relay = Relay()
    server = await asyncio.start_server(relay.handle, host, port, limit=MAX_LINE * 2)
    log.info("listening on %s:%d", host, port)
    async with server:
        await server.serve_forever()


def main():
    parser = argparse.ArgumentParser(description="CROSSGRID relay server")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    try:
        asyncio.run(serve(args.host, args.port))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
