/*
 * cvcart.c -- the FujiNet ColecoVision cartridge for tmsrun's `cvnet`: the
 * firmware's own mailbox, codec and mapper (fujinet-firmware's pico/common
 * and pico/coleco, compiled in from $FW: tools/tmssim/Makefile) behind
 * adamcore's cartridge hook, its frames over TCP to a fujinet-pc's BoIP
 * listener ($FUJINET_TCP, default 127.0.0.1:9995). It is MAME's device
 * (pico/coleco/emu/fujinet.cpp) in C: the console runs the code the
 * cartridge ships, on the core that has the VDP timing guard.
 *
 * The TCP round trip is synchronous: a transaction is answered inside the
 * read that posted it, in no emulated time. The real cartridge takes real
 * time. $TMSRUN_CARTLAG=N holds every byte the mailbox publishes for N
 * frames (the reply and its ACKSEQ together), so a client that looked for
 * its answer too soon is caught here and not on a console.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "adamcore.h"
#include "fuji_mailbox.h"
#include "fujimail.h"
#include "colmap.h"
#include "fuji_cfg.h"
#include "fujitcp.h"

void cvcart_install(adamcore *c, const uint8_t *rom, size_t n);
void cvcart_frame(void);

static uint8_t window[COLMAP_WINDOW], staged[COLMAP_WINDOW];
static uint8_t *image, *staged_image;       /* a banked image, whole (the firmware's RAM store) */
static size_t image_n, staged_image_n;
static struct { uint8_t *b; size_t n, cap; } rx[2];
static colmap_plan_t staged_plan;
static colmap_serve_t serve;
static const uint8_t *base;
static colmap_kind_t pending_hint = COLMAP_KIND_AUTO;
static bool mailbox_live, have_staged, staged_claims, swap_armed, painted;
static const uint8_t *rom0;
static size_t rom0_n;

/* ---- the lag ---- */
#define LAG_MAX 8192
static struct { uint64_t due; uint16_t off; uint8_t v; } lagq[LAG_MAX];
static unsigned lag_head, lag_n;
static uint64_t lag_frames, now_frame;

static void put(unsigned off, uint8_t v)
{
    off &= COLMAP_WINDOW - 1;
    window[off] = v;
    /* an APPBANK client's home window is its image's first 32K, live or staged */
    if (serve.kind == COLMAP_APPBANK && image_n >= COLMAP_WINDOW)
        image[off] = v;
    if (have_staged && staged_claims && staged_plan.kind == COLMAP_APPBANK)
        staged_image[off] = v;
    /* a staged claiming image gets the same publishes */
    if (have_staged && staged_claims)
        staged[off] = v;
}

static void c_poke(unsigned off, uint8_t v)
{
    if (!lag_frames || !painted || lag_n == LAG_MAX) {
        put(off, v);
        return;
    }
    lagq[(lag_head + lag_n) % LAG_MAX].due = now_frame + lag_frames;
    lagq[(lag_head + lag_n) % LAG_MAX].off = (uint16_t)off;
    lagq[(lag_head + lag_n) % LAG_MAX].v = v;
    ++lag_n;
}

/* a frame has passed: what is due is published */
void cvcart_frame(void)
{
    ++now_frame;
    while (lag_n && lagq[lag_head].due <= now_frame) {
        put(lagq[lag_head].off, lagq[lag_head].v);
        lag_head = (lag_head + 1) % LAG_MAX;
        --lag_n;
    }
}

/* ---- the mailbox's port ---- */
static bool c_link_up(void)
{
    return fujitcp_active();
}

static uint8_t c_stream_open(int stream, uint32_t size)
{
    uint8_t err = stream == FN_STREAM_ROM ? colmap_gate(size) : 0;
    if (err)
        return err;
    rx[stream & 1].n = 0;
    return 0;
}

static void c_stream_write(int stream, const uint8_t *chunk, unsigned len)
{
    if (rx[stream & 1].n + len > rx[stream & 1].cap) {
        rx[stream & 1].cap = (rx[stream & 1].n + len) * 2 + 4096;
        rx[stream & 1].b = realloc(rx[stream & 1].b, rx[stream & 1].cap);
        if (!rx[stream & 1].b) { perror("cvcart"); exit(1); }
    }
    memcpy(rx[stream & 1].b + rx[stream & 1].n, chunk, len);
    rx[stream & 1].n += len;
}

static uint8_t c_stream_close(int stream, uint32_t got, bool aborted)
{
    colmap_plan_t plan;
    colmap_kind_t hint;
    uint8_t *b = rx[stream & 1].b;
    size_t n = rx[stream & 1].n;
    (void)got;
    rx[stream & 1].n = 0;
    if (stream == FN_STREAM_CFG) {
        /* the .cfg's mapper= tells Activision and SGC carts from MegaCarts of the same size */
        fuji_cfg_t cfg;
        fuji_cfg_open(&cfg);
        fuji_cfg_write(&cfg, b, (unsigned)n);
        fuji_cfg_close(&cfg, aborted);
        pending_hint = colmap_kind_named(fuji_cfg_mapper(&cfg));
        return 0;
    }
    if (stream != FN_STREAM_ROM)
        return 0;
    hint = pending_hint;
    pending_hint = COLMAP_KIND_AUTO;
    if (aborted)
        return 0;
    if (!n || colmap_plan(b, (uint32_t)n, hint, &plan) != COLMAP_OK)
        return FN_BOOT_ERR_NOMAP;
    free(staged_image);
    staged_image = NULL;
    staged_image_n = 0;
    if (colmap_serves_window(&plan)) {
        colmap_apply(b, &plan, staged);
    } else {
        staged_image = malloc(n);
        if (!staged_image) { perror("cvcart"); exit(1); }
        memcpy(staged_image, b, n);
        staged_image_n = n;
        memcpy(staged, staged_image, sizeof staged);
    }
    staged_plan = plan;
    staged_claims = plan.mailbox_ok;
    have_staged = true;
    fprintf(stderr, "cvcart: staged a %zu-byte image (%s)\n", n, colmap_kindname(plan.kind));
    return 0;
}

static void c_arm_swap(void)
{
    if (have_staged)
        swap_armed = true;
}

static void c_on_txn(const fujimail_txn_t *t)
{
    fprintf(stderr, "cvcart: frame %llu dev=%02X cmd=%02X nparam=%u txlen=%u seq=%u -> err=%d reply=%02X rxlen=%u",
            (unsigned long long)now_frame, t->device, t->command, t->nparam, t->txlen, t->seq, t->status,
            t->reply_cmd, t->rxlen);
    if (t->command == 'S' && t->rxlen >= 4 && t->rx)
        fprintf(stderr, " (waiting %u, connected %u, error %u)", t->rx[0] | t->rx[1] << 8, t->rx[2], t->rx[3]);
    fprintf(stderr, "\n");
}

static fujimail_port_t port = {
    c_poke, c_link_up, fujitcp_transact, fujitcp_send_bare,
    c_stream_open, c_stream_write, c_stream_close, c_arm_swap,
    NULL, NULL, NULL, NULL, NULL,
};

static void apply_serving(const colmap_plan_t *plan)
{
    colmap_serve_reset(plan, &serve);
    base = colmap_serves_window(plan) ? window : image;
}

static void do_swap(void)
{
    memcpy(window, staged, sizeof window);
    free(image);
    image = staged_image;
    image_n = staged_image_n;
    staged_image = NULL;
    staged_image_n = 0;
    apply_serving(&staged_plan);
    swap_armed = false;
    have_staged = false;
    mailbox_live = staged_claims;
    if (mailbox_live)
        fujimail_paint();
    fprintf(stderr, "cvcart: swapped in the staged image (%s); mailbox %s\n",
            colmap_kindname(staged_plan.kind), mailbox_live ? "kept" : "off");
}

/* ---- adamcore's cartridge hook ---- */
static uint8_t cv_read(void *ud, uint16_t off, int commit)
{
    int32_t addr;
    uint8_t data;
    (void)ud;
    off &= COLMAP_WINDOW - 1;
    /* where the cart stops driving, an undriven bus */
    if (colmap_tristate(&serve, off))
        return 0xFF;
    addr = colmap_serve(&serve, off, commit != 0);
    data = addr < 0 ? 0xFF : base[addr];
    if (commit && off >= FN_H_REGSEL) {
        if (off == FN_H_REGSEL + FN_HOT_SWAP) {
            if (swap_armed)
                do_swap();
        } else if (colmap_bank_select(&serve, off)) {
            /* an APPBANK page select; the next read sees the page */
        } else if (mailbox_live) {
            fujimail_read_hotspot(off);
        }
    }
    return data;
}

static void cv_write(void *ud, uint16_t off, uint8_t v)
{
    (void)ud;
    off &= COLMAP_WINDOW - 1;
    /* on the real port a write looks like a read */
    colmap_serve_write(&serve, off, v);
    (void)colmap_serve(&serve, off, true);
}

static void cv_reset(void *ud)
{
    colmap_plan_t plan, flat = { COLMAP_WINDOW, COLMAP_FLAT, false, 0 };
    (void)ud;
    memset(window, 0xFF, sizeof window);
    memset(staged, 0xFF, sizeof staged);
    colmap_serve_reset(&flat, &serve);
    base = window;
    if (rom0 && colmap_plan(rom0, (uint32_t)rom0_n, COLMAP_KIND_AUTO, &plan) == COLMAP_OK) {
        if (colmap_serves_window(&plan)) {
            colmap_apply(rom0, &plan, window);
        } else {
            image = malloc(rom0_n);
            if (!image) { perror("cvcart"); exit(1); }
            memcpy(image, rom0, rom0_n);
            image_n = rom0_n;
        }
        apply_serving(&plan);
        mailbox_live = plan.mailbox_ok;
    } else {
        mailbox_live = false;
    }
    if (!mailbox_live) {
        fprintf(stderr, "cvcart: the image carries no claim signature: the mailbox is dead\n");
        return;
    }
    if (getenv("TMSRUN_CARTLOG"))
        port.on_txn = c_on_txn;
    if (getenv("TMSRUN_CARTLAG"))
        lag_frames = strtoull(getenv("TMSRUN_CARTLAG"), NULL, 0);
    fujimail_init(&port);
    if (fujitcp_init(NULL) != 0)
        fprintf(stderr, "cvcart: no fujinet-pc at $FUJINET_TCP (127.0.0.1:9995)\n");
    fujimail_paint();
    painted = true;
}

static const adamcore_cart_ops ops = { cv_read, cv_write, cv_reset };

void cvcart_install(adamcore *c, const uint8_t *rom, size_t n)
{
    rom0 = rom;
    rom0_n = n;
    adamcore_set_cart_ops(c, &ops, NULL);
}
