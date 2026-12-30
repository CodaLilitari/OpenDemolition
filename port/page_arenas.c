/* OpenDemolition's port: two pages of the menus with the arenas: the one where one is chosen, and the chart of a tournament.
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

#include <stddef.h>

struct arena { uint16_t piece, unused; uint32_t name; };                        /* the planet it is on, a piece of ARENA_KIT, and a text */
#define ARENA_AT(which) VIEW(struct arena, 0x8C0E7B18u + 8u * (uint32_t)(which))
enum { ITS_GALAXY = 7, PLANETS_WAY = 8 };           /* and two more pieces of that */

/* ---- which arena ---------------------------------------------------------------------------------------------------------------------- */

/* 0x8C068600: turns about itself */
PORT(8c068600) {
    ENTER(0x8c068600u);
    FRAME(4);
    if (c->r[5] == TICK) {
        EDIT(struct object, c->r[4])->angles.z += 273.0f;
        swd_put_in_place(c, c->r[4]);
    }
    c->r[0] = 0;
}

/* 0x8C068640: what a planet hangs on that comes from the side, turns there, and goes to the other side when another one comes. If
 * it has not even arrived by then it still does, but the one before it is gone at once. */
enum { COMES, HAS_TO_GO, GOES };                    /* `what` of it. While it is there it is HAS_TO_GO too, and does not move. */
static int32_t planet(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c068640u);
    FRAME(12);
    struct object *o = EDIT(struct object, object);
    switch (message) {
    case TICK:
        EDIT(struct object, o->child)->angles.y += 136.0f;
        swd_put_in_place(c, o->child);
        return 0;
    case BEGIN: {
        swd_is_told_now(c, object);
        uint32_t it = swd_make(c, MENU_KIT(ARENA_KIT), ARENA_AT(argument)->piece, sizeof(struct object), WITH_MOVEMENT | IN_PLACE);
        swd_hang_first(c, object, it);
        EDIT(struct object, it)->place = (vector){0, 0, 0};
        return 0;
    }
    case REACHED:
        if (o->what == COMES) {
            swd_send(c, swd_parent(c, object), REACHED, object);
            o->flags |= MOVES;
            o->what = HAS_TO_GO;
        } else if (o->what == HAS_TO_GO) {
            swd_begin_movement(c, object, 1);
            o->what = GOES;
        } else {
            swd_delete_part(c, object);
        }
        return -1;
    case CHANGES:
        if (o->what == COMES) {
            o->what = HAS_TO_GO;
            if (VIEW(struct object, o->sibling)->piece != ITS_GALAXY) swd_delete_part(c, o->sibling);
        } else {
            swd_begin_movement(c, object, 1);
            o->flags &= ~(uint32_t)MOVES;
            o->what = GOES;
        }
        return 0;
    }
    return 0;
}
PORT(8c068640) { c->r[0] = (uint32_t)planet(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C068820 */
struct arena_page {
    struct object is;
    uint8_t name[256];                              /* struct message */
    uint8_t arena, is_only_shown;                   /* The second one would leave no choice, but nobody ever sets it. */
};
_Static_assert(offsetof(struct arena_page, arena) == 0x1A8, "a page");
#define SELECT_ARENA 0x8C0DC23Cu                    /* texts */
#define ARENA_TITLE  0x8C0DC234u
static int32_t arena_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c068820u);
    FRAME(28);
    struct arena_page *p = EDIT(struct arena_page, object);
    uint32_t name = object + (uint32_t)offsetof(struct arena_page, name);
    switch (message) {
    case TICK: {
        uint32_t pressed = *VIEW(uint32_t, ANYONE_HOLDS);
        if (!p->is_only_shown && pressed & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
            int way = !!(pressed & PRESSED(BUTTON_RIGHT)) - !!(pressed & PRESSED(BUTTON_LEFT));
            p->arena = (uint8_t)((p->arena + way + 8) % 8);
            swd_send(c, p->is.child, CHANGES, 0);
            swd_send(c, object, CHANGES, 0);
        }
        if (pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_START)) {
            uint32_t back = pressed & PRESSED(BUTTON_B);
            swd_menu_sound(c, 1, back ? 1 : 7);
            swd_answer_and_close(c, object, back ? ~0u : p->arena);
        }
        return 0;
    }
    case REACHED:
        if (argument != object) {                   /* The planet has arrived. */
            swd_send(c, swd_parent(c, object), FIGURE_MOVES, HUNTER_MOVES);
            swd_menu_sound_of(c, 1, VIEW(struct kit, MENU_KIT(ARENA_KIT))->sounds, p->arena);
            return 0;
        }
        if (p->is.what != CLOSES) {
            SPEND(9);
            return 0;
        }
        swd_delete_part(c, object);
        return IS_OVER;
    case IS_DRAWN:
        if (!swd_page_shows(c, object)) {
            SPEND(40);
            return 0;
        }
        if (p->is_only_shown) swd_click_does(BUTTON_A);
        else swd_can_go_sideways(0, 60, 640, 340, 0);
        swd_write_title(c, p->is_only_shown ? ARENA_TITLE : SELECT_ARENA);
        swd_set_grey(*VIEW(uint32_t, LINE_FONT), 128);
        swd_type_on(c, name);
        return 0;
    case TIME_IS_UP: {
        swd_wake_page(c, object);
        if (p->is_only_shown) swd_set_hints(c, 2, ACCEPT_BACK);
        else swd_set_hints(c, 3, SELECT_ACCEPT_BACK);
        uint32_t galaxy = swd_make_with_method(c, 0x8C068600u, MENU_KIT(ARENA_KIT), ITS_GALAXY, WITH_MOVEMENT | IN_PLACE);
        swd_hang_last(c, object, galaxy);
        swd_is_told_now(c, galaxy);
        swd_send(c, object, CHANGES, 0);
        return 0;
    }
    case CHANGES: {
        uint32_t it;
        ON_STACK(4) {
            swd_begin_typing(c, name, ARENA_AT(p->arena)->name, 160, 154, CENTRED | NO_FADING);
            it = swd_make_with_method(c, 0x8C068640u, MENU_KIT(ARENA_KIT), PLANETS_WAY, WITH_MOVEMENT);
            swd_hang_first(c, object, it);
        }
        swd_send(c, it, BEGIN, p->arena);
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 3, FOLLOWS, own_place_address(object));
        return 0;
    }
    case HOW_LARGE:
        return 428;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c068820) { c->r[0] = (uint32_t)arena_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the chart of a tournament ------------------------------------------------------------------------------------------------------------- */

/* 0x8C068BE0: a small planet on it */
PORT(8c068be0) {
    ENTER(0x8c068be0u);
    FRAME(4);
    struct object *o = EDIT(struct object, c->r[4]);
    if (c->r[5] == TICK) {
        o->angles.y -= 136.0f;
        swd_put_in_place_sized(c, c->r[4]);
    } else if (c->r[5] == BEGIN) {
        o->number = (int16_t)c->r[6];
        o->place = *swd_at(c->r[4]);
        o->at.m[15] = 0.4f;
        swd_is_told_now(c, c->r[4]);
    }
    c->r[0] = 0;
}

/* 0x8C068C60: the four arenas, and one after the other who else takes part: one in the first round, two in the second and so on.
 * With two players on the same side there is one place less at the end. */
struct chart_page {
    struct object is;                               /* `phase`: how many of them there are so far, and the chart itself */
    uint8_t name[256];                              /* struct message, for a name that is never written */
    int32_t together;
    uint16_t frames[4];                             /* textures: what goes around the last place, and around the others, */
    uint16_t faces[13], unused;                     /* and these are the vehicles */
};
_Static_assert(offsetof(struct chart_page, together) == 0x1A8 && sizeof(struct chart_page) == 464, "a page");
enum { THE_CHART = 8, LAST_PLACE = 9 };             /* a piece of ROOM_KIT, and the number of a part of it */
#define PLAN       0x8C20C190u                      /* int8_t[4]: the arenas (profiles.c), */
#define OTHERS     0x8C20C194u                      /* int8_t[]: and who else takes part */
#define TOURNAMENT_TITLE 0x8C0DC25Cu                /* a text */
static void begin_chart(kr_ctx *c, uint32_t object) {
    struct chart_page *p = EDIT(struct chart_page, object);
    swd_wake_page(c, object);
    swd_set_hints(c, 2, ACCEPT_BACK);
    uint32_t chart = swd_make(c, MENU_KIT(ROOM_KIT), THE_CHART, sizeof(struct object), WITH_MOVEMENT | IN_PLACE);
    swd_hang_first(c, object, chart);
    if (p->together) swd_delete_part(c, swd_part(c, object, LAST_PLACE));
    for (uint32_t round = 0; round < 4; round++) {
        if (round) SPEND(40);
        uint32_t piece = swd_mark_on(c, chart, round + 0x8000u);
        uint32_t it = swd_make_with_method(c, 0x8C068BE0u, MENU_KIT(ARENA_KIT), ARENA_AT(*VIEW(int8_t, PLAN + round))->piece, WITH_MOVEMENT);
        swd_hang_on_piece(c, chart, piece, it);
        swd_send(c, it, BEGIN, round);
    }
    const struct object *place = VIEW(struct object, swd_part(c, object, 0));
    swd_textures_of_movement(c, place->movement, 0, object + (uint32_t)offsetof(struct chart_page, faces), 13);
    swd_textures_of_movement(c, place->movement, 1, object + (uint32_t)offsetof(struct chart_page, frames), 4);
}
static int32_t chart_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c068c60u);
    FRAME(44);
    struct chart_page *p = EDIT(struct chart_page, object);
    switch (message) {
    case TICK: {
        uint32_t pressed = *VIEW(uint32_t, ANYONE_HOLDS);
        if (pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_X)) {
            swd_menu_sound(c, 1, 7);
            swd_answer_and_close(c, object, pressed & PRESSED(BUTTON_B) ? ~0u : 0);
        }
        return 0;
    }
    case REACHED:
        if (p->is.what != CLOSES) {
            SPEND(20);
            return 0;
        }
        swd_delete_part(c, object);
        return IS_OVER;
    case IS_DRAWN:
        if (!swd_page_shows(c, object)) {
            SPEND(58);
            return 0;
        }
        swd_click_does(BUTTON_A);
        swd_write_title(c, TOURNAMENT_TITLE);
        swd_type_on(c, object + (uint32_t)offsetof(struct chart_page, name));
        return 0;
    case TIME_IS_UP: {
        int32_t so_far = p->is.phase, places = 10 - p->together;
        if (!so_far) {
            begin_chart(c, object);
        } else {
            struct object *place = EDIT(struct object, swd_part(c, object, so_far - 1));
            place->flags |= MOVES;
            swd_set_texture(c, place->model, 0, p->faces[*VIEW(int8_t, OTHERS + (uint32_t)so_far - 1u)]);
            swd_set_texture(c, place->model, 1, p->frames[so_far == places ? 0 : 1]);
            swd_menu_sound(c, 1, 3);
        }
        p->is.phase = (uint8_t)(so_far + 1);
        if (so_far < places) swd_set_timer(c, object, 8);
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        const struct setting *s = VIEW(struct setting, argument + SETTING_OF_ROOM);
        p->together = (uint8_t)s->mode > A_DEMO;
        swd_plan_tournament(c, (uint8_t)s->vehicles[0], (uint32_t)p->together);
        return 0;
    }
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c068c60) { c->r[0] = (uint32_t)chart_page(c, c->r[4], c->r[5], c->r[6]); }
