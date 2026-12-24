#!/usr/bin/env python3
"""cutproxy.py -- a proxy in front of the rig's server that drops the link once.

    tools/a2rig/cutproxy.py [LISTEN [SERVER [AT]]]

Listens on LISTEN (9915), passes every connection on to 127.0.0.1:SERVER
(9914), and AT seconds (40) after the first one came, hangs both its ends
up: once. What connects after that is passed on untouched: the client's
redial. For tools/a2rig/rig.sh's EXTRA, with ROOM pointing here:

    EXTRA="python3 tools/a2rig/cutproxy.py" ROOM='tcp://127.0.0.1:9915/?table=dev1' \\
        tools/a2rig/rig.sh tools/a2rig/scripts/cut.txt OUT
"""
import socket
import sys
import threading
import time


def pump(a, b):
    try:
        while True:
            d = a.recv(4096)
            if not d:
                break
            b.sendall(d)
    except OSError:
        pass
    for s in (a, b):
        try:
            s.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass


def main():
    listen = int(sys.argv[1]) if len(sys.argv) > 1 else 9915
    server = int(sys.argv[2]) if len(sys.argv) > 2 else 9914
    at = float(sys.argv[3]) if len(sys.argv) > 3 else 40
    ls = socket.socket()
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ls.bind(("127.0.0.1", listen))
    ls.listen(8)
    first = True
    while True:
        c, _ = ls.accept()
        s = socket.create_connection(("127.0.0.1", server))
        print("connection %s" % ("(to be cut in %g s)" % at if first else "passed on"), flush=True)
        threading.Thread(target=pump, args=(c, s), daemon=True).start()
        threading.Thread(target=pump, args=(s, c), daemon=True).start()
        if first:
            first = False

            def cut(c=c, s=s):
                time.sleep(at)
                print("cut", flush=True)
                for k in (c, s):
                    try:
                        k.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
            threading.Thread(target=cut, daemon=True).start()


if __name__ == "__main__":
    main()
