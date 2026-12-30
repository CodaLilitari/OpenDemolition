/* OpenDemolition's port: the menus' first page: the main menu, and the lists of matches and of options behind its lines.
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
#include "sound.h"
#include "text.h"

#include <stddef.h>

struct main_page {
    struct object is;
    uint8_t objective[512];                         /* a text: what a match is about, in lines */
    int32_t row, first, last;                       /* the line that is chosen, and which are shown: numbers of LINES */
    int32_t title;                                  /* another one of them */
    int32_t explained;                              /* the match whose objective is shown, or 0 */
    uint32_t its_lines;
};
_Static_assert(offsetof(struct main_page, row) == 0x2A8 && sizeof(struct main_page) == 704, "the main menu");
#define LINES 0x8C0E87B4u                           /* uint32_t[25]: texts */
enum {
    PROFILES_LINE, ONE_PLAYER, TWO_PLAYERS, MORE_PLAYERS, CHART_LINE, SCORES_LINE, OPTIONS_LINE,               /* the main menu, */
    FIRST_FOR_ONE = 7, LAST_FOR_ONE = 10, FIRST_FOR_TWO = 11, LAST_FOR_TWO = 15, THE_ONE_FOR_MORE = 16,        /* the matches, */
    DIFFICULTY_LINE = 19, PREFERENCES_LINE, CONTROLLERS_LINE, AUDIO_LINE, CREDITS_LINE,                        /* the options, */
    MAIN_MENU_TITLE = 24                                                                                       /* and a title */
};
/* For each match, from FIRST_FOR_ONE on: */
#define OBJECTIVES 0x8C0E8818u                      /* uint32_t[]: a text, */
#define SPOKEN     0x8C0E8840u                      /* uint8_t[]: who says that (a sound of VEHICLE_KIT), */
#define ITS_MODES  0x8C0E884Cu                      /* uint8_t[]: and its mode */
enum { WELCOME = 14 };                              /* another of these sounds */
#define SELECT_ACCEPT_REPLAY 0x8C0DC9D4u            /* hints: the third one only if there was a match before */
#define PROFILES_PAGE    0x8C062780u                /* methods of the pages behind some lines */
#define CHART_PAGE       0x8C061F80u
#define SCORES_PAGE      0x8C065020u
#define DIFFICULTY_PAGE  0x8C063200u
#define PREFERENCES_PAGE 0x8C063660u
#define CONTROLLERS_PAGE 0x8C063DC0u
#define AUDIO_PAGE       0x8C064A00u
#define CREDITS_PAGE     0x8C0656C0u
enum { ANY_PROFILE = 0, NAME_FOR_ONE = 1, NAMES_FOR_TWO = 3 };                  /* what the first of them is told: whose name he wants */

static void show_lines(struct main_page *p, int32_t first, int32_t last, int32_t title) {
    p->row = p->first = first;
    p->last = last;
    p->title = title;
}
static void show_main_menu(struct main_page *p, int32_t first) {
    show_lines(p, first, OPTIONS_LINE, MAIN_MENU_TITLE);
    *EDIT(uint32_t, FIRST_PORT) = 0;
}
/* Profiles only make sense if they are kept. */
static int32_t first_of_main_menu(void) { return *VIEW(int8_t, IS_KEPT) ? PROFILES_LINE : ONE_PLAYER; }
static int has_name(int32_t player) { return *VIEW(char, swd_profile_of(player)) != 0; }
static int32_t give_hints(kr_ctx *c, const struct main_page *p) {
    if (p->first > ONE_PLAYER) swd_set_hints(c, 3, CHOOSE_ACCEPT_BACK);
    else swd_set_hints(c, MODE >= 0 ? 3 : 2, SELECT_ACCEPT_REPLAY);
    return 0;
}
static int32_t refuse(kr_ctx *c, const struct main_page *p) {
    swd_menu_sound(c, 1, 8);
    return give_hints(c, p);
}
static int32_t open_over(kr_ctx *c, uint32_t object, uint32_t method, uint32_t argument) {
    uint32_t page = swd_make_with_method(c, method, 0, 0, 0);
    swd_hang_last(c, object, page);
    swd_send(c, page, BEGIN, argument);
    swd_put_page_to_sleep(c, object);
    return 0;
}

static int32_t explain(kr_ctx *c, uint32_t object, int32_t match) {
    struct main_page *p = EDIT(struct main_page, object);
    uint32_t which = (uint32_t)(match - FIRST_FOR_ONE);
    swd_play(c, VIEW(struct kit, MENU_KIT(VEHICLE_KIT))->sounds, *VIEW(uint8_t, SPOKEN + which), 0, 0);
    p->explained = match;
    p->objective[0] = 17;                           /* so that each line is in the middle (text.c) */
    if (match != THE_ONE_FOR_MORE || p->row != MORE_PLAYERS) SPEND(96);
    p->its_lines = swd_break_lines(c, VIEW(struct font, *VIEW(uint32_t, LINE_FONT)), *VIEW(uint32_t, OBJECTIVES + 4u * which),
                                   object + (uint32_t)offsetof(struct main_page, objective) + 1u, 256);
    swd_set_hints(c, 2, ACCEPT_BACK);
    return 0;
}

/* The one with the first controller plays alone, and has to be the one who says so. */
static int32_t one_player(kr_ctx *c, uint32_t object) {
    struct main_page *p = EDIT(struct main_page, object);
    uint32_t *first = EDIT(uint32_t, FIRST_PORT);
    for (*first = 0; !swd_is_connected(*first);) {
        SPEND(12);
        if (++*first > 3) {
            SPEND(36);
            *first = 0;
            break;
        }
    }
    if (!(*VIEW(uint32_t, PLAYERS_HOLD + 4u * *first) & PRESSED(BUTTON_A | BUTTON_START))) return refuse(c, p);
    int has = has_name(0);
    show_lines(p, FIRST_FOR_ONE, LAST_FOR_ONE, ONE_PLAYER);
    return has ? give_hints(c, p) : open_over(c, object, PROFILES_PAGE, NAME_FOR_ONE);
}
static int32_t two_players(kr_ctx *c, uint32_t object) {
    struct main_page *p = EDIT(struct main_page, object);
    if (!swd_is_connected(0) || !swd_is_connected(1)) return refuse(c, p);
    int have = has_name(0) && has_name(1);
    show_lines(p, FIRST_FOR_TWO, LAST_FOR_TWO, TWO_PLAYERS);
    return have ? give_hints(c, p) : open_over(c, object, PROFILES_PAGE, NAMES_FOR_TWO);
}
static int32_t accept(kr_ctx *c, uint32_t object) {
    struct main_page *p = EDIT(struct main_page, object);
    swd_menu_sound(c, 1, 7);
    swd_send(c, swd_parent(c, object), FIGURE_MOVES, DANCER_MOVES);
    switch (p->row) {
    case PROFILES_LINE: return open_over(c, object, PROFILES_PAGE, ANY_PROFILE);
    case ONE_PLAYER:    return one_player(c, object);
    case TWO_PLAYERS:   return two_players(c, object);
    case MORE_PLAYERS:
        if (swd_is_connected(0) + swd_is_connected(1) + swd_is_connected(2) + swd_is_connected(3) > 2) return explain(c, object, THE_ONE_FOR_MORE);
        return refuse(c, p);
    case CHART_LINE:    return open_over(c, object, CHART_PAGE, 0);
    case SCORES_LINE:
        swd_send(c, swd_parent(c, object), FIGURE_MOVES, DANCER_DANCES);
        return open_over(c, object, SCORES_PAGE, 0);
    case OPTIONS_LINE:
        show_lines(p, DIFFICULTY_LINE, CREDITS_LINE, OPTIONS_LINE);
        return give_hints(c, p);
    case DIFFICULTY_LINE:  return open_over(c, object, DIFFICULTY_PAGE, 0);
    case PREFERENCES_LINE: return open_over(c, object, PREFERENCES_PAGE, 0);
    case CONTROLLERS_LINE: return open_over(c, object, CONTROLLERS_PAGE, 0);
    case AUDIO_LINE:       return open_over(c, object, AUDIO_PAGE, 0);
    case CREDITS_LINE:     return open_over(c, object, CREDITS_PAGE, 0);
    }
    if (p->row < FIRST_FOR_ONE || p->row > THE_ONE_FOR_MORE) return give_hints(c, p);
    swd_send(c, swd_parent(c, object), FIGURE_MOVES, DANCER_DANCES);
    return explain(c, object, p->row);
}

/* From one of the lists back to the main menu. What the options have changed is saved then. */
static void go_back(kr_ctx *c, struct main_page *p) {
    int32_t from = p->first;
    swd_menu_sound(c, 1, 1);
    show_main_menu(p, first_of_main_menu());
    p->row = from == FIRST_FOR_ONE ? ONE_PLAYER : from == FIRST_FOR_TWO ? TWO_PLAYERS : OPTIONS_LINE;
    uint32_t *has_changed = EDIT(uint32_t, HAS_TO_BE_KEPT);
    if (*has_changed) {
        if (p->first <= 0) swd_keep_progress(c);
        *has_changed = 0;
    }
}
static int32_t look_at_controllers(kr_ctx *c, uint32_t object) {
    struct main_page *p = EDIT(struct main_page, object);
    uint32_t held = *VIEW(uint32_t, ANYONE_HOLDS);
    if (!(held & ANY_PRESSED)) return 0;
    if (p->explained) {
        if (held & PRESSED(BUTTON_B)) {
            swd_menu_sound(c, 1, 1);
            p->explained = 0;
            return give_hints(c, p);
        }
        if (held & PRESSED(BUTTON_A | BUTTON_START)) {
            swd_menu_sound(c, 1, 7);
            swd_answer_and_close(c, object, *VIEW(uint8_t, ITS_MODES + (uint32_t)(p->explained - FIRST_FOR_ONE)));
        }
        return 0;
    }
    if (held & PRESSED(BUTTON_UP) && p->row > p->first) {
        p->row--;
        swd_menu_sound(c, 1, 0);
    }
    if (held & PRESSED(BUTTON_DOWN) && p->row < p->last) {
        p->row++;
        swd_menu_sound(c, 1, 0);
    }
    if (p->first <= ONE_PLAYER) {
        if (held & PRESSED(BUTTON_X) && MODE >= 0) {
            swd_answer_and_close(c, object, THE_LAST_MATCH);
            return 0;
        }
    } else if (held & PRESSED(BUTTON_B)) {
        go_back(c, p);
        held = *VIEW(uint32_t, ANYONE_HOLDS);
    }
    return held & PRESSED(BUTTON_A | BUTTON_START) ? accept(c, object) : give_hints(c, p);
}

/* The native Online menu (native/swd_online.c) puts a line of its own among these. It has the routine that writes them, and knows
 * the three calls by where the original makes them: the return address, the page in r13, and in r10 which line it is. */
#define WRITES_ITEMS 0x8C0576A0u                    /* swd_write (text.c) */
enum { WRITES_TITLE = 0x981A, WRITES_LINE = 0x988C, WRITES_CHOSEN = 0x9936 };   /* 0x8C060000 and this */
static void write_item(kr_ctx *c, uint32_t object, uint32_t font, int32_t line, uint32_t box, uint32_t from) {
    uint32_t before[2] = {c->r[10], c->r[13]};
    FRAME(4);
    c->r[4] = font;
    c->r[5] = *VIEW(uint32_t, LINES + 4u * (uint32_t)line);
    c->r[6] = box;
    c->r[7] = 2;
    c->r[10] = (uint32_t)line;
    c->r[13] = object;
    CALL_SEEN_FROM(WRITES_ITEMS, 0x8C060000u + from);
    c->r[10] = before[0];
    c->r[13] = before[1];
}
static int has_gap_below(int32_t line) { return line == PROFILES_LINE || line == MORE_PLAYERS || line == SCORES_LINE; }
static void write_lines(kr_ctx *c, uint32_t object) {
    const struct main_page *p = VIEW(struct main_page, object);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), box = IN_FRAME(0);
    write_item(c, object, *VIEW(uint32_t, PAGE_FONT), p->title, TITLE_BOX, WRITES_TITLE);
    struct font *f = EDIT(struct font, font);
    int16_t height = (int16_t)swd_line_height(f), *at = kr_port_edit(box, 8), *y = &at[1];
    at[0] = 64;
    at[1] = 52;
    at[2] = 192;
    at[3] = height;
    swd_set_dark(font);
    if (p->first <= ONE_PLAYER) swd_escape_does(ENDS_THE_GAME);
    for (int32_t i = p->first; i <= p->last; i++) {
        if (i > p->first) SPEND(37);
        swd_can_point_at_pairs((struct spot){.x = 64, .y = *y, .width = 192, .height = height, .down = i - p->row, .button = BUTTON_A});
        if (i != p->row) write_item(c, object, font, i, box, WRITES_LINE);
        *y = (int16_t)(*y + height + (has_gap_below(i) ? 8 : 0));
    }
    swd_set_grey(font, 128);
    *y = (int16_t)(52 + height * (p->row - p->first));
    if (p->first <= ONE_PLAYER)
        for (int32_t i = p->first; i < p->row; i++) *y = (int16_t)(*y + (has_gap_below(i) ? 8 : 0));
    write_item(c, object, font, p->row, box, WRITES_CHOSEN);
}
#define OBJECTIVE_TITLE 0x8C0DC9ECu                 /* a text */
static void write_objective(kr_ctx *c, uint32_t object) {
    const struct main_page *p = VIEW(struct main_page, object);
    uint32_t font = *VIEW(uint32_t, LINE_FONT);
    struct font *f = EDIT(struct font, font);
    struct font_file *file = EDIT(struct font_file, f->file);
    swd_write_title(c, *VIEW(uint32_t, LINES + 4u * (uint32_t)p->explained));
    int32_t y = (116 - (int32_t)p->its_lines * (file->line / 2 - 2)) / 2 + 36, closer = f->flags & IN_PAIRS ? 4 : 2;
    FRAME(4);
    swd_click_does(BUTTON_A);
    swd_set_grey(font, 128);
    swd_draw_text_at(c, font, OBJECTIVE_TITLE, 32, y);
    swd_set_blue(font);
    file->line = (uint8_t)(file->line - closer);
    swd_draw_text_at(c, font, object + (uint32_t)offsetof(struct main_page, objective), 160, y + 20);
    file->line = (uint8_t)(file->line + closer);
}

/* 0x8C069020 */
static int32_t main_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c069020u);
    FRAME(52);
    struct main_page *p = EDIT(struct main_page, object);
    switch (message) {
    case TICK:
        return look_at_controllers(c, object);
    case REACHED:
        if (p->is.what != CLOSES) return 0;
        swd_delete_part(c, object);
        return IS_OVER;
    case IS_DRAWN:
        if (!swd_page_shows(c, object)) return 0;
        if (p->explained) write_objective(c, object);
        else write_lines(c, object);
        return 0;
    case TIME_IS_UP:
        swd_play(c, VIEW(struct kit, MENU_KIT(VEHICLE_KIT))->sounds, WELCOME, 0, 0);
        swd_wake_page(c, object);
        return give_hints(c, p);
    case CHANGES:                                   /* The page over this one is gone. */
        swd_wake_page(c, object);
        if ((p->first == FIRST_FOR_ONE && !has_name(0)) || (p->first == FIRST_FOR_TWO && (!has_name(0) || !has_name(1)))) show_main_menu(p, 0);
        return give_hints(c, p);
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:
        *EDIT(uint32_t, HAS_TO_BE_KEPT) = 0;
        show_main_menu(p, first_of_main_menu());
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c069020) { c->r[0] = (uint32_t)main_page(c, c->r[4], c->r[5]); }
