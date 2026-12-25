/*
 * nstrans.c -- the link to the server on the Master System: an N:TCP socket
 * on the FujiNet SMS cartridge, its mailbox driven by hand, never waited on
 * (the NES's src/nes/nstrans.c, which says why and how).
 *
 * The mailbox (fujinet-firmware pico/sms: fuji_mailbox.h) is at B000h-BFFFh
 * whatever is in slot 2: a register is set by a store to B500h + its number;
 * each store to B700h adds a byte to the request (each parameter its size,
 * then its value, low byte first; then the data). A sequence number
 * different from the last one acknowledged launches it; when ACKSEQ (B400h)
 * has caught up, the reply is at B000h, its length at B404h.
 *
 * Each step is one of: a WRITE of the frames queued (it goes first), else a
 * STATUS, whose reply says how many bytes wait and whether the socket is
 * up, and a READ of exactly that many. The open and the close are
 * fujinet-lib's (a wait, once). The time is the frame interrupt's count (60
 * a second), which counts on while a lib call waits.
 *
 * nst_frame takes the bytes up to a frame's end, undoes the COBS and checks
 * the Fletcher sum.
 */
#include <string.h>
#include "nstrans.h"
#include "fujinet-network.h"
#include "fujinet-sms.h"
#include "sms.h"
#include "plat.h"

#define MB_REPLY    ((volatile uint8_t *)0xB000)
#define MB_ACKSEQ   (*(volatile uint8_t *)0xB400)
#define MB_ERR      (*(volatile uint8_t *)0xB402)
#define MB_REPLYCMD (*(volatile uint8_t *)0xB403)
#define MB_RXLEN_LO (*(volatile uint8_t *)0xB404)
#define MB_RXLEN_HI (*(volatile uint8_t *)0xB405)

#define MB_REG(reg)   (*(volatile uint8_t *)(0xB500 + (reg)))
#define MB_TX       (*(volatile uint8_t *)0xB700)

/* the jiffies, 16 bits (the high byte read twice: a carry between the reads) */
static uint16_t jiffies(void)
{
    uint8_t hibyte, lobyte;
    do {
        hibyte = *((volatile uint8_t *)&frame_count + 1);
        lobyte = *(volatile uint8_t *)&frame_count;
    } while (hibyte != *((volatile uint8_t *)&frame_count + 1));
    return (uint16_t)hibyte << 8 | lobyte;
}

#define R_DEVICE   0x00
#define R_CMD      0x01
#define R_NPARAM   0x02
#define R_DATA_RST 0x05
#define R_SEQ      0x10

#define DEV_NET   0x71          /* N1: */
#define C_STATUS  0x53
#define C_READ    0x52
#define C_WRITE   0x57
#define ACK       0x06

#define WAIT_MAX   330          /* frames for a reply (the cart's own is 5 s) */
#define DOWN_AFTER 60           /* statuses saying the socket is shut */
#define WRITE_TRIES 10
#define RMAX 256                /* a read, at most (the server keeps < 192 unacknowledged) */
#define FMAX 136                /* an encoded frame, at most */
#define OMAX 64                 /* a frame we send, at most */
#define QMAX 96                 /* frames flushed, not yet written */

enum { T_IDLE, T_STATUS, T_READ, T_WRITE };

uint8_t nst_buf[FMAX];
uint8_t nst_taken;

static char dev[64];
static uint8_t state, down, wtries, seq, hold, held, is_open, lost, garbled;
static uint8_t stale;                       /* a request's number that timed out (0 none) */
static uint8_t rbuf[RMAX];
static uint16_t rlen, rpos, polled, started, want;
static uint8_t dlen, drem, dzero, dbad;     /* the frame being decoded */
static uint8_t obuf[OMAX], olen, oover;     /* the frame being put */
static uint8_t qbuf[QMAX], qlen;            /* frames flushed, not yet written */
static uint8_t tlen;                        /* how many of them the write going has */

/* A request goes: the registers, the parameter (a 16-bit one, when n16),
 * the data; then the launch. */
static void request(uint8_t cmd, uint8_t n16, uint16_t param, const uint8_t *data, uint8_t howmany)
{
    MB_REG(R_DATA_RST) = 0;
    MB_REG(R_DEVICE) = DEV_NET;
    MB_REG(R_CMD) = cmd;
    MB_REG(R_NPARAM) = 0;
    if (n16) {
        MB_TX = 2;
        MB_TX = (uint8_t)param;
        MB_TX = (uint8_t)(param >> 8);
        MB_REG(R_NPARAM) = 1;
    }
    while (howmany--)
        MB_TX = *data++;
    /* the cart's sequence, not ours: a console Reset doesn't reset it;
     * never the number of one that timed out (its reply may yet come, and
     * would be taken for this one's) */
    seq = MB_ACKSEQ + 1;
    if (!seq)
        seq = 1;
    if (seq == stale && !++seq)
        seq = 1;
    MB_REG(R_SEQ) = seq;
    started = jiffies();
}

/* 0 not done yet, 1 an ACK, 2 failed (or no answer in time). */
static uint8_t collect(void)
{
    if (MB_ACKSEQ != seq) {
        if ((uint16_t)(jiffies() - started) < WAIT_MAX)
            return 0;
        stale = seq;                    /* (no answer in time) */
        return 2;
    }
    return (MB_ERR == 0 && MB_REPLYCMD == ACK) ? 1 : 2;
}

static void start_write(void)
{
    request(C_WRITE, 1, tlen, qbuf, tlen);
    state = T_WRITE;
}

/* One look at the mailbox: what finished is taken, and the next call
 * started. */
static void step(void)
{
    uint8_t reg;
    uint16_t left;
    volatile uint8_t *source;

    if (state != T_IDLE) {
        reg = collect();
        if (reg == 0)
            return;                         /* still going */
        switch (state) {
        case T_STATUS:
            state = T_IDLE;
            if (reg != 1)
                break;
            if (MB_REPLY[2])                /* connected */
                down = 0;
            else if (down < 255)
                ++down;
            want = MB_REPLY[0] | (uint16_t)MB_REPLY[1] << 8;
            if (want && !hold) {
                if (want > RMAX)
                    want = RMAX;
                request(C_READ, 1, want, 0, 0);
                state = T_READ;
                return;
            }
            break;
        case T_READ:
            state = T_IDLE;
            if (reg == 1) {
                left = MB_RXLEN_LO | (uint16_t)MB_RXLEN_HI << 8;
                if (left > RMAX)
                    left = RMAX;
                source = MB_REPLY;
                for (rlen = 0; rlen < left; ++rlen)
                    rbuf[rlen] = source[rlen];
                rpos = 0;
            } else {
                garbled = 1;                /* the bytes are gone: the credit goes short */
            }
            return;                         /* (the bytes first) */
        case T_WRITE:
            state = T_IDLE;
            if (reg != 1 && !hold && ++wtries < WRITE_TRIES) {    /* (closing: no again) */
                start_write();              /* the same again */
                return;
            }
            if (reg != 1)
                lost = 1;
            qlen -= tlen;                   /* (frames flushed meanwhile stay) */
            memmove(qbuf, qbuf + tlen, qlen);
            tlen = 0;
            break;
        }
    }
    if (hold)
        return;
    if (qlen) {
        tlen = qlen;
        wtries = 0;
        start_write();
        return;
    }
    left = jiffies();
    if (!held && polled != left) {                      /* once a frame at most */
        polled = left;
        request(C_STATUS, 0, 0, 0, 0);
        state = T_STATUS;
    }
}

/* What's going finishes (bounded: a reply that never comes times out). */
static void quiesce(void)
{
    hold = 1;                               /* (nothing new starts) */
    while (state != T_IDLE)
        step();
    hold = 0;
}

/* "N:TCP://host:port/": the connection is made here (a wait, once). */
uint8_t nst_open(const char *host, uint16_t port)
{
    char *write_at = dev, num[6];
    const char *source = "N:TCP://";
    uint8_t idx;

    nst_close();
    while (*source)
        *write_at++ = *source++;
    while (*host && write_at < dev + sizeof(dev) - 8)
        *write_at++ = *host++;
    *write_at++ = ':';
    idx = 5;
    num[5] = 0;
    do {
        num[--idx] = '0' + port % 10;
        port /= 10;
    } while (port);
    strcpy(write_at, num + idx);
    strcat(write_at, "/");
    state = T_IDLE;
    rlen = rpos = 0;
    dlen = drem = dzero = dbad = 0;
    olen = oover = qlen = tlen = 0;
    down = lost = garbled = hold = held = 0;
    nst_taken = 0;
    polled = jiffies() - 1;
    if (network_open(dev, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    is_open = 1;
    nst_put(0);                     /* ends whatever came before: our first frame is clean */
    return 1;
}

void nst_close(void)
{
    if (is_open) {
        is_open = 0;
        quiesce();
        qlen = tlen = 0;
        network_close(dev);
    }
}

/* A frame is gathered, then queued for the next write at its closing 0. */
void nst_put(uint8_t letter)
{
    if (olen < OMAX)
        obuf[olen++] = letter;
    else
        oover = 1;
    if (letter)
        return;
    if (!oover && is_open && qlen + olen <= QMAX) {
        memcpy(qbuf + qlen, obuf, olen);
        qlen += olen;
        if (state == T_IDLE)
            step();                         /* it goes now */
    } else if (is_open) {
        lost = 1;                           /* a frame that can't go: the link is out of step */
    }
    olen = oover = 0;
}

/* The frame's end: its Fletcher sum checked; its length, or 255. The sums
 * are mod 255 with no division: a carry goes in at the bottom (256 is 1),
 * and 255 is 0, which is looked to at the end. */
static uint8_t frame_end(void)
{
    static uint8_t idx, outs, one, two, letter;
    if (dbad || drem || dlen < 3)
        return 255;
    outs = dlen - 2;
    one = two = 0;
    for (idx = 0; idx < outs; ++idx) {
        letter = nst_buf[idx];
        one += letter;
        if (one < letter)
            ++one;
        two += one;
        if (two < one)
            ++two;
    }
    if (one == 255)
        one = 0;
    if (two == 255)
        two = 0;
    if (one != nst_buf[outs] || two != nst_buf[outs + 1])
        return 255;
    return outs;
}

/* Bytes up to a frame's end, the COBS undone as they come: a code byte n
 * says n-1 bytes follow, then a 0 (unless n is $FF, or the frame ends). */
uint8_t nst_frame(void)
{
    uint8_t letter, howmany;
    if (rpos >= rlen && is_open)
        step();
    while (rpos < rlen) {
        letter = rbuf[rpos++];
        ++nst_taken;
        if (!letter) {
            howmany = dlen || drem || dbad ? frame_end() : 0;
            dlen = drem = dzero = dbad = 0;
            if (howmany)
                return howmany;
            continue;
        }
        if (dlen >= FMAX - 1) {
            dbad = 1;           /* too long: wait for the next 0 */
            continue;
        }
        if (!drem) {
            if (dzero)
                nst_buf[dlen++] = 0;
            drem = letter - 1;
            dzero = letter < 0xFF;
        } else {
            nst_buf[dlen++] = letter;
            --drem;
        }
    }
    return 0;
}

uint8_t nst_lost(void)
{
    return is_open && (lost || down >= DOWN_AFTER);
}

uint8_t nst_garbled(void)
{
    uint8_t bad = garbled;
    garbled = 0;
    return bad;
}

/* The appkeys (fujinet-lib) take the mailbox: what's going first finishes. */
void nst_pause(void)
{
    quiesce();
}

void nst_resume(void)
{
}

/* While a pass waits for its frame (plat.c): the link's next call at once,
 * not a pass later. What was read is taken before more is asked for. */
void nst_idle(void)
{
    if (is_open && rpos >= rlen)
        step();
}

/* a script plays: no status asked till it is over (a write still goes) */
void nst_hold(void)
{
    held = 1;
}

void nst_wake(void)
{
    held = 0;
    polled = jiffies() - 1;     /* (ask at once) */
    if (is_open && state == T_IDLE)
        step();
}
