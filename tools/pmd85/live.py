#!/usr/bin/env python3
"""live.py -- the PMD 85 client against a server of its own, in the emulator.

    python3 tools/pmd85/live.py [options] [-- pmd85-headless's options and events]

Starts a private golfd, builds the client for
it (src/pmd85/build.sh, into build/pmd85-live/LABEL: r2r/ is not touched), and
runs it in fujinet-go-pmd85-desktop's pmd85-headless with its in-process
FujiNet, whose folders are the run's own: there are no appkeys at first. All of
it is in a network of its own (unshare), which has nothing but this: the
in-process FujiNet's port is a fixed one, and would else be shared with any
other emulator that runs here.
Events are the emulator's own (--key F:KEY, --type F:TEXT, --shot F:FILE ...).

    --seconds N      how long (60)
    --auto           the client plays its shots and passes the scorecards
    --scnmax N       room for so long a scene only
    --devset S       golfd's -devset (holes=3,bots=2,clock=0)
    --room ID        straight into this room, as PMD (the build's ROOM=), without
                     the title and the list; --watching: to watch
    --label L        so that several can run side by side
    --bot "ROOM NAME [golfbot's options]"   a golfbot too, after --bot-after s
    --garble N       a byte of every N that the server sends is another one
    --lose N         a byte of every N never comes
    --cut A,B        the link is cut at these seconds after it was made
    --every S        a picture every S seconds: build/pmd85-live/LABEL/shots/NNNN.png
    --watch A,B      variables (golf.map's) printed each second when they change
    --watch-every F  every F frames instead of 50, and the frame's number then
    --stay           keep the folders, and say where they are

At the end: the link's counters (bad frames, exchanges that failed, RESYNCs).
"""
import argparse
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
HEADLESS = os.environ.get("PMD85_HEADLESS", os.path.join(
    ROOT, "..", "fujinet-go", "fujinet-go-pmd85-desktop", "build", "core", "pmd85-headless"))
sys.path.insert(0, HERE)
from refcheck import memory  # noqa: E402


def relay(args, port, dest):
    """a bad line between the client and the server"""
    srv = socket.create_server(("127.0.0.1", port))
    cuts = [float(val) for val in args.cut.split(",") if val]
    begun = []

    def carry(src, dst, spoil):
        count = 0
        try:
            while data := bytearray(src.recv(4096)):
                if spoil:
                    out = bytearray()
                    for byte in data:
                        count += 1
                        if args.lose and count % args.lose == 0:
                            continue
                        out.append(byte ^ 0x15 if args.garble and count % args.garble == 0 else byte)
                    data = out
                dst.sendall(data)
        except OSError:
            pass
        for sock in (src, dst):
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass

    def serve():
        while True:
            cli, _ = srv.accept()
            far = socket.create_connection(("127.0.0.1", dest))
            if not begun:
                begun.append(time.time())
            for num, secs in enumerate(cuts):
                wait = begun[0] + secs - time.time()
                if wait > 0:
                    threading.Timer(wait, lambda one=far: one.shutdown(socket.SHUT_RDWR) if one.fileno() >= 0 else None).start()
                    break
            threading.Thread(target=carry, args=(cli, far, False), daemon=True).start()
            threading.Thread(target=carry, args=(far, cli, True), daemon=True).start()
    threading.Thread(target=serve, daemon=True).start()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=float, default=60)
    ap.add_argument("--auto", action="store_true")
    ap.add_argument("--scnmax", type=int, default=3072)
    ap.add_argument("--devset", default="holes=3,bots=2,clock=0")
    ap.add_argument("--room", default="")
    ap.add_argument("--watching", action="store_true")
    ap.add_argument("--label", default="0")
    ap.add_argument("--bot")
    ap.add_argument("--bot-after", type=float, default=0)
    ap.add_argument("--garble", type=int, default=0)
    ap.add_argument("--lose", type=int, default=0)
    ap.add_argument("--cut", default="")
    ap.add_argument("--every", type=float, default=0)
    ap.add_argument("--watch", default="SHOWN,PMODE,CMODE")
    ap.add_argument("--watch-every", type=int, default=50)
    ap.add_argument("--stay", action="store_true")
    ap.add_argument("rest", nargs="*")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pmd85-live-")
    port = dest = 9914
    if args.garble or args.lose or args.cut:
        port = 9915
        relay(args, port, dest)
    procs = []
    try:
        for name in ("golfd", "golfbot"):
            subprocess.run(["go", "build", "-o", os.path.join(tmp, name), "./cmd/" + name],
                           cwd=os.path.join(ROOT, "server"), check=True)
        build = os.path.join(ROOT, "build", "pmd85-live", args.label)
        out = os.path.join(build, "shots")
        env = dict(os.environ, SERVER=f"127.0.0.1:{port}", OUT=build, R2R=os.path.join(build, "out"),
                   AUTO="1" if args.auto else "0", SCNMAX=str(args.scnmax),
                   ROOM=args.room, WATCH="1" if args.watching else "0")
        got = subprocess.run(["bash", os.path.join(ROOT, "src", "pmd85", "build.sh")], env=env, capture_output=True, text=True)
        if got.returncode:
            sys.exit(got.stdout + got.stderr)
        syms = {}
        for line in open(os.path.join(build, "out", "golf.map")):
            hit = re.match(r"(\w+)\s*=\s*\$([0-9A-Fa-f]{4})", line)
            if hit:
                syms[hit.group(1)] = int(hit.group(2), 16)
        log = open(os.path.join(tmp, "golfd.log"), "w")
        procs.append(subprocess.Popen([os.path.join(tmp, "golfd"), "-stream", f"127.0.0.1:{dest}",
                                       "-devset", args.devset, "-seed", "1"], stdout=log, stderr=log))
        time.sleep(0.5)
        if args.bot:
            words = shlex.split(args.bot)
            cmd = [os.path.join(tmp, "golfbot"), *words[2:], f"127.0.0.1:{dest}", *words[:2]]
            procs.append(subprocess.Popen(["sh", "-c", f"sleep {args.bot_after}; exec {shlex.join(cmd)}"],
                                          stdout=log, stderr=log))
        frames = int(args.seconds * 50)
        cmd = [HEADLESS, "--load", os.path.join(build, "out", "golf.bin"), "--frames", str(frames + 10),
               "--fujinet-log", os.path.join(tmp, "fujinet.log")] + args.rest
        watch = [name for name in args.watch.split(",") if name in syms]
        marks = []
        for frame in range(args.watch_every // 2, frames, args.watch_every):
            for name in watch:
                cmd += ["--cmd", f"{frame}:mem {syms[name]:04X}h 1"]
            marks.append(frame)
        for name in ("NBAD", "NXFAIL", "NRES"):
            cmd += ["--cmd", f"{frames}:mem {syms[name]:04X}h 1"]
        shutil.rmtree(out, ignore_errors=True)
        os.makedirs(out)
        shots = []
        if args.every:
            step = int(args.every * 50)
            for idx, frame in enumerate(range(step, frames, step)):
                shots.append(os.path.join(out, f"{frame // 50:04d}.ppm"))
                cmd += ["--shot", f"{frame}:{shots[-1]}"]
        got = subprocess.run(["timeout", str(int(args.seconds) + 60), *cmd], capture_output=True, text=True)
        vals = [int(hit.group(2).split()[0], 16) for hit in
                (re.match(r"^([0-9A-F]{4})  ((?:[0-9A-F]{2} +)+)", line) for line in got.stdout.splitlines()) if hit]
        last = None
        for idx, frame in enumerate(marks):
            now = vals[idx * len(watch):(idx + 1) * len(watch)]
            if now != last and now:
                print((f"{frame // 50:4d} s  " if args.watch_every == 50 else f"{frame:5d}  ") + " ".join(f"{name}={val}" for name, val in zip(watch, now)))
            last = now
        ends = vals[len(marks) * len(watch):]
        print("bad frames, failed exchanges, resyncs:", ends, " exit", got.returncode)
        if got.returncode:
            print(got.stdout[-500:], got.stderr[-1500:])
        for name in os.listdir(out):
            if name.endswith(".ppm"):
                subprocess.run(["convert", os.path.join(out, name), os.path.join(out, name[:-3] + "png")])
                os.remove(os.path.join(out, name))
        log.flush()
        print(open(os.path.join(tmp, "golfd.log")).read()[-1500:])
        if args.stay:
            print("kept:", tmp)
    finally:
        for proc in procs:
            proc.terminate()
        for proc in procs:
            proc.wait()
        if not args.stay:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    if os.environ.get("PMD85_LIVE") != "1":
        os.execvpe("unshare", ["unshare", "-rn", "sh", "-c", 'ip link set lo up && exec "$@"', "sh",
                               sys.executable, *sys.argv], dict(os.environ, PMD85_LIVE="1"))
    main()
