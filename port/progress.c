/* OpenDemolition's port: the players' progress on a memory unit, as the menus ask for it.
 *
 * It is a file of six blocks: what the console shows of it, with an icon that moves, then the profiles, the controllers and the
 * options, and a sum over all of that (docs/saves.md).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "disc.h"
#include "match.h"
#include "menus.h"
#include "progress.h"
#include "saves.h"
#include "sound.h"
#include "windows.h"

#include <string.h>

enum { MOST_UNITS = 8, MOST_FILES = 200, NAME_BYTES = 26, HEADER_BYTES = 2048 };
#define UNIT_NUMBERS 0x8C0E7CD0u                    /* uint32_t[8]: what the library calls each of them */
#define UNIT_SCREENS 0x8C0E7CF0u                    /* uint32_t[8]: and how their screens are counted (saves.h) */
#define FILE_NAMES   0x8C0EC9D0u                    /* uint32_t[8]: a list of names for each, */
#define FILE_HEADERS 0x8C0EC9F0u                    /* uint32_t[8]: room for the beginnings of so many files, which stays unused, */
#define FILE_COUNTS  0x8C20490Cu                    /* int32_t[8]: and how many there are */
#define FILE_NAME    0x8C0DB718u                    /* "SWDEMOLI.TIO" */
static uint32_t of_unit(uint32_t table, uint32_t unit) { return *VIEW(uint32_t, table + 4u * unit); }
static uint32_t library_number(uint32_t unit) { return of_unit(UNIT_NUMBERS, unit); }

static void wait_frames(kr_ctx *c, int frames, unsigned cycles) {
    for (int i = 0; i < frames; i++) {
        if (i) SPEND(cycles);
        swd_next_frame(c);
    }
}
void swd_notice(kr_ctx *c, uint32_t text) {
    FRAME(4);
    swd_question_at(c, text, 0, 320, 240, NO_ANSWER);
}
void swd_print_with_unit(kr_ctx *c, uint32_t to, uint32_t format, int32_t unit) {
    swd_print(c, to, format, 2, (uint32_t[]){(uint32_t)('A' + unit / 2), (uint32_t)(unit % 2 + 1)});
}

/* ---- the units -------------------------------------------------------------------------------------------------------------------- */

/* 0x8C060D60 */
#define UNIT_KINDS 0x8C0ECA18u                      /* uint8_t[8]: what is_there has said about each */
void swd_begin_units(kr_ctx *c) {
    ENTER(0x8c060d60u);
    FRAME(32);
    for (uint32_t unit = 0; unit < MOST_UNITS; unit++) {
        if (unit) SPEND(65);
        *EDIT(uint8_t, UNIT_KINDS + unit) = 0;
        uint32_t before = of_unit(FILE_NAMES, unit), room;
        if (before) swd_free(c, before);
        room = swd_allocate_cleared(c, NAME_BYTES, MOST_FILES);
        *EDIT(uint32_t, FILE_NAMES + 4u * unit) = room;
        before = of_unit(FILE_HEADERS, unit);
        if (before) swd_free(c, before);
        room = swd_allocate_cleared(c, HEADER_BYTES, MOST_FILES);
        *EDIT(uint32_t, FILE_HEADERS + 4u * unit) = room;
        swd_mount_unit(c, library_number(unit));
        *EDIT(int32_t, FILE_COUNTS + 4u * unit) = 0;
        for (uint32_t i = 0; i < MOST_FILES; i++) {
            if (i) SPEND(11);
            *EDIT(int16_t, of_unit(FILE_HEADERS, unit) + HEADER_BYTES * i + 64u) = -1;
        }
        for (int i = 0; i < 5; i++) swd_next_frame(c);
    }
}
PORT(8c060d60) { swd_begin_units(c); }

/* 0x8C060E40 */
void swd_end_units(kr_ctx *c) {
    ENTER(0x8c060e40u);
    FRAME(32);
    for (uint32_t unit = 0; unit < MOST_UNITS; unit++) {
        if (unit) SPEND(21);
        swd_unmount_unit(c, library_number(unit));
        uint32_t names = of_unit(FILE_NAMES, unit), headers = of_unit(FILE_HEADERS, unit);
        if (names) {
            swd_unmount_unit(c, library_number(unit));
            swd_free(c, names);
            if (headers) swd_free(c, headers);
        }
        *EDIT(uint32_t, FILE_HEADERS + 4u * unit) = 0;
        *EDIT(uint32_t, FILE_NAMES + 4u * unit) = 0;
    }
}
PORT(8c060e40) { swd_end_units(c); }

/* 0x8C060EC0: is there one? The library needs up to three seconds to know it. */
enum { NOTHING_THERE = 3, UNIT_THERE = 6 };
static uint32_t is_there(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c060ec0u);
    FRAME(24);
    if (!VIEW(struct unit, swd_save_unit(c, unit))->is_there) return NOTHING_THERE;
    for (int i = 0;; i++) {
        swd_next_frame(c);
        if (VIEW(struct unit, swd_save_unit(c, unit))->is_mounted) return UNIT_THERE;
        if (i > 179) return NOTHING_THERE;
        SPEND(12);
    }
}
PORT(8c060ec0) { c->r[0] = is_there(c, c->r[4]); }

/* 0x8C060B60: asks which one, if there is more than one or he has already been asked. Returns -1 for none. */
#define CHECKING      0x8C0DB6D0u                   /* texts: that he has to wait, */
#define SELECT_UNIT   0x8C0DB70Cu
#define UNIT_NAMES    0x8C0E8330u                   /* uint32_t[9]: for each its place, and that he wants none */
static int32_t choose_unit(kr_ctx *c) {
    ENTER(0x8c060b60u);
    FRAME(140);
    uint32_t names = IN_FRAME(0);
    int32_t units[MOST_UNITS + 2];
    for (int again = 0;; again = 1) {
        swd_notice(c, CHECKING);
        wait_frames(c, 60, 5);
        uint32_t count = 0;
        for (uint32_t unit = 0; unit < MOST_UNITS; unit++) {
            if (unit) SPEND(25);
            uint32_t kind = is_there(c, unit);
            *EDIT(uint8_t, UNIT_KINDS + unit) = (uint8_t)kind;
            if (kind != UNIT_THERE) continue;
            *EDIT(uint32_t, names + 4u * count) = of_unit(UNIT_NAMES, unit);
            units[count++] = (int32_t)unit;
        }
        *EDIT(uint32_t, TELL_OF_UNITS) = NOTE_CHANGES;
        int32_t chosen = -1;
        if (count) {
            chosen = units[0];
            if (count > 1 || again) {
                *EDIT(uint32_t, names + 4u * count++) = 0;                      /* some space */
                *EDIT(uint32_t, names + 4u * count) = of_unit(UNIT_NAMES, MOST_UNITS);
                units[count++] = -1;
                ON_STACK(12) chosen = swd_choose(c, SELECT_UNIT, 0, 320, 240, names, (int32_t)count, 0);
                if (chosen >= 0) chosen = units[chosen];
            }
        }
        *EDIT(uint32_t, TELL_OF_UNITS) = NOTE_THE_ONE;
        *EDIT(uint32_t, UNITS_CHANGED) = 0;
        if (chosen != -2) return chosen;
        swd_end_units(c);                           /* One was put in or taken out meanwhile. */
        swd_begin_units(c);
        SPEND(129);
    }
}
PORT(8c060b60) { c->r[0] = (uint32_t)choose_unit(c); }

/* ---- the file --------------------------------------------------------------------------------------------------------------------- */

struct progress {
    uint8_t buttons[4][16];                         /* what each player has set (controllers.c), */
    int16_t axes[4];
    uint32_t options;
    uint8_t profile_of[4];
    int8_t stereo, song_after;
    int16_t music, effects;                         /* how loud they are */
    uint8_t unused[2];
    struct profile profiles[8];
    uint32_t sum;
};
_Static_assert(offsetof(struct progress, profiles) == 0x58 && offsetof(struct progress, sum) == 0x178, "a player's progress");
#define SET_BUTTONS 0x8C0E53ACu
#define SET_AXES    0x8C0E53ECu

struct save_file {
    char name[16], long_name[32], game[16];
    int16_t icon_count, icon_speed, picture, check;
    uint32_t bytes;                                 /* of what follows the header */
    uint32_t unused[5];
    uint16_t palette[16];
    uint8_t icons[3][512];
    struct progress is;
    uint8_t rest[3072 - 1664 - sizeof(struct progress)];
};
_Static_assert(sizeof(struct save_file) == 3072 && offsetof(struct save_file, is) == 1664, "a file on a memory unit");
#define FILES_LOADED 0x8C203CBCu                    /* struct save_file */
#define FILES_TO_BE  0x8C205D74u                    /* struct save_file[8] */

/* 0x8C060840: over all but itself */
static uint32_t sum_of(kr_ctx *c, uint32_t progress) {
    ENTER(0x8c060840u);
    uint32_t sum = 0xA5A5A5A5u;
    for (uint32_t i = 0; i < offsetof(struct progress, sum) / 4u; i++) {
        if (i) SPEND(5);
        sum ^= *VIEW(uint32_t, progress + 4u * i);
    }
    return sum;
}
PORT(8c060840) { c->r[0] = sum_of(c, c->r[4]); }

/* 0x8C060860 */
static void take_progress(kr_ctx *c, uint32_t to) {
    ENTER(0x8c060860u);
    FRAME(36);
    struct progress *p = EDIT(struct progress, to);
    *EDIT(uint32_t, to) = 0;
    memcpy(p->profile_of, kr_port_view(PROFILE_OF, 4), 4);
    swd_copy_blocks(c, p->profiles, kr_port_view(PROFILES, sizeof p->profiles), sizeof p->profiles / 16u);
    swd_copy(c, to, SET_BUTTONS, sizeof p->buttons);
    memcpy(p->axes, kr_port_view(SET_AXES, 8), 8);
    uint32_t stereo;
    int32_t music, effects;
    swd_get_sound(c, &stereo, &music, &effects);
    p->music = (int16_t)music;
    p->effects = (int16_t)effects;
    p->stereo = (int8_t)stereo;
    p->song_after = *VIEW(int8_t, SONG_AFTER);
    p->options = *VIEW(uint32_t, OPTIONS);
    p->sum = sum_of(c, to);
}
PORT(8c060860) { take_progress(c, c->r[4]); }

/* 0x8C060940. If it is stereo is saved, and yet stays as it was. */
static void give_progress(kr_ctx *c, uint32_t from) {
    ENTER(0x8c060940u);
    FRAME(24);
    const struct progress *p = VIEW(struct progress, from);
    uint32_t stereo;
    int32_t music, effects;
    swd_get_sound(c, &stereo, &music, &effects);
    memcpy(kr_port_edit(PROFILE_OF, 4), p->profile_of, 4);
    swd_copy_blocks(c, kr_port_edit(PROFILES, sizeof p->profiles), p->profiles, sizeof p->profiles / 16u);
    swd_copy(c, SET_BUTTONS, from, sizeof p->buttons);
    memcpy(kr_port_edit(SET_AXES, 8), p->axes, 8);
    swd_set_sound(c, stereo != 0, p->music, p->effects);
    *EDIT(int8_t, SONG_AFTER) = p->song_after;
    *EDIT(uint32_t, OPTIONS) = p->options;
    swd_silence(c);
    swd_keep_menu_sounds(c);
}
PORT(8c060940) { give_progress(c, c->r[4]); }

/* 0x8C060CE0: the names of all files on it. Returns how many. */
static int32_t list_files(kr_ctx *c, uint32_t unit, uint32_t names) {
    ENTER(0x8c060ce0u);
    FRAME(32);
    int32_t count = 0;
    for (;;) {
        c->r[4] = library_number(unit);
        c->r[5] = names;
        CALL(0x8C02F620u);                          /* the first one: -1 while the unit is busy, */
        if (c->r[0] != ~0u) break;
        SPEND(7);
    }
    while (!c->r[0]) {
        count++;
        for (;;) {
            c->r[4] = library_number(unit);
            c->r[5] = names + NAME_BYTES * (uint32_t)count;
            CALL(0x8C02F64Eu);                      /* and the next one: 0 if there is one */
            if (c->r[0] != ~0u) break;
            SPEND(8);
        }
        if (!c->r[0]) SPEND(12);
    }
    return count;
}
PORT(8c060ce0) { c->r[0] = (uint32_t)list_files(c, c->r[4], c->r[5]); }

/* 0x8C061020: which of them is the game's, or -1 */
static int32_t find_file(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c061020u);
    FRAME(68);
    for (int32_t i = 0; i < MOST_FILES; i++) {
        if (i) SPEND(17);
        if (i < *VIEW(int32_t, FILE_COUNTS + 4u * unit) &&
            swd_same_text(c, of_unit(FILE_NAMES, unit) + NAME_BYTES * (uint32_t)i, FILE_NAME)) return i;
    }
    return -1;
}
PORT(8c061020) { c->r[0] = (uint32_t)find_file(c, c->r[4]); }

static int32_t look_for_file(kr_ctx *c, uint32_t unit) {
    int32_t count = list_files(c, unit, of_unit(FILE_NAMES, unit));
    *EDIT(int32_t, FILE_COUNTS + 4u * unit) = count;
    return find_file(c, unit);
}
static void show_work(kr_ctx *c) { swd_show_on_unit(c, UNIT_SHOWS_WORK, of_unit(UNIT_SCREENS, *VIEW(uint32_t, SAVE_UNIT))); }

/* 0x8C060F20. Returns -1 if there is none, and -2 if its sum is wrong. */
static int32_t load(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c060f20u);
    FRAME(20);
    show_work(c);
    int32_t which = look_for_file(c, unit);
    if (which < 0) return -1;
    uint32_t number = library_number(unit), progress = FILES_LOADED + (uint32_t)offsetof(struct save_file, is);
    if (swd_load_from_unit(c, number, of_unit(FILE_NAMES, unit) + NAME_BYTES * (uint32_t)which, FILES_LOADED))
        kr_trapa(c, 0, 0x8C060F88u);
    swd_wait_for_unit(c, number);
    if (sum_of(c, progress) != VIEW(struct progress, progress)->sum) {
        kr_trapa(c, 0, 0x8C060FC0u);
        return -2;
    }
    give_progress(c, progress);
    return 0;
}
PORT(8c060f20) { c->r[0] = (uint32_t)load(c, c->r[4]); }

/* 0x8C0610A0 */
#define LONG_NAME 0x8C0DB728u                       /* "Star Wars Demolition" */
#define SHORT_NAME 0x8C0DB740u                      /* "SW Demolition" */
#define ICON_PALETTE 0x8C0E7D10u                    /* 32 bytes */
#define ICONS     0x8C0E7D30u                       /* 1,536 bytes */
int32_t swd_save_progress(kr_ctx *c, uint32_t unit) {
    ENTER(0x8c0610a0u);
    FRAME(144);
    uint32_t text = IN_FRAME(0), name = text + 36u, file = FILES_TO_BE + 3072u * unit;
    if (look_for_file(c, unit) < 0 && (uint32_t)(int32_t)(int16_t)VIEW(struct unit, swd_save_unit(c, unit))->room < BLOCKS_NEEDED)
        return -2;
    swd_print(c, text, FILE_NAME, 0, NULL);         /* which nobody reads */
    uint32_t length = swd_text_length(c, text);
    if (length < 32) swd_fill(c, text + length, 0, 32u - length);
    memcpy(kr_port_edit(name, 13), kr_port_view(FILE_NAME, 13), 13);
    struct save_file *f = EDIT(struct save_file, file);
    memcpy(f->long_name, kr_port_view(LONG_NAME, 21), 21);
    swd_print(c, file, SHORT_NAME, 0, NULL);
    memset(f->game, 0, sizeof f->game);
    f->icon_count = 3;
    f->icon_speed = 16;
    f->picture = f->check = 0;
    f->bytes = sizeof *f;
    memset(f->unused, 0, sizeof f->unused);
    memcpy(f->palette, kr_port_view(ICON_PALETTE, sizeof f->palette), sizeof f->palette);
    swd_copy_blocks(c, f->icons, kr_port_view(ICONS, sizeof f->icons), sizeof f->icons / 16u);
    take_progress(c, file + (uint32_t)offsetof(struct save_file, is));
    swd_save_to_unit(c, library_number(unit), name, file, BLOCKS_NEEDED);
    swd_wait_for_unit(c, library_number(unit));
    return 0;
}
PORT(8c0610a0) { c->r[0] = (uint32_t)swd_save_progress(c, c->r[4]); }

/* 0x8C061280 */
void swd_delete_progress(kr_ctx *c) {
    ENTER(0x8c061280u);
    FRAME(4);
    swd_delete_from_unit(c, library_number(*VIEW(uint32_t, SAVE_UNIT)), FILE_NAME);
}
PORT(8c061280) { swd_delete_progress(c); }

/* ---- what the menus do with it ---------------------------------------------------------------------------------------------------- */

/* 0x8C0612C0 */
#define LOADING 0x8C0DB750u
int32_t swd_load_progress(kr_ctx *c) {
    ENTER(0x8c0612c0u);
    FRAME(24);
    if (*VIEW(int32_t, SAVE_UNIT) < 0) {
        int32_t unit = choose_unit(c);
        *EDIT(int32_t, SAVE_UNIT) = unit;
    }
    if (*VIEW(int32_t, SAVE_UNIT) < 0) return 0;
    swd_notice(c, LOADING);
    wait_frames(c, 60, 4);
    int32_t result = load(c, *VIEW(uint32_t, SAVE_UNIT));
    swd_show_logo_on_units(c);
    return result == -2 ? -2 : result == 0;
}
PORT(8c0612c0) { c->r[0] = (uint32_t)swd_load_progress(c); }

/* 0x8C061380 */
#define NO_ROOM 0x8C0DB7C0u                         /* and whether he wants to go on without saving */
void swd_keep_progress(kr_ctx *c) {
    ENTER(0x8c061380u);
    FRAME(1056);
    if (*VIEW(int32_t, SAVE_UNIT) >= 0) {
        *EDIT(uint32_t, UNIT_GONE) = 0;
        swd_notice(c, AUTOSAVING);
        wait_frames(c, 60, 5);
        for (;;) {
            swd_begin_units(c);
            show_work(c);
            int32_t result = swd_save_progress(c, *VIEW(uint32_t, SAVE_UNIT));
            if (result == -2) {
                uint32_t text = IN_FRAME(0);
                int32_t answer = 0;
                swd_print_with_unit(c, text, NO_ROOM, *VIEW(int32_t, SAVE_UNIT));
                ON_STACK(12) answer = swd_question(c, text, YES_OR_NO | KEEPS_NOTHING | BREAKS_LINES | WIDTH(320));
                if (answer != 1) {
                    result = 0;                     /* Yes: he goes on without it. With no it is tried again. */
                    *EDIT(int8_t, IS_KEPT) = 0;
                    *EDIT(int32_t, SAVE_UNIT) = -1;
                }
            }
            swd_end_units(c);
            if (!result) break;
            SPEND(53);
        }
    }
    swd_show_logo_on_units(c);
}
PORT(8c061380) { swd_keep_progress(c); }
