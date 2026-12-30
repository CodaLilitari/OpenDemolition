/* OpenDemolition's port: a frame of a match: what the players do, everything that moves by it, and the picture of it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "console.h"
#include "disc.h"
#include "effects.h"
#include "frame.h"
#include "match.h"
#include "objects.h"
#include "own_view.h"
#include "pointer.h"
#include "saves.h"
#include "screen.h"
#include "sound.h"
#include "start.h"
#include "text.h"
#include "vehicles.h"
#include "wide.h"

#include "kr/kr_picture.h"

/* ---- time ------------------------------------------------------------------------------------------------------------------------ */

/* The match goes by ticks, 60 a second. A frame that took longer has more of them, but never more than four. */
#define TICKS      0x8C1B6FECu                      /* int32_t: of this frame */
#define HELD_NOW   0x8C0E4D64u                      /* uint32_t[4]: what each player has held in any of them, with what was pressed, */
#define ANYONE_NOW 0x8C0E4D74u                      /* uint32_t: and all of them */
#define DEMO_LEFT  0x8C1B8770u                      /* int32_t: ticks until it ends */
enum { OTHER_VIEW = 0x80 };                         /* of a pad's `held`, like those in driving.c */

#define START PRESSED(BUTTON_START)

static int32_t ticks_since(void) {
    int32_t since = *VIEW(int32_t, BLANKS) - *VIEW(int32_t, FRAMES);
    return since > 4 ? 4 : since < 1 ? 1 : since;
}

/* Vehicles go on by themselves here; what players want they take from their pads. */
static void go_on_a_tick(kr_ctx *c, int last) {
    swd_take_next_reading(c);
    uint32_t anyone = swd_fill_pads(c);
    *EDIT(uint32_t, ANYONE_NOW) |= anyone;
    uint32_t now = ++*EDIT(uint32_t, FRAMES);
    *EDIT(uint16_t, CLOCK) = (uint16_t)now;
    swd_tell_time(c, last ? *VIEW(uint32_t, TICKS) : 0);
    swd_look_at_timers(c, *VIEW(uint32_t, FRAMES));
    swd_let_all_meet(c);
    for (uint32_t player = 0; player < 4; player++) {
        if (player) SPEND(47);
        uint32_t port = player ? player : *VIEW(uint32_t, FIRST_PORT), vehicle = *VIEW(uint32_t, PLAYERS + 4u * player);
        *EDIT(uint32_t, HELD_NOW + 4u * player) |= *VIEW(uint32_t, PLAYERS_HOLD + 4u * port);
        if (vehicle && VIEW(struct pad, PADS + 24u * player)->held & PRESSED(OTHER_VIEW)) {
            struct vehicle *v = EDIT(struct vehicle, vehicle);
            v->seen_from = (uint8_t)(SEEN_FROM_BEHIND + SEEN_FROM_TURRET - v->seen_from);
            swd_jump(c);
        }
        int32_t *earned = EDIT(int32_t, EARNED + 4u * player);
        if (*earned) {                              /* It is counted up on the screen. */
            ++*EDIT(int32_t, MONEY + 4u * player);
            --*earned;
        }
    }
}

static void go_on(kr_ctx *c) {
    int32_t *ticks = EDIT(int32_t, TICKS);
    swd_go_on_with_sounds(c, (uint32_t)*ticks);
    *ticks = ticks_since();
    if (*VIEW(uint32_t, RECORDED)) {                /* It has to go as it did then: two frames of the screen for each tick. */
        if (*ticks <= 1) {
            swd_next_frame(c);
            ++*ticks;
        }
        *ticks = 1;
    } else if (*VIEW(uint32_t, OPTIONS) & OPTION_SLOW) {
        *ticks = 1;
    }
    for (int32_t i = 0; i < *ticks; i++) {
        SPEND(93);
        go_on_a_tick(c, i == *ticks - 1);
    }
    swd_move_all(c, *VIEW(uint16_t, FRAMES));
}

/* Whoever presses Start pauses the match, and with A, B, X and Y as well leaves it. A controller or a memory unit that has been
 * pulled out counts as Start. */
static void look_at_start(kr_ctx *c) {
    int gone = *VIEW(uint32_t, UNIT_GONE) != 0;
    uint32_t *held = kr_port_edit(HELD_NOW, 16), *anyone = EDIT(uint32_t, ANYONE_NOW), *paused = EDIT(uint32_t, PAUSED);
    *EDIT(uint32_t, ANYONE_HOLDS) = *anyone;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(41);
        uint32_t vehicle = *VIEW(uint32_t, PLAYERS + 4u * i);
        if (!vehicle) continue;
        if (*VIEW(uint32_t, NEARLY_OVER) || !VIEW(struct object, vehicle)->strength) EDIT(struct vehicle, vehicle)->seen_from = 0;
        *EDIT(uint32_t, PLAYERS_HOLD + 4u * i) = held[i];
        if (gone || VIEW(struct pad, PADS + 24u * i)->connected <= 0) {
            gone = 0;
            held[i] |= START;
            *anyone |= START;
        }
    }
    if (!(*anyone & START)) return;
    if (*VIEW(uint32_t, RECORDED)) {
        *EDIT(int8_t, COMES_NEXT) = THE_TITLE_TOO;
        *paused |= PAGE_LEAVES;
        return;
    }
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(61);
        if (!*VIEW(uint32_t, PLAYERS + 4u * i) || !(held[i] & START)) continue;
        if ((held[i] & ALL_BUTTONS) == ALL_BUTTONS) {
            SPEND(32);
            *EDIT(int8_t, COMES_NEXT) = THE_TITLE;
            *paused |= PAGE_LEAVES;
        } else if (!*paused) {
            *paused = HAS_PAUSED + (held[0] & START ? 1u : held[1] & START ? 2u : held[2] & START ? 3u : 4u);
        }
        return;
    }
}

static void do_what_players_want(kr_ctx *c) {
    memset(kr_port_edit(HELD_NOW, 20), 0, 20);
    CALL(0x8C0299D4u);                              /* the disc library has something to do as well */
    ++*EDIT(uint32_t, 0x8C0E4B14u);                 /* frames in this second (frame.c) */
    swd_timer(c);
    if (*VIEW(uint32_t, PAUSED) & HAS_PAUSED) {
        swd_take_next_reading(c);
        swd_fill_pads(c);
        *EDIT(int32_t, TICKS) = ticks_since();
        return;
    }
    go_on(c);
    if (MODE != A_DEMO) {
        look_at_start(c);
        return;
    }
    int32_t *left = EDIT(int32_t, DEMO_LEFT);
    if (!*VIEW(uint32_t, ANYONE_HOLDS) && (*left -= *VIEW(int32_t, TICKS)) >= 0) return;
    *EDIT(uint32_t, PAUSED) = PAGE_LEAVES;
    *EDIT(int8_t, COMES_NEXT) = THE_TITLE_TOO;
}

/* ---- a player's view ----------------------------------------------------------------------------------------------------------------- */

#define MESSAGE        0x8C1B6AECu                  /* struct message */
#define FILLER_TEXTURE 0x8C1E87CCu                  /* uint32_t: struct texture */
#define PAUSE_FONT     0x8C1B8664u                  /* uint32_t: the same font as MAIN_FONT */
#define DIRECTLY       0x8C1E8788u                  /* what some are told as their third argument if there is one view; none looks */

/* 0x8C04ED00: what separates the views */
static void draw_borders(kr_ctx *c) {
    ENTER(0x8c04ed00u);
    FRAME(28);
    uint32_t views = *VIEW(uint32_t, VIEW_COUNT);
    float more = (float)swd_margin();
    if (views == 1 || views == 3) swd_fill_rectangle(c, PLAIN_MATERIAL, &(struct rectangle){0, 238, 640 + 2 * more, 5}, 0xFF000000u);
    if (views == 2 || views == 3) swd_fill_rectangle(c, PLAIN_MATERIAL, &(struct rectangle){318 + more, 0, 4, 480}, 0xFF000000u);
}
PORT(8c04ed00) { draw_borders(c); }

/* 0x8C04EC80: the light that something has added to the whole picture (effects.c, glare.c) */
#define ADDED_LIGHT 0x8C1E87E4u                     /* uint8_t[3]: red, green, blue */
static void add_light(kr_ctx *c) {
    ENTER(0x8c04ec80u);
    FRAME(52);
    uint32_t *light = EDIT(uint32_t, ADDED_LIGHT);
    if (!*light) return;
    const uint8_t *part = VIEW(uint8_t, ADDED_LIGHT);
    uint32_t colour = (uint32_t)part[0] << 16 | (uint32_t)part[1] << 8 | part[2];
    struct overlay all = {.width = 640.0f + 2.0f * (float)swd_margin(), .height = 480.0f, .depth = 1024.0f};
    swd_fill_overlay(c, PLAIN_LIGHT, &all, colour);
    *light = 0;
}
PORT(8c04ec80) { add_light(c); }

/* 0x8C051520: a texture over a whole view */
static void fill_view(kr_ctx *c, const struct rectangle *r, uint32_t texture) {
    ENTER(0x8c051520u);
    FRAME(64);
    float *next = EDIT(float, NEXT_ON_TOP);
    *next += 0.1f;
    struct picture p = {r->x, r->y, r->width, r->height, {0, 0}, *next + 5120.0f, {1, 1}, 0xFFFFFFFFu};
    swd_show_picture(c, PICTURE_BEHIND, texture, &p);
    *next += 0.2f;
}
PORT(8c051520) {
    struct rectangle r = *VIEW(struct rectangle, c->r[4]);
    fill_view(c, &r, c->r[5]);
}

/* Looks out of a vehicle: from its turret, which is why it is not drawn itself then, or from behind it */
static int is_on_its_way(uint32_t vehicle) { return (VIEW(struct object, vehicle)->flags & ON_ITS_WAY) != 0; }
static int from_turret(uint32_t vehicle) { return VIEW(struct vehicle, vehicle)->seen_from == SEEN_FROM_TURRET && !is_on_its_way(vehicle); }
static void can_be_seen_again(uint32_t vehicle) {
    if (!is_on_its_way(vehicle)) EDIT(struct object, vehicle)->flags &= ~(uint32_t)UNSEEN;
}
static void look_out_of(kr_ctx *c, uint32_t vehicle, uint32_t player, int can_be_hidden) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t from = v->camera;
    if (from_turret(vehicle)) {
        if (can_be_hidden) EDIT(struct object, vehicle)->flags |= UNSEEN;
        from = v->turret;
    }
    swd_look_from_object(c, from, (uint16_t)VIEW(struct object, v->camera)->strength);
    swd_copy_blocks(c, EDIT(matrix, VIEW_MATRICES + 64u * player), VIEW(matrix, VIEW_MATRIX), 4);
}

/* The other views of a screen with more than one. A player that nobody plays has a picture instead. */
enum again { BEFORE, WITH_THE_MARK, AFTER };        /* when the vehicle can be seen again by the others */
static void draw_view(kr_ctx *c, uint32_t player, enum again when) {
    uint32_t vehicle = *VIEW(uint32_t, PLAYERS + 4u * player);
    if (!vehicle) {
        if (MODE <= 10) return;
        const struct window *w = VIEW(struct window, WINDOW);
        fill_view(c, &(struct rectangle){w->corner.x, w->corner.y, w->width, w->height}, *VIEW(uint32_t, FILLER_TEXTURE));
        swd_fill(c, VIEW_MATRICES + 64u * player, 0, sizeof(matrix));
        EDIT(matrix, VIEW_MATRICES + 64u * player)->m[14] = 65536.0f;       /* Nothing is heard there. */
        return;
    }
    if (when == BEFORE && !from_turret(vehicle)) can_be_seen_again(vehicle);
    look_out_of(c, vehicle, player, 1);
    swd_draw_scene(c);
    if (when == WITH_THE_MARK) can_be_seen_again(vehicle);
    swd_mark_target(c, vehicle, VIEW_MATRIX);
    if (when == AFTER) can_be_seen_again(vehicle);
    if (VIEW(struct vehicle, vehicle)->seen_from && !*VIEW(uint32_t, PAUSED))
        swd_show_display(c, vehicle, 2u * *VIEW(uint32_t, VIEW_COUNT) + player);
}

static uint32_t show_pause(kr_ctx *c, uint32_t font, uint32_t paused) { return swd_show_pause(c, *VIEW(uint32_t, font), paused); }

/* A hunt for droids takes three minutes. `room` is for the text. */
#define TIME_FORMAT 0x8C0DA6B8u                     /* two numbers of two digits */
static void show_time_left(kr_ctx *c, uint32_t room) {
    int32_t left = 180 - *VIEW(int32_t, FRAMES) / 60;
    if (left < 0) left = 0;
    swd_print(c, room, TIME_FORMAT, 2, (const uint32_t[]){(uint32_t)(left / 60), (uint32_t)(left % 60)});
    FRAME(12);
    struct font *f = EDIT(struct font, *VIEW(uint32_t, MAIN_FONT));
    f->set_red = f->set_green = f->set_blue = 128;
    swd_draw_text_at(c, *VIEW(uint32_t, MAIN_FONT), room, swd_at_the_left(16), 416);
    if (!left) *EDIT(uint32_t, NEARLY_OVER) = 1;
}

/* 0x8C0514E0: a message to all players */
void swd_say(kr_ctx *c, uint32_t text) {
    ENTER(0x8c0514e0u);
    FRAME(8);
    swd_begin_message(c, MESSAGE, text, 320, 240, CENTRED | ON_SCREEN);
}
PORT(8c0514e0) { swd_say(c, c->r[4]); }

/* That message. Once the match is decided and nothing is left of it, the results come. Returns 0 then. */
static int show_message(kr_ctx *c) {
    return swd_show_message(c, MESSAGE, *VIEW(uint32_t, MAIN_FONT), *VIEW(int32_t, TICKS)) || !*VIEW(uint32_t, NEARLY_OVER);
}
static void show_results(kr_ctx *c) {
    *EDIT(uint32_t, PAUSED) |= PAGE_RESULTS;
    swd_write_results(c, PAGE_TEXT);
}

/* ---- the picture --------------------------------------------------------------------------------------------------------------------- */

#define VIEW_WIDTH   0x8C20C038u                    /* int32_t, both (graphics.c) */
#define VIEW_HEIGHT  0x8C20C0C8u
#define LIGHTS_FROM  0x8C21BD18u                    /* uint32_t[256]: the colours of what lights up on the display, which change */
#define LIGHTS_TOO   0x8C21C118u                    /* with what it shows: for the upper two of four views, and for the lower two */
#define LIGHTS_FIRST 0x8C21B470u                    /* uint32_t: which of all colours the first one is */
static void change_lights(kr_ctx *c, uint32_t from) { swd_change_colours(c, from, *VIEW(uint32_t, LIGHTS_FIRST), 256); }

/* One view on the whole screen */
static void draw_one(kr_ctx *c) {
    uint32_t vehicle = *VIEW(uint32_t, PLAYERS), other = *VIEW(uint32_t, PLAYERS + 4u);
    if (MODE > 5 && !VIEW(struct object, vehicle)->strength) {      /* the one who is left, once the match is decided */
        uint32_t lost = vehicle;
        vehicle = other;
        other = lost;
    }
    if (other) can_be_seen_again(other);
    if (!from_turret(vehicle)) can_be_seen_again(vehicle);
    look_out_of(c, vehicle, 0, !(VIEW(struct object, vehicle)->flags & A_TARGET));
    swd_copy_blocks(c, EDIT(matrix, VIEW_MATRICES + 192u), VIEW(matrix, VIEW_MATRICES), 4);
    swd_begin_pass(c);
    swd_go_to_view(c, 0, 0);
    swd_cut_to_window(c, 38);
    *EDIT(uint32_t, 0x8C0E4B20u) = 0;               /* Nobody looks at it. */
    swd_draw_scene(c);

    uint32_t *paused = EDIT(uint32_t, PAUSED);
    if (*paused) {
        uint32_t now = show_pause(c, MAIN_FONT, *paused);
        *paused = now;
        swd_forget_glares(c);
    } else {
        swd_mark_target(c, vehicle, VIEW_MATRIX);
        uint8_t from = VIEW(struct vehicle, vehicle)->seen_from;
        if (from) {
            swd_show_display(c, vehicle, 2u - from);
            swd_show_note(c, 0, *VIEW(int32_t, TICKS));
        }
        if (*VIEW(uint32_t, RECORDED) || MODE == A_DEMO) {
            if ((*VIEW(uint32_t, FRAMES) & 63u) <= 39) {
                struct font *f = EDIT(struct font, *VIEW(uint32_t, MAIN_FONT));
                f->set_red = f->set_green = 128;
                f->set_blue = 0;
                swd_draw_text_in_box(c, *VIEW(uint32_t, MAIN_FONT), 0x8C0DA6C4u, kr_port_view(0x8C0DA6CEu, 8), 10);      /* that it is a demo */
            }
        } else {
            if (MODE == 4) show_time_left(c, IN_FRAME(104));
            if (!show_message(c)) show_results(c);
        }
        swd_show_glares(c);
        add_light(c);
    }
    swd_end_pass(c);
    swd_begin_pass(c);
    swd_go_to_view(c, 0, 0);
    swd_cut_to_window(c, 38);
    swd_send_tree(c, 0);
    change_lights(c, LIGHTS_FROM);
}

/* What can be seen through comes last, for both views of a picture, or both halves of one. */
static void send_both(kr_ctx *c, const struct tiles *first, const struct tiles *second) {
    swd_begin_pass(c);
    swd_cut_lists(c, first, CUT, 10);
    swd_send_tree(c, 0);
    swd_cut_lists(c, second, CUT, 9);
    swd_send_tree(c, 1);
}

/* The upper two of four, or the only two */
static void draw_two(kr_ctx *c, struct tiles *first, struct tiles *second) {
    uint32_t views = *VIEW(uint32_t, VIEW_COUNT), *paused = EDIT(uint32_t, PAUSED);
    if (views == 2) first->right = 9, first->bottom = 14;
    if (views == 3) first->right = 9, first->bottom = 7;
    if (views == 1) first->right = 19, first->bottom = 7;
    swd_begin_pass(c);
    swd_cut_lists(c, first, NOT_CUT, 10);
    draw_view(c, 0, AFTER);
    draw_borders(c);
    if (*paused) {
        show_pause(c, PAUSE_FONT, *paused | ONLY_SHOW);
    } else {
        if (MODE == 10) show_time_left(c, IN_FRAME(88));
        if (show_message(c)) swd_show_note(c, 0, *VIEW(int32_t, TICKS));
        else show_results(c);
    }
    if (*VIEW(uint32_t, VIEW_COUNT) == 1) {         /* One above the other: these are two pictures, each for half of the screen. */
        swd_end_pass(c);
        swd_begin_pass(c);
        swd_cut_lists(c, first, NOT_CUT, 10);
        swd_send_tree(c, 0);
        swd_end_pass(c);
        swd_draw_picture(c, 1);
        swd_go_to_view(c, 0, *VIEW(int32_t, VIEW_HEIGHT));
        *second = (struct tiles){0, 7, 19, 14};
        swd_draw_only(c, 0, 240, 639, 479);
        swd_begin_scene(c);
        swd_begin_pass(c);
    }
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    swd_choose_tree(c, 1);
    views = *VIEW(uint32_t, VIEW_COUNT);
    if (views == 2 || views == 3) {
        swd_go_to_view(c, *VIEW(int32_t, VIEW_WIDTH), 0);
        *second = (struct tiles){10, 0, 19, views == 2 ? 14 : 7};
    }
    swd_cut_lists(c, second, *VIEW(uint32_t, VIEW_COUNT) == 1 ? NOT_CUT : CUT, 9);
    draw_view(c, 1, BEFORE);
    draw_borders(c);
    if (!*paused) {
        if (MODE == 10) show_time_left(c, IN_FRAME(104));
        if (show_message(c)) swd_show_note(c, 1, *VIEW(int32_t, TICKS));
    } else if (MODE > 10) {
        show_pause(c, PAUSE_FONT, *paused | ONLY_SHOW);
    } else {
        uint32_t now = show_pause(c, PAUSE_FONT, *paused);
        *paused = now;
    }
}

/* Of four the lower two */
static void draw_lower_two(kr_ctx *c, struct tiles *first, struct tiles *second) {
    uint32_t *paused = EDIT(uint32_t, PAUSED);
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    swd_draw_only(c, 0, 240, 639, 479);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    swd_begin_pass(c);
    swd_go_to_view(c, 0, *VIEW(int32_t, VIEW_HEIGHT));
    *first = (struct tiles){0, 7, 9, 14};
    swd_cut_lists(c, first, NOT_CUT, 9);
    draw_view(c, 2, WITH_THE_MARK);
    draw_borders(c);
    if (*paused) show_pause(c, PAUSE_FONT, *paused | ONLY_SHOW);
    else if (show_message(c)) swd_show_note(c, 2, *VIEW(int32_t, TICKS));
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    swd_choose_tree(c, 1);
    swd_go_to_view(c, *VIEW(int32_t, VIEW_WIDTH), *VIEW(int32_t, VIEW_HEIGHT));
    *second = (struct tiles){10, 7, 19, 14};
    swd_cut_lists(c, second, NOT_CUT, 9);
    draw_view(c, 3, WITH_THE_MARK);
    draw_borders(c);
    if (*paused) {
        uint32_t now = show_pause(c, PAUSE_FONT, *paused);
        *paused = now;
    } else if (show_message(c)) {
        swd_show_note(c, 3, *VIEW(int32_t, TICKS));
    }
}

static uint32_t draw_several(kr_ctx *c) {
    struct tiles first = {0, 0, 0, 0}, second = {0, 0, 0, 0};
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    swd_go_to_view(c, 0, 0);
    swd_draw_only(c, 0, 0, 639, 479);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    uint32_t began = swd_timer(c);
    draw_two(c, &first, &second);
    swd_end_pass(c);
    if (MODE <= 10) {
        if (*VIEW(uint32_t, VIEW_COUNT) == 1) {
            swd_begin_pass(c);
            swd_cut_lists(c, &second, NOT_CUT, 10);
            swd_send_tree(c, 1);
        } else {
            send_both(c, &first, &second);
        }
        swd_empty_trees(c);
        change_lights(c, LIGHTS_FROM);
        return began;
    }
    send_both(c, &first, &second);
    swd_end_pass(c);
    swd_empty_trees(c);
    *EDIT(int32_t, PICTURE) = -1;
    change_lights(c, LIGHTS_FROM);
    swd_draw_picture(c, 1);
    draw_lower_two(c, &first, &second);
    swd_end_pass(c);
    send_both(c, &first, &second);
    return began;
}

/* ---- all of it ------------------------------------------------------------------------------------------------------------------------- */

#define LAST_PICTURE 0x8C1B70B8u                    /* uint32_t: when it was ready, by swd_timer */

static void draw_picture(kr_ctx *c) {
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    uint32_t began;
    if (*VIEW(uint32_t, VIEW_COUNT)) {
        began = draw_several(c);
    } else {
        swd_begin_scene(c);
        swd_choose_tree(c, 0);
        began = swd_timer(c);
        draw_one(c);
    }
    *EDIT(uint32_t, 0x8C1B6114u) = swd_timer_between(c, began, swd_timer(c));       /* how long it took, for somebody who looked into that */
    swd_end_pass(c);
    swd_empty_trees(c);
    if (*VIEW(int32_t, VIEW_COUNT) > 2) {
        swd_wait_for_picture(c);                    /* the upper half, which has colours of its own */
        *EDIT(int32_t, PICTURE) = -1;
        change_lights(c, LIGHTS_TOO);
    }
    swd_draw_picture(c, 0);
}
/* and for a window that is wider than the game's picture (wide.h) */
static void draw_wider(kr_ctx *c, void *user) {
    (void)user;
    swd_widen_views(c);
    draw_picture(c);
}

/* or for a window that has one player's view alone (own_view.h): as in a match for one, but with the eyes of this player, and with what
 * stands there for all of them. The game draws one picture for two views side by side, and else two, one for each half. */
static void draw_own(kr_ctx *c, void *user) {
    uint32_t player = *(const uint32_t *)user, views = *VIEW(uint32_t, VIEW_COUNT), vehicle = *VIEW(uint32_t, PLAYERS + 4u * player);
    swd_begin_own_view(1);
    *EDIT(uint32_t, VIEW_COUNT) = 0;
    swd_set_views(c, 0);
    swd_widen_views(c);
    for (uint32_t i = 0; i < 4; i++) {              /* One of them may have looked out of a turret last. */
        uint32_t other = *VIEW(uint32_t, PLAYERS + 4u * i);
        if (other) can_be_seen_again(other);
    }
    swd_camera_for_one(c, VIEW(struct vehicle, vehicle)->camera);

    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    swd_draw_only(c, 0, 0, 639, 479);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    look_out_of(c, vehicle, player, 1);
    swd_begin_pass(c);
    swd_go_to_view(c, 0, 0);
    swd_cut_to_window(c, 38);
    swd_draw_scene(c);
    if (*VIEW(uint32_t, PAUSED)) {
        *EDIT(uint32_t, VIEW_COUNT) = views;        /* There is a line about it. */
        show_pause(c, PAUSE_FONT, *VIEW(uint32_t, PAUSED) | ONLY_SHOW);
        *EDIT(uint32_t, VIEW_COUNT) = 0;
    } else {
        uint8_t from = VIEW(struct vehicle, vehicle)->seen_from;
        swd_mark_target(c, vehicle, VIEW_MATRIX);
        if (from) swd_show_display(c, vehicle, 2u - from);
        if (MODE == HUNT_OF_TWO) show_time_left(c, IN_FRAME(88));
        if (show_message(c)) swd_show_note(c, player, *VIEW(int32_t, TICKS));
        swd_flash_alone(player);
        add_light(c);
    }
    swd_end_pass(c);
    swd_begin_pass(c);
    swd_go_to_view(c, 0, 0);
    swd_cut_to_window(c, 38);
    swd_send_tree(c, 0);
    swd_end_pass(c);
    swd_empty_trees(c);
    swd_picture_differs(*VIEW(uint32_t, LIGHTS_FIRST), 256, LIGHTS_FROM);           /* The game's own has the lights of others. */
    swd_draw_picture(c, 0);
    if (views != 2) kr_picture_leave_out();
    swd_begin_own_view(0);
}

/* 0x8C04EE40 */
void swd_play_frame(kr_ctx *c) {
    ENTER(0x8c04ee40u);
    FRAME(228);
    *EDIT(uint32_t, 0x8C1B876Cu) = 0;               /* Nobody looks at this either. */
    do_what_players_want(c);
    if (MODE != A_DEMO && !*VIEW(uint32_t, RECORDED) && !*VIEW(uint32_t, PAUSED)) swd_mouse_steers();
    int32_t here = swd_player_here();
    if (here >= 0) kr_picture_aside(c, draw_own, &(uint32_t){(uint32_t)here});
    else if (swd_window_is_wider()) kr_picture_aside(c, draw_wider, NULL);
    draw_picture(c);
    uint32_t *last = EDIT(uint32_t, LAST_PICTURE), before = *last, now = swd_timer(c), took = swd_timer_between(c, before, now);
    *EDIT(uint32_t, 0x8C1B623Cu) = took;
    if (took > 14000) ++*EDIT(uint32_t, 0x8C0E4D78u);                               /* how often that was too long */
    *last = now;
    swd_go_on_with_music(c);
}
PORT(8c04ee40) { swd_play_frame(c); }
