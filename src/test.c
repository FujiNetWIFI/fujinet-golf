/*
 * test.c -- offline test scenes (TEST=1 builds, tools/atarisim/refcheck.py):
 * the fixture's scenes (`make fixture`: refview -fixture) fed to the
 * picture's decoder the way the link feeds them, so the rig can hold this
 * machine's picture memory to the server's. Nothing of it is in the game.
 *
 * A test build waits at start-up for the rig to poke test_scene (a button
 * goes on to the game): 1-4 a scene; +16: then the fixture's drive is played
 * over it. Then test_bar and test_cur show the swing gauge.
 */
#ifdef TEST_SCENES
#include <string.h>
#include "game.h"
#include "plat.h"
#include "input.h"
#ifdef __CC65__
#pragma rodata-name (push, "FIXTURE")   /* (its own segment: the 5200 keeps it in the main ROM) */
#endif
#include "fixture.h"                    /* (this machine's: its own on the include path) */
#ifdef __CC65__
#pragma rodata-name (pop)
#endif

uint8_t test_scene, test_done;
uint8_t test_bar, test_cur = 0x80;      /* the rig's: the gauge filled test_bar - 1 rows, its mark at test_cur */

void test_check(void)
{
    uint16_t t, off, len;
    uint8_t n, k;
    const uint8_t *p;
    (void)t;
    while (!test_scene) {               /* the rig's poke; a button: the game */
        tick();
        if (ev_btn || ev_key != KEY_NONE)
            return;
    }
    n = (test_scene & 15) - 1;
    if (n >= FX_SCENES)
        n = 0;
    hud_text(0, 1, "TEST SCENE");
    view_show();
    p = fx_scenes[n];
    len = fx_lens[n];
    view_begin(n + 1);
    for (off = 0; off < len; off += k) {        /* a frame's worth a pass */
        k = len - off > 121 ? 121 : (uint8_t)(len - off);
        view_feed(p + off, k);
        tick();
    }
    memset(st, 0, STATE_LEN);
    st[O_PHASE] = PH_PLAY;
    st[O_SV] = view_sv;
    st[O_SUBJECT] = st[O_SEAT] = NONE;
    play_enter();
    if (test_scene & 16) {
        memcpy(script, fx_script, sizeof(fx_script));
        seg_ready = 1;
    }
    test_done = 1;
    for (;;) {
        tick();
        play_frame();
        if (test_bar)
            pm_bar(test_bar - 1, test_cur);
        else
            pm_bar_off();
        if (!seg_ready && (test_scene & 16))
            test_done = 2;              /* the script has ended */
    }
}
#else
void test_check(void) {}
#endif
