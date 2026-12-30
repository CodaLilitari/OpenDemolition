/* OpenDemolition's port: what stands on the screen while a match does not go on. That is the pause with its menu, or how the match
 * ended, and in High Stakes also what is bet next.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "controllers.h"
#include "disc.h"
#include "frame.h"
#include "match.h"
#include "pointer.h"
#include "saves.h"
#include "screen.h"
#include "sound.h"
#include "text.h"
#include "wide.h"

/* PAUSED has the page: the pause itself, then whether one really wants to quit, then PAGE_RESULTS, the next bets, and with this one
 * the match is left. Each of them says what comes after it. */
enum { PAGE_PAUSE = 0, PAGE_SURE = 0x100, PAGE_BETS = 0x300, SPLIT_CHANGED = 0x40 };

#define LINE        0x8C0EC96Cu                     /* int8_t: which line of the menu is chosen: */
enum { LINE_SONG, LINE_SPLIT, LINE_END };
#define LINES       0x8C0EC96Du                     /* uint8_t: a bit for each that there is. With bets: for each who has done his. */
#define CHOICES     0x8C0EC96Eu                     /* int8_t[3]: what is chosen in each: a song, one of two ways to split the */
enum { TO_QUIT, TO_RESUME };                        /* screen, and one of these */
#define COUNTS      0x8C0E5558u                     /* int8_t[3]: from how many */
#define LAST_BLANK  0x8C0EC968u                     /* uint32_t: BLANKS when this was called last */
#define IS_PAUSED   0x8C1E9464u                     /* uint32_t: nobody looks at it */

#define SONGS       0x8C0EBBE8u                     /* uint8_t: how many there are */
#define SONG        0x8C0EBBE9u                     /* uint8_t */
#define SONG_NAMES  0x8C0E5508u                     /* texts */

#define VEHICLE_LETTERS 0x8C0E7B58u                 /* texts: two for each vehicle, as in the names of files */
#define REPLACE_UNIT       0x8C0DB248u
#define REPLACE_CONTROLLER 0x8C0DB370u
#define VOICE_FILES 0x8C0DB3BCu                     /* a format: of the folder, the vehicle, how it ended, and one of four */
#define VICTORY     0x8C0DB3D0u
#define DEFEAT      0x8C0DB3D8u
#define VICTORY_VT  0x8C0DB3E0u
#define DEFEAT_DF   0x8C0DB3E4u
#define ARE_YOU_SURE 0x8C0DB3E8u
#define TITLE       0x8C0DB414u
#define NEXT_LINE   0x8C0DB41Cu
#define TITLE_OF    0x8C0DB420u                     /* a format with the player's number */
#define NUMBER      0x8C0DB430u
#define TRACK       0x8C0DB434u
#define LESS        0x8C0DB43Cu
#define MORE        0x8C0DB440u
#define SPLIT       0x8C0DB444u
#define VERTICAL    0x8C0DB44Cu
#define HORIZONTAL  0x8C0DB458u
#define RULE        0x8C0DB464u
#define QUIT        0x8C0DB46Cu
#define RESUME      0x8C0DB474u
#define YES         0x8C0E5534u
#define NO          0x8C0E5538u

enum { LEFT, RIGHT, MIDDLE, HALF_WAY_DOWN = 8 };    /* how text stands in a box */

static void bright(uint32_t font, int is) {
    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = f->set_blue = is ? 128 : 64;
}

/* 0x8C0517E0: the whole screen, behind what is written */
static void darken(kr_ctx *c) {
    ENTER(0x8c0517e0u);
    FRAME(52);
    float more = (float)swd_margin();
    swd_fill_late(c, &(struct picture){.x = 0.0f - more, .width = 640 + 2 * more, .height = 480, .depth = 5120.0f - *VIEW(float, NEXT_ON_TOP),
                                       .colour = 0xC0000000u});
}
PORT(8c0517e0) { darken(c); }

/* ---- somebody has pulled something out ------------------------------------------------------------------------------------------- */

static int is_unit_gone(void) { return *VIEW(int32_t, SAVE_UNIT) >= 0 && *VIEW(uint32_t, UNIT_GONE); }

/* `player` is whose controller is gone if it was not the memory unit. */
static void ask_for_it(kr_ctx *c, uint32_t font, uint32_t player, uint32_t held, int32_t top, uint32_t text) {
    if (is_unit_gone()) {
        uint32_t unit = *VIEW(uint32_t, SAVE_UNIT), port = 'A' + unit / 2, socket = 1 + unit % 2;
        swd_print(c, text, REPLACE_UNIT, 5, (const uint32_t[]){port, socket, port, port, socket});
        swd_draw_text_at(c, font, text, 320, top - 64);
        if (held & PRESSED(BUTTON_START)) *EDIT(uint32_t, UNIT_GONE) = 0;
    } else {
        uint32_t port = player ? player : *VIEW(uint32_t, FIRST_PORT);
        swd_print(c, text, REPLACE_CONTROLLER, 2, (const uint32_t[]){'1' + port, 'A' + port});
        swd_draw_text_at(c, font, text, 320, top);
    }
}

/* ---- the pause itself --------------------------------------------------------------------------------------------------------------- */

static void begin_menu(kr_ctx *c, uint32_t state, int16_t *box) {
    int8_t *choices = kr_port_edit(CHOICES, 3), *counts = kr_port_edit(COUNTS, 3);
    int32_t views = *VIEW(int32_t, VIEW_COUNT);
    int can_split = views == 1 || views == 2;
    *EDIT(int8_t, LINE) = LINE_END;
    *EDIT(uint8_t, LINES) = 1u << LINE_SONG | 1u << LINE_END | (can_split ? 1u << LINE_SPLIT : 0u);
    counts[LINE_SONG] = *VIEW(int8_t, SONGS);
    counts[LINE_SPLIT] = 2;
    choices[LINE_SPLIT] = (int8_t)(views - 1);
    choices[LINE_END] = TO_RESUME;
    box[3] = can_split ? 168 : 152;
    if (state & HAS_PAUSED) {
        CALL(0x8C0C0F00u);                          /* holds the music, */
        CALL(0x8C05BB40u);                          /* and the sounds */
        *EDIT(uint32_t, IS_PAUSED) = 1;
    }
}

static void choose_line(uint32_t held) {
    int8_t *line = EDIT(int8_t, LINE);
    uint32_t lines = *VIEW(uint8_t, LINES);
    if (held & PRESSED(BUTTON_UP)) {
        while (*line && !(lines >> --*line & 1u)) {}
    }
    if (held & PRESSED(BUTTON_DOWN)) {
        while (*line < LINE_END && !(lines >> ++*line & 1u)) {}
    }
}

/* Left and right: the line's choice, round and round. Returns what PAUSED is to be. */
static uint32_t choose(kr_ctx *c, uint32_t held, uint32_t state) {
    int8_t line = *VIEW(int8_t, LINE), *choice = EDIT(int8_t, CHOICES + (uint32_t)line), count = *VIEW(int8_t, COUNTS + (uint32_t)line);
    if (held & PRESSED(BUTTON_LEFT)) *choice = (int8_t)(*choice ? *choice - 1 : count ? count - 1 : 0);
    else *choice = (int8_t)(*choice >= count - 1 ? 0 : *choice + 1);
    if (line == LINE_SONG) {
        swd_play_song(c, (uint32_t)*choice, *VIEW(int8_t, SONG_AFTER));
    } else if (line == LINE_SPLIT) {
        uint32_t views = (uint32_t)(*choice + 1);
        *EDIT(uint32_t, VIEW_COUNT) = views;
        swd_set_views(c, views);
        swd_let_stay(c, swd_blanks_in_match(views == 1));
        swd_set_view(c, *VIEW(uint32_t, VIEWS));
        swd_set_view(c, *VIEW(uint32_t, VIEWS + 4u));
        state |= SPLIT_CHANGED;
    }
    return state;
}

/* Two boxes next to each other: for what a line is called, and for its choice */
struct columns { int16_t name[4], choice[4]; };

/* A line of the menu for the mouse, or a part of it: its name only chooses it, and to the left and right of its choice are the arrows. Only
 * the player who has paused can do that. */
static void point_at(const int16_t *box, int32_t line, int32_t right, uint32_t button, uint32_t player) {
    swd_can_point_at((struct spot){.x = box[0], .y = box[1], .width = box[2], .height = box[3], .right = right,
                                   .down = line - *VIEW(int8_t, LINE), .button = button, .player = player + 1u});
}
static void point_at_choice(const struct columns *at, int32_t line, uint32_t player) {
    int16_t half = (int16_t)(at->choice[2] / 2);
    point_at(at->name, line, 0, 0, player);
    point_at((int16_t[]){at->choice[0], at->choice[1], half, at->choice[3]}, line, 0, BUTTON_LEFT, player);
    point_at((int16_t[]){(int16_t)(at->choice[0] + half), at->choice[1], half, at->choice[3]}, line, 0, BUTTON_RIGHT, player);
}

static void write_choice(kr_ctx *c, uint32_t font, struct columns *at, uint32_t name, uint32_t choice, int is_chosen) {
    bright(font, is_chosen);
    swd_write(c, font, name, at->name, LEFT);
    swd_write(c, font, choice, at->choice, MIDDLE);
    bright(font, 1);
    swd_write(c, font, LESS, at->choice, LEFT);
    swd_write(c, font, MORE, at->choice, RIGHT);
}

static uint32_t show_menu(kr_ctx *c, uint32_t font, uint32_t player, uint32_t held, uint32_t state, const int16_t *box, struct columns *at,
                          uint32_t text) {
    int8_t *choices = kr_port_edit(CHOICES, 3);
    if (MODE > A_DEMO) {
        swd_print(c, text, TITLE_OF, 1, (const uint32_t[]){'1' + player});
        swd_write(c, font, text, box, MIDDLE);
    } else {
        swd_write(c, font, TITLE, box, MIDDLE);
    }
    swd_draw_text_at(c, font, NEXT_LINE, box[0], box[1]);
    choices[LINE_SONG] = *VIEW(int8_t, SONG);
    EDIT(struct font, font)->flags = 0;
    int32_t line = *VIEW(int8_t, LINE);
    swd_print(c, text, NUMBER, 1, (const uint32_t[]){(uint32_t)(choices[LINE_SONG] + 1)});
    swd_escape_does(BUTTON_START);
    point_at_choice(at, LINE_SONG, player);
    write_choice(c, font, at, TRACK, choices[LINE_SONG] >= 0 ? *VIEW(uint32_t, SONG_NAMES + 4u * (uint32_t)choices[LINE_SONG]) : text,
                 line == LINE_SONG);
    if (*VIEW(uint8_t, LINES) & 1u << LINE_SPLIT) {
        at->name[1] = at->choice[1] = (int16_t)(at->choice[1] + 32);
        point_at_choice(at, LINE_SPLIT, player);
        write_choice(c, font, at, SPLIT, choices[LINE_SPLIT] ? VERTICAL : HORIZONTAL, line == LINE_SPLIT);
    }
    at->name[1] = at->choice[1] = (int16_t)(at->choice[1] + 64);
    swd_draw_text_at(c, font, RULE, at->name[0], at->name[1]);
    point_at(at->name, LINE_END, TO_QUIT - choices[LINE_END], BUTTON_A, player);
    point_at(at->choice, LINE_END, TO_RESUME - choices[LINE_END], BUTTON_A, player);
    bright(font, line == LINE_END && choices[LINE_END] == TO_QUIT);
    swd_write(c, font, QUIT, at->name, LEFT);
    bright(font, line == LINE_END && choices[LINE_END] == TO_RESUME);
    swd_write(c, font, RESUME, at->choice, RIGHT);

    choose_line(held);
    if (held & (PRESSED(BUTTON_LEFT) | PRESSED(BUTTON_RIGHT))) return choose(c, held, state);
    if (held & PRESSED(BUTTON_START)) return state & ~(uint32_t)IS_SHOWN;
    if (!(held & PRESSED(BUTTON_A)) || *VIEW(int8_t, LINE) != LINE_END) return state;
    if (choices[LINE_END] == TO_RESUME) return state & ~(uint32_t)IS_SHOWN;
    *EDIT(int8_t, LINE) = 1;                        /* "No" */
    return state | PAGE_SURE;
}

static uint32_t ask_if_sure(kr_ctx *c, uint32_t font, uint32_t player, uint32_t held, uint32_t state, const int16_t *box, struct columns *at) {
    at->name[2] = at->choice[2] = 192;
    at->choice[0] = (int16_t)(at->name[0] + 192);
    swd_draw_text_at(c, font, ARE_YOU_SURE, box[0], box[1]);
    EDIT(struct font, font)->flags = 0;
    int8_t *line = EDIT(int8_t, LINE);
    swd_escape_does(BUTTON_START);
    point_at(at->name, *line, 0 - *line, BUTTON_A, player);                     /* Here LINE is 0 for yes and 1 for no, side by side. */
    point_at(at->choice, *line, 1 - *line, BUTTON_A, player);
    bright(font, !*line);
    swd_write(c, font, YES, at->name, MIDDLE | HALF_WAY_DOWN);
    bright(font, *line);
    swd_write(c, font, NO, at->choice, MIDDLE | HALF_WAY_DOWN);
    if (held & PRESSED(BUTTON_LEFT)) *line = 0;
    if (held & PRESSED(BUTTON_RIGHT)) *line = 1;
    if (held & PRESSED(BUTTON_START)) {
        *line = LINE_END;
        state &= 255u;
    }
    if (!(held & PRESSED(BUTTON_A))) {
        SPEND(111);
        return state;
    }
    if (*line) {
        *line = LINE_END;
        return state & 255u;
    }
    *EDIT(int8_t, COMES_NEXT) = THE_TITLE_TOO;
    return state + (PAGE_LEAVES - PAGE_SURE);
}

/* ---- how it ended --------------------------------------------------------------------------------------------------------------------- */

static void write_page(kr_ctx *c, uint32_t font) {
    enum { FLAG_4 = 4 };
    EDIT(struct font, font)->flags = FLAG_4;
    swd_draw_text_at(c, font, PAGE_TEXT, 32, 0);
    EDIT(struct font, font)->flags = 0;
}

/* For the mouse: "Press A to restart, Y to quit", with something to click on before the comma and behind it, or else "Press A to continue" */
static void point_at_last_line(const struct font *f) {
    int32_t behind, half = swd_last_line_width(f, PAGE_TEXT, &behind) / 2;
    swd_escape_does(behind ? BUTTON_Y : BUTTON_A);
    if (!behind) {
        swd_click_does(BUTTON_A);
        return;
    }
    struct spot at = {.x = 320 - half - 8, .y = 408, .width = 2 * half - behind + 8, .height = 48, .button = BUTTON_A};
    swd_can_point_at(at);
    at.x += at.width;
    at.width = behind + 8;
    at.button = BUTTON_Y;
    swd_can_point_at(at);
}

/* The page is typed line by line. Then one of the vehicle's drivers says something, and only after that a button counts. */
static uint32_t show_results(kr_ctx *c, uint32_t font, uint32_t held, uint32_t state, int32_t time, uint32_t text) {
    enum { IS_TYPED, IS_SPOKEN, IS_THERE };
    int8_t *step = EDIT(int8_t, CHOICES), *lines = EDIT(int8_t, COUNTS), *next_in = EDIT(int8_t, COUNTS + 1u);
    uint32_t end = 0;                               /* of what is typed so far */
    if (*step == IS_TYPED) {
        *next_in = (int8_t)(*next_in - time);
        if (*next_in <= 0) {
            *next_in = (int8_t)(*next_in + 15);
            ++*lines;
            swd_play(c, *VIEW(uint32_t, SOUNDS), 22, 0, 0);
        }
        end = PAGE_TEXT;
        for (int32_t left = *lines; left; left--) {
            if (left != *lines) SPEND(11);
            end = swd_find_byte(c, end + 1u, '\n');
            if (!end) break;
        }
        if (end) {
            *EDIT(uint8_t, end) = 0;
        } else {
            swd_play(c, *VIEW(uint32_t, SOUNDS), 24, 0, 0);
            uint32_t one_of_four = '1' + ((uint32_t)swd_random(c) & 3u), who = *VIEW(uint8_t, HAS_WON);
            int won = (who & 128u) != 0;
            uint32_t vehicle = (uint32_t)*VIEW(int8_t, VEHICLE_OF + (who & 3u)), file = text + 0x400u;
            swd_print(c, file, VOICE_FILES, 5, (const uint32_t[]){won ? VICTORY : DEFEAT, one_of_four, *VIEW(uint32_t, VEHICLE_LETTERS + 4u * vehicle),
                                                                  won ? VICTORY_VT : DEFEAT_DF, one_of_four});
            swd_speak(c, file);
            *step = IS_SPOKEN;
        }
    } else if (*step == IS_SPOKEN && swd_has_spoken(c)) {
        swd_play(c, *VIEW(uint32_t, SOUNDS), *VIEW(uint8_t, HAS_WON) ? 64 : 63, 0, 0);
        *step = IS_THERE;
    }
    write_page(c, font);
    if (end) *EDIT(uint8_t, end) = '\n';
    point_at_last_line(VIEW(struct font, font));
    if (*step == IS_TYPED) return state;

    uint32_t goes_on = held & (PRESSED(BUTTON_A) | PRESSED(BUTTON_START)), quits = held & PRESSED(BUTTON_Y);
    if (*VIEW(int8_t, COMES_NEXT) != SAME_MATCH_AGAIN) {                        /* There is only one way. */
        quits = goes_on;
        goes_on = 0;
    }
    if (!goes_on && !quits) return state;
    if (quits) {
        *EDIT(int8_t, COMES_NEXT) = THE_MENUS;
    } else if (MODE == HIGH_STAKES || MODE == HIGH_STAKES_OF_TWO) {
        *next_in = *lines = 0;
        memset(kr_port_edit(CHOICES, 2), 0, 2);
        int two = MODE == HIGH_STAKES_OF_TWO;
        swd_set_odds(c, (uint32_t)*VIEW(int8_t, VEHICLE_OF), (uint32_t)*VIEW(int8_t, VEHICLE_OF + 1u), two);
        *EDIT(uint8_t, LINES) = two ? 0 : 2;        /* The computer does not choose. */
        swd_silence(c);
        swd_write_bets(c, PAGE_TEXT, *VIEW(uint8_t, LINES));
        return (state + (PAGE_BETS - PAGE_RESULTS)) | HAS_PAUSED;
    }
    return state + (PAGE_LEAVES - PAGE_RESULTS);
}

/* Left and right a hundred less or more, over and over if it is held. A or Start: that is it. */
static uint32_t show_bets(kr_ctx *c, uint32_t font, uint32_t state, int32_t time) {
    write_page(c, font);
    swd_can_bet(MODE > A_DEMO);
    swd_escape_does(DOES_NOTHING);
    swd_can_point_at((struct spot){.x = 120, .y = 400, .width = 400, .height = 60, .button = BUTTON_A});        /* "Press A to continue" */
    uint8_t *done = EDIT(uint8_t, LINES);
    for (uint32_t i = 0; i <= (MODE > A_DEMO); i++) {
        if (i) SPEND(189);
        uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * i);
        int8_t *again_in = EDIT(int8_t, COUNTS + i);
        if (!held) {
            *EDIT(int8_t, CHOICES + i) = 0;
            *again_in = 0;
        } else {
            int again = 0;
            if (*again_in) {
                *again_in = (int8_t)(*again_in - time);
                again = *again_in <= 0;
            }
            if (again) {
                *again_in = (int8_t)(*again_in + 6);
                held |= PRESSED(held & (BUTTON_LEFT | BUTTON_RIGHT));
            } else if (held >> 16) {
                *again_in = 30;
            }
        }
        int more = (held & PRESSED(BUTTON_RIGHT)) != 0, less = (held & PRESSED(BUTTON_LEFT)) != 0;
        if (more != less) {
            int32_t *bet = EDIT(int32_t, BETS + 4u * i), money = *VIEW(int32_t, MONEY + 4u * i), least = money > 100 ? 100 : money;
            int32_t next = 100 * (less ? (*bet - 1) / 100 : *bet / 100 + 1);
            *bet = next < least ? least : next > money ? money : next;
            *done &= (uint8_t)~(1u << i);
            swd_write_bets(c, PAGE_TEXT, *done);
        }
        if (held & (PRESSED(BUTTON_A) | PRESSED(BUTTON_START))) {
            *done |= (uint8_t)(1u << i);
            swd_write_bets(c, PAGE_TEXT, *done);
        }
    }
    return (*done & 3u) == 3u ? state + (PAGE_LEAVES - PAGE_BETS) : state;
}

/* ---- all of them ------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C052A00: once a frame, with what PAUSED is. Returns what it is to be: 0 if the match goes on, below 0 if it is left. */
uint32_t swd_show_pause(kr_ctx *c, uint32_t font, uint32_t state) {
    ENTER(0x8c052a00u);
    FRAME(1192);
    uint32_t text = IN_FRAME(16);                 /* room for 1,024 bytes, and for the name of a file behind them */
    int32_t player = (int32_t)(state & PAUSED_BY) - 1;
    uint32_t held = player >= 0 ? *VIEW(uint32_t, PLAYERS_HOLD + 4u * (uint32_t)player) : *VIEW(uint32_t, ANYONE_HOLDS);
    int only_show = (state & ONLY_SHOW) != 0;       /* Nobody can press anything then. */
    state &= ~(uint32_t)ONLY_SHOW;
    if (only_show) {
        if (state & PAGE_LEAVES) return state;
        held = 0;
    }

    int16_t *box = kr_port_edit(0x8C0E5548u, 8);
    int32_t time = 0;
    if (state & IS_SHOWN) {
        time = (int32_t)(*VIEW(uint32_t, BLANKS) - *VIEW(uint32_t, LAST_BLANK));
    } else {
        *EDIT(int32_t, QUIET_FOR) = 0;
        if (state & PAGE_RESULTS) {
            memset(kr_port_edit(COUNTS, 2), 0, 2);
            *EDIT(int8_t, CHOICES) = 0;
        } else {
            begin_menu(c, state, box);
            if (state & HAS_PAUSED) held = 0;
        }
        state |= IS_SHOWN;
    }
    if (state & HAS_PAUSED) {
        *EDIT(uint32_t, BLANKS) = *VIEW(uint32_t, FRAMES);
        if (!only_show) {
            swd_show_logo_on_units(c);
            ++*EDIT(int32_t, QUIET_FOR);
        }
    }
    *EDIT(uint32_t, LAST_BLANK) = *VIEW(uint32_t, BLANKS);

    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = 64;
    f->set_blue = 128;
    swd_set_opacity(c, font, 255);
    struct columns at = {{box[0], (int16_t)(box[1] + 48), 96, 32}, {(int16_t)(box[0] + 96), (int16_t)(box[1] + 48), 288, 32}};
    if (is_unit_gone() || (player >= 0 && !VIEW(struct pad, PADS + 24u * (uint32_t)player)->connected)) {
        ask_for_it(c, font, (uint32_t)player, held, box[1], text);
    } else {
        switch (state & PAGE) {
        case PAGE_PAUSE: state = show_menu(c, font, (uint32_t)player, held, state, box, &at, text); break;
        case PAGE_SURE: state = ask_if_sure(c, font, (uint32_t)player, held, state, box, &at); break;
        case PAGE_RESULTS: state = show_results(c, font, held, state, time, text); break;
        case PAGE_BETS: state = show_bets(c, font, state, time); break;
        case PAGE_LEAVES: return ~0u;
        }
        if (!(state & IS_SHOWN)) {
            *EDIT(uint32_t, IS_PAUSED) = 0;
            if (state & HAS_PAUSED) {
                CALL(0x8C05BBE0u);                  /* the sounds are heard again, */
                CALL(0x8C0C0F60u);                  /* and the music goes on */
            }
            return 0;
        }
    }
    darken(c);
    if (held) *EDIT(int32_t, QUIET_FOR) = 0;
    if (*VIEW(int32_t, QUIET_FOR) > QUIET_TOO_LONG) swd_spare_the_screen(c);
    return state;
}
PORT(8c052a00) { c->r[0] = swd_show_pause(c, c->r[4], c->r[6]); }
