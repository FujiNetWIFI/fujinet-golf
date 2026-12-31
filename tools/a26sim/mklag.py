#!/usr/bin/env python3
"""mklag.py CartFUJI.cxx OUT -- Stella's FujiNet cartridge with the real
one's sense of time. Stella draws a row or runs a blit inside the store that
asks for it; the cartridge's core0 does it afterwards, one job at a time
(fuji_cart.c's fuji_cart_service_deferred), never while a transaction is
out, and then rewrites the 36-column kernel's code a row at a time. A client
that wants more of a frame than that leaves passes in Stella and shows
nothing on a console. Rig only (build.sh LAG=1 makes vprobe-lag of it).

Env, in 6507 cycles (0, the default: at once):
  FNLAG_INIT   turning the 36 columns on (k36_init: 446,000 instructions
               counted under qemu-arm, 1.8 ms at 250 MHz and one a clock:
               2100 cycles at the very least, 3000 to 4000 likely)
  FNLAG_STEP   one row's code (33,000 instructions: 160 to 300 cycles)
  FNLAG_JOB    any other row or blit
and in milliseconds, for the link:
  FNLAG_TXN    every transaction,  FNLAG_OPEN  a network OPEN besides
"""
import sys

src = open(sys.argv[1]).read()


def swap(old, new, count=1):
    global src
    if src.count(old) != count:
        sys.exit("mklag: %d of %r" % (src.count(old), old[:60]))
    src = src.replace(old, new)


swap('#include "vcs_render.hxx"\n', '''#include "vcs_render.hxx"
#include <chrono>
#include <cstdlib>
#include <thread>

namespace {
  struct Lag {
    uInt64 init, step, job;
    int txn, open;
    bool render{false}, blit{false}, running{false};
    int kind{0};
    uInt8 xform{0};
    uInt64 done{0};
    static uInt64 num(const char* name) {
      const char* text = std::getenv(name);
      return text ? std::strtoull(text, nullptr, 10) : 0;
    }
    Lag() : init{num("FNLAG_INIT")}, step{num("FNLAG_STEP")}, job{num("FNLAG_JOB")},
            txn{static_cast<int>(num("FNLAG_TXN"))}, open{static_cast<int>(num("FNLAG_OPEN"))} { }
  } lag;
}
''')

# the two jobs' bodies move out of the store into runJob()
start = src.index("    case VCS_EV_TEND:\n")
mid = src.index("    case VCS_EV_BLIT:\n", start)
end = src.index("    case VCS_EV_ARMED:\n", mid)


def body(text, head):
    text = text[len(head):].rstrip()
    if not text.endswith("break;"):
        sys.exit("mklag: a case without its break")
    return text[:-len("break;")]


tend = body(src[start:mid], "    case VCS_EV_TEND:\n")
blit = body(src[mid:end], "    case VCS_EV_BLIT:\n")
steps = blit.count("k36_build(&myK36, myK36Code);") + tend.count("k36_build(&myK36, myK36Code);")
if steps < 6:
    sys.exit("mklag: the builds moved")
tend = tend.replace("k36_build(&myK36, myK36Code);", "")
blit = blit.replace("k36_build(&myK36, myK36Code);", "").replace("evB", "lag.xform")
src = (src[:start] + '''    case VCS_EV_TEND:
      lag.render = true;
      LAGRUN();
      break;

    case VCS_EV_BLIT:
      lag.blit = true;
      lag.xform = evB;
      LAGRUN();
      break;

''' + src[end:])

# core0's loop, looked at on every access: a job is taken when the one before
# it is done, and its result shows when its time is up. (Macros: the class's
# header, which other objects share, stays as it is.)
macro = '''
#define LAGRUN() do {                                                        \\
    const uInt64 now = mySystem ? mySystem->cycles() : 0;                    \\
    if(lag.done > now + 100000) lag.done = now;                              \\
    for(;;) {                                                                \\
      if(lag.running) {                                                      \\
        if(now < lag.done) break;                                            \\
        lag.running = false;                                                 \\
        if(lag.kind == 0) { LAGTEND }                                        \\
        else if(lag.kind == 1) { LAGBLIT }                                   \\
        else k36_build_step(&myK36, myK36Code);                              \\
      }                                                                      \\
      if(myTxnInFlight.load(std::memory_order_relaxed) ||                    \\
         myQueueHead.load(std::memory_order_relaxed) !=                      \\
         myQueueTail.load(std::memory_order_relaxed)) {                      \\
        lag.done = now;                                                      \\
        break;                                                               \\
      }                                                                      \\
      const uInt64 from = std::max(lag.done, lag.asked);                     \\
      if(lag.render) { lag.render = false; lag.kind = 0; lag.done = from + lag.job; } \\
      else if(lag.blit) {                                                    \\
        lag.blit = false; lag.kind = 1;                                      \\
        lag.done = from + ((lag.xform == FN_BLIT_K36 && (myMem.blit_src & 0xFF) && !myMem.k36) \\
                           ? lag.init : lag.job);                            \\
      }                                                                      \\
      else if(myMem.k36 && (myK36.dirty || myK36.stale)) { lag.kind = 2; lag.done = from + lag.step; } \\
      else break;                                                            \\
      lag.running = true;                                                    \\
    }                                                                        \\
  } while(0)
'''


def flat(text):
    out = []
    for line in text.splitlines():
        line = line.split("//")[0].rstrip()
        if line:
            out.append(line)
    return " ".join(out)


swap("    int kind{0};\n", "    int kind{0};\n    uInt64 asked{0};\n")
src = src.replace("      lag.render = true;\n", "      lag.asked = mySystem ? mySystem->cycles() : 0;\n      lag.render = true;\n")
src = src.replace("      lag.blit = true;\n", "      lag.asked = mySystem ? mySystem->cycles() : 0;\n      lag.blit = true;\n")
spot = src.index("// - - -", src.index("CartridgeFUJI* s_fuji{nullptr};"))
src = (src[:spot] + "#define LAGTEND " + flat(tend) + "\n#define LAGBLIT " + flat(blit) + macro + "\n" + src[spot:])

ready = "  if(myPublishReady.load(std::memory_order_acquire)) [[unlikely]]\n    drainPublished();\n"
swap(ready, ready + "  LAGRUN();\n", 3)

swap("  const fb_status_t status =\n", '''  if(lag.txn || (lag.open && device >= 0x71 && device <= 0x78 && command == 'O'))
    std::this_thread::sleep_for(std::chrono::milliseconds(
      lag.txn + ((device >= 0x71 && device <= 0x78 && command == 'O') ? lag.open : 0)));
  const fb_status_t status =
''')
open(sys.argv[2], "w").write(src)
