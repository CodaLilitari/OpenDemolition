/* OpenDemolition's port: the memory units that the players' progress is saved to.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "saves.h"
#include "disc.h"
#include "progress.h"
#include "swd_port.h"
#include "windows.h"

#define GONE_FOR 0x8C203CB8u                        /* int32_t: so many frames more until it counts as gone */

/* 0x8C05E5A0 */
void swd_look_for_saves(kr_ctx *c) {
    ENTER(0x8c05e5a0u);
    int32_t *left = EDIT(int32_t, GONE_FOR);
    if (*left && !--*left) *EDIT(uint32_t, UNIT_GONE) = 1;
}
PORT(8c05e5a0) { swd_look_for_saves(c); }

/* 0x8C05E580 and 0x8C05E5E0: struct unit and its number. In the menus it may be away for a quarter of a second. */
PORT(8c05e580) {
    ENTER(0x8c05e580u);
    *EDIT(uint32_t, UNITS_CHANGED) = 1;
}
PORT(8c05e5e0) {
    ENTER(0x8c05e5e0u);
    if (c->r[5] == *VIEW(uint32_t, SAVE_UNIT) && *VIEW(int8_t, IS_KEPT))
        *EDIT(int32_t, GONE_FOR) = VIEW(struct unit, c->r[4])->is_there ? 0 : 15;
}

/* ---- the library -------------------------------------------------------------------------------------------------------------- */

#define UNITS 0x8C21CC94u                           /* struct unit[9]; there can be eight */
static inline uint32_t unit_at(uint32_t unit) { return UNITS + (uint32_t)sizeof(struct unit) * unit; }

/* 0x8C0B89A0 */
void swd_start_saves(kr_ctx *c) {
    ENTER(0x8c0b89a0u);
    FRAME(4);
    swd_fill(c, UNITS, 0, 9u * sizeof(struct unit));
    c->r[4] = 122;                                  /* which kind of unit, */
    c->r[5] = 255;                                  /* and all eight places for them */
    c->r[6] = 0;
    c->r[7] = 0x8C0B9100u;                          /* and calls this when it is ready */
    CALL(0x8C02F1B4u);
}
PORT(8c0b89a0) { swd_start_saves(c); }

/* 0x8C0B9100: tells it what else to call */
PORT(8c0b9100) {
    ENTER(0x8c0b9100u);
    FRAME(4);
    c->r[4] = 0x8C0B91A0u;                          /* when something is done, */
    CALL(0x8C02F43Cu);
    c->r[4] = 0x8C0B92C0u;                          /* and as it goes on */
    CALL(0x8C02F442u);
}

/* 0x8C0B89E0 */
void swd_end_saves(kr_ctx *c) {
    ENTER(0x8c0b89e0u);
    FRAME(8);
    for (;;) {
        CALL(0x8C02F29Au);
        if (!c->r[0]) break;                        /* It is not busy any more. */
        SPEND(4);
    }
}
PORT(8c0b89e0) { swd_end_saves(c); }

/* ---- units ------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0B8A00 */
uint32_t swd_save_unit(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0b8a00u);
    return unit_at(unit);
}
PORT(8c0b8a00) { c->r[0] = swd_save_unit(c, c->r[4]); }

/* 0x8C0B8C00: all but its last result, whether it is there and how much memory it needs */
static void forget_unit(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0b8c00u);
    struct unit *u = EDIT(struct unit, unit_at(unit));
    u->is_mounted = u->is_known = 0;
    memset(&u->step, 0, offsetof(struct unit, is_there) - offsetof(struct unit, step));
    u->work_area = 0;
}
PORT(8c0b8c00) { forget_unit(c, c->r[4]); }

/* Memory of the libraries' own */
static void free_work_area(kr_ctx *c, uint32_t memory) {
    c->r[4] = memory;
    CALL(0x8C0C156Cu);
}

/* 0x8C0B8B40 */
void swd_mount_unit(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0b8b40u);
    FRAME(16);
    struct unit *u = EDIT(struct unit, unit_at(unit));
    if (u->work_area) {                             /* It is already. The game stops here, if a debugger is there to see it. */
        kr_trapa(c, 0, 0x8C0B8B5Au);
        return;
    }
    c->r[4] = u->work_bytes;
    CALL(0x8C0C14A0u);
    u->work_area = c->r[0];
    c->r[4] = unit;
    c->r[5] = u->work_area;
    c->r[6] = u->work_bytes;
    CALL(0x8C02FDC4u);
}
PORT(8c0b8b40) { swd_mount_unit(c, c->r[4]); }

/* 0x8C0B8BA0 */
void swd_unmount_unit(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0b8ba0u);
    FRAME(16);
    uint32_t at = unit_at(unit);
    if (!VIEW(struct unit, at)->work_area) return;
    c->r[4] = unit;
    CALL(0x8C02F4D6u);
    free_work_area(c, VIEW(struct unit, at)->work_area);
    forget_unit(c, unit);
}
PORT(8c0b8ba0) { swd_unmount_unit(c, c->r[4]); }

/* 0x8C0B8A20. It may be busy, so this asks for two seconds. */
int32_t swd_load_from_unit(kr_ctx *c, uint32_t unit, uint32_t name, uint32_t to) {
    ENTER(0x8c0b8a20u);
    FRAME(36);
    EDIT(struct unit, unit_at(unit))->operation = UNIT_LOADS;
    for (int i = 0; i < 30; i++) {
        if (i) SPEND(6);
        swd_next_frame(c);
    }
    for (int tries = 0;; tries++) {
        if (tries) SPEND(14);
        c->r[4] = unit;
        c->r[5] = name;
        c->r[6] = to;
        c->r[7] = 0;                                /* all of it */
        CALL(0x8C02FB70u);
        if (!c->r[0] || tries > 119) return (int32_t)c->r[0];
        swd_next_frame(c);
    }
}
PORT(8c0b8a20) { c->r[0] = (uint32_t)swd_load_from_unit(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B8AA0 */
void swd_save_to_unit(kr_ctx *c, uint32_t unit, uint32_t name, uint32_t from, uint32_t blocks) {
    ENTER(0x8c0b8aa0u);
    FRAME(36);
    uint32_t now = IN_FRAME(0);                        /* room for the time */
    c->r[4] = now;
    CALL(0x8C02CADEu);
    EDIT(struct unit, unit_at(unit))->operation = UNIT_SAVES;
    ON_STACK(8) {
        uint32_t *more = kr_port_edit(IN_FRAME(0), 8);
        more[0] = now;
        more[1] = 0x80000000u;                      /* It reads it once more and compares. */
        c->r[4] = unit;
        c->r[5] = name;
        c->r[6] = from;
        c->r[7] = blocks;
        CALL(0x8C02FBC8u);
    }
}
PORT(8c0b8aa0) { swd_save_to_unit(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0B8B20 */
void swd_delete_from_unit(kr_ctx *c, uint32_t unit, uint32_t name) {
    ENTER(0x8c0b8b20u);
    FRAME(4);
    c->r[4] = unit;
    c->r[5] = name;
    CALL(0x8C02F8FAu);
}
PORT(8c0b8b20) { swd_delete_from_unit(c, c->r[4], c->r[5]); }

/* 0x8C0B9140 */
void swd_wait_for_unit(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0b9140u);
    FRAME(24);
    const struct unit *u = VIEW(struct unit, unit_at(unit));
    for (int frames = 0; u->operation; frames++) {
        if (frames) SPEND(9);
        if (frames > 179) break;
        swd_next_frame(c);
    }
}
PORT(8c0b9140) { swd_wait_for_unit(c, c->r[4]); }

/* 0x8C0B91A0: something is done */
static void look_into_unit(kr_ctx *c, uint32_t unit, uint32_t at) {
    c->r[4] = unit;
    c->r[5] = at + offsetof(struct unit, known);
    CALL(0x8C02F5C4u);
}
PORT(8c0b91a0) {
    ENTER(0x8c0b91a0u);
    FRAME(28);
    uint32_t unit = c->r[4], operation = c->r[5], at = unit_at(unit);
    int32_t result = (int32_t)c->r[6];
    struct unit *u = EDIT(struct unit, at);
    switch (operation) {
    case UNIT_IS_FOUND:                             /* The result is how much memory it needs. */
        u->is_there = 1;
        u->work_bytes = (uint32_t)result * 512u + 32u;
        u->work_blocks = (uint32_t)result;
        break;
    case UNIT_MOUNTS:
        if (result) break;
        u->is_mounted = 1;
        look_into_unit(c, unit, at);
        if (!c->r[0]) u->is_known = 1;
        u->result = 0;
        break;
    case UNIT_REMOVED:
    case UNIT_REMOVED_TOO:
        if (u->work_area) free_work_area(c, u->work_area);
        forget_unit(c, unit);
        u->is_there = 0;
        break;
    default:
        u->result = result;
        look_into_unit(c, unit, at);
        break;
    }
    u->operation = 0;
    uint32_t tell = *VIEW(uint32_t, TELL_OF_UNITS);
    if (tell) {
        c->r[4] = at;
        c->r[5] = unit;
        CALL(tell);
    }
    c->r[0] = 0;
}

/* 0x8C0B92C0: how far it is */
PORT(8c0b92c0) {
    ENTER(0x8c0b92c0u);
    struct unit *u = EDIT(struct unit, unit_at(c->r[4]));
    u->operation = c->r[5];
    u->step = c->r[6];
    u->steps = c->r[7];
    c->r[0] = 0;
}

/* ---- their screens ------------------------------------------------------------------------------------------------------------------ */

#define PICTURES 0x8C0E9440u                        /* four of 48 by 32 pixels, a byte each */
#define PICTURE_BYTES 1536u
#define NO_PICTURE 0x8C21C690u                      /* room for one that is empty */

/* 0x8C0B92E0: the way round that it can be read, if there is a screen */
static void show_picture(kr_ctx *c, uint32_t picture, uint32_t screen) {
    ENTER(0x8c0b92e0u);
    FRAME(28);
    c->r[4] = screen;
    CALL(0x8C02AE88u);
    if (!c->r[0]) return;
    c->r[4] = screen;
    CALL(0x8C02AF3Cu);
    uint32_t way = c->r[0] == 1 ? 3 : 0;
    for (int tries = 0; tries < 60; tries++) {
        if (tries) SPEND(10);
        c->r[4] = screen;
        c->r[5] = picture;
        c->r[6] = way;
        CALL(0x8C02ADD8u);
        if ((int32_t)c->r[0] != -1) break;          /* It is not busy. */
    }
}
PORT(8c0b92e0) { show_picture(c, c->r[4], c->r[5]); }

/* 0x8C0B9360 */
static void wait_frames(kr_ctx *c, int32_t frames) {
    ENTER(0x8c0b9360u);
    FRAME(12);
    for (; frames > 0; frames--) {
        swd_next_frame(c);
        if (frames > 1) SPEND(5);
    }
}
PORT(8c0b9360) { wait_frames(c, (int32_t)c->r[4]); }

static void beep(kr_ctx *c, uint32_t screen) {
    static const uint8_t sound[] = {0xC0, 0x80}, silence[] = {0, 0};
    uint32_t at = IN_FRAME(0);                         /* how it sounds: four bytes, two of them for the second one that it could make */
    wait_frames(c, 2);
    memset(kr_port_edit(at, 4), 0, 4);
    for (int i = 0; i < 2; i++) {
        memcpy(kr_port_edit(at, 2), i ? silence : sound, 2);
        c->r[4] = screen;
        c->r[5] = at;
        CALL(0x8C02B2ECu);
        if (!i) wait_frames(c, 15);
    }
}

/* 0x8C0B93A0 */
void swd_show_on_unit(kr_ctx *c, uint32_t picture, uint32_t screen) {
    ENTER(0x8c0b93a0u);
    FRAME(36);
    switch (picture) {
    case UNIT_SHOWS_NOTHING:
        swd_fill(c, NO_PICTURE, 0, PICTURE_BYTES);
        show_picture(c, NO_PICTURE, screen);
        break;
    case UNIT_SHOWS_WORK: show_picture(c, PICTURES, screen); break;
    case UNIT_SHOWS_ONE_AND_BEEPS:
        show_picture(c, PICTURES + PICTURE_BYTES, screen);
        beep(c, screen);
        break;
    case UNIT_SHOWS_TWO_AND_BEEPS:
        show_picture(c, PICTURES + 2u * PICTURE_BYTES, screen);
        beep(c, screen);
        beep(c, screen);
        break;
    case UNIT_SHOWS_LOGO: show_picture(c, PICTURES + 4u * PICTURE_BYTES, screen); break;
    }
}
PORT(8c0b93a0) { swd_show_on_unit(c, c->r[4], c->r[5]); }

/* 0x8C0B9520 */
#define SCREENS 0x8C0EB260u                         /* uint32_t[8] */
void swd_show_logo_on_units(kr_ctx *c) {
    ENTER(0x8c0b9520u);
    FRAME(16);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(5);
        swd_show_on_unit(c, UNIT_SHOWS_LOGO, *VIEW(uint32_t, SCREENS + 4u * i));
    }
}
PORT(8c0b9520) { swd_show_logo_on_units(c); }
