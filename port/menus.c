/* OpenDemolition's port: the menus as a whole: what comes before them, the room in which their pages hang, and which page
 * follows which.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "frame.h"
#include "match.h"
#include "menus.h"
#include "movies.h"
#include "objects.h"
#include "pointer.h"
#include "progress.h"
#include "saves.h"
#include "screen.h"
#include "sound.h"
#include "start.h"
#include "text.h"
#include "windows.h"

#include <stddef.h>
#include <string.h>

static void go_on_with_disc(kr_ctx *c) { CALL(0x8C0299D4u); }                   /* The disc library has something to do as well. */

/* ---- sounds ------------------------------------------------------------------------------------------------------------------------- */

void swd_keep_menu_sounds(kr_ctx *c) {
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t number = swd_keep_sound(c);
        *EDIT(uint8_t, KEPT_SOUNDS + i) = (uint8_t)number;
    }
}
static uint32_t kept(uint32_t number) { return (uint32_t)*VIEW(int8_t, KEPT_SOUNDS + number - 1u); }

/* 0x8C05E4C0, 0x8C05E500 and 0x8C05E540 */
void swd_menu_sound(kr_ctx *c, uint32_t number, uint32_t which) {
    ENTER(0x8c05e4c0u);
    FRAME(8);
    swd_play_on(c, kept(number), *VIEW(uint32_t, MENU_SOUNDS), which, KEPT, 0);
}
PORT(8c05e4c0) { swd_menu_sound(c, c->r[4], c->r[5]); }
void swd_menu_sound_of(kr_ctx *c, uint32_t number, uint32_t sounds, uint32_t which) {
    ENTER(0x8c05e500u);
    FRAME(8);
    swd_play_on(c, kept(number), sounds, which, KEPT, 0);
}
PORT(8c05e500) { swd_menu_sound_of(c, c->r[4], c->r[5], c->r[6]); }
void swd_menu_sound_varied(kr_ctx *c, uint32_t number, uint32_t which) {
    ENTER(0x8c05e540u);
    FRAME(8);
    swd_play_on(c, kept(number), *VIEW(uint32_t, MENU_SOUNDS), which, KEPT | A_LITTLE_OFF, 0);
}
PORT(8c05e540) { swd_menu_sound_varied(c, c->r[4], c->r[5]); }

/* 0x8C061E20: an object that says one after the other */
enum { NO_MORE = 255 };
#define NEXT_TO_SAY(object) (EDIT(struct object, object)->others[0])            /* where its number is */
static int32_t say_in_turn(kr_ctx *c, uint32_t object, uint32_t message, uint32_t list) {
    ENTER(0x8c061e20u);
    FRAME(28);
    struct object *o = EDIT(struct object, object);
    uint32_t sounds;
    switch (message) {
    case TICK:
        if (swd_plays(c, o->sound)) {
            o->what = 1;
            return 0;
        }
        if (!o->what) return 0;                     /* It has not begun yet. */
        list = NEXT_TO_SAY(object);
        if (*VIEW(uint8_t, list) == NO_MORE) {
            swd_delete_with_shadow(c, object);
            return -1;
        }
        ON_STACK(4) {
            sounds = VIEW(struct kit, o->kit)->sounds;
            swd_play_on(c, o->sound, sounds, *VIEW(uint8_t, list), KEPT, 0);
        }
        NEXT_TO_SAY(object) = list + 1u;
        o->what = 0;
        return 0;
    case BEGIN:
        sounds = VIEW(struct kit, o->kit)->sounds;
        o->sound = (uint8_t)swd_play(c, sounds, *VIEW(uint8_t, list), KEPT, 0);
        NEXT_TO_SAY(object) = list + 1u;
        swd_is_told_now(c, object);
        return o->sound;
    }
    return 0;
}
PORT(8c061e20) { c->r[0] = (uint32_t)say_in_turn(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C061F20 */
uint32_t swd_say_in_turn(kr_ctx *c, uint32_t kit, uint32_t list) {
    ENTER(0x8c061f20u);
    FRAME(8);
    uint32_t object = swd_make_with_method(c, 0x8C061E20u, kit, NONE, 0);
    return (uint32_t)swd_send(c, object, BEGIN, list);
}
PORT(8c061f20) { c->r[0] = swd_say_in_turn(c, c->r[4], c->r[5]); }

/* ---- hints -------------------------------------------------------------------------------------------------------------------------- */

#define HINTS      0x8C203C78u                      /* uint32_t: the texts, or 0 */
#define HINT_COUNT 0x8C204930u                      /* int32_t */
#define HINT_ROOM  0x8C0ECA20u

/* 0x8C061980 */
static uint32_t keep_hints(kr_ctx *c, int32_t count, uint32_t texts) {
    ENTER(0x8c061980u);
    FRAME(24);
    *EDIT(int32_t, HINT_COUNT) = count;
    uint32_t to = HINT_ROOM;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(13);
        swd_copy_text(c, to, texts);
        texts += swd_text_length(c, texts) + 1u;
        to += swd_text_length(c, to) + 1u;
    }
    return HINT_ROOM;
}
PORT(8c061980) { c->r[0] = keep_hints(c, (int32_t)c->r[4], c->r[5]); }

/* 0x8C0619E0 and 0x8C061A00 */
void swd_set_hints(kr_ctx *c, int32_t count, uint32_t texts) {
    ENTER(0x8c0619e0u);
    FRAME(4);
    texts = keep_hints(c, count, texts);
    *EDIT(uint32_t, HINTS) = texts;
}
PORT(8c0619e0) { swd_set_hints(c, (int32_t)c->r[4], c->r[5]); }
void swd_no_hints(kr_ctx *c) {
    ENTER(0x8c061a00u);
    *EDIT(uint32_t, HINTS) = 0;
}
PORT(8c061a00) { swd_no_hints(c); }

/* 0x8C061A20: in one line, with the same space between them. A 7 and a byte have the font go on at that place (text.c). */
enum { WHERE = 7, LINE_WIDTH = 304, BESIDE_IT = 8, FROM_TOP = 210 };            /* pairs of pixels */
/* Each begins with the picture of its button: a sign of the font from 128 on. Two more are directions. */
static uint32_t button_of(uint8_t sign) {
    static const uint16_t buttons[] = {BUTTON_A, BUTTON_B, BUTTON_X, BUTTON_Y};
    return sign >= 128 && sign < 132 ? buttons[sign - 128] : 0;
}
static void draw_hints(kr_ctx *c, uint32_t texts) {
    ENTER(0x8c061a20u);
    FRAME(296);
    uint32_t font = *VIEW(uint32_t, LINE_FONT);
    struct font *f = EDIT(struct font, font);
    f->flags = IN_PAIRS;
    f->set_red = 40;
    f->set_green = 32;
    f->set_blue = 24;
    int32_t count = *VIEW(int32_t, HINT_COUNT), width = 0;
    uint32_t text = texts;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(19);
        width += (int32_t)swd_width_ahead(c, f, text);
        text += swd_text_length(c, text) + 1u;
    }
    int32_t gap = swd_quotient(c, LINE_WIDTH - width, count + 1);
    uint32_t line = IN_FRAME(0), at = (uint32_t)gap + BESIDE_IT, to = line;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(39);
        uint32_t length = swd_text_length(c, texts);
        uint8_t *where = kr_port_edit(to, 2);
        where[0] = WHERE;
        where[1] = (uint8_t)at;
        swd_copy(c, to + 2u, texts, length + 1u);
        uint32_t width_of_it = swd_width_ahead(c, f, texts), button = button_of(*VIEW(uint8_t, texts));
        if (button)
            swd_can_point_at_pairs((struct spot){.x = (int32_t)at - 4, .y = FROM_TOP - 4, .width = (int32_t)width_of_it + 8,
                                                 .height = swd_line_height(f) + 8, .button = button});
        at += width_of_it + (uint32_t)gap;
        to += length + 2u;                          /* The next one begins on the last one's 0. */
        texts += length + 1u;
    }
    swd_draw_text_in_window(c, font, line, 0, FROM_TOP);
}
PORT(8c061a20) { draw_hints(c, c->r[4]); }

/* 0x8C05E6C0: the room, for DRAWS_BEHIND */
static void draw_room(kr_ctx *c) {
    ENTER(0x8c05e6c0u);
    FRAME(4);
    swd_draw_all(c, ALL);
    swd_tell(c, SECOND, IS_DRAWN, 0);
    uint32_t hints = *VIEW(uint32_t, HINTS);
    if (hints) draw_hints(c, hints);
}
PORT(8c05e6c0) { draw_room(c); }

/* ---- pages -------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C061B60 and 0x8C061B80 */
void swd_begin_typing(kr_ctx *c, uint32_t at, uint32_t text, int32_t x, int32_t y, uint32_t flags) {
    ENTER(0x8c061b60u);
    FRAME(8);
    swd_begin_message(c, at, text, x, y, flags);
}
PORT(8c061b60) { swd_begin_typing(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], *VIEW(uint32_t, c->r[15])); }
void swd_go_on_typing(kr_ctx *c, uint32_t at, uint32_t font, int32_t time) {
    ENTER(0x8c061b80u);
    FRAME(8);
    swd_show_message(c, at, font, time);
    const struct message *m = VIEW(struct message, at);
    if (m->typed & 8) {                             /* every other two letters */
        int32_t letter = m->typed / 4;
        if (letter < m->unused[2] && m->text[letter] != ' ') swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 10, 0, 0);
    }
}
PORT(8c061b80) { swd_go_on_typing(c, c->r[4], c->r[5], (int32_t)c->r[7]); }

/* 0x8C061BE0: this was to be a number from 0 to 1 that gets smaller, but it is kept as a whole number, which is always 0. */
#define FLICKERS 0x8C0EC9BCu                        /* int32_t */
void swd_flicker(kr_ctx *c) {
    ENTER(0x8c061be0u);
    FRAME(12);
    int32_t *much = EDIT(int32_t, FLICKERS);
    if (!(swd_random(c) & 31)) *much = (int32_t)((float)swd_random(c) * (1.0f / 32768.0f));
    if (!*much) return;
    int32_t less = (int32_t)((float)*much - 0.2f);
    *much = less > 0 ? less : 0;
}
PORT(8c061be0) { swd_flicker(c); }

/* Both have one more argument on the stack than anything takes. */
void swd_write_title(kr_ctx *c, uint32_t text) {
    FRAME(4);
    swd_write(c, *VIEW(uint32_t, PAGE_FONT), text, kr_port_view(TITLE_BOX, 8), 2);
}
void swd_type_on(kr_ctx *c, uint32_t at) {
    FRAME(4);
    swd_go_on_typing(c, at, *VIEW(uint32_t, LINE_FONT), 2);
}

enum { NEW_FOR = 31 };                              /* frames */
int swd_page_shows(kr_ctx *c, uint32_t page) {
    swd_flicker(c);
    struct object *p = EDIT(struct object, page);
    int32_t shown = (uint16_t)p->strength;          /* how often it was drawn so far */
    if (shown >= NEW_FOR) return 1;
    p->strength = (int16_t)++shown;
    return shown > swd_random(c) * (NEW_FOR - 1) / 32768;
}

/* 0x8C061C40 and 0x8C061C60 */
void swd_show_page(kr_ctx *c, uint32_t page) {
    ENTER(0x8c061c40u);
    FRAME(4);
    swd_add(c, SECOND, page);
}
PORT(8c061c40) { swd_show_page(c, c->r[4]); }
void swd_hide_page(kr_ctx *c, uint32_t page) {
    ENTER(0x8c061c60u);
    FRAME(4);
    swd_remove(c, SECOND, page);
}
PORT(8c061c60) { swd_hide_page(c, c->r[4]); }

void swd_wake_page(kr_ctx *c, uint32_t page) {
    swd_show_page(c, page);
    swd_is_told_now(c, page);
}
void swd_put_page_to_sleep(kr_ctx *c, uint32_t page) {
    swd_hide_page(c, page);
    swd_is_not_told(c, page);
}
int32_t swd_leave_page(kr_ctx *c, uint32_t page) {
    swd_send(c, swd_parent(c, page), CHANGES, 0);
    swd_delete_part(c, page);
    return -1;
}

/* 0x8C061C80. The page unfolds, and gets to know when it has: its movement ends then. */
enum { SCREEN = 2 };                                /* the piece of the kit that is the screen of light */
#define PIECE_NUMBER(mark) (((mark) + 0x8000u) & 0xFFFFu)
uint32_t swd_open_page(kr_ctx *c, uint32_t parent, uint32_t mark, uint32_t method) {
    ENTER(0x8c061c80u);
    FRAME(20);
    uint32_t piece = swd_mark_on(c, parent, PIECE_NUMBER(mark));
    uint32_t page = swd_make_with_method(c, method, VIEW(struct object, parent)->kit, SCREEN, WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
    swd_hang_on_piece(c, parent, piece, page);
    swd_move_on(c, page, (float)*VIEW(int16_t, CLOCK));
    struct object *p = EDIT(struct object, page);
    swd_set_timer(c, page, (uint16_t)(p->since - *VIEW(int16_t, CLOCK)));
    swd_send(c, page, BEGIN, parent);
    p->place = *VIEW(vector, swd_place_in_world(c, page));
    swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 5, FOLLOWS, own_place_address(page));
    return page;
}
PORT(8c061c80) { c->r[0] = swd_open_page(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C061D60, 0x8C061DA0 and 0x8C061E00 */
void swd_close_page(kr_ctx *c, uint32_t page) {
    ENTER(0x8c061d60u);
    FRAME(8);
    EDIT(struct object, page)->what = CLOSES;
    swd_begin_movement(c, page, CLOSES);
    swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 4, FOLLOWS, own_place_address(page));
}
PORT(8c061d60) { swd_close_page(c, c->r[4]); }
void swd_answer(kr_ctx *c, uint32_t page, uint32_t answer) {
    ENTER(0x8c061da0u);
    FRAME(12);
    swd_no_hints(c);
    swd_hide_page(c, page);
    swd_is_not_told(c, page);
    swd_send(c, swd_parent(c, page), CHOSEN, answer);
}
PORT(8c061da0) { swd_answer(c, c->r[4], c->r[5]); }
void swd_answer_and_close(kr_ctx *c, uint32_t page, uint32_t answer) {
    ENTER(0x8c061e00u);
    FRAME(8);
    swd_answer(c, page, answer);
    swd_close_page(c, page);
}
PORT(8c061e00) { swd_answer_and_close(c, c->r[4], c->r[5]); }

/* ---- the room ------------------------------------------------------------------------------------------------------------------------ */

/* Its kit (KITS[0], from Shell\Shell.exp) has the room itself, which is the object that all pages hang on, and these: */
enum { THE_ROOM = 0, THE_CAMERA = 1, ITS_GATE = 3, THE_DANCER = 4, SOME_MUSICIAN = 5, THE_OTHER_MUSICIAN = 6, THE_HUNTER = 7 };

/* 0x8C069B00: she dances if somebody makes a choice, and for longer when he is told about it. `what` is how far she goes on,
 * and `phase` which of her movements it is: */
enum { STANDS = 0, BEGINS = 1, ENDS = 2, DANCES = 3, ENDS_THAT = 4 };
enum { DANCES_ON = -2 };
static int32_t dancer(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c069b00u);
    FRAME(4);
    struct object *o = EDIT(struct object, object);
    if (message == REACHED) {
        if (argument != object) return 0;
        if (o->phase == BEGINS) {
            o->phase = o->what == 1 ? ENDS : DANCES;
        } else if (o->phase == DANCES) {
            o->phase = ENDS_THAT;
        } else {
            return 0;
        }
        swd_begin_movement(c, object, o->phase);
        return DANCES_ON;
    }
    if (message != FIGURE_MOVES) return 0;
    int32_t how_far = (int32_t)argument + 1;
    if (how_far <= (int8_t)o->what) return 0;
    o->what = (uint8_t)how_far;
    if (o->phase == STANDS) {
        o->phase = BEGINS;
    } else if (argument && o->phase == ENDS) {
        o->phase = DANCES;
    } else {
        return 0;
    }
    swd_go_over_to_at(c, object, o->phase, (uint32_t)(int32_t)*VIEW(int16_t, CLOCK), 30);
    return 0;
}
PORT(8c069b00) { c->r[0] = (uint32_t)dancer(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C069BC0: she looks up, and down again */
static int32_t hunter(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c069bc0u);
    FRAME(4);
    struct object *o = EDIT(struct object, object);
    uint32_t clock = (uint32_t)(int32_t)*VIEW(int16_t, CLOCK);
    if (message == FIGURE_MOVES) {
        o->what = 1;
        swd_go_over_to_at(c, object, 1, clock, 8);
    } else if (message == REACHED && o->what) {
        o->what = 0;
        swd_go_over_to_at(c, object, 0, clock, 30);
    }
    return 0;
}
PORT(8c069bc0) { c->r[0] = (uint32_t)hunter(c, c->r[4], c->r[5]); }

/* 0x8C06A220: the camera goes to a page, or back from it. It gets there in a while of its own if that is given as a number below
 * 0, and tells the room when it is there. Its strength, which it does not need, is how far the eye is from the picture. */
#define ROOM_OF(camera) (EDIT(struct object, camera)->others[0])
enum { FROM_PICTURE = 512, IT_STAYS = -1 };
static int32_t camera(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c06a220u);
    FRAME(16);
    int32_t way = (int32_t)argument;
    switch (message) {
    case BEGIN:
        EDIT(struct object, object)->strength = FROM_PICTURE;
        ROOM_OF(object) = argument;
        swd_moves_now(c, object);
        return 0;
    case REACHED:
        swd_moves_no_more(c, object);
        swd_place_between(c, object, (float)*VIEW(int16_t, CLOCK));
        swd_send(c, ROOM_OF(object), REACHED, argument);
        return IT_STAYS;
    case CHOSEN:
        if (way >= 0) {
            swd_begin_movement(c, object, argument);
        } else {
            swd_go_over_to_at(c, object, (uint32_t)-way, (uint32_t)(int32_t)*VIEW(int16_t, CLOCK), 30);
            swd_move_smoothly(c, object, (float)*VIEW(int16_t, CLOCK));
            swd_tell_when_there(c, object);
        }
        swd_moves_now(c, object);
        return 0;
    }
    return 0;
}
PORT(8c06a220) { c->r[0] = (uint32_t)camera(c, c->r[4], c->r[5], c->r[6]); }

/* ---- which page follows which ------------------------------------------------------------------------------------------------------- */

struct selector {                                   /* the room itself. `what` of it is the page, or below 0 once all is over. */
    struct object is;                               /* its others[]: the camera, and the page's object */
    uint32_t dancer, hunter, gate;
    struct setting setting;                         /* what has been chosen so far (match.h: modes and arenas) */
};
_Static_assert(offsetof(struct selector, dancer) == 0xA8 && offsetof(struct selector, setting) == SETTING_OF_ROOM, "the room");
enum { SELECTOR_BYTES = 200 };

enum {                                              /* the pages, */
    MAIN_MENU, ARENA_BEFORE, ARENA_AFTER,           /* the arena before the contestants, or after them if they were chosen first */
    ONE_AFTER, TWO_AFTER, FOUR_AFTER,               /* who takes part, for one player, two or up to four: after an arena, */
    ONE_FIRST, TWO_FIRST,                           /* or before anything else */
    CHART_OF_ONE, CHART_OF_TWO,                     /* who takes part in a tournament */
    MATCH_BEGINS, LAST_MATCH_AGAIN                  /* and ways out of here */
};
struct page {
    uint32_t method;
    uint8_t mark;                                   /* the piece of the room at which it hangs, */
    int8_t camera;                                  /* and the camera's movement to it */
    int8_t before;                                  /* the page before it, */
    int8_t camera_back;                             /* and the movement back to that, or below 0 if there is none */
};
#define PAGE_AT(which) (*VIEW(struct page, 0x8C0E8858u + 8u * (uint32_t)(which)))
enum { THROUGH_THE_GATE = 2 };                      /* a movement of the camera */

static uint32_t open_page(kr_ctx *c, uint32_t room, int32_t which) {
    const struct page p = PAGE_AT(which);
    return swd_open_page(c, room, p.mark, p.method);
}
static void tell_camera(kr_ctx *c, uint32_t room, int8_t movement) {
    swd_send(c, VIEW(struct selector, room)->is.others[0], CHOSEN, (uint32_t)(int32_t)movement);
}

/* Which page is next, when there is an answer on this one */
static uint8_t next_page(kr_ctx *c, struct selector *s, uint32_t answer) {
    struct setting *to = &s->setting;
    uint32_t mode = (uint8_t)to->mode;
    switch (s->is.what) {
    case MAIN_MENU:
        if (answer == THE_LAST_MATCH) return LAST_MATCH_AGAIN;
        to->mode = (int8_t)answer;
        for (int i = 0; i < 8; i++) {
            if (i) SPEND(4);
            to->vehicles[i] = -1;
        }
        return answer == TOURNAMENT ? ONE_FIRST : answer == TOURNAMENT_TOGETHER ? TWO_FIRST : ARENA_BEFORE;
    case ARENA_BEFORE:
        to->arena = (int8_t)answer;
        return mode > 10 ? FOUR_AFTER : mode > 5 || mode == HIGH_STAKES ? TWO_AFTER : ONE_AFTER;
    case ARENA_AFTER:
        to->arena = (int8_t)answer;
        return MATCH_BEGINS;
    case ONE_AFTER:
    case ONE_FIRST:
        return mode == TOURNAMENT ? CHART_OF_ONE : MATCH_BEGINS;
    case TWO_AFTER:
    case TWO_FIRST:
        return mode == TOURNAMENT_TOGETHER ? CHART_OF_TWO : MATCH_BEGINS;
    case FOUR_AFTER:
        return MATCH_BEGINS;
    case CHART_OF_ONE:
    case CHART_OF_TWO:
        *EDIT(int32_t, MONEY) = 1000;
        return MATCH_BEGINS;
    }
    return s->is.what;
}

/* One of four sentences about the one who is chosen, while the camera goes */
#define SELECTED_FILE 0x8C0DC9FCu                   /* "SELECT%c\\%sSH00%c.sta" */
#define VOICE_NAMES   0x8C0E7B58u                   /* uint32_t[13]: two letters for each vehicle's driver */
static void talk_about(kr_ctx *c, uint8_t vehicle) {
    uint32_t path = IN_FRAME(0), which = '1' + (uint32_t)(swd_random(c) & 3);
    FRAME(16);
    swd_print(c, path, SELECTED_FILE, 3, (uint32_t[]){which, *VIEW(uint32_t, VOICE_NAMES + 4u * vehicle), which});
    swd_speak(c, path);
}

/* 0x8C069C40 */
static int32_t selector(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c069c40u);
    FRAME(96);
    struct selector *s = EDIT(struct selector, object);
    int8_t *page = (int8_t *)&s->is.what;
    switch (message) {
    case HOW_LARGE:
        return SELECTOR_BYTES;
    case BEGIN: {
        s->is.flags |= MOVES;
        swd_copy(c, object + (uint32_t)offsetof(struct selector, setting), LAST_SETTING, sizeof s->setting);
        uint32_t kit = s->is.kit, gate = swd_make(c, kit, ITS_GATE, sizeof(struct object), WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
        s->gate = gate;
        matrix *at = &EDIT(struct object, gate)->at;
        swd_matrix_of(c, at, swd_mark_on(c, object, PIECE_NUMBER(16)));
        swd_combine(c, &s->is.at, at, at);
        EDIT(struct object, gate)->flags |= MOVES;
        swd_enter(c, gate);
        static const struct { uint32_t method, piece; } figures[4] = {
            {0x8C069B00u, THE_DANCER}, {0x8C069BC0u, THE_HUNTER}, {0, THE_OTHER_MUSICIAN}, {0, SOME_MUSICIAN},
        };
        for (int i = 0; i < 4; i++) {
            uint32_t how = WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT, figure = figures[i].method
                ? swd_make_with_method(c, figures[i].method, kit, figures[i].piece, how)
                : swd_make(c, kit, figures[i].piece, sizeof(struct object), how);
            if (i == 0) s->dancer = figure;
            if (i == 1) s->hunter = figure;
            EDIT(struct object, figure)->flags |= MOVES;
            swd_enter(c, figure);
        }
        return 0;
    }
    case TIME_IS_UP:                                /* The camera is on its way through it. */
        swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 2, FOLLOWS, place_address(s->gate));
        return 0;
    case FIGURE_MOVES:
        if (argument == DANCER_MOVES) return swd_send(c, s->dancer, FIGURE_MOVES, 0);
        if (argument == HUNTER_MOVES) return swd_send(c, s->hunter, FIGURE_MOVES, 0);
        if (argument == DANCER_DANCES) return swd_send(c, s->dancer, FIGURE_MOVES, 1);
        return 0;
    case CHOSEN: {
        if ((int32_t)argument < 0) {                /* back */
            struct page p = PAGE_AT(*page);
            *page = p.before;
            if (p.camera_back >= 0) tell_camera(c, object, p.camera_back);
            else s->is.others[1] = open_page(c, object, *page);
            return 0;
        }
        *page = (int8_t)next_page(c, s, argument);
        if (PAGE_AT(*page).camera == THROUGH_THE_GATE) swd_set_timer(c, object, 60);
        tell_camera(c, object, PAGE_AT(*page).camera);
        if (*page >= MATCH_BEGINS && (uint8_t)s->setting.mode <= A_DEMO) talk_about(c, (uint8_t)s->setting.vehicles[0]);
        return 0;
    }
    case REACHED:
        if (argument != s->is.others[0]) {
            SPEND(13);
            return 0;
        }
        if (*page < MATCH_BEGINS) {
            s->is.others[1] = open_page(c, object, *page);
            return 0;
        }
        if (*page != LAST_MATCH_AGAIN) {
            swd_take_setting(c, object + (uint32_t)offsetof(struct selector, setting));
            memset(kr_port_edit(WINS, 16), 0, 16);
            *EDIT(int8_t, ROUND) = 0;
        }
        *page = -1;
        return IT_STAYS;
    }
    return 0;
}
PORT(8c069c40) { c->r[0] = (uint32_t)selector(c, c->r[4], c->r[5], c->r[6]); }

/* ---- while they are there ------------------------------------------------------------------------------------------------------------- */

/* As the original has it on its stack: whoever loads what was saved meanwhile goes back through it. */
static void keep_registers(kr_ctx *c, uint32_t end) {
    for (int i = 8; i < 15; i++) *EDIT(uint32_t, end -= 4u) = c->r[i];
    *EDIT(uint32_t, end - 4u) = c->pr;
}
static uint32_t make_menu_font(kr_ctx *c, uint32_t where, uint32_t offset) {
    uint32_t resources = *VIEW(uint32_t, RESOURCES), font = swd_make_font(c, resources + *VIEW(uint32_t, resources + offset), 35);
    *EDIT(uint32_t, where) = font;
    return font;
}

/* 0x8C06A340: from the first page until a match is chosen, or whatever else ends them */
#define ROOM_FILE     0x8C0DCA14u                   /* "Shell\\Shell.exp" */
#define FROM_BEFORE   0x8C0DCA24u                   /* vector, both: where the light comes from */
#define FROM_ABOVE    0x8C0DCA34u
#define IN_TURN       0x8C0E53F8u                   /* uint32_t: 0 and 1, frame by frame. Nobody looks. */
#define UNIT_IS_GONE  0x8C0DCA44u                   /* a text */
#define START_OVER    0x8C1B7034u                   /* uint32_t: somebody has pressed Start with the other four (controllers.c) */
static void run_pages(kr_ctx *c, int resume) {
    if (!resume) {
        ENTER(0x8c06a340u);
        keep_registers(c, c->r[15]);
    }
    FRAME(PAGE_FRAME);
    uint32_t room, eye;
    if (resume) {
        room = c->r[14];
        eye = *VIEW(uint32_t, IN_FRAME(0x404));
        goto ready;
    }
    swd_go_on_with_sounds(c, 1);
    *EDIT(uint32_t, HINTS) = 0;
    swd_begin_objects(c);
    swd_load_kits(c, ROOM_FILE, KITS, ~0u >> 1);
    swd_put_lights_out(c);
    ON_STACK(4) {
        uint32_t grey = IN_FRAME(0);
        *EDIT(uint32_t, grey) = 0x808080;
        swd_set_light(c, 1, VIEW(vector, FROM_BEFORE), grey);
        swd_set_light(c, 2, VIEW(vector, FROM_ABOVE), grey);
        swd_end_to_load(c, 0);
        swd_set_window(c, 640, 480, 320, 240);
        struct font *window = EDIT(struct font, make_menu_font(c, WINDOW_FONT, FONT_OF_WINDOWS));
        struct font *line = EDIT(struct font, make_menu_font(c, LINE_FONT, FONT_OF_LINES));
        struct font *page = EDIT(struct font, make_menu_font(c, PAGE_FONT, FONT_OF_PAGES));
        window->flags |= IN_PAIRS;
        line->flags |= IN_PAIRS;
        page->flags |= IN_PAIRS;
        page->set_red = page->set_green = 64;
        page->set_blue = 128;
        *EDIT(uint32_t, FRAMES) = 0;
        *EDIT(uint32_t, BLANKS) = 0;
        *EDIT(int16_t, CLOCK) = 0;
        room = swd_make_with_method(c, 0x8C069C40u, *VIEW(uint32_t, KITS), THE_ROOM, WITH_MOVEMENT);
        swd_enter(c, room);
        eye = swd_make_with_method(c, 0x8C06A220u, *VIEW(uint32_t, KITS), THE_CAMERA, WITH_MOVEMENT | IN_PLACE | WITH_SMOOTH_MOVEMENT);
    }
    swd_send(c, eye, BEGIN, room);
    EDIT(struct selector, room)->is.others[0] = eye;
    swd_note_texture_memory(c);
    *EDIT(uint32_t, DRAWS_BEHIND) = 0x8C05E6C0u;
    swd_repeat_song(c, 0);
    *EDIT(uint32_t, BLANKS) = *VIEW(uint32_t, FRAMES);

ready:;
    const int8_t *page = (const int8_t *)&VIEW(struct object, room)->what;
    for (;;) {
        c->r[11] = FRAMES;                          /* as the original has them here */
        c->r[13] = QUIET_FOR;
        c->r[14] = room;
        *EDIT(uint32_t, IN_FRAME(0x400)) = eye + (uint32_t)offsetof(struct object, strength);
        *EDIT(uint32_t, IN_FRAME(0x404)) = eye;
        CAN_SAVE(SAVED_PAGE);
        swd_go_on_with_sounds(c, 1);
        swd_take_next_reading(c);
        uint32_t held = swd_fill_pads(c), frame = ++*EDIT(uint32_t, FRAMES);
        *EDIT(int16_t, CLOCK) = (int16_t)frame;
        swd_tell_time(c, 1);
        swd_look_at_timers(c, *VIEW(uint32_t, FRAMES));
        swd_move_all(c, *VIEW(uint16_t, FRAMES));
        *EDIT(uint32_t, IN_TURN) = 1u - *VIEW(uint32_t, IN_TURN);

        swd_set_window(c, 640, 480, 320, 240);
        swd_look_from_object(c, eye, VIEW(struct object, eye)->strength);
        go_on_with_disc(c);
        swd_open_picture(c);
        ENTER(0x8c074da0u);                         /* does nothing (nothing.c) */
        swd_draw_all(c, ALL);
        swd_tell(c, SECOND, IS_DRAWN, 0);
        uint32_t hints = *VIEW(uint32_t, HINTS);
        if (hints) draw_hints(c, hints);
        int32_t *quiet = EDIT(int32_t, QUIET_FOR);
        if (held) *quiet = 0;
        if ((*quiet)++ >= QUIET_TOO_LONG) swd_spare_the_screen(c);
        swd_close_picture(c);

        if (*VIEW(int32_t, SAVE_UNIT) >= 0 && *VIEW(uint32_t, UNIT_GONE)) {
            int32_t unit = *VIEW(int32_t, SAVE_UNIT);
            uint32_t text = IN_FRAME(0), port = (uint32_t)('A' + unit / 2), socket = (uint32_t)(unit % 2 + 1);
            *EDIT(float, NEXT_ON_TOP) += 5.0f;
            swd_print(c, text, UNIT_IS_GONE, 5, (uint32_t[]){port, socket, port, port, socket});
            *EDIT(uint32_t, UNIT_GONE) = 0;
            ON_STACK(24) swd_question(c, text, PRESS_A | KEEPS_NOTHING | BREAKS_LINES | WIDTH(400));
        }
        if (*VIEW(uint32_t, START_OVER)) break;
        swd_go_on_with_music(c);
        swd_go_on_speaking(c);
        if (*page < 0) break;
        SPEND(265);
    }
    *EDIT(uint32_t, DRAWS_BEHIND) = 0;
    while (!swd_has_spoken(c)) {                    /* what is said about the one who has been chosen */
        swd_next_frame(c);
        swd_go_on_speaking(c);
        SPEND(12);
    }
    swd_stop_speaking(c);
    swd_no_hints(c);
    swd_delete(c, eye);
    swd_free_font_only(c, *VIEW(uint32_t, WINDOW_FONT));
    swd_free_font_only(c, *VIEW(uint32_t, LINE_FONT));
    swd_free_font_only(c, *VIEW(uint32_t, PAGE_FONT));
    swd_end_objects(c);
}
PORT(8c06a340) { run_pages(c, 0); }

/* ---- what comes before them ------------------------------------------------------------------------------------------------------------ */

static int starts_over(void) { return *VIEW(uint32_t, START_OVER) != 0; }
static int start_is_held(void) { return (*VIEW(uint32_t, ANYONE_HOLDS) & PRESSED(BUTTON_START)) != 0; }
static void show_picture_behind(kr_ctx *c) {
    swd_open_picture(c);
    uint32_t behind = *VIEW(uint32_t, DRAWS_BEHIND);
    if (behind) CALL(behind);
    swd_close_picture(c);
}
static void begin_menu_backdrop(kr_ctx *c) {
    uint32_t resources = *VIEW(uint32_t, RESOURCES);
    swd_load_backdrop(c, resources + *VIEW(uint32_t, resources + ITS_PICTURE), 0, 0, EDIT(struct backdrop, MENU_BACKDROP));
    *EDIT(uint32_t, DRAWS_BEHIND) = DRAW_BACKDROP;
}
static void end_menu_backdrop(kr_ctx *c) {
    *EDIT(uint32_t, DRAWS_BEHIND) = 0;
    swd_free_backdrop(c, VIEW(struct backdrop, MENU_BACKDROP)->texture);
}

/* The films of those who made it, only when the game was just started. A and Start end each, and with Start held down the rest
 * is left out as well. Returns 0 if somebody wants to start over. */
#define NO_CONTROLLER   0x8C0DCB58u                 /* a text */
#define LUCASARTS_FILM  0x8C0DCBB0u
#define ACTIVISION_FILM 0x8C0DCBC4u
#define INTRO_FILM      0x8C0DCBDCu
#define INTRO_AGAIN     0x8C0DCBF0u                 /* the same */
static int any_controller(void) {
    for (uint32_t i = 0; i < 4; i++) if (VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * i)->connected) return 1;
    return 0;
}
static int show_films(kr_ctx *c) {
    ENTER(0x8c053e80u);                             /* does nothing (controllers.c) */
    swd_look_at_controllers(c);
    if (!any_controller()) {
        ON_STACK(4) swd_question_at(c, NO_CONTROLLER, 0, 320, 240, NO_ANSWER);
        for (;;) {
            swd_look_at_controllers(c);
            go_on_with_disc(c);
            if (any_controller()) break;
            SPEND(18);
        }
    }
    swd_play_movie(c, LUCASARTS_FILM);
    if (!starts_over() && !start_is_held()) swd_play_movie(c, ACTIVISION_FILM);
    if (starts_over()) return 0;
    if (!start_is_held()) {
        swd_show_slogan(c);
        for (int i = 1; !(swd_look_at_controllers(c) & PRESSED(BUTTON_A | BUTTON_START)); i++) {
            swd_next_frame(c);
            go_on_with_disc(c);
            if (i > 119) break;
            SPEND(12);
        }
        ENTER(0x8c058840u);                         /* does nothing (nothing.c) */
    }
    if (!starts_over() && !start_is_held()) {
        swd_show_makers_logo(c);
        if (!starts_over()) {
            for (int i = 1;; i++) {
                swd_look_at_controllers(c);
                swd_next_frame(c);
                go_on_with_disc(c);
                if (i > 179 || starts_over()) break;
                SPEND(13);
            }
        }
        ENTER(0x8c058840u);
    }
    if (starts_over()) return 0;
    if (!start_is_held()) {
        swd_end_to_load(c, 0);
        *EDIT(uint32_t, MOVIE_IS_LONG) = 1;
        swd_play_movie(c, INTRO_FILM);
        *EDIT(uint32_t, MOVIE_IS_LONG) = 0;
        if (starts_over()) return 0;
    }
    return 1;
}

/* Is there progress on a memory unit? If not, or if it cannot be read, he is asked what he wants: to have it there from now on, or
 * to play without. The same is asked again until that is clear. */
enum { YES = 0, NO = 1 };
enum { ITS_QUESTION = YES_OR_NO | KEEPS_NOTHING | BREAKS_LINES | WIDTH(320) };
#define LOOKS_FOR_ONE 0x8C0DCC04u                   /* texts */
#define WAS_LOADED    0x8C0DCC34u
#define CANNOT_READ   0x8C0DCC64u                   /* shall it be deleted? */
#define NO_UNIT       0x8C0DCCECu                   /* does he want to go on without one? */
#define UNIT_IS_FULL  0x8C0DCD98u                   /* the same */
#define NOTHING_ON_IT 0x8C0DCE70u                   /* shall it be saved there? */
#define PLAYER_NAME   0x8C0DCF10u                   /* "PLAYER %c" */
static int32_t question_about_unit(kr_ctx *c, uint32_t format) {
    uint32_t text = IN_FRAME(0);
    int32_t answer = 0;
    swd_print_with_unit(c, text, format, *VIEW(int32_t, SAVE_UNIT));
    ON_STACK(12) answer = swd_question(c, text, ITS_QUESTION);
    return answer;
}
static int32_t question_without_unit(kr_ctx *c) {
    uint32_t text = IN_FRAME(0);
    int32_t answer = 0;
    swd_print(c, text, NO_UNIT, 0, NULL);
    ON_STACK(4) answer = swd_question(c, text, ITS_QUESTION);
    return answer;
}
static void look_for_progress(kr_ctx *c) {
    begin_menu_backdrop(c);
    ON_STACK(4) {
        swd_question_at(c, LOOKS_FOR_ONE, 0, 320, 240, KEEPS_NOTHING | BREAKS_LINES | WIDTH(320));
        swd_begin_units(c);
    }
    for (int32_t loaded = 0;;) {
        *EDIT(int32_t, SAVE_UNIT) = -1;
        if (!starts_over()) {
            loaded = swd_load_progress(c);
            if (loaded > 0) {
                uint32_t behind = *VIEW(uint32_t, DRAWS_BEHIND);
                if (behind) CALL(behind);
                swd_question(c, WAS_LOADED, PRESS_A | KEEPS_NOTHING | BREAKS_LINES | FOR_SECONDS(30) | WIDTH(320));
                *EDIT(int8_t, IS_KEPT) = 1;
                break;
            }
        }
        if (loaded < 0 && !starts_over() && question_about_unit(c, CANNOT_READ) == YES) {
            swd_delete_progress(c);
            loaded = 0;
        }
        if (starts_over()) {
            SPEND(53);
            break;
        }
        int32_t unit = *VIEW(int32_t, SAVE_UNIT), saved = -1;
        if (unit < 0 || VIEW(struct unit, swd_save_unit(c, (uint32_t)unit))->room < BLOCKS_NEEDED) {
            if ((unit < 0 ? question_without_unit(c) : question_about_unit(c, UNIT_IS_FULL)) != NO) {
                *EDIT(int8_t, IS_KEPT) = 0;
                break;
            }
        } else if (loaded >= 0) {
            if (question_about_unit(c, NOTHING_ON_IT) == NO) {
                SPEND(340);
                *EDIT(int32_t, SAVE_UNIT) = -1;
                break;
            }
            swd_notice(c, AUTOSAVING);
            for (int i = 0; i < 60; i++) {
                if (i) SPEND(5);
                swd_next_frame(c);
            }
            saved = swd_save_progress(c, *VIEW(uint32_t, SAVE_UNIT));
            *EDIT(int8_t, IS_KEPT) = 1;
        }
        swd_show_logo_on_units(c);
        if (!saved) break;
        swd_end_units(c);
        swd_begin_units(c);
        SPEND(329);
    }
    swd_end_units(c);
    show_picture_behind(c);                         /* twice, since there are two pictures that are shown in turn */
    show_picture_behind(c);
    end_menu_backdrop(c);
    if (!*VIEW(int8_t, IS_KEPT)) {
        for (uint32_t i = 0; i < 4; i++) {
            if (i) SPEND(12);
            swd_print(c, PROFILES + 36u * i, PLAYER_NAME, 1, (uint32_t[]){'1' + i});
        }
    }
    swd_keep_setting(c, LAST_SETTING);
}

/* The title, and the intro whenever nobody has pressed Start for a while */
static void show_title(kr_ctx *c) {
    int8_t *next = EDIT(int8_t, COMES_NEXT);
    if (*next <= THE_TITLE) {
        if (*next == THE_FILMS) {
            swd_begin_profiles(c);
            *EDIT(int8_t, ITS_MODE) = -1;
            *EDIT(int8_t, SONG_AFTER) = 0;
        }
        *next = THE_TITLE_TOO;
    }
    swd_take_setting(c, LAST_SETTING);
    if (!starts_over()) {
        while (!swd_show_title(c)) {
            *EDIT(uint32_t, MOVIE_WITH_TEXT) = 1;
            *EDIT(uint32_t, MOVIE_RESOURCES) = *VIEW(uint32_t, RESOURCES);
            *EDIT(uint32_t, MOVIE_IS_LONG) = 1;
            swd_play_movie(c, INTRO_AGAIN);
            *EDIT(uint32_t, MOVIE_IS_LONG) = 0;
            *EDIT(uint32_t, MOVIE_WITH_TEXT) = 0;
            if (starts_over()) break;
            SPEND(21);
        }
    }
    swd_menu_sound(c, 1, 7);
    if (starts_over()) {
        swd_leave(c);                               /* That is not for another round of all this but for the console's own menu. */
    } else if (*VIEW(int32_t, SAVE_UNIT) >= -1) {
        SPEND(32);                                  /* He was asked before. */
    } else {
        look_for_progress(c);
    }
    swd_begin_to_load(c);
}

#define FILM_OF_END 0x8C0DBC40u                     /* "%s\\%s.SFD" */
#define DEFEAT      0x8C0DBC4Cu
#define VICTORY     0x8C0DBC54u
void swd_name_film(kr_ctx *c, uint32_t path, uint32_t vehicle, int won) {
    swd_print(c, path, FILM_OF_END, 2, (uint32_t[]){won ? VICTORY : DEFEAT, swd_contestant(vehicle)->film});
}
static void show_end_of_tournament(kr_ctx *c) {
    if (*VIEW(int8_t, COMES_NEXT) < THE_MENUS || (*VIEW(int8_t, ROUND) <= 3 && *VIEW(uint8_t, HAS_WON))) return;
    swd_end_to_load(c, 0);
    uint32_t path = IN_FRAME(0);
    swd_name_film(c, path, (uint32_t)*VIEW(int8_t, VEHICLE_OF), *VIEW(uint8_t, HAS_WON));
    if ((uint8_t)*VIEW(int8_t, VEHICLE_OF) < WITH_FILMS) swd_play_movie(c, path);
    ENTER(0x8c058820u);                             /* does nothing (nothing.c) */
}

/* 0x8C06A7C0 */
#define RESOURCE_FILE 0x8C0DBC00u                   /* "Shell\\Resource.tbl" */
#define SOUND_FILE    0x8C0DCB44u                   /* "Shell\\Sounds.SND" */
#define SAVES_PROGRESS 0x8C0DCF1Cu                  /* a text */
#define ITS_IN_MENUS  0x8C0E540Au                   /* uint8_t: IN_MENUS (match.h) */
static void show_nothing(kr_ctx *c) {
    swd_open_picture(c);
    ENTER(0x8c05f5e0u);                             /* does nothing (title.c) */
    swd_close_picture(c);
}
static void go_through_all(kr_ctx *c, int resume) {
    if (resume) {
        run_pages(c, 1);
        c->pr = 0x8C06B034u;
        goto after_pages;
    }
    if (*VIEW(int8_t, COMES_NEXT) == THE_FILMS && !show_films(c)) {
        show_nothing(c);
        return;
    }
    for (;;) {
        if (*VIEW(int8_t, COMES_NEXT) <= THE_TITLE_TOO) show_title(c);
        if (!starts_over() && (MODE == TOURNAMENT || MODE == TOURNAMENT_TOGETHER)) {
            *EDIT(int8_t, ITS_MODE) = -1;
            show_end_of_tournament(c);
        } else if (MODE == HIGH_STAKES || MODE == HIGH_STAKES_OF_TWO) {
            *EDIT(int8_t, ITS_MODE) = -1;
        }
        if (!starts_over() && *VIEW(int8_t, COMES_NEXT) == THE_MENUS && *VIEW(int8_t, IS_KEPT)) {
            swd_end_to_load(c, 0);
            swd_show_only_text(c, SAVES_PROGRESS, 1);
            begin_menu_backdrop(c);
            swd_keep_progress(c);
            end_menu_backdrop(c);
            swd_begin_to_load(c);
        }
        if (!starts_over()) {
            c->r[14] = START_OVER;                  /* as the original has it here */
            CALL_FROM(0x8C06A340u, 0x8C06B034u);    /* run_pages */
        }
after_pages:
        if (starts_over()) show_nothing(c);
        else swd_begin_to_load(c);
        if (*VIEW(int8_t, COMES_NEXT) != THE_TITLE) return;
        SPEND(769);
    }
}
static uint32_t run_menus(kr_ctx *c, int resume) {
    if (!resume) {
        ENTER(0x8c06a7c0u);
        keep_registers(c, c->r[15]);
    }
    FRAME(MENU_FRAME);
    if (resume) {
        go_through_all(c, 1);
        goto after_menus;
    }
    *EDIT(uint32_t, VIEW_COUNT) = 0;
    for (;;) {
        *EDIT(uint8_t, ITS_IN_MENUS) = 1;
        *EDIT(uint32_t, FIRST_PORT) = 0;
        *EDIT(uint32_t, TELL_OF_UNITS) = NOTE_THE_ONE;
        swd_note_texture_memory(c);
        if (starts_over()) {
            swd_end_to_load(c, 1);
            *EDIT(int8_t, COMES_NEXT) = THE_TITLE;
            *EDIT(uint32_t, START_OVER) = 0;
            *EDIT(int32_t, SAVE_UNIT) = -2;
        }
        swd_begin_backdrops(c);
        *EDIT(uint32_t, BEFORE_NEXT) = AFTER_PICTURE;
        swd_set_window(c, 640, 480, 320, 240);
        swd_silence(c);
        swd_keep_menu_sounds(c);
        uint32_t loaded = swd_load(c, RESOURCE_FILE);
        *EDIT(uint32_t, RESOURCES) = loaded;
        loaded = swd_load_sounds(c, SOUND_FILE);
        *EDIT(uint32_t, MENU_SOUNDS) = loaded;

        go_through_all(c, 0);

after_menus:
        swd_keep_setting(c, LAST_SETTING);
        swd_go_on_with_sounds(c, 1);
        swd_free(c, *VIEW(uint32_t, RESOURCES));
        swd_free_sounds(c, *VIEW(uint32_t, MENU_SOUNDS));
        *EDIT(uint8_t, ITS_IN_MENUS) = 0;
        *EDIT(int8_t, COMES_NEXT) = THE_MENUS;
        swd_after_picture(c);
        swd_after_picture(c);
        swd_keep_textures(c, 0);
        swd_next_frame(c);
        swd_free_backdrops(c);
        swd_forget_textures(c);
        if (!starts_over()) return *VIEW(int8_t, ARENA_NUMBER) >= 0;
        SPEND(1142);
    }
}
uint32_t swd_run_menus(kr_ctx *c) { return run_menus(c, 0); }
uint32_t swd_resume_menus(kr_ctx *c) { return run_menus(c, 1); }
PORT(8c06a7c0) { c->r[0] = swd_run_menus(c); }
