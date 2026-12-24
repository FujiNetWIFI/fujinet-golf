#!/usr/bin/env python3
"""uart-real.py CORE -- make a copy of fujinet-go-h89-desktop's console
serial port and terminal behave as the real ones do where the client leans
on it, when H89_UART_REAL is set (tools/h89rig/pace/mkrunner.sh):

  - the 8250's transmitter is free again a character time after a byte,
    by its divisor (the desktop's: always 9600 baud's);
  - it interrupts when its holding register empties, if asked (IER bit 1),
    and says so in IIR, as a real one does: the client's bytes then leave
    one behind the other with nobody watching the line;
  - the terminal takes ESC r (the baud rate: the next character, A-M), as
    the H19's own firmware does (tools/h89rig/baud runs that firmware).

CORE is the copy's core folder."""
import os
import sys

core = sys.argv[1]


def patch(path, pairs):
    name = os.path.join(core, path)
    text = open(name).read()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit("uart-real.py: %s is not the source this was written for: %r" % (path, old[:60]))
        text = text.replace(old, new)
    open(name, "w").write(text)


patch("v89/INS8250.h", [
    ("    void reset() override;\n", """    void reset() override;

    /// (FujiNet Golf's rig) the transmitter's interrupt, when its time comes
    void poll();
"""),
    ("    unsigned long     lastTransmit;\n", """    unsigned long     lastTransmit;

    // (FujiNet Golf's rig)
    bool               thrIrq_m     = false; // the transmitter's interrupt is pending
    bool               thrArmed_m   = false; // a byte went: the interrupt when it has left
    unsigned long long charCycles_m = 2133;  // a character's time on the line
    bool               thre() const;
"""),
])

patch("v89/INS8250.cpp", [
    ('#include "SerialPortDevice.h"\n', '''#include "SerialPortDevice.h"

#include <cstdlib>

namespace
{
// (FujiNet Golf's rig: tools/h89rig/pace/uart-real.py)
const bool real_c = std::getenv("H89_UART_REAL") != nullptr;
}

bool
INS8250::thre() const
{
    return (WallClock::instance()->getClock() - lastTransmit) > (real_c ? charCycles_m : 2133);
}

void
INS8250::poll()
{
    if (real_c && thrArmed_m && thre())
    {
        thrArmed_m = false;
        if (saveIER & IER_TransmitHoldingEmpty)
        {
            thrIrq_m = true;
            raiseInterrupt();
        }
    }
}
'''),
    ("""                        rxByteAvail             = false;
                        receiveInterruptPending = false;
                        lowerInterrupt();
""", """                        rxByteAvail             = false;
                        receiveInterruptPending = false;
                        if (!thrIrq_m)
                        {
                            lowerInterrupt();
                        }
"""),
    ("""                if (receiveInterruptPending)
                {
                    val = IIR_DataAvailable;
                }
                else
                {
                    val = IIR_NoInterruptPending;
                }
""", """                if (receiveInterruptPending)
                {
                    val = IIR_DataAvailable;
                }
                else if (thrIrq_m)
                {
                    // read as the source, the transmitter's interrupt is taken back
                    val      = IIR_TransmitterEmpty;
                    thrIrq_m = false;
                    lowerInterrupt();
                }
                else
                {
                    val = IIR_NoInterruptPending;
                }
"""),
    ("""                if ((WallClock::instance()->getClock() - lastTransmit) > 2133)
                {
                    val |= LSB_THRE;
                }
""", """                if (thre())
                {
                    val |= LSB_THRE;
                }
"""),
    ("""                        device_m->receiveData(val);
                        lastTransmit = WallClock::instance()->getClock();
""", """                        device_m->receiveData(val);
                        lastTransmit = WallClock::instance()->getClock();
                        if (real_c)
                        {
                            thrArmed_m = true;
                            if (thrIrq_m)
                            {
                                thrIrq_m = false;
                                if (!receiveInterruptPending)
                                {
                                    lowerInterrupt();
                                }
                            }
                        }
"""),
    ("""                    unsigned int div;
                    lsBaudDiv = val;
                    div       = (msBaudDiv << 8) | (lsBaudDiv);

                    if (div)
                    {
                        baud_m = 115200 / div;
                    }
""", """                    unsigned int div;
                    lsBaudDiv = val;
                    div       = (msBaudDiv << 8) | (lsBaudDiv);

                    if (div)
                    {
                        baud_m       = 115200 / div;
                        charCycles_m = (unsigned long long) div * 160 * 2048000ULL / 1843200ULL;
                    }
"""),
    ("""                    saveIER = val;

                    if (val & IER_ReceiveData)
""", """                    saveIER = val;
                    if (real_c)
                    {
                        // asked for while the transmitter is free: it interrupts at once
                        if ((val & IER_TransmitHoldingEmpty) && thre())
                        {
                            thrArmed_m = false;
                            thrIrq_m   = true;
                            raiseInterrupt();
                        }
                        else if (!(val & IER_TransmitHoldingEmpty) && thrIrq_m)
                        {
                            thrIrq_m = false;
                            if (!receiveInterruptPending)
                            {
                                lowerInterrupt();
                            }
                        }
                    }

                    if (val & IER_ReceiveData)
"""),
    ("""                    msBaudDiv = val;
                    div       = (msBaudDiv << 8) | (lsBaudDiv);

                    if (div)
                    {
                        baud_m = 115200 / div;
                    }
""", """                    msBaudDiv = val;
                    div       = (msBaudDiv << 8) | (lsBaudDiv);

                    if (div)
                    {
                        baud_m       = 115200 / div;
                        charCycles_m = (unsigned long long) div * 160 * 2048000ULL / 1843200ULL;
                    }
"""),
])

patch("machine/H19Terminal.cpp", [
    ('#include <cstdio>\n', '''#include <cstdio>
#include <cstdlib>
'''),
    ("""H19Terminal::notification(unsigned int cycleCount)
{
""", """H19Terminal::notification(unsigned int cycleCount)
{
    if (uart_m)
    {
        uart_m->poll(); // (FujiNet Golf's rig: the 8250's transmitter interrupt)
    }
"""),
    ("""    // mask off the high bit just in case, the real H19 would not have it set.
    ch &= 0x7f;
""", """    // mask off the high bit just in case, the real H19 would not have it set.
    ch &= 0x7f;

    // (FujiNet Golf's rig: ESC r, the baud rate, is the next character, A-M, as the
    // H19's firmware takes it: its low four bits are the switches' code)
    static const bool realUart = std::getenv("H89_UART_REAL") != nullptr;
    static bool       baudNext = false;
    if (baudNext)
    {
        baudNext = false;
        if (ch >= 'A' && ch <= 'M')
        {
            baud_m       = baudTable[ch & 0x0f];
            charCycles_m = deviceHz_c * 10 / baud_m;
        }
        return;
    }
    if (realUart && mode_m == Escape && !ansiMode_m && ch == 'r')
    {
        baudNext = true;
        mode_m   = Normal;
        return;
    }
"""),
])
print("uart-real.py: patched")
