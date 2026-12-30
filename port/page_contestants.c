/* OpenDemolition's port: the pages of the menus on which everybody chooses a vehicle, and with that who drives it: for one player,
 * for two and for up to four. Two more come over them: who the opponents are, and how much each of two players bets.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "match.h"
#include "menus.h"
#include "objects.h"
#include "pointer.h"
#include "sound.h"
#include "text.h"
#include "vehicles.h"

#include <stddef.h>
#include <string.h>

/* ---- vehicles and drivers, as they hang there ------------------------------------------------------------------------------------------ */

enum { VEHICLES = 13, NOBODY = 13 };                /* What is nobody's is a piece of VEHICLE_KIT as well, without a shape. */
enum { A_HOLDER = 14 };                             /* another piece of that */
#define HOLDER 0x8C065900u                          /* methods */
#define TURNS  0x8C065B60u

/* 0x8C065900: what one of them hangs on. When it is told that it CHANGES it goes away by itself, or, if it is given a place, it
 * glides there within a second and becomes as large as the place's z. */
struct holder {
    struct object is;                               /* where it glides from: is.place, with the size in place.z */
    vector to;
};
_Static_assert(offsetof(struct holder, to) == 0xA8 && sizeof(struct holder) == 180, "a holder");
enum { STAYS_HERE = 0, GOES_AWAY = 255 };           /* `what` of it */
enum { GLIDES_FOR = 60 };                           /* frames: `phase` counts them */
static void glide(kr_ctx *c, uint32_t object) {
    struct holder *h = EDIT(struct holder, object);
    vector *from = &h->is.place;
    float part = (float)h->is.phase * (1.0f / GLIDES_FOR), size = (h->to.z - from->z) * part + from->z;
    h->is.at.m[15] = h->is.at.m[10] = h->is.at.m[5] = h->is.at.m[0] = size;
    h->is.at.m[12] = (h->to.x - from->x) * part + from->x;
    h->is.at.m[13] = (h->to.y - from->y) * part + from->y;
    if (++h->is.phase > GLIDES_FOR) {
        *from = h->to;
        swd_is_not_told(c, object);
    }
}
static int32_t holder(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c065900u);
    FRAME(20);
    struct holder *h = EDIT(struct holder, object);
    switch (message) {
    case HOW_LARGE:
        return sizeof *h;
    case TICK:
        glide(c, object);
        return 0;
    case REACHED:
        if (h->is.what == GOES_AWAY) {
            swd_take_off(c, object);
            swd_delete_with_shadow(c, object);
        } else {
            EDIT(struct player, h->is.movement)->next = 0;                      /* It has come: that was all of its movement. */
            h->is.place.z = 1.0f;
        }
        return -1;
    case CHANGES:
        if (argument) {
            h->to = *VIEW(vector, argument);
            if (h->is.flags & IS_TOLD) h->is.place = (vector){h->is.at.m[12], h->is.at.m[13], h->is.at.m[15]};          /* from where it is now */
            else swd_is_told_now(c, object);
            swd_moves_no_more(c, object);
            h->is.phase = 0;
            return 0;
        }
        for (uint32_t other = h->is.sibling; other;) {                          /* If one still goes away here that is gone at once. */
            const struct object *o = VIEW(struct object, other);
            if (o->method == HOLDER && o->what == GOES_AWAY && o->place.x == h->is.place.x && o->place.y == h->is.place.y) {
                SPEND(64);
                swd_delete_part(c, other);
                break;
            }
            other = o->sibling;
            if (other) SPEND(23);
        }
        h->is.place.z = 0;
        swd_begin_own_movement(c, object, 1);
        h->is.what = GOES_AWAY;
        return 0;
    }
    return 0;
}
PORT(8c065900) { c->r[0] = (uint32_t)holder(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C065B60: a vehicle that turns about itself. Its size is one of its own. */
PORT(8c065b60) {
    ENTER(0x8c065b60u);
    FRAME(4);
    struct object *o = EDIT(struct object, c->r[4]);
    if (c->r[5] == TICK) {
        o->angles.y += 273.0f;
        swd_put_in_place_sized(c, c->r[4]);
    } else if (c->r[5] == BEGIN) {
        o->at.m[15] = 1.0f;
        o->place = (vector){0, 0, 0};
        swd_is_told_now(c, c->r[4]);
    }
    c->r[0] = 0;
}

static uint32_t make_holder(kr_ctx *c) {
    return swd_make_with_method(c, HOLDER, MENU_KIT(VEHICLE_KIT), A_HOLDER, WITH_SMOOTH_MOVEMENT);
}
static uint32_t make_vehicle(kr_ctx *c, uint32_t which) {
    uint32_t it = swd_make_with_method(c, TURNS, MENU_KIT(VEHICLE_KIT), which, WITH_MOVEMENT);
    swd_send(c, it, BEGIN, 0);
    return it;
}
static void hang_up(kr_ctx *c, uint32_t page, uint32_t holder, uint32_t it) {
    swd_put_in_place(c, holder);
    swd_hang_last(c, holder, it);
    swd_hang_first(c, page, holder);
}

/* 0x8C066840: a driver: one of the pictures that the only movement of that kit goes through */
static uint32_t make_driver(kr_ctx *c, int32_t which) {
    ENTER(0x8c066840u);
    FRAME(12);
    uint32_t it = swd_make(c, MENU_KIT(DRIVER_KIT), 0, sizeof(struct object), IN_PLACE);
    EDIT(struct object, it)->flags = MOVES;
    swd_begin_movement_at(c, it, 0, 0);
    swd_move_on(c, it, (float)which * 16.0f);
    return it;
}
PORT(8c066840) { c->r[0] = make_driver(c, (int32_t)c->r[4]); }

/* ---- what the three pages share ------------------------------------------------------------------------------------------------------------ */

enum { HIDDEN_FROM = 10 };                          /* The last three are left out as long as nobody has earned them. */
#define HAS_DECIDED(player) (0x1000000u << (player))                            /* flags of a page */
#define LOCKED   0x8C0E7B04u                        /* texts */
#define SELECTED 0x8C0E7B0Cu
#define CONTESTANTS_TITLE 0x8C0DC214u

static const uint8_t *known_by(uint32_t player) { return VIEW(struct profile, swd_profile_of((int32_t)player))->known; }
static int way_of(uint32_t held) { return !!(held & PRESSED(BUTTON_RIGHT)) - !!(held & PRESSED(BUTTON_LEFT)); }
static int32_t answer_of(uint32_t held) { return held & PRESSED(BUTTON_B) ? -1 : 0; }

/* Three numbers that grow one by one until they are what the vehicle is rated */
static void grow_bars(kr_ctx *c, uint8_t *bars, uint32_t vehicle, unsigned cycles) {
    const uint8_t *rated = VIEW(struct make, MAKE_OF(vehicle))->rated;
    for (int i = 0; i < 3; i++) {
        if (i) SPEND(cycles);
        int more = rated[i] - bars[i];
        bars[i] = (uint8_t)(bars[i] + (more < -1 ? -1 : more > 1 ? 1 : more));
    }
}
#define BARS       0x8C0DC1E4u                      /* the format of these: a sign, full squares and empty ones, three times */
#define FULL_ENDS  0x8C0E87B2u                      /* ten full squares end here, */
#define EMPTY_ONES 0x8C0E879Cu                      /* and ten empty ones begin */
static void write_bars(kr_ctx *c, uint32_t room, const uint8_t *bars, int32_t x) {
    uint32_t arguments[6];
    for (int i = 0; i < 3; i++) {
        arguments[2 * i] = FULL_ENDS - bars[i];
        arguments[2 * i + 1] = EMPTY_ONES + bars[i];
    }
    FRAME(28);
    swd_print(c, room, BARS, 6, arguments);
    swd_draw_text_at(c, *VIEW(uint32_t, LINE_FONT), room, x, 120);
}
/* A player's name, in the box for that */
#define FIRST_NAME_BOX  0x8C0E83A8u                 /* int16_t[4], both */
#define SECOND_NAME_BOX 0x8C0E83B0u
#define THE_CPU         0x8C0DC120u                 /* a text */
static void write_name(kr_ctx *c, uint32_t name, const int16_t *box) {
    FRAME(4);
    swd_set_blue(*VIEW(uint32_t, LINE_FONT));
    swd_write(c, *VIEW(uint32_t, LINE_FONT), name, box, 6);
    swd_set_grey(*VIEW(uint32_t, LINE_FONT), 128);
}
static void write_two_names(kr_ctx *c, int second_is_person) {
    write_name(c, swd_name_of_player(c, 0), kr_port_view(FIRST_NAME_BOX, 8));
    write_name(c, second_is_person ? swd_name_of_player(c, 1) : THE_CPU, kr_port_view(SECOND_NAME_BOX, 8));
}
static void type_name(kr_ctx *c, uint32_t at, uint32_t name, int32_t x, int32_t y) {
    swd_begin_typing(c, at, name, x, y, CENTRED | NO_FADING);
}

/* A page that comes over this one, and asks for more: who the opponents are, or how much the players bet. This one is hidden
 * meanwhile, all but its vehicles, which get out of the way. */
#define OPPONENTS_PAGE 0x8C065BE0u
#define BETS_PAGE      0x8C066300u
static uint32_t make_page_over(kr_ctx *c, uint32_t method) { return swd_make_with_method(c, method, 0, NONE, 0); }
static int32_t end_page(kr_ctx *c, uint32_t page, uint32_t argument, unsigned cycles) {         /* when it is folded up */
    if (argument == page && VIEW(struct object, page)->what == CLOSES) {
        swd_delete_part(c, page);
        return IS_OVER;
    }
    SPEND(cycles);
    return 0;
}

/* ---- the opponents -------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C065BE0: four of them, or three for two players on the same side. A frame shows which one is about to change; left and right
 * change it, up and down go to another one. Somebody has chosen for him at first (profiles.c). */
struct opponents_page {
    struct object is;
    uint8_t name[256];                              /* struct message */
    uint32_t setting, frame;
    uint32_t vehicles[4];                           /* their holders */
    uint8_t who[4];
    uint32_t unused;
    int32_t count, which;
    uint32_t taken;                                 /* a bit for each vehicle that the players have, or nobody has earned */
};
_Static_assert(offsetof(struct opponents_page, who) == 0x1C0 && sizeof(struct opponents_page) == 468, "a page");
enum { THE_FRAME = 10 };                            /* a piece of ROOM_KIT */
enum { HAS_ANOTHER = 4, IS_NEXT = 8 };              /* argument of CHANGES, with the number: this one has changed, or is about to */
#define OPPONENT_PLACES  0x8C0E8748u                /* vector[4], then vector[3] */
#define OPPONENTS_TITLE  0x8C0DC0F8u                /* texts */
#define NONE_OF_THEM     0x8C0DC10Cu
#define SELECT_BOTH_WAYS 0x8C0DBCA4u                /* hints: select, with another sign, accept and back */
static const vector *place_of_opponent(const struct opponents_page *p, uint32_t which) {
    return VIEW(vector, OPPONENT_PLACES + 12u * which + (p->count == 4 ? 0 : 48u));
}
/* For the mouse: the frame goes to the vehicle that it points at, and a click changes that one, back at its left and on at its right. */
static void point_at_opponents(const struct opponents_page *p) {
    enum { MIDDLE = 317, BELOW = 192, SCALE = 190, HALF = 48, HIGH = 72 };      /* measured: where the frame is in the picture */
    for (int32_t i = 0; i < p->count; i++) {
        const vector *at = place_of_opponent(p, (uint32_t)i);
        for (int32_t half = 0; half < 2; half++)
            swd_can_point_at((struct spot){.x = MIDDLE + (int32_t)(at->x * SCALE) - HALF + HALF * half, .y = BELOW + (int32_t)(at->y * SCALE) - HIGH / 2,
                                           .width = HALF, .height = HIGH, .down = i - p->which, .button = half ? BUTTON_RIGHT : BUTTON_LEFT});
    }
    swd_wheel_turns(WHEEL_TURNS_PICTURES);
}
static void answer_page(kr_ctx *c, uint32_t object, uint32_t answer) {         /* to the one that this hangs on */
    swd_send(c, swd_parent(c, object), CHOSEN, answer);
    swd_delete_part(c, object);
}
static void change_opponent(kr_ctx *c, uint32_t object, uint32_t held) {
    struct opponents_page *p = EDIT(struct opponents_page, object);
    int32_t which = p->which;
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        uint32_t taken = p->taken;
        if (!(*VIEW(uint32_t, OPTIONS) & OPTION_SAME)) {
            for (int32_t i = 0; i < p->count; i++) {
                if (i) SPEND(15);
                if (i != which && p->who[i] != NOBODY) taken |= 1u << p->who[i];
            }
        }
        uint8_t *who = &p->who[which];
        for (;;) {
            *who = (uint8_t)((*who + way_of(held) + VEHICLES + 1) % (VEHICLES + 1));
            if (!(taken >> *who & 1u)) break;
            SPEND(25);
        }
        swd_send(c, p->vehicles[which], CHANGES, 0);
        swd_send(c, object, CHANGES, (uint32_t)which | HAS_ANOTHER | IS_NEXT);
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 3, FOLLOWS, own_place_address(object));
    }
    if (held & PRESSED(BUTTON_UP | BUTTON_DOWN)) {
        int32_t next = which + p->count + (held & PRESSED(BUTTON_DOWN) ? 1 : -1);
        next -= swd_quotient(c, next, p->count) * p->count;
        p->which = next;
        swd_menu_sound(c, 1, 0);
        swd_send(c, object, CHANGES, (uint32_t)next | IS_NEXT);
    }
}
/* Returns 0 if there are none. That is only for the options to allow. */
static int take_opponents(kr_ctx *c, uint32_t object) {
    struct opponents_page *p = EDIT(struct opponents_page, object);
    struct setting *s = EDIT(struct setting, p->setting);
    int any = p->who[0] < NOBODY || p->who[1] < NOBODY || p->who[2] < NOBODY || (p->count == 4 && p->who[3] < NOBODY);
    if (!any && !(*VIEW(uint32_t, OPTIONS) & OPTION_ALONE)) return 0;
    for (int32_t i = 0; i < p->count; i++) {
        if (i) SPEND(16);
        s->vehicles[2 + i] = p->who[i] < NOBODY ? (int8_t)p->who[i] : -1;
    }
    if (!any) s->mode = BATTLE_TOO;
    return 1;
}
static void begin_opponents(kr_ctx *c, uint32_t object, uint32_t setting) {
    struct opponents_page *p = EDIT(struct opponents_page, object);
    const struct setting *s = VIEW(struct setting, setting);
    p->setting = setting;
    swd_put_in_place(c, object);
    swd_wake_page(c, object);
    swd_set_hints(c, 3, SELECT_BOTH_WAYS);
    p->frame = swd_make(c, MENU_KIT(ROOM_KIT), THE_FRAME, sizeof(struct object), WITH_MOVEMENT | IN_PLACE);
    swd_hang_last(c, object, p->frame);
    int two = (uint8_t)s->mode > A_DEMO;
    p->count = two ? 3 : 4;
    uint32_t taken = swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF));
    if (two) taken &= swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF + 1u));
    taken |= 1u << s->vehicles[0];
    if (two) taken |= 1u << s->vehicles[1];
    p->taken = taken;
    for (int32_t i = 0; i < p->count; i++) {
        if (i) SPEND(15);
        p->who[i] = (uint8_t)s->vehicles[2 + i];
        swd_send(c, object, CHANGES, (uint32_t)i | HAS_ANOTHER);
    }
    swd_send(c, object, CHANGES, IS_NEXT);
    *EDIT(uint32_t, ANYONE_HOLDS) = 0;
}
static int32_t opponents_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c065be0u);
    FRAME(48);
    struct opponents_page *p = EDIT(struct opponents_page, object);
    uint32_t name = object + (uint32_t)offsetof(struct opponents_page, name);
    switch (message) {
    case TICK: {
        struct object *frame = EDIT(struct object, p->frame);
        vector *at = swd_at(p->frame);              /* It gets there more and more slowly. */
        at->x = (frame->place.x - at->x) * 0.0625f + at->x;
        at->y = (frame->place.y - at->y) * 0.0625f + at->y;
        at->z = (frame->place.z - at->z) * 0.0625f + at->z;
        uint32_t held = *VIEW(uint32_t, ANYONE_HOLDS);
        if (!(held & ANY_PRESSED)) return 0;
        change_opponent(c, object, held);
        if (held & PRESSED(BUTTON_B)) {
            swd_menu_sound(c, 1, 1);
            answer_page(c, object, 0);
        } else if (!(held & PRESSED(BUTTON_A | BUTTON_START))) {
            SPEND(19);
        } else if (take_opponents(c, object)) {
            swd_menu_sound(c, 1, 7);
            answer_page(c, object, object + (uint32_t)offsetof(struct opponents_page, who));                    /* anything but 0 */
        } else {
            swd_menu_sound(c, 1, 8);
        }
        return 0;
    }
    case IS_DRAWN:
        if (!swd_page_shows(c, object)) {
            SPEND(40);
            return 0;
        }
        swd_write_title(c, OPPONENTS_TITLE);
        swd_set_grey(*VIEW(uint32_t, LINE_FONT), 128);
        swd_type_on(c, name);
        point_at_opponents(p);
        return 0;
    case CHANGES: {
        uint32_t which = argument & 3u;
        const vector *place = place_of_opponent(p, which);
        if (argument & HAS_ANOTHER) {
            uint32_t holder = make_holder(c), it = make_vehicle(c, p->who[which]);
            EDIT(struct object, it)->at.m[15] = 0.35f;
            vector *its = &EDIT(struct object, holder)->place;
            its->x += place->x;
            its->y += place->y;
            its->z += place->z;
            p->vehicles[which] = holder;
            hang_up(c, object, holder, it);
        }
        if (argument & IS_NEXT) {
            FRAME(4);
            type_name(c, name, p->who[which] == NOBODY ? NONE_OF_THEM : swd_contestant(p->who[which])->vehicle, 160, 158);
            EDIT(struct object, p->frame)->place = *place;
        }
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:
        begin_opponents(c, object, argument);
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c065be0) { c->r[0] = (uint32_t)opponents_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- how much they bet ------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C066300 */
struct bets_page {
    struct object is;                               /* its flags: HAS_DECIDED */
    char odds[16], text[258];
    uint8_t second_is_person;
    uint8_t unused;
};
_Static_assert(offsetof(struct bets_page, text) == 0xB8 && offsetof(struct bets_page, second_is_person) == 0x1BA && sizeof(struct bets_page) == 444,
               "a page");
enum { LEAST_BET = 100, MOST_BET = 1000 };          /* and a multiple of the first */
#define BETS_TITLE  0x8C0DC114u                     /* texts */
#define BETS_FORMAT 0x8C0DC128u                     /* what each has won and lost, his money, his bet, and what that would bring him */
#define ODDS_FORMAT 0x8C0DC1C4u
#define BET_ACCEPT_BACK 0x8C0DC1B0u                 /* hints */
static void change_bet(kr_ctx *c, uint32_t object, uint32_t player) {
    struct bets_page *p = EDIT(struct bets_page, object);
    uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * player);
    if (!(held & ANY_PRESSED)) return;
    if (way_of(held)) {
        int32_t *bet = EDIT(int32_t, BETS + 4u * player), more = *bet + way_of(held) * LEAST_BET;
        *bet = more < LEAST_BET ? LEAST_BET : more > MOST_BET ? MOST_BET : more;
        p->is.flags &= ~HAS_DECIDED(player);
        swd_send(c, object, CHANGES, 0);
    }
    if (held & PRESSED(BUTTON_B)) {
        swd_menu_sound(c, 1, 1);
        answer_page(c, object, 0);
    } else if (held & PRESSED(BUTTON_A | BUTTON_START)) {
        p->is.flags |= HAS_DECIDED(player);
        swd_send(c, object, CHANGES, 0);
        swd_menu_sound(c, 1, 7);
        if (!(~p->is.flags & (HAS_DECIDED(0) | HAS_DECIDED(1)))) answer_page(c, object, object);
    }
}
static void write_bets(kr_ctx *c, uint32_t object) {
    const struct bets_page *p = VIEW(struct bets_page, object);
    enum { TO_THE_LEFT = 135, TO_THE_RIGHT = 136 }; /* two signs of the font, around a bet that can still change */
    const int32_t *wins = kr_port_view(WINS, 8), *losses = kr_port_view(LOSSES, 8), *bets = kr_port_view(BETS, 8), *odds = kr_port_view(ODDS, 8);
    uint32_t left[2], right[2];
    for (int i = 0; i < 2; i++) {
        int has = (p->is.flags & HAS_DECIDED(i)) != 0;
        left[i] = has ? ' ' : TO_THE_LEFT;
        right[i] = has ? ' ' : TO_THE_RIGHT;
    }
    int32_t brings = (swd_quotient(c, bets[0] * odds[1], odds[0]) + 2) / 5 * 5;                                 /* to the next multiple of five */
    int32_t brings_other = (swd_quotient(c, bets[1] * odds[0], odds[1]) + 2) / 5 * 5;
    swd_print(c, object + (uint32_t)offsetof(struct bets_page, text), BETS_FORMAT, 14, (uint32_t[]){
        (uint32_t)wins[0], (uint32_t)losses[0], (uint32_t)wins[1], (uint32_t)losses[1], 1000, 1000,
        left[0], (uint32_t)bets[0], right[0], left[1], (uint32_t)bets[1], right[1], (uint32_t)brings, (uint32_t)brings_other});
}
static int32_t bets_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c066300u);
    FRAME(40);
    struct bets_page *p = EDIT(struct bets_page, object);
    switch (message) {
    case TICK:
        for (uint32_t player = 0;; player++) {      /* even when the page is gone, since the first one wanted to go back */
            change_bet(c, object, player);
            if (player + 1u > p->second_is_person) break;
            SPEND(138);
        }
        return 0;
    case IS_DRAWN: {
        if (!swd_page_shows(c, object)) {
            SPEND(42);
            return 0;
        }
        swd_write_title(c, BETS_TITLE);
        write_two_names(c, p->second_is_person);
        swd_can_bet(p->second_is_person != 0);
        FRAME(4);
        swd_draw_text_at(c, *VIEW(uint32_t, LINE_FONT), object + (uint32_t)offsetof(struct bets_page, odds), 160, 48);
        swd_draw_text_at(c, *VIEW(uint32_t, LINE_FONT), object + (uint32_t)offsetof(struct bets_page, text), 32, 88);
        return 0;
    }
    case CHANGES:
        write_bets(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        const struct setting *s = VIEW(struct setting, argument);
        p->second_is_person = (uint8_t)s->mode > A_DEMO;
        int32_t *money = kr_port_edit(MONEY, 8);
        money[0] = money[1] = 1000;
        swd_set_odds(c, (uint8_t)s->vehicles[0], (uint8_t)s->vehicles[1], p->second_is_person);
        swd_put_in_place(c, object);
        swd_wake_page(c, object);
        swd_set_hints(c, 3, BET_ACCEPT_BACK);
        swd_print(c, object + (uint32_t)offsetof(struct bets_page, odds), ODDS_FORMAT, 2,
                  (uint32_t[]){*VIEW(uint32_t, ODDS), *VIEW(uint32_t, ODDS + 4u)});
        if (!p->second_is_person) p->is.flags |= HAS_DECIDED(1);                /* The computer has. */
        swd_send(c, object, CHANGES, 0);
        memset(kr_port_edit(PLAYERS_HOLD, 8), 0, 8);
        return 0;
    }
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c066300) { c->r[0] = (uint32_t)bets_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- one player ----------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0668A0 */
struct one_page {
    struct object is;
    uint32_t vehicle, driver;                       /* their holders */
    uint32_t setting;                               /* struct setting, in the room (menus.c) */
    uint8_t names[2][256];                          /* struct message, both: the driver's and the vehicle's */
    uint8_t bars[4];                                /* three of them */
    int32_t chosen;
};
_Static_assert(offsetof(struct one_page, names) == 0xB4 && sizeof(struct one_page) == 700, "a page");
#define ONE_TITLE 0x8C0DC1D0u                       /* a text */
static int one_chooses(kr_ctx *c, uint32_t object) {                            /* Returns 0 if he cannot have that one. */
    struct one_page *p = EDIT(struct one_page, object);
    uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD);
    const uint8_t *known = known_by(0);
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        for (;;) {
            p->chosen = (p->chosen + way_of(held) + VEHICLES) % VEHICLES;
            if (p->chosen < HIDDEN_FROM || known[p->chosen]) break;
            SPEND(29);
        }
        swd_send(c, p->vehicle, CHANGES, 0);
        swd_send(c, p->driver, CHANGES, 0);
        swd_send(c, object, CHANGES, 0);
    }
    if (held & PRESSED(BUTTON_B)) {
        swd_menu_sound(c, 1, 1);
        swd_answer_and_close(c, object, ~0u);
        return 1;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START))) return 1;
    if (!known[p->chosen]) {
        swd_menu_sound(c, 1, 8);
        return 0;
    }
    swd_menu_sound(c, 1, 7);
    struct setting *s = EDIT(struct setting, p->setting);
    s->vehicles[0] = (int8_t)p->chosen;
    if (s->mode != BATTLE) {
        swd_answer_and_close(c, object, (uint32_t)p->chosen);
        return 1;
    }
    uint32_t opponents = make_page_over(c, OPPONENTS_PAGE), place = IN_FRAME(0);
    *EDIT(vector, place) = (vector){-0.625f, -0.1875f, 0.7f};
    swd_put_page_to_sleep(c, object);
    swd_send(c, p->vehicle, CHANGES, place);
    swd_send(c, p->driver, CHANGES, 0);
    swd_hang_first(c, object, opponents);
    uint32_t taken = 1u << p->chosen | swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF));
    swd_choose_others(c, s, 4, taken);
    swd_send(c, opponents, BEGIN, p->setting);
    return 1;
}
static int32_t one_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0668a0u);
    FRAME(124);
    struct one_page *p = EDIT(struct one_page, object);
    uint32_t names = object + (uint32_t)offsetof(struct one_page, names);
    switch (message) {
    case TICK:
        if (*VIEW(uint32_t, ANYONE_HOLDS) & ANY_PRESSED && !one_chooses(c, object)) return 0;
        if (!(*VIEW(uint32_t, FRAMES) & 3u)) grow_bars(c, p->bars, (uint32_t)p->chosen, 35);
        return 0;
    case REACHED:
        return end_page(c, object, argument, 18);
    case IS_DRAWN: {
        if (!swd_page_shows(c, object)) {
            SPEND(51);
            return 0;
        }
        swd_can_go_sideways(0, 60, 640, 340, 0);
        swd_write_title(c, ONE_TITLE);
        write_name(c, swd_name_of_player(c, 0), kr_port_view(TITLE_BOX, 8));
        swd_type_on(c, names);
        swd_type_on(c, names + 256u);
        write_bars(c, IN_FRAME(12), p->bars, 200);
        return 0;
    }
    case TIME_IS_UP:
        swd_wake_page(c, object);
        swd_set_hints(c, 3, SELECT_ACCEPT_BACK);
        swd_send(c, object, CHANGES, 0);
        return 0;
    case CHANGES: {
        uint32_t holder = make_holder(c), it = make_vehicle(c, (uint16_t)p->chosen);
        vector *place = &EDIT(struct object, holder)->place;
        place->x = 0.5f;
        place->y = -0.15625f;
        hang_up(c, object, holder, it);
        p->vehicle = holder;
        holder = make_holder(c);
        place = &EDIT(struct object, holder)->place;
        place->x = -0.75f;
        place->y = 0.046875f;
        swd_put_in_place(c, holder);
        swd_hang_last(c, holder, make_driver(c, p->chosen));
        p->driver = holder;
        swd_hang_first(c, object, holder);
        const struct contestant *who = swd_contestant((uint32_t)p->chosen);
        FRAME(4);
        type_name(c, names, who->driver, 80, 158);
        type_name(c, names + 256u, known_by(0)[p->chosen] ? who->vehicle : LOCKED, 200, 158);
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 3, FOLLOWS, own_place_address(object));
        swd_menu_sound_of(c, 1, VIEW(struct kit, MENU_KIT(VEHICLE_KIT))->sounds, (uint32_t)p->chosen);
        memset(p->bars, 0, 3);
        return 0;
    }
    case CHOSEN: {                                  /* what the page with the opponents says: no if one wants to go back */
        if (argument) {
            swd_answer_and_close(c, object, (uint32_t)p->chosen);
            return 0;
        }
        uint32_t holder = make_holder(c), place = IN_FRAME(0);
        *EDIT(vector, place) = (vector){0.5f, -0.15625f, 1.0f};
        vector *of_driver = &EDIT(struct object, holder)->place;
        of_driver->x = -0.75f;
        of_driver->y = 0.046875f;
        swd_put_in_place(c, holder);
        swd_hang_last(c, holder, make_driver(c, p->chosen));
        p->driver = holder;
        swd_hang_first(c, object, holder);
        swd_send(c, p->vehicle, CHANGES, place);
        swd_wake_page(c, object);
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:
        p->setting = argument + SETTING_OF_ROOM;
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c0668a0) { c->r[0] = (uint32_t)one_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- two players, or one against the computer --------------------------------------------------------------------------------------------------- */

/* 0x8C067080: both choose at the same time, and it goes on when both have decided. Player n has the sounds of number n + 1. */
struct two_page {
    struct object is;                               /* its flags: HAS_DECIDED */
    uint32_t vehicles[2];                           /* their holders */
    uint32_t setting;
    uint8_t names[2][256];                          /* struct message, both */
    int32_t second_is_person;
    uint32_t unknown;                               /* a bit for each vehicle that none of them has earned */
    uint8_t bars[2][3];
    int16_t chosen[2];
};
_Static_assert(offsetof(struct two_page, second_is_person) == 0x2B4 && offsetof(struct two_page, chosen) == 0x2C2 && sizeof(struct two_page) == 712,
               "a page");
static uint32_t name_at(uint32_t object, uint32_t player) { return object + (uint32_t)offsetof(struct two_page, names) + 256u * player; }

/* "Wade Vox - versus - Boba Fett", or both together: numbers of sounds */
#define TO_SAY 0x8C0EC9C0u                          /* uint8_t[4] */
enum { VERSUS = 13, THAT_IS_ALL = 255 };
static void say_who(kr_ctx *c, const struct two_page *p, int8_t mode) {
    uint8_t *say = kr_port_edit(TO_SAY, 4);
    *say++ = (uint8_t)p->chosen[0];
    if (mode != TOGETHER && mode != TOURNAMENT_TOGETHER) *say++ = VERSUS;
    *say++ = (uint8_t)p->chosen[1];
    *say = THAT_IS_ALL;
    swd_say_in_turn(c, MENU_KIT(VEHICLE_KIT), TO_SAY);
}
/* Both vehicles get out of the way of the other page. */
static void move_both(kr_ctx *c, const struct two_page *p, uint32_t place, float x, float other_x, float y, float size) {
    *EDIT(vector, place) = (vector){x, y, size};
    swd_send(c, p->vehicles[0], CHANGES, place);
    EDIT(vector, place)->x = other_x;
    swd_send(c, p->vehicles[1], CHANGES, place);
}
static void two_go_on(kr_ctx *c, uint32_t object) {
    struct two_page *p = EDIT(struct two_page, object);
    struct setting *s = EDIT(struct setting, p->setting);
    say_who(c, p, s->mode);
    s->vehicles[0] = (int8_t)p->chosen[0];
    s->vehicles[1] = (int8_t)p->chosen[1];
    if (s->mode == TOGETHER) {
        uint32_t opponents = make_page_over(c, OPPONENTS_PAGE);
        swd_put_page_to_sleep(c, object);
        move_both(c, p, IN_FRAME(0), -1.0f, -0.25f, -0.25f, 0.6f);
        swd_hang_first(c, object, opponents);
        uint32_t unknown = swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF));
        unknown |= swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF + 1u));
        swd_choose_others(c, s, 3, 1u << p->chosen[1] | 1u << p->chosen[0] | unknown);
        swd_send(c, opponents, BEGIN, p->setting);
    } else if (s->mode == HIGH_STAKES || s->mode == HIGH_STAKES_OF_TWO) {
        uint32_t bets = make_page_over(c, BETS_PAGE);
        swd_put_page_to_sleep(c, object);
        move_both(c, p, IN_FRAME(12), -0.75f, 0.75f, -0.25f, 0.6f);
        swd_hang_first(c, object, bets);
        swd_send(c, bets, BEGIN, p->setting);
    } else {
        swd_answer_and_close(c, object, 0);
    }
}
static void one_of_two_chooses(kr_ctx *c, uint32_t object, uint32_t player) {
    struct two_page *p = EDIT(struct two_page, object);
    uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * player);
    int16_t *chosen = &p->chosen[player];
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        for (;;) {
            *chosen = (int16_t)((*chosen + way_of(held) + VEHICLES) % VEHICLES);
            if (*chosen < HIDDEN_FROM || !(p->unknown >> *chosen & 1u)) break;
            SPEND(30);
        }
        p->is.flags &= ~HAS_DECIDED(player);
        swd_send(c, p->vehicles[player], CHANGES, 0);
        swd_send(c, object, CHANGES, player);
    }
    if (held & PRESSED(BUTTON_B)) {
        swd_menu_sound(c, 1, 1);
        swd_answer_and_close(c, object, ~0u);
        return;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START)) || p->is.flags & HAS_DECIDED(player)) return;
    int is_taken = !(*VIEW(uint32_t, OPTIONS) & OPTION_SAME) && p->is.flags & HAS_DECIDED(1u - player) && p->chosen[0] == p->chosen[1];
    if (p->unknown >> *chosen & 1u || is_taken) {
        swd_menu_sound(c, player + 1u, 8);
        return;
    }
    swd_menu_sound(c, player + 1u, 7);
    p->is.flags |= HAS_DECIDED(player);
    ON_STACK(4) type_name(c, name_at(object, player), SELECTED, (int32_t)(player * 160u) + 80, 158);
    if (~p->is.flags & (HAS_DECIDED(0) | HAS_DECIDED(1))) SPEND(67);
    else two_go_on(c, object);
}
static int32_t two_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c067080u);
    FRAME(164);
    struct two_page *p = EDIT(struct two_page, object);
    switch (message) {
    case TICK:
        if (*VIEW(uint32_t, ANYONE_HOLDS) & ANY_PRESSED && p->second_is_person >= 0) {
            for (uint32_t player = 0;; player++) {
                one_of_two_chooses(c, object, player);
                if ((int32_t)player + 1 > p->second_is_person) break;
                SPEND(555);
            }
        }
        if (!(*VIEW(uint32_t, FRAMES) & 3u)) {
            for (int i = 0; i < 2; i++) {
                if (i) SPEND(61);
                grow_bars(c, p->bars[i], (uint32_t)p->chosen[i], 43);
            }
        }
        return 0;
    case REACHED:
        return end_page(c, object, argument, 16);
    case IS_DRAWN:
        if (!swd_page_shows(c, object)) {
            SPEND(64);
            return 0;
        }
        swd_write_title(c, CONTESTANTS_TITLE);
        write_two_names(c, p->second_is_person);
        for (uint32_t i = 0; i < 2; i++) {
            if (i) SPEND(65);
            if (!i || p->second_is_person) swd_can_go_sideways(320 * (int32_t)i, 60, 320, 340, i + 1u);
            swd_type_on(c, name_at(object, i));
            write_bars(c, IN_FRAME(24), p->bars[i], (int32_t)(80u + 160u * i));
        }
        return 0;
    case TIME_IS_UP:
        swd_wake_page(c, object);
        swd_set_hints(c, 3, SELECT_ACCEPT_BACK);
        if (p->second_is_person) {
            p->chosen[1] = 1;
        } else {                                    /* The computer has decided. */
            uint32_t unknown = swd_unknown_vehicles(c, *VIEW(uint8_t, PROFILE_OF));
            int32_t which;
            while (unknown >> (which = swd_random(c) * VEHICLES / 32768) & 1u) SPEND(16);
            p->chosen[1] = (int16_t)which;
            p->is.flags |= HAS_DECIDED(1);
        }
        swd_send(c, object, CHANGES, 0);
        swd_send(c, object, CHANGES, 1);
        return 0;
    case CHANGES: {                                 /* of player `argument` */
        uint32_t holder = make_holder(c), chosen = (uint16_t)p->chosen[argument], it = make_vehicle(c, chosen);
        vector *place = &EDIT(struct object, holder)->place;
        place->x = argument ? 0.78125f : -0.78125f;
        place->y = -0.15625f;
        p->vehicles[argument] = holder;
        hang_up(c, object, holder, it);
        int is_locked = (!argument || p->second_is_person) && p->unknown >> chosen & 1u;
        FRAME(4);
        type_name(c, name_at(object, argument), is_locked ? LOCKED : swd_contestant(chosen)->vehicle, (int32_t)(argument * 160u) + 80, 158);
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 3, FOLLOWS, own_place_address(object));
        memset(p->bars[argument], 0, 3);
        return 0;
    }
    case CHOSEN: {                                  /* what the page over this one says: no if they want to go back */
        if (argument) {
            swd_answer_and_close(c, object, 0);
            return 0;
        }
        move_both(c, p, IN_FRAME(0), -0.78125f, 0.78125f, -0.15625f, 1.0f);
        p->is.flags &= ~(HAS_DECIDED(0) | (p->second_is_person ? HAS_DECIDED(1) : 0u));
        FRAME(4);
        for (uint32_t i = 0; i < 2; i++)
            type_name(c, name_at(object, i), swd_contestant((uint32_t)p->chosen[i])->vehicle, (int32_t)(80u + 160u * i), 158);
        swd_wake_page(c, object);
        swd_set_hints(c, 3, SELECT_ACCEPT_BACK);
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        p->setting = argument + SETTING_OF_ROOM;
        p->second_is_person = (uint8_t)VIEW(struct setting, p->setting)->mode > A_DEMO;
        uint32_t unknown = 0;
        for (uint32_t i = 0; i < VEHICLES; i++) {
            if (i) SPEND(17);
            if (!known_by(0)[i] && !(p->second_is_person && known_by(1)[i])) unknown |= 1u << i;
        }
        p->unknown = unknown;
        return 0;
    }
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c067080) { c->r[0] = (uint32_t)two_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- up to four players ------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C067C60: whoever has no controller has NOBODY. If only one has not decided yet he has six seconds, unless he does something. */
struct four_page {
    struct object is;                               /* its flags: HAS_DECIDED */
    int32_t waited, waits_for;                      /* for so many ticks already, and the player */
    uint32_t vehicles[4];
    uint32_t setting;
    uint8_t names[4][256];
    int16_t chosen[4];
    uint32_t unknown;
};
_Static_assert(offsetof(struct four_page, names) == 0xC4 && offsetof(struct four_page, chosen) == 0x4C4 && sizeof(struct four_page) == 1232, "a page");
enum { WAITS_FOR = 6 * 60 };
static uint32_t name_of_four(uint32_t object, uint32_t player) { return object + (uint32_t)offsetof(struct four_page, names) + 256u * player; }
static int32_t line_of(uint32_t player) { return player & 2u ? 158 : 86; }      /* two of them above the other two */
static int32_t row_of(uint32_t player) { return (int32_t)((player & 1u) * 160u) + 80; }

static void four_go_on(kr_ctx *c, uint32_t object, uint32_t answer) {
    const struct four_page *p = VIEW(struct four_page, object);
    struct setting *s = EDIT(struct setting, p->setting);
    for (int i = 0; i < 4; i++) s->vehicles[i] = p->chosen[i] >= NOBODY ? -1 : (int8_t)p->chosen[i];
    swd_answer_and_close(c, object, answer);
}
/* `other` is the game's mistake: whom it means is always the one that it looked at last for something else. */
static void one_of_four_chooses(kr_ctx *c, uint32_t object, uint32_t player, uint32_t *other) {
    struct four_page *p = EDIT(struct four_page, object);
    uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * player);
    int16_t *chosen = &p->chosen[player];
    if (!(p->is.flags & HAS_DECIDED(*other)) && held & PRESSED(BUTTON_A | BUTTON_START | BUTTON_LEFT | BUTTON_RIGHT)) p->waited = 0;
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        for (;;) {
            *chosen = (int16_t)((*chosen + way_of(held) + VEHICLES) % VEHICLES);
            if (*chosen < HIDDEN_FROM || !(p->unknown >> *chosen & 1u)) break;
            SPEND(31);
        }
        p->is.flags &= ~HAS_DECIDED(player);
        swd_send(c, p->vehicles[player], CHANGES, 0);
        swd_send(c, object, CHANGES, player);
    }
    if (held & PRESSED(BUTTON_B)) {
        swd_menu_sound(c, 1, 1);
        swd_answer_and_close(c, object, ~0u);
        return;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START)) || p->is.flags & HAS_DECIDED(player)) return;
    for (*other = 0; !(p->is.flags & HAS_DECIDED(*other) && p->chosen[*other] == *chosen);) {
        if (++*other > 3) break;
        SPEND(13);
    }
    int is_taken = !(*VIEW(uint32_t, OPTIONS) & OPTION_SAME) && *other <= 3;
    if (p->unknown >> *chosen & 1u || is_taken) {
        swd_menu_sound(c, player + 1u, 8);
        return;
    }
    swd_menu_sound(c, player + 1u, 7);
    p->is.flags |= HAS_DECIDED(player);
    ON_STACK(4) swd_begin_message(c, name_of_four(object, player), SELECTED, row_of(player), line_of(player), CENTRED | NO_FADING);
    int decided = 0, are_not_there = 0;
    for (*other = 0; *other < 4; ++*other) {
        if (*other) SPEND(15);
        if (p->is.flags & HAS_DECIDED(*other)) decided++;
        else are_not_there += p->chosen[*other] >= NOBODY;
    }
    if (decided > 2 && decided + are_not_there > 3) four_go_on(c, object, (uint32_t)answer_of(held));
}
static void look_who_is_there(kr_ctx *c, uint32_t object) {
    struct four_page *p = EDIT(struct four_page, object);
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(59);
        int is_there = VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * i)->connected != 0;
        if (is_there == (p->chosen[i] < NOBODY)) continue;
        p->chosen[i] = is_there ? 0 : NOBODY;
        p->is.flags &= ~HAS_DECIDED(i);
        swd_send(c, p->vehicles[i], CHANGES, 0);
        swd_send(c, object, CHANGES, i);
    }
}
/* A box for a player's name, or for how many seconds are left for him */
static uint32_t copy_box(uint32_t to, uint32_t player, int further_down) {
    memcpy(kr_port_edit(to, 8), kr_port_view(player & 1u ? SECOND_NAME_BOX : FIRST_NAME_BOX, 8), 8);
    int16_t *y = EDIT(int16_t, to + 2u);
    *y = (int16_t)(*y + (player & 2u ? 72 : 0) + further_down);
    return to;
}
#define SECONDS_LEFT 0x8C0DC228u                    /* "%d" */
static int32_t four_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c067c60u);
    FRAME(140);
    struct four_page *p = EDIT(struct four_page, object);
    switch (message) {
    case TICK: {                                    /* `argument`: so many of them */
        look_who_is_there(c, object);
        int decided = 0;
        for (int i = 0; i < 4; i++) {
            if (i) SPEND(12);
            if (p->is.flags & HAS_DECIDED(i)) decided++;
            else p->waits_for = i;
        }
        if (argument && decided > 2) {
            p->waited += (int32_t)argument;
            if (p->waited >= WAITS_FOR) {           /* He does not take part. */
                p->chosen[p->waits_for] = NOBODY;
                four_go_on(c, object, 0);
                return 0;
            }
        }
        if (!(*VIEW(uint32_t, ANYONE_HOLDS) & ANY_PRESSED)) {
            SPEND(27);
            return 0;
        }
        uint32_t other = 4;
        for (uint32_t player = 0; player < 4; player++) {
            if (player) SPEND(338);
            one_of_four_chooses(c, object, player, &other);
        }
        return 0;
    }
    case REACHED:
        return end_page(c, object, argument, 24);
    case IS_DRAWN: {
        if (!swd_page_shows(c, object)) {
            SPEND(89);
            return 0;
        }
        swd_write_title(c, CONTESTANTS_TITLE);
        uint32_t box = IN_FRAME(0);
        for (uint32_t i = 0; i < 4; i++) {
            if (i) SPEND(69);
            copy_box(box, i, 0);
            swd_can_go_sideways(i & 1u ? 320 : 0, i & 2u ? 230 : 60, 320, 170, i + 1u);
            write_name(c, swd_name_of_player(c, i), kr_port_view(box, 8));
            swd_type_on(c, name_of_four(object, i));
        }
        if (p->waited >= 60) {
            uint32_t text = box + 16u;
            box += 8u;
            swd_print(c, text, SECONDS_LEFT, 1, (uint32_t[]){(uint32_t)(WAITS_FOR / 60 - p->waited / 60)});
            copy_box(box, (uint32_t)p->waits_for, 36);
            swd_set_grey(*VIEW(uint32_t, PAGE_FONT), 128);
            FRAME(4);
            swd_write(c, *VIEW(uint32_t, PAGE_FONT), text, kr_port_view(box, 8), 10);
        }
        return 0;
    }
    case TIME_IS_UP:
        swd_wake_page(c, object);
        swd_set_hints(c, 3, SELECT_ACCEPT_BACK);
        for (uint32_t i = 0; i < 4; i++) {
            if (i) SPEND(13);
            p->chosen[i] = (int16_t)i;
            swd_send(c, object, CHANGES, i);
        }
        return 0;
    case CHANGES: {                                 /* of player `argument` */
        uint32_t holder = make_holder(c), chosen = (uint16_t)p->chosen[argument], it = make_vehicle(c, chosen);
        EDIT(struct object, it)->at.m[15] = 0.6f;
        vector *place = &EDIT(struct object, holder)->place;
        place->x = argument & 1u ? 0.78125f : -0.78125f;
        place->y = argument & 2u ? 0.375f : -0.3125f;
        p->vehicles[argument] = holder;
        hang_up(c, object, holder, it);
        uint32_t name = p->chosen[argument] >= NOBODY ? 0x8C0DC22Cu : swd_contestant(chosen)->vehicle;
        if (p->unknown >> chosen & 1u) name = LOCKED;
        FRAME(4);
        type_name(c, name_of_four(object, argument), name, row_of(argument), line_of(argument));
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 3, FOLLOWS, own_place_address(object));
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        uint32_t unknown = 0;
        for (uint32_t i = 0; i < VEHICLES; i++) {
            if (i) SPEND(21);
            if (!known_by(0)[i] && !known_by(1)[i] && !known_by(2)[i] && !known_by(3)[i]) unknown |= 1u << i;
        }
        p->unknown = unknown;
        p->setting = argument + SETTING_OF_ROOM;
        p->waited = 0;
        return 0;
    }
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c067c60) { c->r[0] = (uint32_t)four_page(c, c->r[4], c->r[5], c->r[6]); }
