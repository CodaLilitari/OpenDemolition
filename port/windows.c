/* OpenDemolition's port: windows with a text, over the menus: with nothing more, with answers, or with a list.
 *
 * They run on their own until there is an answer: the menus stand still behind them. The buttons are those of all players
 * together.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "menus.h"
#include "pointer.h"
#include "screen.h"
#include "sound.h"
#include "text.h"
#include "windows.h"

enum { IN_THE_MIDDLE = 2 };                         /* how a text stands in its lines */

/* 0x8C05F660: how large it has to be for a text */
static void take_size(kr_ctx *c, struct panel *window, uint32_t text, const struct font *f) {
    ENTER(0x8c05f660u);
    FRAME(36);
    int32_t widest = 0, lines = 1;
    for (uint32_t end; (end = swd_find_byte(c, text, '\n')) != 0; text = end + 1u) {
        int32_t width = (int32_t)swd_line_width(c, f, text);
        if (width > widest) widest = width;
        lines++;
        SPEND(18);
    }
    int32_t width = (int32_t)swd_line_width(c, f, text);
    if (width > widest) widest = width;
    window->width = (int16_t)(widest + 16);
    window->height = (int16_t)(lines * swd_line_height(f) + 16);
}
PORT(8c05f660) { take_size(c, EDIT(struct panel, c->r[4]), c->r[5], VIEW(struct font, c->r[6])); }

/* 0x8C05F720 */
static void draw_window(kr_ctx *c, const struct panel *window, uint32_t text, uint32_t font) {
    ENTER(0x8c05f720u);
    FRAME(36);
    struct panel *p = EDIT(struct panel, IN_FRAME(0));
    *p = *window;
    swd_escape_does(DOES_NOTHING);                  /* B would take the answer that is lit. */
    ENTER(0x8c0588c0u);                             /* does nothing (nothing.c) */
    swd_fill_panel(c, p, 0);
    swd_frame_panel(c, p, 0xFFFFFF);
    p->x++;
    p->y++;
    p->width = (int16_t)(p->width - 2);
    p->height = (int16_t)(p->height - 2);
    swd_frame_panel(c, p, 0xFFFFFF);
    p->y = (int16_t)(p->y + 7);
    for (uint32_t end; (end = swd_find_byte(c, text, '\n')) != 0; text = end + 1u) {
        *EDIT(uint8_t, end) = 0;
        swd_draw_text_in_box(c, font, text, &p->x, IN_THE_MIDDLE);
        p->y = (int16_t)(p->y + swd_line_height(VIEW(struct font, font)));
        *EDIT(uint8_t, end) = '\n';
        SPEND(37);
    }
    swd_draw_text_in_box(c, font, text, &p->x, IN_THE_MIDDLE);
}
PORT(8c05f720) { draw_window(c, VIEW(struct panel, c->r[4]), c->r[5], c->r[6]); }

/* ---- what both kinds do ----------------------------------------------------------------------------------------------------------- */

void swd_draw_behind(kr_ctx *c) {
    swd_open_picture(c);
    uint32_t behind = *VIEW(uint32_t, DRAWS_BEHIND);
    if (behind) CALL(behind);
}
static uint32_t menu_font(kr_ctx *c) {
    uint32_t resources = *VIEW(uint32_t, RESOURCES);
    return swd_make_font(c, resources + *VIEW(uint32_t, resources + FONT_OF_WINDOWS), 1);
}
static void set_brightness(uint32_t font, uint8_t much) {
    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = f->set_blue = much;
}
/* A text of its own, broken into lines */
static uint32_t break_text(kr_ctx *c, uint32_t text, uint32_t font, uint32_t how, int32_t width) {
    uint32_t broken = swd_allocate(c, 2u * swd_text_length(c, text));
    int32_t least = (int32_t)how >> 22;
    swd_break_lines(c, VIEW(struct font, font), text, broken, width >= least ? width : least);
    return broken;
}
/* From its middle to its corner. The answers or the list are further down than the text, so its own place moves on. */
static void place_window(struct panel *window, int32_t x, int32_t y) {
    window->x = (int16_t)(x - window->width / 2);
    window->y = (int16_t)(y - window->height / 2);
}
static int is_quiet(void) {                         /* for so long that the screen gets darker */
    int32_t *quiet = EDIT(int32_t, QUIET_FOR);
    return (*quiet)++ >= QUIET_TOO_LONG;
}
static void after_answer(kr_ctx *c) {               /* nobody else shall take the button for his own */
    swd_next_frame(c);
    swd_go_on_with_sounds(c, 1);
    uint32_t *hold = kr_port_edit(PLAYERS_HOLD, 8);
    hold[0] = hold[1] = 0;
}
static void close_window(kr_ctx *c, uint32_t broken, uint32_t given_font, uint32_t font) {
    if (broken) swd_free(c, broken);
    if (!given_font) swd_free_font_only(c, font);
}

/* ---- answers ---------------------------------------------------------------------------------------------------------------------- */

static uint32_t next_text(kr_ctx *c, uint32_t text) { return text + swd_text_length(c, text) + 1u; }

/* 0x8C05F8A0: the answers are texts, one behind the other. */
static int32_t ask(kr_ctx *c, uint32_t text, uint32_t given_font, int32_t x, int32_t y, uint32_t answers, int32_t count, uint32_t how) {
    ENTER(0x8c05f8a0u);
    FRAME(128);
    struct panel *window = EDIT(struct panel, IN_FRAME(0)), *all = window + 1;
    uint32_t font = given_font ? given_font : menu_font(c), broken = 0;
    const struct font *f = VIEW(struct font, font);
    int32_t chosen = count - 1, width = 0;
    uint32_t answer = answers;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(16);
        width += (int32_t)swd_line_width(c, f, answer) + 16;
        answer = next_text(c, answer);
    }
    if (how & BREAKS_LINES) text = broken = break_text(c, text, font, how, width);
    take_size(c, window, text, f);
    if (width > window->width) window->width = (int16_t)width;
    if (count) window->height = (int16_t)(window->height + 8 + swd_line_height(f));
    place_window(window, x, y);
    if (!(how & KEEPS_NOTHING)) ENTER(0x8c058880u); /* These do nothing, */
    *all = *window;
    window->y = (int16_t)(window->y + window->height - VIEW(struct font_file, f->file)->height - 8);

    width = 0;
    answer = answers;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(15);
        width += (int32_t)swd_width_ahead(c, f, answer);
        answer = next_text(c, answer);
    }
    int32_t gap = swd_quotient(c, window->width - width, count + 1);
    if (count) {
        uint32_t ticks = how & 64 ? (how >> 10 & 63u) * 60u : 0;
        int32_t left = window->x + gap;
        for (;;) {
            swd_draw_behind(c);
            set_brightness(font, 128);
            draw_window(c, all, text, font);
            if (count == 1) {                       /* "Press A to continue" */
                swd_click_does(BUTTON_A);
                swd_escape_does(BUTTON_A);
            }
            answer = answers;
            int32_t at = left;
            for (int32_t i = 0; i < count; i++) {
                if (i) SPEND(62);
                set_brightness(font, i == chosen ? 128 : 64);
                swd_draw_text_in_window(c, font, answer, at, window->y);
                int32_t width_of_it = (int32_t)swd_width_ahead(c, f, answer);
                swd_can_point_at((struct spot){.x = at - gap / 2, .y = window->y - 8, .width = width_of_it + gap, .height = swd_line_height(f) + 16,
                                               .right = i - chosen, .button = BUTTON_A});
                at += width_of_it + gap;
                answer = next_text(c, answer);
            }
            if (*VIEW(int32_t, QUIET_FOR) >= QUIET_TOO_LONG) swd_spare_the_screen(c);
            *EDIT(int32_t, QUIET_FOR) = 0;
            swd_close_picture(c);

            uint32_t pressed;
            while (!(pressed = swd_look_at_controllers(c)) && !is_quiet()) {
                swd_next_frame(c);
                swd_go_on_with_sounds(c, 1);
                swd_go_on_with_music(c);
                swd_go_on_speaking(c);
                CALL(0x8C0299D4u);                  /* the disc library has something to do as well */
                if (!ticks) {
                    SPEND(31);
                } else if (--ticks) {
                    SPEND(33);
                } else {
                    chosen = -2;
                    break;
                }
            }
            if (pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_START | BUTTON_LEFT | BUTTON_RIGHT)) swd_menu_sound(c, 1, 0);
            if (chosen && pressed & PRESSED(BUTTON_LEFT)) chosen--;
            if (chosen < count - 1 && pressed & PRESSED(BUTTON_RIGHT)) chosen++;
            if (pressed) *EDIT(int32_t, QUIET_FOR) = 0;
            CALL(0x8C0299D4u);
            if (chosen < 0 || pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_START)) break;
            SPEND(179);
        }
        after_answer(c);
    } else {
        swd_draw_behind(c);
        draw_window(c, all, text, font);
        swd_close_picture(c);
        swd_go_on_with_music(c);
        swd_go_on_speaking(c);
    }
    close_window(c, broken, given_font, font);
    if (!(how & KEEPS_NOTHING)) {
        ENTER(0x8c0588a0u);
        swd_free(c, 0);
        ENTER(0x8c04dc40u);                         /* and this one neither. */
    }
    return chosen;
}
PORT(8c05f8a0) {
    const uint32_t *more = kr_port_view(c->r[15], 12);
    c->r[0] = (uint32_t)ask(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], more[0], (int32_t)more[1], more[2]);
}

/* 0x8C05FDE0 */
int32_t swd_question_at(kr_ctx *c, uint32_t text, uint32_t font, int32_t x, int32_t y, uint32_t how) {
    ENTER(0x8c05fde0u);
    static const struct { uint32_t texts; int32_t count; } answers[8] = {
        [PRESS_A] = {0x8C0DB59Cu, 1}, [OK_OR_CANCEL] = {0x8C0DB5BCu, 2}, [YES_OR_NO] = {0x8C0DB5C8u, 2},
        [YES_NO_OR_CANCEL] = {0x8C0DB5D0u, 3},
    };
    FRAME(16);
    int32_t answer = 0;
    ON_STACK(12) answer = ask(c, text, font, x, y, answers[how & 7u].texts, answers[how & 7u].count, how);
    return answer;
}
PORT(8c05fde0) {
    c->r[0] = (uint32_t)swd_question_at(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C05FEC0 */
int32_t swd_question(kr_ctx *c, uint32_t text, uint32_t how) {
    ENTER(0x8c05fec0u);
    FRAME(8);
    return swd_question_at(c, text, 0, 320, 240, how);
}
PORT(8c05fec0) { c->r[0] = (uint32_t)swd_question(c, c->r[4], c->r[5]); }

/* ---- a list ----------------------------------------------------------------------------------------------------------------------- */

#define LEFT_OUT 0x8C0E8C60u                        /* uint32_t: which layers of an arena are not drawn (scene.c) */

/* 0x8C05FEE0 */
int32_t swd_choose(kr_ctx *c, uint32_t text, uint32_t given_font, int32_t x, int32_t y, uint32_t list, int32_t count, uint32_t how) {
    ENTER(0x8c05fee0u);
    FRAME(124);
    struct panel *window = EDIT(struct panel, IN_FRAME(0)), *all = window + 1, *line = window + 2;
    uint32_t font = given_font ? given_font : menu_font(c), broken = 0;
    const struct font *f = VIEW(struct font, font);
    int32_t chosen = 0, width = 0;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(12);
        int32_t its_width = (int32_t)swd_line_width(c, f, *VIEW(uint32_t, list + 4u * (uint32_t)i)) + 16;
        if (its_width > width) width = its_width;
    }
    if (how & BREAKS_LINES) text = broken = break_text(c, text, font, how, width);
    take_size(c, window, text, f);
    if (width > window->width) window->width = (int16_t)width;
    if (count) window->height = (int16_t)(window->height + 32 + swd_line_height(f) * count);
    place_window(window, x, y);
    *all = *window;
    window->y = (int16_t)(window->y + VIEW(struct font_file, f->file)->height + 32);
    if (count) {
        for (;;) {
            *line = *window;
            swd_draw_behind(c);
            set_brightness(font, 128);
            draw_window(c, all, text, font);
            for (int32_t i = 0; i < count; i++) {
                if (i) SPEND(86);
                uint32_t entry = *VIEW(uint32_t, list + 4u * (uint32_t)i);
                if (entry) {
                    swd_can_point_at((struct spot){.x = line->x, .y = line->y, .width = line->width, .height = swd_line_height(f), .down = i - chosen,
                                                   .button = BUTTON_A});
                    set_brightness(font, i == chosen ? 128 : 64);
                    swd_draw_text_in_box(c, font, entry, &line->x, IN_THE_MIDDLE);
                } else {
                    *EDIT(uint32_t, LEFT_OUT) = 0;
                }
                line->y = (int16_t)(line->y + swd_line_height(f));
            }
            if (is_quiet()) swd_spare_the_screen(c);
            *EDIT(int32_t, QUIET_FOR) = 0;
            *EDIT(uint32_t, WIPE) = 1;
            swd_close_picture(c);

            uint32_t pressed;
            while (!((pressed = swd_look_at_controllers(c)) & PRESSED(BUTTON_A | BUTTON_START | BUTTON_UP | BUTTON_DOWN)) && !is_quiet()) {
                swd_next_frame(c);
                swd_go_on_with_sounds(c, 1);
                CALL(0x8C0299D4u);
                if (*VIEW(uint32_t, UNITS_CHANGED)) {
                    chosen = -2;
                    break;
                }
                SPEND(27);
            }
            if (pressed) {
                *EDIT(int32_t, QUIET_FOR) = 0;
                if (pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_START | BUTTON_UP | BUTTON_DOWN)) swd_menu_sound(c, 1, 0);
            }
            if (pressed & PRESSED(BUTTON_UP)) {
                for (chosen--;; chosen--) {
                    if (chosen < 0) chosen = count - 1;
                    if (*VIEW(uint32_t, list + 4u * (uint32_t)chosen)) break;
                    SPEND(14);
                }
            }
            if (pressed & PRESSED(BUTTON_DOWN)) {
                for (chosen++;; chosen++) {
                    if (chosen >= count) chosen = 0;
                    if (*VIEW(uint32_t, list + 4u * (uint32_t)chosen)) break;
                    SPEND(14);
                }
            }
            CALL(0x8C0299D4u);
            if (chosen < 0 || pressed & PRESSED(BUTTON_A | BUTTON_B | BUTTON_START)) break;
            SPEND(232);
        }
        after_answer(c);
    } else {
        swd_draw_behind(c);
        draw_window(c, all, text, font);
        swd_close_picture(c);
    }
    close_window(c, broken, given_font, font);
    return chosen;
}
PORT(8c05fee0) {
    const uint32_t *more = kr_port_view(c->r[15], 12);
    c->r[0] = (uint32_t)swd_choose(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], more[0], (int32_t)more[1], more[2]);
}
