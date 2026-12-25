#!/usr/bin/env python3
"""sndwav.py -- every sound of the Studio II client as a WAV, recorded from
MAME (the image's own player: src/studio2/src/test.inc's `test 2 ID`).

    sndwav.py OUTDIR

Builds the TEST image (build/studio2-snd); a run a sound, eight at a time,
each cut from its first beep into OUTDIR/NN-name.wav.
"""
import concurrent.futures
import os
import struct
import subprocess
import sys
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import mksnd  # noqa: E402


def record(img, lst, out, num, name, seconds):
    raw = os.path.join(out, "%02d.raw.wav" % num)
    env = dict(os.environ, S2SIM_WAV=raw, S2SIM_LST=lst, S2SIM_SECONDS="60")
    subprocess.run([sys.executable, os.path.join(TOP, "tools/s2sim/s2sim.py"), "-", os.path.join(out, "run%02d" % num), img],
                   input="test 2 %d\nwait %d\n" % (num, int(seconds * 60)), text=True, env=env, cwd=TOP,
                   capture_output=True, check=True)
    with wave.open(raw) as wav:
        rate, chans, count = wav.getframerate(), wav.getnchannels(), wav.getnframes()
        data = struct.unpack("<%dh" % (count * chans), wav.readframes(count))
    os.remove(raw)
    start = next((at // chans for at in range(0, len(data), chans) if abs(data[at]) > 1000), None)
    if start is None:
        return "%s: silent" % name
    data = data[max(0, start - rate // 50) * chans:]
    with wave.open(os.path.join(out, "%02d-%s.wav" % (num, name)), "wb") as wav:
        wav.setnchannels(chans)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(struct.pack("<%dh" % len(data), *data))
    last = max(at for at, val in enumerate(data) if abs(val) > 1000) / chans / rate
    return "%s: %.2f s" % (name, last)


def main():
    out = os.path.abspath(sys.argv[1])
    os.makedirs(out, exist_ok=True)
    build = os.path.join(TOP, "build", "studio2-snd")
    subprocess.run(["bash", os.path.join(TOP, "src/studio2/build.sh")], cwd=TOP, check=True,
                   capture_output=True, env=dict(os.environ, TEST="1", OUT=build, R2R=build))
    names = mksnd.IDS + ["mus_" + tune for tune in mksnd.TUNES]
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        jobs = [pool.submit(record, os.path.join(build, "golf.st2"), os.path.join(build, "golf.lst"), out, num, name,
                            36 if name.startswith("mus_") else 2) for num, name in enumerate(names) if name != "none"]
        for job in jobs:
            print(job.result())


if __name__ == "__main__":
    main()
