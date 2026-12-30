/* OpenDemolition's port: the menus' page for the players' profiles: which of the eight each player has, and what they are called.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "match.h"
#include "menus.h"
#include "objects.h"
#include "pointer.h"
#include "progress.h"
#include "text.h"

#include <stddef.h>
#include <string.h>

enum { MOST_PLAYERS = 4, ALL_PROFILES = 8, NAME_LENGTH = 8 };
struct profiles_page {
    struct object is;
    uint8_t chosen[MOST_PLAYERS];                   /* which profile each player has */
    int8_t does[MOST_PLAYERS];                      /* CHOOSES or below, or the number of the letter that is being typed, from 1 on */
    uint8_t wait[MOST_PLAYERS];                     /* frames until a direction that is held counts as pressed again */
    char name[MOST_PLAYERS][NAME_LENGTH];           /* what has been typed so far, filled up with blanks */
};
_Static_assert(offsetof(struct profiles_page, name) == 0xB4 && sizeof(struct profiles_page) == 212, "the profiles' page");
enum { CHOOSES = 0, WILL_NOT_DELETE = -1, WILL_DELETE = -2 };                   /* the last two while it is asked, */
enum { TO_THE_OTHER = -3 };                         /* and what both of them are together */
enum { FIRST_WAIT = 30, NEXT_WAIT = 9 };
#define DIRECTIONS (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT)

static char *name_in(uint32_t profile) { return EDIT(struct profile, PROFILES + 36u * profile)->name; }
static void sound(kr_ctx *c, uint32_t player, uint32_t which) { swd_menu_sound(c, player + 1, which); }

/* Nobody else may have it. `but`: this player does not count, or none does if there is no such one. */
static int is_free(kr_ctx *c, const struct profiles_page *p, uint32_t profile, uint32_t but, uint32_t again) {
    for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
        if (i) SPEND(again);
        if (i != but && swd_is_connected(i) && p->chosen[i] == profile) return 0;
    }
    return 1;
}

/* Another player may have come in between with the profile that this one had. */
static void find_free_one(kr_ctx *c, struct profiles_page *p, uint32_t player) {
    if (p->does[player] != CHOOSES || p->chosen[player] >= ALL_PROFILES) return;
    for (uint32_t profile = p->chosen[player];; profile = profile + 1 < ALL_PROFILES ? profile + 1 : 0) {
        if (is_free(c, p, profile, player, 17)) {
            p->chosen[player] = (uint8_t)profile;
            return;
        }
        SPEND(32);
    }
}

static uint32_t typed_by(uint32_t page, uint32_t player) {
    return page + (uint32_t)offsetof(struct profiles_page, name) + NAME_LENGTH * player;
}
static void type(kr_ctx *c, uint32_t page, uint32_t player, uint32_t held, int32_t up) {
    struct profiles_page *p = EDIT(struct profiles_page, page);
    char *name = p->name[player];
    int8_t *at = &p->does[player];
    if (up) {                                       /* a blank, and A to Z, round and round */
        char *letter = &name[*at - 1];
        int32_t next = *letter + up;
        *letter = (char)(next == ' ' - 1 ? 'Z' : next == ' ' + 1 ? 'A' : next == 'A' - 1 || next == 'Z' + 1 ? ' ' : next);
        sound(c, player, 0);
        return;
    }
    if (held & PRESSED(BUTTON_LEFT) && *at > 1) {
        --*at;
        sound(c, player, 0);
    }
    if (held & PRESSED(BUTTON_RIGHT) && *at < NAME_LENGTH) {
        ++*at;
        sound(c, player, 0);
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START))) return;
    int32_t length = NAME_LENGTH;
    while (name[length - 1] == ' ' && --length > 0) SPEND(7);
    uint32_t mine = p->chosen[player];
    for (uint32_t i = 0; i < ALL_PROFILES; i++) {
        if (i) SPEND(33);
        if (i != mine && swd_same_bytes(c, typed_by(page, player), PROFILES + 36u * i, (uint32_t)length) && !name_in(i)[length]) {
            sound(c, player, 8);                    /* Another one has that name. */
            return;
        }
    }
    *EDIT(uint32_t, HAS_TO_BE_KEPT) = 1;
    *at = CHOOSES;
    swd_clear_profile(c, mine);
    memcpy(name_in(mine), name, NAME_LENGTH);
    name_in(mine)[length] = 0;
    sound(c, player, 7);
}
static void ask_for_deletion(kr_ctx *c, struct profiles_page *p, uint32_t player, uint32_t held) {
    int8_t *does = &p->does[player];
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        sound(c, player, 0);
        *does = (int8_t)(TO_THE_OTHER - *does);
        return;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START))) {
        SPEND(32);
        return;
    }
    if (*does == WILL_DELETE) *name_in(p->chosen[player]) = 0;
    sound(c, player, *does == WILL_DELETE ? 7 : 1);
    *does = CHOOSES;
}
/* Returns 1 if the page is to be closed: once nobody is busy with a name any more. */
static int choose(kr_ctx *c, uint32_t page, uint32_t player, uint32_t held, int32_t up) {
    struct profiles_page *p = EDIT(struct profiles_page, page);
    if (up)
        for (uint32_t profile = p->chosen[player] - (uint32_t)up; profile < ALL_PROFILES; profile -= (uint32_t)up) {
            if (is_free(c, p, profile, MOST_PLAYERS, 13)) {
                SPEND(63);
                p->chosen[player] = (uint8_t)profile;
                sound(c, player, 0);
                break;
            }
            SPEND(24);
        }
    int has_name = *name_in(p->chosen[player]) != 0;
    if (held & BUTTON_X || (!has_name && held & PRESSED(BUTTON_A | BUTTON_START))) {
        if (!has_name) {
            swd_fill(c, typed_by(page, player), ' ', NAME_LENGTH);
            p->does[player] = 1;
        } else p->does[player] = WILL_NOT_DELETE;
        sound(c, player, 7);
        return 0;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START | BUTTON_B))) {
        SPEND(11);
        return 0;
    }
    for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
        if (p->does[i] != CHOOSES) return 0;
        if (i > 1) SPEND(7);
    }
    return 1;
}

static int32_t close(kr_ctx *c, uint32_t page, int accepted) {
    const struct profiles_page *p = VIEW(struct profiles_page, page);
    swd_menu_sound(c, 1, accepted ? 7 : 1);
    if (accepted)
        for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
            if (i) SPEND(5);
            *EDIT(uint8_t, PROFILE_OF + i) = p->chosen[i];
        }
    int32_t gone = swd_leave_page(c, page);
    if (*VIEW(uint32_t, HAS_TO_BE_KEPT)) {
        if (*VIEW(int8_t, IS_KEPT)) swd_keep_progress(c);
        *EDIT(uint32_t, HAS_TO_BE_KEPT) = 0;
    }
    return gone;
}
/* With a keyboard one can just write. */
static void take_letters(kr_ctx *c, struct profiles_page *p) {
    for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
        int32_t at = p->does[i];
        if (at <= CHOOSES || !swd_take_letters(i + 1u, (uint8_t *)p->name[i], NAME_LENGTH, &at, ' ', 'A')) continue;
        p->does[i] = (int8_t)at;
        sound(c, i, 0);
    }
}
static int32_t look_at_controllers(kr_ctx *c, uint32_t page) {
    struct profiles_page *p = EDIT(struct profiles_page, page);
    take_letters(c, p);
    for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
        if (i) SPEND(764);
        uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * i);
        if (!held) {
            p->wait[i] = 0;
            find_free_one(c, p, i);
            continue;
        }
        if (p->wait[i] && !--p->wait[i]) {
            p->wait[i] = NEXT_WAIT;
            held |= PRESSED(held & DIRECTIONS);
        } else if (held & ANY_PRESSED) p->wait[i] = FIRST_WAIT;
        if (!(held & ANY_PRESSED)) continue;
        int32_t up = held & PRESSED(BUTTON_UP) ? 1 : held & PRESSED(BUTTON_DOWN) ? -1 : 0;
        if (p->does[i] == CHOOSES) {
            if (choose(c, page, i, held, up)) return close(c, page, held & PRESSED(BUTTON_A | BUTTON_START));
        } else if (held & PRESSED(BUTTON_B)) {
            p->does[i] = CHOOSES;
            sound(c, i, 1);
        } else if (p->does[i] < CHOOSES) ask_for_deletion(c, p, i, held);
        else type(c, page, i, held, up);
    }
    return 0;
}

#define ITS_TITLE       0x8C0DBCC0u                 /* texts */
#define SIGN_OF_PLAYER  0x8C0DBCD0u                 /* "P%c" */
#define DELETE_QUESTION 0x8C0DBCD8u                 /* "delete %s", */
#define NO              0x8C0DBCE4u
#define YES             0x8C0DBCE8u
#define FOUR_HINTS      0x8C0DBCECu                 /* select, delete, accept, back */
enum { CURSOR = 0x8E };
static char shown(char letter) { return letter == ' ' ? '_' : letter; }

/* Returns 1 if this player is typing a name, so that it stands where the old one was. */
static int draw_player(kr_ctx *c, uint32_t page, uint32_t player, uint32_t font, int32_t y, int32_t width, int32_t height) {
    const struct profiles_page *p = VIEW(struct profiles_page, page);
    uint32_t room = IN_FRAME(0);
    char *text = kr_port_edit(room, 2);
    swd_print(c, room, SIGN_OF_PLAYER, 1, (uint32_t[]){'1' + player});
    swd_draw_text_at(c, font, room, 120, y);
    if (p->does[player] < CHOOSES) {
        swd_print(c, room, DELETE_QUESTION, 1, (uint32_t[]){p->does[player] == WILL_NOT_DELETE ? NO : YES});
        swd_draw_text_at(c, font, room, 192, y);
        swd_can_point_at_pairs((struct spot){.x = 188, .y = y, .width = 128, .height = height, .button = BUTTON_RIGHT, .player = player + 1u});
    }
    if (p->does[player] <= CHOOSES) return 0;
    swd_can_write(player + 1u);
    text[1] = 0;
    for (int32_t i = 0; i < NAME_LENGTH; i++) {
        if (i) SPEND(47);
        text[0] = i == p->does[player] - 1 && *VIEW(uint32_t, FRAMES) & 8 ? (char)CURSOR : shown(p->name[player][i]);
        swd_can_point_at_pairs((struct spot){.x = 128 + width * i, .y = y, .width = width, .height = height, .right = i - (p->does[player] - 1),
                                             .player = player + 1u, .only_clicked = 1});
        swd_draw_text_at(c, font, room, 128 + width * i, y);
    }
    return 1;
}
static void draw(kr_ctx *c, uint32_t page) {
    const struct profiles_page *p = VIEW(struct profiles_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), room = IN_FRAME(0), typing = 0;
    swd_write_title(c, ITS_TITLE);
    struct font *f = EDIT(struct font, font);
    int32_t height = swd_line_height(f) - 2, width = VIEW(struct font_file, f->file)->letter[0].advance;
    if (f->flags & IN_PAIRS) width >>= 1;
    swd_set_grey(font, 128);
    for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
        if (i) SPEND(210);
        if (!swd_is_connected(i)) continue;
        for (int32_t line = 0; p->does[i] == CHOOSES && line < ALL_PROFILES; line++)
            swd_can_point_at_pairs((struct spot){.x = 112, .y = 48 + height * line, .width = 160, .height = height, .down = line - p->chosen[i],
                                                 .button = BUTTON_A, .player = i + 1u});
        if (draw_player(c, page, i, font, 48 + height * p->chosen[i], width, height)) typing |= 1u << p->chosen[i];
    }
    swd_set_dark(font);
    char *text = kr_port_edit(room, NAME_LENGTH + 1);
    text[NAME_LENGTH] = 0;
    for (uint32_t i = 0; i < ALL_PROFILES; i++) {
        if (i) SPEND(69);
        if (typing >> i & 1) continue;
        const char *name = name_in(i);
        int32_t length = 0;
        while (name[length]) {
            text[length] = shown(name[length]);
            if (++length == NAME_LENGTH) break;
            SPEND(14);
        }
        for (int32_t k = length; k < NAME_LENGTH; k++) {
            if (k > length) SPEND(5);
            text[k] = '_';
        }
        swd_draw_text_at(c, font, room, 128, 48 + height * (int32_t)i);
    }
}

/* 0x8C062780. What it is told at the beginning, whose name is wanted, does not matter to it. */
static int32_t profiles_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c062780u);
    FRAME(196);
    switch (message) {
    case TICK:
        return look_at_controllers(c, object);
    case IS_DRAWN:
        draw(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof(struct profiles_page);
    case BEGIN:
        swd_wake_page(c, object);
        swd_set_hints(c, 4, FOUR_HINTS);
        for (uint32_t i = 0; i < MOST_PLAYERS; i++) {
            if (i) SPEND(5);
            EDIT(struct profiles_page, object)->chosen[i] = *VIEW(uint8_t, PROFILE_OF + i);
        }
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c062780) { c->r[0] = (uint32_t)profiles_page(c, c->r[4], c->r[5]); }
