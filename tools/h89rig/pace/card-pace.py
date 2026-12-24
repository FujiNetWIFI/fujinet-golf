#!/usr/bin/env python3
"""card-pace.py FujiNetCard.cpp -- make a copy of fujinet-go-h89-desktop's
emulated FujiNet card answer at a real card's pace when H89_CARD_ESP32_PACE
is set (tools/h89rig/pace/mkrunner.sh says why). After the program reads a
reply byte: if that byte had waited 2 ms or less, the next is there 20
cycles later (the ESP32 was still spinning); if longer, at the next 10 ms
tick."""
import sys

name = sys.argv[1]
text = open(name).read()


def sub(old, new):
    global text
    if text.count(old) != 1:
        sys.exit("card-pace.py: the card's source is not the one this was written for: %r" % old[:50])
    text = text.replace(old, new)


sub("namespace\n{\n", """namespace
{
// (FujiNet Golf's rig: the real card's pace)
const bool               pace_c     = std::getenv("H89_CARD_ESP32_PACE") != nullptr;
const unsigned long long paceSpin_c = 4096;  // 2 ms of 2.048 MHz
const unsigned long long paceTick_c = 20480; // 10 ms
unsigned long long       paceNow, paceIbfAt, paceNext;
""")
sub("""            BYTE val = inLatch_m;
            ibf_m    = false;
            fillInput();
""", """            BYTE val = inLatch_m;
            if (pace_c && ibf_m)
            {
                paceNext = (paceNow - paceIbfAt <= paceSpin_c) ? paceNow + 20
                                                               : (paceNow / paceTick_c + 1) * paceTick_c;
            }
            ibf_m = false;
            fillInput();
""")
sub("""    if (ibf_m || !mode2() || !pipe_m)
    {
        return;
    }
    uint8_t b;
    if (rawpipe_get(pipe_m, &b))
    {
        inLatch_m = b;
        ibf_m     = true;
""", """    if (ibf_m || !mode2() || !pipe_m)
    {
        return;
    }
    if (pace_c && paceNow < paceNext)
    {
        return;
    }
    uint8_t b;
    if (rawpipe_get(pipe_m, &b))
    {
        inLatch_m = b;
        ibf_m     = true;
        paceIbfAt = paceNow;
""")
sub("""FujiNetCard::notification(unsigned int cycleCount)
{
    sincePoll_m += cycleCount;
""", """FujiNetCard::notification(unsigned int cycleCount)
{
    sincePoll_m += cycleCount;
    paceNow     += cycleCount;
""")
if "#include <cstdlib>" not in text:
    text = text.replace("#include", "#include <cstdlib>\n#include", 1)
open(name, "w").write(text)
