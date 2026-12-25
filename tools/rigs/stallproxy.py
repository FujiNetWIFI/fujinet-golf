#!/usr/bin/env python3
"""stallproxy.py LISTEN_PORT SERVER_PORT AT SECONDS -- a TCP proxy that holds
what each client sends, once, from AT seconds after it connects for SECONDS
(then passes it on, late). Held over a shot, the client's D for a segment
comes too late: the server gives up on it (the script's length and 4 s)
and goes on, so the client gets the next state and the field where it
waited for a segment. It must drop the shot and resync (R).
AT may be `shotN`: from the moment the server sends the Nth SCRIPT whose
last segment is still to come (the client cannot credit it: the server has
to give up on it), or the Nth of any kind if one message holds it all."""
import asyncio
import sys
import time


hold = {"from": None}                   # when the holding starts


def unstuff(frame):
    """COBS, one frame without its 0."""
    out, pos = bytearray(), 0
    while pos < len(frame):
        code = frame[pos]
        out += frame[pos + 1:pos + code]
        pos += code
        if code < 0xFF and pos < len(frame):
            out.append(0)
    return bytes(out)


class Shots:
    """The server's frames, watched for the Nth shot's first SCRIPT."""

    def __init__(self, nth):
        self.left, self.part, self.sid = nth, bytearray(), None

    def feed(self, data):
        for byte in data:
            if byte:
                self.part.append(byte)
                continue
            frame, self.part = unstuff(bytes(self.part)), bytearray()
            for pos in range(0, min(3, len(frame))):
                if frame[pos] == ord("S") and len(frame) > pos + 3:
                    if frame[pos + 1] != self.sid:
                        self.sid = frame[pos + 1]
                        self.left -= 1
                        if self.left == 0:
                            print("stallproxy: shot %d, flags %d: holding" % (self.sid, frame[pos + 3]), flush=True)
                            hold["from"] = time.monotonic()
                    break


async def pipe(r, w, hold_from=None, hold_for=0, shots=None):
    held = bytearray()
    try:
        while True:
            try:
                data = await asyncio.wait_for(r.read(4096), 0.05)
            except asyncio.TimeoutError:
                data = None
            now = time.monotonic()
            if shots and data:
                shots.feed(data)
            if hold_for and hold_from is None and hold["from"]:
                hold_from = hold["from"]
            holding = hold_from is not None and hold_from <= now < hold_from + hold_for
            if data == b"":
                break
            if data:
                held += data
            if held and not holding:
                if hold_from is not None and now >= hold_from + hold_for and hold_for:
                    print("stallproxy: released %d bytes" % len(held), flush=True)
                    hold_for = 0
                w.write(bytes(held))
                held.clear()
                await w.drain()
    except (ConnectionError, asyncio.CancelledError):
        pass
    finally:
        w.close()


async def handle(cr, cw):
    sr, sw = await asyncio.open_connection("127.0.0.1", int(sys.argv[2]))
    if sys.argv[3].startswith("shot"):
        shots = Shots(int(sys.argv[3][4:] or 1))
        await asyncio.gather(pipe(cr, sw, None, float(sys.argv[4])), pipe(sr, cw, shots=shots))
        return
    at = time.monotonic() + float(sys.argv[3])
    print("stallproxy: a client; holding its bytes in %s s for %s s" % (sys.argv[3], sys.argv[4]), flush=True)
    await asyncio.gather(pipe(cr, sw, at, float(sys.argv[4])), pipe(sr, cw))


async def main():
    srv = await asyncio.start_server(handle, "127.0.0.1", int(sys.argv[1]))
    async with srv:
        await srv.serve_forever()


asyncio.run(main())
