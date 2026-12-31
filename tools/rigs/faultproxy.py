#!/usr/bin/env python3
"""faultproxy.py LISTEN_PORT SERVER_PORT [RULE ...] -- a TCP proxy that loses
or damages what passes, a frame (up to its 0) at a time. A RULE is

    WAY:WHAT:TYPES:CHANCE[:COUNT]

WAY    down (server to client) or up (client to server)
WHAT   drop   the whole frame, its 0 too: nothing shows it was there
       lose   one byte of it goes missing (its 0 included)
       flip   one byte is changed
TYPES  the frame types it applies to (V, S, QC, A ...), any for all; V+ is
       only a scene's last frame, swing only a swing's action
CHANCE of each such frame, 0 to 1
COUNT  no more than so many times (default: no end)

A hello is never touched, nor the first two seconds of a connection. SEED in
the environment seeds the chances. Each fault is logged."""
import asyncio
import os
import random
import sys
import time

pick = random.Random(int(os.environ.get("SEED", "1")))
start = time.time()


class Rule:
    def __init__(self, text):
        part = text.split(":")
        self.way, self.what, self.types = part[:3]
        self.chance = float(part[3])
        self.left = int(part[4]) if len(part) > 4 else -1

    def wants(self, way, raw):
        if way != self.way or not self.left:
            return False
        kind = chr(raw[0]) if raw else ""
        if self.types == "V+":
            if kind != "V" or not raw[2] & 1:
                return False
        elif self.types == "swing":
            if kind != "A" or len(raw) < 3 or raw[2] != 4:
                return False
        elif self.types != "any" and kind not in self.types:
            return False
        if kind == "H" or pick.random() >= self.chance:
            return False
        self.left -= 1
        return True


def unstuff(frame):
    out, pos = bytearray(), 0
    while pos < len(frame):
        code = frame[pos]
        out += frame[pos + 1:pos + code]
        pos += code
        if code < 0xFF and pos < len(frame):
            out.append(0)
    return bytes(out)


rules = [Rule(text) for text in sys.argv[3:]]


async def pipe(way, src, dst):
    part, since = bytearray(), time.time()
    try:
        while data := await src.read(4096):
            out = bytearray()
            for byte in data:
                part.append(byte)
                if byte:
                    continue
                frame, part = part, bytearray()
                raw = unstuff(frame[:-1])
                if raw and time.time() - since > 2:
                    for rule in rules:
                        if not rule.wants(way, raw):
                            continue
                        print("%.1f %s %s %c %s" % (time.time() - start, way, rule.what,
                                                    raw[0], raw[1:7].hex(" ")), flush=True)
                        spot = pick.randrange(len(frame))
                        if rule.what == "drop":
                            frame = bytearray()
                        elif rule.what == "lose":
                            del frame[spot]
                        else:
                            frame[spot] ^= pick.randrange(1, 256)
                        break
                out += frame
            if out:
                dst.write(out)
                await dst.drain()
    except ConnectionError:
        pass
    finally:
        dst.close()


async def handle(cli_in, cli_out):
    srv_in, srv_out = await asyncio.open_connection("127.0.0.1", int(sys.argv[2]))
    await asyncio.gather(pipe("up", cli_in, srv_out), pipe("down", srv_in, cli_out))


async def main():
    srv = await asyncio.start_server(handle, "127.0.0.1", int(sys.argv[1]))
    async with srv:
        await srv.serve_forever()


asyncio.run(main())
