/* OpenDemolition's port: two pages of the menus with what the players have achieved: what each vehicle has won in tournaments, with
 * its driver's story and films, and the high scores.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "match.h"
#include "menus.h"
#include "movies.h"
#include "objects.h"
#include "pointer.h"
#include "progress.h"
#include "scroll.h"
#include "text.h"

#include <stddef.h>

/* ---- what each vehicle has won ------------------------------------------------------------------------------------------------------------- */

struct records_page {                               /* It hangs there with a picture of each vehicle. */
    struct object is;
    uint32_t mark;                                  /* an object: what goes to the vehicle that is chosen */
    uint8_t name[256];                              /* struct message */
    struct scroll story;
    int32_t vehicle;
    int32_t offers;                                 /* STORY, DEFEAT_FILM or VICTORY_FILM; 0 while a vehicle is chosen; below 0 the story moves */
    int32_t time;                                   /* for that: ticks, one line of the screen for eight of them */
};
_Static_assert(offsetof(struct records_page, story) == 0x1AC && offsetof(struct records_page, offers) == 0x1D0 &&
               sizeof(struct records_page) == 472, "a page");
enum { STORY = 1, DEFEAT_FILM, VICTORY_FILM };
enum { ALL_VEHICLES = 9, THE_MARK = 10 };           /* pieces of ROOM_KIT */
#define NEXT_TO      0x8C0E83B8u                    /* int8_t[4][13]: what is to the left of a vehicle, below, to the right and above, or -1 */
#define NAMES_OF_OFFERS 0x8C0E83ECu                 /* uint32_t[3]: texts, */
#define ITS_OFFER    0x8C0DBC70u                    /* and with what is written around them */
#define STAGES       0x8C0E8408u                    /* uint32_t[4]: texts for LOCKED, UNLOCKED, COMPLETED and what follows */
#define DRIVER_STAGE 0x8C0DBC9Cu                    /* "%s - %s" */
#define ITS_TITLE    0x8C0DBC5Cu
#define SELECT_STEER 0x8C0DBCA4u                    /* hints: three */
#define STORY_BOX    0x8C0E83F8u                    /* int16_t[4] */
#define STORIES      24u                            /* in RESOURCES: where each vehicle's begins, and where the last one ends */

static int32_t stage_of(int32_t vehicle) {          /* 0 to 3 */
    int32_t known = VIEW(struct profile, swd_profile_of(0))->known[vehicle];
    return known < 3 ? known : 3;
}
static uint32_t story_at(uint32_t page) { return page + (uint32_t)offsetof(struct records_page, story); }
static void end_story(kr_ctx *c, uint32_t page) {
    swd_end_scroll(c, story_at(page));
}
static void show_again(struct records_page *p) {
    p->offers = 0;
    p->is.flags &= ~(uint32_t)UNSEEN;
}

static int32_t choose_offer(kr_ctx *c, uint32_t page, uint32_t held) {
    struct records_page *p = EDIT(struct records_page, page);
    if (held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT)) {
        int way = !!(held & PRESSED(BUTTON_RIGHT)) - !!(held & PRESSED(BUTTON_LEFT));
        if (VIEW(struct profile, swd_profile_of(0))->known[p->vehicle] < 2) p->offers = STORY + DEFEAT_FILM - p->offers;
        else p->offers = (p->offers - 1 + way + 3) % 3 + 1;
        swd_menu_sound(c, 1, 3);
        return 0;
    }
    if (!(held & PRESSED(BUTTON_A | BUTTON_START))) {
        if (held & PRESSED(BUTTON_B)) {
            p->offers = 0;
            swd_menu_sound(c, 1, 1);
        } else SPEND(18);
        return 0;
    }
    if (p->offers == STORY) {
        swd_menu_sound(c, 1, 7);
        uint32_t font = *VIEW(uint32_t, LINE_FONT), resources = *VIEW(uint32_t, RESOURCES);
        const uint32_t *story = VIEW(uint32_t, resources + STORIES + 4u * (uint32_t)p->vehicle);
        swd_set_dark(font);
        swd_begin_scroll(c, story_at(page), font, kr_port_view(STORY_BOX, 8), resources + story[0], story[1] - story[0]);
        p->is.flags |= UNSEEN;
        p->offers = -1;
        return 0;
    }
    uint32_t path = IN_FRAME(0);
    swd_name_film(c, path, (uint32_t)p->vehicle, p->offers != DEFEAT_FILM);
    if (p->vehicle < WITH_FILMS) swd_play_movie(c, path);
    swd_repeat_song(c, 0);
    p->offers = 0;
    return 0;
}
static int32_t choose_vehicle(kr_ctx *c, uint32_t page, uint32_t held) {
    struct records_page *p = EDIT(struct records_page, page);
    if (held & PRESSED(BUTTON_LEFT | BUTTON_DOWN | BUTTON_RIGHT | BUTTON_UP)) {
        uint32_t way = held & PRESSED(BUTTON_LEFT) ? 0 : held & PRESSED(BUTTON_DOWN) ? 1 : held & PRESSED(BUTTON_RIGHT) ? 2 : 3;
        int8_t next = *VIEW(int8_t, NEXT_TO + 13u * way + (uint32_t)p->vehicle);
        if (next != -1) {
            p->vehicle = next;
            swd_send(c, page, CHANGES, 0);
            return 0;
        }
    }
    if (held & PRESSED(BUTTON_A | BUTTON_START)) {
        int known = stage_of(p->vehicle) != 0;
        swd_menu_sound(c, 1, known ? 7 : 8);
        if (known) p->offers = STORY;
        return 0;
    }
    if (!(held & PRESSED(BUTTON_B))) {
        SPEND(17);
        return 0;
    }
    swd_menu_sound(c, 1, 1);
    return swd_leave_page(c, page);
}
static int32_t go_on(kr_ctx *c, uint32_t page, int32_t ticks) {
    struct records_page *p = EDIT(struct records_page, page);
    vector *mark = swd_at(p->mark);
    const vector *to = &VIEW(struct object, p->mark)->place;
    mark->x = (to->x - mark->x) * 0.0625f + mark->x;
    mark->y = (to->y - mark->y) * 0.0625f + mark->y;
    mark->z = (to->z - mark->z) * 0.0625f + mark->z;
    if (p->offers < 0 && (p->time += 2 * ticks) > 2) {
        p->story.down--;
        p->time -= 8;
    }
    uint32_t held = *VIEW(uint32_t, ANYONE_HOLDS);
    if (!(held & ANY_PRESSED)) return 0;
    if (p->offers > 0) return choose_offer(c, page, held);
    if (!p->offers) return choose_vehicle(c, page, held);
    if (held & PRESSED(BUTTON_A | BUTTON_START | BUTTON_B)) {
        end_story(c, page);
        swd_menu_sound(c, 1, 1);
        show_again(p);
    }
    return 0;
}

/* For the mouse: the mark goes to the vehicle that it points at, by as few steps as the table allows. Of a way there, `right` and `down` say
 * how it begins and how long it is. */
static void point_at_vehicles(uint32_t page, int32_t from) {
    enum { SHOWN = 10, MIDDLE = 317, BELOW = 192, SCALE = 190, HALF = 30, HIGH = 44 };                          /* measured, as with the opponents */
    static const struct { int8_t right, down; } ways[] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    int8_t first[SHOWN], far[SHOWN], queue[SHOWN];
    memset(far, -1, sizeof far);
    far[from] = first[from] = 0;
    queue[0] = (int8_t)from;
    for (int at = 0, end = 1; at < end; at++) {
        int8_t here = queue[at];
        for (uint32_t way = 0; way < 4; way++) {
            int8_t next = *VIEW(int8_t, NEXT_TO + 13u * way + (uint32_t)here);
            if (next < 0 || next >= SHOWN || far[next] >= 0) continue;
            far[next] = (int8_t)(far[here] + 1);
            first[next] = here == from ? (int8_t)way : first[here];
            queue[end++] = next;
        }
    }
    for (uint32_t it = VIEW(struct object, page)->child; it; it = VIEW(struct object, it)->sibling) {
        int32_t i = VIEW(struct object, it)->number;
        const vector *at = swd_at(it);
        if (i >= 0 && i < SHOWN && it != VIEW(struct records_page, page)->mark && far[i] >= 0)
            swd_can_point_at((struct spot){.x = MIDDLE + (int32_t)(at->x * SCALE) - HALF, .y = BELOW + (int32_t)(at->y * SCALE) - HIGH / 2,
                                           .width = 2 * HALF, .height = HIGH, .right = ways[first[i]].right * far[i],
                                           .down = ways[first[i]].down * far[i], .button = BUTTON_A});
    }
}
static void draw(kr_ctx *c, uint32_t page) {
    struct records_page *p = EDIT(struct records_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT);
    if (p->offers < 0) {
        swd_click_does(BUTTON_B);
        swd_set_dark(font);
        swd_draw_scroll_in_front(c, story_at(page));
        if (p->story.first) {
            SPEND(77);
            return;
        }
        end_story(c, page);
        show_again(p);
        return;
    }
    if (p->offers) swd_can_go_sideways(0, 60, 640, 340, 0);
    else point_at_vehicles(page, p->vehicle);
    swd_write_title(c, ITS_TITLE);
    swd_set_blue(font);
    uint32_t name = swd_name_of_player(c, 0);
    ON_STACK(4) swd_write(c, font, name, kr_port_view(TITLE_BOX, 8), 4 | 2);
    swd_set_dark(font);
    swd_type_on(c, page + (uint32_t)offsetof(struct records_page, name));
    if (!p->offers) {
        SPEND(53);
        return;
    }
    uint32_t text = IN_FRAME(0);
    FRAME(8);
    swd_print(c, text, ITS_OFFER, 1, VIEW(uint32_t, NAMES_OF_OFFERS + 4u * (uint32_t)(p->offers - 1)));
    swd_set_grey(font, 128);
    swd_draw_text_at(c, font, text, 80, 162);
}
static void say_what_is_chosen(kr_ctx *c, uint32_t page) {
    struct records_page *p = EDIT(struct records_page, page);
    EDIT(struct object, p->mark)->place = *swd_at(swd_part(c, page, p->vehicle));
    uint32_t text = IN_FRAME(64);
    FRAME(12);
    swd_print(c, text, DRIVER_STAGE, 2,
              (uint32_t[]){swd_contestant((uint32_t)p->vehicle)->driver, *VIEW(uint32_t, STAGES + 4u * (uint32_t)stage_of(p->vehicle))});
    swd_begin_typing(c, page + (uint32_t)offsetof(struct records_page, name), text, 160, 148, CENTRED | NO_FADING);
    swd_menu_sound(c, 1, 3);
}
static void begin(kr_ctx *c, uint32_t page) {
    struct records_page *p = EDIT(struct records_page, page);
    swd_wake_page(c, page);
    uint32_t movement = VIEW(struct object, swd_part(c, page, 0))->movement, faces = IN_FRAME(8), frames = IN_FRAME(0);
    swd_textures_of_movement(c, movement, 0, faces, 13);
    swd_textures_of_movement(c, movement, 1, frames, 4);
    int32_t i = 0;
    for (uint32_t it; (it = swd_part(c, page, i)) != 0; i++) {
        struct object *vehicle = EDIT(struct object, it);
        vehicle->flags |= MOVES;
        swd_set_texture(c, vehicle->model, 0, *VIEW(uint16_t, faces + 2u * (uint32_t)i));
        swd_set_texture(c, vehicle->model, 1, *VIEW(uint16_t, frames + 2u * (uint32_t)stage_of(i)));
        SPEND(50);
    }
    p->mark = swd_make(c, MENU_KIT(ROOM_KIT), THE_MARK, sizeof(struct object), WITH_MOVEMENT | IN_PLACE);
    swd_copy_blocks(c, &EDIT(struct object, p->mark)->at, &VIEW(struct object, swd_part(c, page, 0))->at, sizeof(matrix) / 16u);
    swd_hang_last(c, page, p->mark);
    swd_set_hints(c, 3, SELECT_STEER);
    swd_send(c, page, CHANGES, 0);
}
/* 0x8C061F80 */
static int32_t records_page(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c061f80u);
    FRAME(368);
    switch (message) {
    case TICK:
        return go_on(c, object, (int32_t)argument);
    case IS_DRAWN:
        draw(c, object);
        return 0;
    case CHANGES:
        say_what_is_chosen(c, object);
        return 0;
    case MAKE:
        return (int32_t)swd_make(c, MENU_KIT(ROOM_KIT), ALL_VEHICLES, sizeof(struct records_page), WITH_MOVEMENT | IN_PLACE);
    case BEGIN:
        begin(c, object);
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c061f80) { c->r[0] = (uint32_t)records_page(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the high scores ----------------------------------------------------------------------------------------------------------------------- */

enum { BATTLES, STAKES, HUNTS, LISTS, PLACES = 8 };
struct scores_page {
    struct object is;
    int32_t list;                                   /* BATTLES, STAKES or HUNTS */
    uint8_t order[PLACES];                          /* profiles, the best one first */
};
_Static_assert(offsetof(struct scores_page, order) == 0xAC && sizeof(struct scores_page) == 180, "a page");
/* As long as a profile has no name it is somebody whom the game has made up. */
struct made_up { char name[10]; uint16_t won, lost, droids, hunts, unused; int32_t money; };
_Static_assert(sizeof(struct made_up) == 24, "somebody made up");
#define ALL_MADE_UP   0x8C0E867Cu                   /* struct made_up[8] */
#define SCORES_TITLE  0x8C0DC070u                   /* texts: */
#define HEADS         0x8C0E873Cu                   /* uint32_t[3]: what stands above each list, */
#define A_BATTLER     0x8C0DC07Cu                   /* and a line of it: place, name, won, lost, percent */
#define A_GAMBLER     0x8C0DC094u                   /* place, name, money */
#define A_HUNTER      0x8C0DC0A4u                   /* place, name, droids, hunts, and the time for one of them: minutes, seconds */
#define CYCLE_BACK    0x8C0DC0C4u                   /* hints: two */
enum { SECONDS_OF_HUNT = 180 };

static struct profile *profile_at(uint32_t number) { return EDIT(struct profile, PROFILES + 36u * number); }

/* Whether the lower one of two has to be above the other */
static int is_better(const struct profile *lower, const struct profile *upper, int32_t list) {
    if (list == STAKES) return (uint32_t)lower->money > (uint32_t)upper->money;
    if (list == BATTLES) {
        if (!upper->won && lower->won) return 1;
        return upper->won * (lower->lost + lower->won) < lower->won * (upper->won + upper->lost);
    }
    if (!upper->hunts && lower->hunts) return 1;
    return (int32_t)((uint32_t)upper->hunts * lower->droids) > (int32_t)((uint32_t)lower->hunts * upper->droids);
}
static void sort(kr_ctx *c, struct scores_page *p) {
    for (uint32_t i = 0; i < PLACES; i++) {
        if (i) SPEND(5);
        p->order[i] = (uint8_t)i;
    }
    int32_t last = PLACES - 1;                      /* behind this all is in order, */
    for (int32_t from = 0;;) {
        int32_t end = last, next = -1;              /* and before this too */
        for (int32_t i = from; i < end; i++) {
            if (i > from) SPEND(166);
            uint8_t *at = &p->order[i];
            if (!is_better(profile_at(at[1]), profile_at(at[0]), p->list)) continue;
            uint8_t upper = at[0];
            at[0] = at[1];
            at[1] = upper;
            last = i;
            if (next < 0) next = i > 1 ? i - 1 : 0;
        }
        if (next < 0) break;
        from = next;
        SPEND(178);
    }
}
static void write_scores(kr_ctx *c, uint32_t page) {
    const struct scores_page *p = VIEW(struct scores_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), text = IN_FRAME(0);
    swd_can_point_at((struct spot){.x = 0, .y = 60, .width = 320, .height = 340, .button = BUTTON_LEFT});
    swd_can_point_at((struct spot){.x = 320, .y = 60, .width = 320, .height = 340, .button = BUTTON_RIGHT});
    swd_wheel_turns(WHEEL_TURNS_PICTURES);
    swd_write_title(c, SCORES_TITLE);
    swd_set_blue(font);
    ON_STACK(4) swd_draw_text_at(c, font, *VIEW(uint32_t, HEADS + 4u * (uint32_t)p->list), 32, 36);
    int32_t height = swd_line_height(VIEW(struct font, font)) - 2;
    for (uint32_t i = 0; i < PLACES; i++) {
        if (i) SPEND(163);
        uint32_t it = PROFILES + 36u * p->order[i];
        const struct profile *who = VIEW(struct profile, it);
        if (p->list == BATTLES) {
            int32_t all = who->won + who->lost;
            swd_print(c, text, A_BATTLER, 5,
                      (uint32_t[]){i + 1, it, who->won, who->lost, (uint32_t)(all ? swd_quotient(c, who->won * 100, all) : 0)});
        } else if (p->list == STAKES) {
            swd_print(c, text, A_GAMBLER, 3, (uint32_t[]){i + 1, it, (uint32_t)who->money});
        } else if (p->list == HUNTS) {
            int32_t time = who->droids ? swd_quotient(c, who->hunts * SECONDS_OF_HUNT, who->droids) : 0;
            swd_print(c, text, A_HUNTER, 6,
                      (uint32_t[]){i + 1, it, who->droids, who->hunts, (uint32_t)(time / 60), (uint32_t)(time % 60)});
        }
        swd_draw_text_at(c, font, text, 32, 40 + height * (2 + (int32_t)i));
    }
}
/* 0x8C065020 */
static int32_t scores_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c065020u);
    FRAME(152);
    struct scores_page *p = EDIT(struct scores_page, object);
    switch (message) {
    case TICK: {
        uint32_t held = *VIEW(uint32_t, ANYONE_HOLDS);
        int way = !!(held & PRESSED(BUTTON_RIGHT)) - !!(held & PRESSED(BUTTON_LEFT));
        if (way) {
            p->list = (p->list + way + LISTS) % LISTS;
            swd_send(c, object, CHANGES, 0);
            swd_menu_sound(c, 1, 3);
            return 0;
        }
        if (!(held & PRESSED(BUTTON_A | BUTTON_START | BUTTON_B))) {
            if (held & ANY_PRESSED) SPEND(19);
            return 0;
        }
        int32_t gone = swd_leave_page(c, object);
        swd_menu_sound(c, 1, 1);
        return gone;
    }
    case IS_DRAWN:
        write_scores(c, object);
        return 0;
    case CHANGES:
        sort(c, p);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        uint32_t next = ALL_MADE_UP;
        for (uint32_t i = 0; i < PLACES; i++) {
            if (i) SPEND(70);
            struct profile *it = profile_at(i);
            if (it->name[0]) continue;
            const struct made_up *m = VIEW(struct made_up, next);
            it->known[0] = 0;                       /* That is known to everybody else. */
            swd_copy_text(c, PROFILES + 36u * i, next);
            it->won = m->won;
            it->lost = m->lost;
            it->droids = m->droids;
            it->hunts = m->hunts;
            it->money = m->money;
            next += (uint32_t)sizeof *m;
        }
        swd_wake_page(c, object);
        swd_send(c, object, CHANGES, 0);
        swd_set_hints(c, 2, CYCLE_BACK);
        return 0;
    }
    case END:
        swd_put_page_to_sleep(c, object);
        for (uint32_t i = 0; i < PLACES; i++) {     /* They are gone again. */
            if (i) SPEND(9);
            if (!profile_at(i)->known[0]) swd_clear_profile(c, i);
        }
        return 0;
    }
    return 0;
}
PORT(8c065020) { c->r[0] = (uint32_t)scores_page(c, c->r[4], c->r[5]); }
