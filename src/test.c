/*
 * test.c -- offline test scenes (TEST=1 builds, tools/atarisim/refcheck.py):
 * the fixture's scenes (`make fixture`: refview -fixture) fed to the
 * picture's decoder the way the link feeds them, so the rig can hold this
 * machine's picture memory to the server's. Nothing of it is in the game.
 *
 * A test build waits at start-up for the rig to poke test_scene (a button
 * goes on to the game): 1-4 a scene; +16: then the fixture's drive is played
 * over it; +32: it is our shot (the aim mark, the gauge: the rig's stick).
 * 64: no scene, every sound in turn, a second and a half apart (the shot's
 * by their numbers, then the screens'). After a scene, test_bar and
 * test_cur show the swing gauge. 96 (the Atari's, TEST_DLI): a text screen,
 * its rows in every palette in turn, for the display interrupts' test
 * (tools/atarisim/dlicheck.py); +128: any of them with POKEY's timer
 * interrupting as the serial port does in a game (tmix.s).
 */
#ifdef TEST_SCENES
#include <string.h>
#include "game.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#ifdef __CC65__
#pragma rodata-name (push, "FIXTURE")   /* (its own segment: the 5200 keeps it in the main ROM) */
#endif
#include "fixture.h"                    /* (this machine's: its own on the include path) */
#ifdef __CC65__
#pragma rodata-name (pop)
#endif

#ifdef __OSIC1P__
void __fastcall__ ovl_load(uint8_t overlay);
uint8_t test_pose;              /* the rig's: the golfer in this pose, 1 on */
uint8_t test_ready;
#endif
#ifdef APPLE2GS                 /* (src/apple2gs/gstest.c feeds them too) */
const unsigned char *const *const fx_all = fx_scenes;
const unsigned int *const fx_long = fx_lens;
#endif
#ifdef TEST_DLI
void test_irqs(void);
#endif
uint8_t test_scene, test_done;
uint8_t test_bar, test_cur = 0x80;      /* the rig's: the gauge filled test_bar - 1 rows, its mark at test_cur */

void test_check(void)
{
    uint16_t t, off, len;
    uint8_t n, k, barred = 0;
    const uint8_t *p;
    (void)t;
#ifdef __OSIC1P__
again:
    test_ready = 1;
#endif
    while (!test_scene) {               /* the rig's poke; a button: the game */
        tick();
#ifdef TEST_TOUR
        if (test_tour())
            return;
#endif
        if (ev_btn || ev_key != KEY_NONE)
            return;
    }
#ifdef __OSIC1P__                       /* (the fixture is the ROOM overlay's: src/osic1p/golf.cfg) */
    ovl_load(1);
    memcpy(script, fx_script, sizeof(fx_script));
#endif
#ifdef TEST_DLI
    if (test_scene & 128) {
        test_irqs();
        test_scene &= 127;
    }
    if (test_scene == 96) {
        scr_begin();
        for (n = 0; n < SCR_ROWS; ++n) {
            scr_row(n, n % (PAL_SEAT + 8));
            scr_text(n, 3, "FUJINET GOLF 0123456789 THE ROWS");
        }
        scr_show();
        test_done = 1;
        for (;;)
            tick();
    }
#endif
    if (test_scene == 64) {
        for (n = 1; n <= SND_ROLL + 5; ++n) {
            snd_cue(n <= SND_ROLL ? n : UI_TICK + (n - SND_ROLL - 1), 0);
            for (k = 0; k < 90; ++k)
                tick();
        }
        test_done = 3;
        for (;;)
            tick();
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
    if (test_scene & 32) {
        my_seat = st[O_SEAT] = st[O_SUBJECT] = 0;
        st[O_SUB] = SS_AIM;
        st[O_AIMX] = view_hdr[SN_AIMX];
        st[O_AIMX + 1] = view_hdr[SN_AIMX + 1];
    }
    play_enter();
    if (test_scene & 16) {
#ifndef __OSIC1P__
        memcpy(script, fx_script, sizeof(fx_script));
#endif
        seg_ready = 1;
    }
    test_done = 1;
    for (;;) {
        tick();
        play_frame();
#ifdef __OSIC1P__
        if (!test_scene) {              /* (the rig's next scene, without a boot) */
            test_done = barred = test_bar = test_pose = 0;
            my_seat = NONE;
            seg_ready = 0;
            goto again;
        }
        if (test_pose && view_hdr[SN_KIND] == SK_VIEW)
            pm_golfer(test_pose - 1, view_hdr[SN_BALLX], view_hdr[SN_BALLY]);
#endif
        if (test_bar) {                 /* the rig's gauge (never over the player's own: +32) */
            pm_bar(test_bar - 1, test_cur);
            barred = 1;
        } else if (barred) {
            pm_bar_off();
            barred = 0;
        }
        if (!seg_ready && (test_scene & 16))
            test_done = 2;              /* the script has ended */
    }
}
#else
void test_check(void) {}
#endif
