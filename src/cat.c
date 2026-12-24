/*
 * cat.c -- the CATALOG: the words and numbers the server has for every
 * client (the clubs, the lies, the bots' tiers, the settings, the
 * messages). See server/internal/game/catalog.go for its layout: a name
 * is its length, then its letters.
 */
#include <string.h>
#include "game.h"

uint8_t cat_ok;
static uint16_t at_clubs, at_lies, at_tiers, at_sets, at_msgs;

/* skip n names from p */
static uint16_t names(uint16_t p, uint8_t n)
{
    while (n--)
        p += 1 + catalog[p];
    return p;
}

static void name(uint16_t p, char *out)
{
    uint8_t n = catalog[p];
    if (n > 20)
        n = 20;
    memcpy(out, catalog + p + 1, n);
    out[n] = 0;
}

uint8_t cat_check(void)
{
    uint16_t p, s1 = 0, s2 = 0, i;
    uint8_t n;
    if (cat_ok)
        return 1;
    if (!cat_len || cat_len != ST16(O_CAT_LEN))
        return 0;
    for (i = 0; i < cat_len; ++i) {
        s1 += catalog[i];
        if (s1 >= 255)
            s1 -= 255;
        s2 += s1;
        if (s2 >= 255)
            s2 -= 255;
    }
    if (s1 != st[O_CAT_SUM] || s2 != st[O_CAT_SUM + 1])
        return 0;
    at_clubs = 1;
    p = 2;
    for (n = catalog[1]; n; --n)
        p += 3 + catalog[p + 2];
    at_lies = p;
    p = names(p + 1, catalog[p]);
    at_tiers = p;
    p = names(p + 1, catalog[p]);
    at_sets = p;
    n = catalog[p++];
    while (n--) {
        p += 1 + catalog[p];
        p = names(p + 1, catalog[p]);
    }
    at_msgs = p;
    cat_ok = 1;
    return 1;
}

uint8_t cat_clubs(void)
{
    return cat_ok ? catalog[at_clubs] : 0;
}

static uint16_t club_at(uint8_t club)
{
    uint16_t p = at_clubs + 1;
    while (club--)
        p += 3 + catalog[p + 2];
    return p;
}

uint16_t cat_carry(uint8_t club)
{
    uint16_t p;
    if (!cat_ok || club >= catalog[at_clubs])
        return 0;
    p = club_at(club);
    return catalog[p] | W16(catalog[p + 1]) << 8;
}

void cat_club(uint8_t club, char *out)
{
    out[0] = 0;
    if (cat_ok && club < catalog[at_clubs])
        name(club_at(club) + 2, out);
}

static void nth(uint16_t list, uint8_t i, char *out)
{
    out[0] = 0;
    if (cat_ok && i < catalog[list])
        name(names(list + 1, i), out);
}

void cat_lie(uint8_t lie, char *out)
{
    nth(at_lies, lie, out);
}

void cat_tier(uint8_t t, char *out)
{
    nth(at_tiers, t, out);
}

void cat_msg(uint8_t m, char *out)
{
    nth(at_msgs, m, out);
}

/* the setting's label */
static uint16_t set_at(uint8_t k)
{
    uint16_t p = at_sets + 1;
    while (k--) {
        p += 1 + catalog[p];
        p = names(p + 1, catalog[p]);
    }
    return p;
}

void cat_label(uint8_t k, char *out)
{
    out[0] = 0;
    if (cat_ok && k < catalog[at_sets])
        name(set_at(k), out);
}

uint8_t cat_count(uint8_t k)
{
    uint16_t p;
    if (!cat_ok || k >= catalog[at_sets])
        return 0;
    p = set_at(k);
    return catalog[p + 1 + catalog[p]];
}

void cat_value(uint8_t k, uint8_t v, char *out)
{
    uint16_t p;
    out[0] = 0;
    if (!cat_ok || k >= catalog[at_sets])
        return;
    p = set_at(k);
    p += 1 + catalog[p];
    if (v < catalog[p])
        name(names(p + 1, v), out);
}
