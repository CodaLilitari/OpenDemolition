/* OpenDemolition's port: the console's own system, in place of the library that came with it: what happens by itself, the time, and what
 * the console knows of its owner.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"

#include "kr/kr_console.h"

/* ---- what happens by itself ------------------------------------------------------------------------------------------------------- */

/* Who is called at each vertical blank, and in which order */
#define LISTENERS 0x8C37B528u
enum { MOST_LISTENERS = 16 };
struct listener {
    uint32_t routine, order, argument, unused;       /* routine 0 means nobody */
    uint64_t registered;
};

uint32_t swd_on_event(kr_ctx *c, uint32_t event, uint32_t routine, uint32_t order, uint32_t argument) {
    (void)c;
    struct listener *l = kr_port_edit(LISTENERS, MOST_LISTENERS * sizeof *l);
    if (event != EACH_BLANK) return 0;
    for (uint32_t i = 0; i < MOST_LISTENERS; i++) {
        if (l[i].routine) continue;
        l[i] = (struct listener){routine, order, argument, 0, kr_cycles};
        return i + 1u;
    }
    return 0;
}
void swd_on_event_no_more(kr_ctx *c, uint32_t which) {
    (void)c;
    if (which && which <= MOST_LISTENERS) EDIT(struct listener, LISTENERS + (which - 1u) * (uint32_t)sizeof(struct listener))->routine = 0;
}
PORT(8c02def8) { c->r[0] = swd_on_event(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

static void tell_listeners(kr_ctx *c) {
    /* A blank may already be pending when a listener joins, as the controllers do at startup.
     * Take the time once. A listener can itself wait for the next scan line. */
    uint64_t now = kr_cycles;
    for (uint32_t last = 0;;) {
        const struct listener *l = kr_port_view(LISTENERS, MOST_LISTENERS * sizeof *l), *next = NULL;
        for (uint32_t i = 0; i < MOST_LISTENERS; i++)
            if (l[i].routine && l[i].registered < now && l[i].order > last && (!next || l[i].order < next->order)) next = &l[i];
        if (!next) return;
        last = next->order;
        c->r[4] = next->argument;
        CALL(next->routine);
    }
}

/* Katana tells of it, at the moments at which the console would have interrupted the game. Sounds that have ended are looked for both times. */
static void happened(kr_ctx *c, unsigned what) {
    if (what & KR_PICTURE_DRAWN) {
        swd_picture_is_drawn(c);
        swd_look_for_ended_sounds(c);
    }
    if (what & KR_AT_BLANK) {
        swd_blank_for_pictures();
        tell_listeners(c);
    }
}
#define ITS_STACK 0x8C336528u                       /* the end of 4,096 bytes that the library had for that, too */
__attribute__((constructor)) static void listen(void) { kr_events_to(happened, ITS_STACK); }

/* 0x8C02E36C, 0x8C02DEA8, 0x8C02E396 and 0x8C02E3A6: it begins, and it ends. From the start on until here nothing interrupts anybody. */
PORT(8c02e36c) { kr_set_sr(c, kr_get_sr(c) & ~KR_SR_BL); }
PORT(8c02dea8) {
    (void)c;
    memset(kr_port_edit(LISTENERS, MOST_LISTENERS * sizeof(struct listener)), 0, MOST_LISTENERS * sizeof(struct listener));
}
PORT(8c02e396) { (void)c; }
PORT(8c02e3a6) { (void)c; }

/* 0x8C0D9180: the compiler's own beginning. The game has nothing that would have to be made before it starts. */
PORT(8c0d9180) { (void)c; }

/* ---- the CPU's cache ---------------------------------------------------------------------------------------------------------------- */

/* 0x8C02D534: how it is used. Half of it can be memory, and the game asks for that itself (start.c). 0x8C02DAEA and 0x8C02DD78: nobody has
 * to be told any more that memory has changed. */
#define CACHE_CONTROL 0xFF00001Cu
PORT(8c02d534) { kr_write32(c, CACHE_CONTROL, c->r[4] | 0x808u); }
PORT(8c02daea) { (void)c; }
PORT(8c02dd78) { (void)c; }

/* ---- the time ------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C02D21C, 0x8C02D236 and 0x8C02D326: a timer that calls a routine each second. That counts for somebody who looked into how fast the game
 * was (frame.c), so there is none. */
PORT(8c02d21c) { (void)c; }
PORT(8c02d236) { (void)c; }
PORT(8c02d326) { (void)c; }

/* The clock: 0x8C02CA7C it begins, 0x8C02CAA6 it ends, 0x8C02CADE what it says now */
struct date { uint16_t year; uint8_t month, day, hour, minute, second, weekday, moon; };       /* 0: Sunday; days since a new moon */
enum { FIRST_YEAR = 1950, A_DAY = 86400, A_MOON = 0x26EE7F, NEW_MOON = 0x5CB417D1 };            /* seconds, the last since 1950 */
static uint32_t days_in(uint32_t year) { return year % 4u ? 365 : 366; }
PORT(8c02ca7c) { (void)c; }
PORT(8c02caa6) { (void)c; }
PORT(8c02cade) {
    static const uint8_t month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint32_t now = kr_clock(), day = now / A_DAY, second = now % A_DAY, year = FIRST_YEAR, month = 0;
    uint32_t weekday = day % 7u;                    /* 1950 began on a Sunday. */
    for (; day >= days_in(year); year++) day -= days_in(year);
    for (uint32_t days; day >= (days = month_days[month] + (month == 1 && days_in(year) == 366)); month++) day -= days;
    uint32_t since = now >= NEW_MOON ? (now - NEW_MOON) % A_MOON : A_MOON - (NEW_MOON - now) % A_MOON;
    struct date *d = EDIT(struct date, c->r[4]);
    d->year = (uint16_t)year;
    d->month = (uint8_t)(month + 1u);
    d->day = (uint8_t)(day + 1u);
    d->hour = (uint8_t)(second / 3600u);
    d->minute = (uint8_t)(second / 60u % 60u);
    d->second = (uint8_t)(second % 60u);
    d->weekday = (uint8_t)weekday;
    d->moon = (uint8_t)(since / A_DAY);
}

/* ---- what the console knows --------------------------------------------------------------------------------------------------------------- */

/* 0x8C02C2C8: where the picture goes, a monitor. 0x8C02C1DC: which system a television has, NTSC. 0x8C02C2EC and 0x8C02C33E: whether it has one
 * speaker, no; and 0x8C02C308, which would keep what a player chooses in the console. */
PORT(8c02c2c8) { c->r[0] = 0; }
PORT(8c02c1dc) { c->r[0] = 0; }
PORT(8c02c2ec) { (void)c; }
PORT(8c02c33e) {
    if (c->r[4]) *EDIT(uint32_t, c->r[4]) = 0;
}
PORT(8c02c308) { (void)c; }

/* 0x8C02C268: its own menu, from where another game can be started */
PORT(8c02c268) {
    (void)c;
    kr_leave();
}
