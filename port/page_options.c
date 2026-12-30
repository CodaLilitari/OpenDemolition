/* OpenDemolition's port: the menus' pages behind the lines of Options: difficulty, preferences, controllers, audio, and the credits.
 * What has been changed on one of them counts once it is left with A or Start.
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
#include "sound.h"
#include "text.h"
#include "vehicles.h"

#include <stddef.h>
#include <string.h>

#define CHANGE_ACCEPT_BACK 0x8C0DBCA4u              /* hints: three */
#define ARROWS_AROUND      0x8C0DBD50u              /* a text: arrows to the left and right of the line that is chosen */
static uint32_t text_of(uint32_t table, uint32_t which) { return *VIEW(uint32_t, table + 4u * which); }

/* Which way a line is to be changed. On some pages it is enough that the direction is held. */
static int32_t way_held(uint32_t held) { return held & BUTTON_LEFT ? -1 : held & BUTTON_RIGHT ? 1 : 0; }

/* Returns -1 when the page is left with A, Start or B. */
static int is_left(uint32_t held) { return (held & PRESSED(BUTTON_A | BUTTON_START | BUTTON_B)) != 0; }
static int is_accepted(uint32_t held) { return (held & PRESSED(BUTTON_A | BUTTON_START)) != 0; }
static int32_t leave(kr_ctx *c, uint32_t page, int accepted) {
    if (accepted) *EDIT(uint32_t, HAS_TO_BE_KEPT) = 1;
    swd_menu_sound(c, 1, accepted ? 7 : 1);
    return swd_leave_page(c, page);
}
static void begin(kr_ctx *c, uint32_t page) {
    swd_wake_page(c, page);
    swd_set_hints(c, 3, CHANGE_ACCEPT_BACK);
}

/* ---- difficulty ---------------------------------------------------------------------------------------------------------------------- */

enum { ITS_DIFFICULTY, ITS_DAMAGE, SETTINGS, LEVELS = 3 };
struct difficulty_page {
    struct object is;
    int32_t row[2];                                 /* one for each of the first two players: ITS_DIFFICULTY or ITS_DAMAGE */
    int32_t level[2][SETTINGS];
};
_Static_assert(offsetof(struct difficulty_page, level) == 0xB0 && sizeof(struct difficulty_page) == 192, "a page");
#define DIFFICULTY_TITLE 0x8C0DBD44u                /* texts */
#define NAMES_OF_SETTINGS 0x8C0E8418u               /* uint32_t[2] */
#define NAMES_OF_LEVELS   0x8C0E8420u               /* uint32_t[2][3] */
#define NAME_BOXES        0x8C0E83A8u               /* int16_t[2][4]: for the players' names */

/* 0x8C063200 */
static void draw_difficulty(kr_ctx *c, uint32_t page) {
    const struct difficulty_page *p = VIEW(struct difficulty_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), box = IN_FRAME(0);
    swd_write_title(c, DIFFICULTY_TITLE);
    FRAME(4);
    swd_set_blue(font);
    for (uint32_t player = 0; player < 2; player++)
        swd_write(c, font, swd_name_of_player(c, player), kr_port_view(NAME_BOXES + 8u * player, 8), 6);
    int32_t height = swd_line_height(VIEW(struct font, font));
    int16_t *at = kr_port_edit(box, 8);
    at[2] = 0;
    at[3] = 32;
    for (uint32_t player = 0; player < 2; player++) {
        if (player) SPEND(99);
        at[0] = (int16_t)(80 + 160 * player);
        for (uint32_t i = 0; i < SETTINGS; i++) {
            if (i) SPEND(79);
            at[1] = (int16_t)(64 + 48 * i);
            for (int32_t half = 0; half < 2; half++)                            /* back at its left, and on at its right */
                swd_can_point_at_pairs((struct spot){.x = 160 * (int32_t)player + 80 * half, .y = at[1], .width = 80, .height = at[3], .player = player + 1u,
                                                     .down = (int32_t)i - p->row[player], .button = half ? BUTTON_RIGHT : BUTTON_LEFT});
            if (p->row[player] == (int32_t)i) {
                swd_set_grey(font, 128);
                swd_draw_text_at(c, font, ARROWS_AROUND, at[0] - 48, at[1] + at[3] - height);
            } else swd_set_dark(font);
            swd_write(c, font, text_of(NAMES_OF_SETTINGS, i), at, 2);
            swd_write(c, font, text_of(NAMES_OF_LEVELS + 12u * i, (uint32_t)p->level[player][i]), at, 6);
        }
    }
}
static int32_t change_difficulty(kr_ctx *c, uint32_t page) {
    struct difficulty_page *p = EDIT(struct difficulty_page, page);
    if (!(*VIEW(uint32_t, ANYONE_HOLDS) & ANY_PRESSED)) return 0;
    for (uint32_t player = 0; player < 2; player++) {
        if (player) SPEND(59);
        uint32_t held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * player);
        if (held & PRESSED(BUTTON_UP | BUTTON_DOWN)) {
            p->row[player] = 1 - p->row[player];
            swd_menu_sound(c, 1, 0);
        }
        if (way_held(held)) {
            int32_t *level = &p->level[player][p->row[player]];
            *level = (*level + way_held(held) + LEVELS) % LEVELS;
            swd_menu_sound(c, 1, 3);
        }
    }
    uint32_t held = *VIEW(uint32_t, ANYONE_HOLDS);
    if (!is_left(held)) return 0;
    if (is_accepted(held))
        for (int32_t player = 0; player < 2; player++) {
            struct profile *its = EDIT(struct profile, swd_profile_of(player));
            its->difficulty = (uint8_t)p->level[player][ITS_DIFFICULTY];
            its->damage = (uint8_t)p->level[player][ITS_DAMAGE];
        }
    return leave(c, page, is_accepted(held));
}
static int32_t difficulty_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c063200u);
    FRAME(72);
    struct difficulty_page *p = EDIT(struct difficulty_page, object);
    switch (message) {
    case TICK:
        return change_difficulty(c, object);
    case IS_DRAWN:
        draw_difficulty(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:
        for (int32_t player = 0; player < 2; player++) {
            const struct profile *its = VIEW(struct profile, swd_profile_of(player));
            p->level[player][ITS_DIFFICULTY] = its->difficulty;
            p->level[player][ITS_DAMAGE] = its->damage;
        }
        begin(c, object);
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c063200) { c->r[0] = (uint32_t)difficulty_page(c, c->r[4], c->r[5]); }

/* ---- preferences, and secret names ---------------------------------------------------------------------------------------------------- */

enum { PREFERENCES = 6, SECRET_LENGTH = 10, TRIES = 3, ALPHABET = 27 };
struct preferences_page {
    struct object is;
    uint32_t options;                               /* OPTIONS as they are to be */
    uint8_t row;                                    /* the bit of one of them */
    uint8_t typing;                                 /* which letter of a secret name, from 1 on, or 0 */
    uint8_t wait;                                   /* frames until a direction that is held counts as pressed again */
    uint8_t tries;                                  /* that are left */
    uint8_t secret[SECRET_LENGTH];                  /* 0 for none, 1 to 26 */
};
_Static_assert(offsetof(struct preferences_page, secret) == 0xB0 && sizeof(struct preferences_page) == 188, "a page");
#define PREFERENCES_TITLE   0x8C0DBDC8u             /* texts */
#define NAMES_OF_PREFERENCES 0x8C0E8438u            /* uint32_t[6], */
#define ON_OR_OFF           0x8C0E8450u             /* and [2]: off, on */
#define ARROWS_AT_ITS_RIGHT 0x8C0DBDD4u
#define PASSCODE            0x8C0DBDDCu
#define FILMS_IN_TURN       0x8C0E8460u             /* uint8_t[10]: vehicles */
#define NORMAL_GRAVITY      0.00244140625f
enum { CURSOR = 0x8E, IN_WHITE = 6 };

/* 0x8C063660 */
static void draw_preferences(kr_ctx *c, uint32_t page) {
    const struct preferences_page *p = VIEW(struct preferences_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), text = IN_FRAME(0);
    swd_write_title(c, PREFERENCES_TITLE);
    FRAME(4);
    int32_t height = swd_line_height(VIEW(struct font, font)), y = 64;
    for (uint32_t i = 0; i < PREFERENCES; i++, y += height) {
        if (i) SPEND(82);
        if (!p->typing)
            swd_can_point_at_pairs((struct spot){.x = 56, .y = y, .width = 224, .height = height, .down = (int32_t)i - p->row, .button = BUTTON_RIGHT});
        if (!p->typing && i == p->row) {
            swd_set_grey(font, 128);
            swd_draw_text_at(c, font, ARROWS_AT_ITS_RIGHT, 216, y);
        } else swd_set_dark(font);
        swd_draw_text_at(c, font, text_of(NAMES_OF_PREFERENCES, i), 64, y);
        swd_draw_text_at(c, font, text_of(ON_OR_OFF, p->options >> i & 1u), 240, y);
    }
    if (!p->typing) return;
    swd_can_write(0);
    swd_set_grey(font, 128);
    swd_draw_text_at(c, font, PASSCODE, 64, y);
    uint8_t *to = kr_port_edit(text, SECRET_LENGTH + 2);
    *to++ = IN_WHITE;
    to[SECRET_LENGTH] = 0;
    for (int32_t i = 0; i < SECRET_LENGTH; i++) {
        if (i) SPEND(25);
        to[i] = i == p->typing - 1 && *VIEW(uint32_t, FRAMES) & 8 ? CURSOR : p->secret[i] ? (uint8_t)(p->secret[i] + 'A' - 1) : '_';
    }
    swd_draw_text_at(c, font, text, 264, y);
}

/* All ten films of one kind, one after the other. Start ends that. */
static void show_all_films(kr_ctx *c, int won) {
    uint32_t path = IN_FRAME(64);
    ENTER(0x8c04dc40u);                             /* does nothing (nothing.c) */
    for (uint32_t i = 0; i < WITH_FILMS; i++) {
        if (i) SPEND(28);
        swd_name_film(c, path, *VIEW(uint8_t, FILMS_IN_TURN + i), won);
        ON_STACK(12) swd_play_movie(c, path);
        if (*VIEW(uint32_t, ANYONE_HOLDS) & PRESSED(BUTTON_START)) break;
    }
    ENTER(0x8c04dc40u);
    swd_next_frame(c);
}
static void try_secret(kr_ctx *c, uint32_t page) {
    struct preferences_page *p = EDIT(struct preferences_page, page);
    int32_t which = swd_secret_name(c, page + (uint32_t)offsetof(struct preferences_page, secret));
    if (which < 0) {
        swd_menu_sound(c, 1, 8);
        if (!--p->tries) {                          /* and all that others have done is gone */
            p->options &= 0xFFu;
            p->typing = 0;
        }
        return;
    }
    uint32_t option = 1u << which;
    p->options ^= option;                           /* so the same one again takes it back */
    swd_menu_sound(c, 1, 7);
    p->typing = 0;
    if (option == OPTION_EVERYBODY) {
        uint8_t *known = EDIT(struct profile, swd_profile_of(0))->known;
        for (uint32_t i = 0; i < sizeof VIEW(struct profile, 0)->known; i++) {
            if (i) SPEND(10);
            if (!known[i]) known[i] = 1;
        }
    } else if (option == OPTION_LIGHT) {
        *EDIT(float, GRAVITY) = p->options & OPTION_LIGHT ? NORMAL_GRAVITY / 2 : NORMAL_GRAVITY;
    } else if (option == OPTION_VICTORIES || option == OPTION_DEFEATS) {
        show_all_films(c, option == OPTION_VICTORIES);
    } else SPEND(47);
}
static int32_t type_secret(kr_ctx *c, uint32_t page) {
    struct preferences_page *p = EDIT(struct preferences_page, page);
    int32_t at = p->typing;
    if (swd_take_letters(0, p->secret, SECRET_LENGTH, &at, 0, 1)) {             /* written with a keyboard */
        p->typing = (uint8_t)at;
        swd_menu_sound(c, 1, 0);
    }
    uint32_t *holds = EDIT(uint32_t, ANYONE_HOLDS);
    if (!*holds) {
        p->wait = 0;
    } else if (p->wait && !--p->wait) {
        *holds |= PRESSED(*holds & (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT));
        p->wait = 9;
    } else if (*holds & ANY_PRESSED) {
        p->wait = 30;
    }
    if (!(*holds & ANY_PRESSED)) return 0;
    int32_t way = *holds & BUTTON_UP ? -1 : *holds & BUTTON_DOWN ? 1 : 0;
    if (way) {
        uint8_t *letter = &p->secret[p->typing - 1];
        *letter = (uint8_t)((*letter + way + ALPHABET) % ALPHABET);
        swd_menu_sound(c, 1, 0);
    } else if (*holds & BUTTON_LEFT && p->typing > 1) {
        p->typing--;
        swd_menu_sound(c, 1, 0);
    } else if (*holds & BUTTON_RIGHT && p->typing < SECRET_LENGTH) {
        p->typing++;
        swd_menu_sound(c, 1, 0);
    }
    if (*holds & PRESSED(BUTTON_B)) {
        swd_menu_sound(c, 1, 1);
        p->typing = 0;
    }
    if (is_accepted(*holds)) try_secret(c, page);
    return 0;
}
static int32_t change_preferences(kr_ctx *c, uint32_t page) {
    struct preferences_page *p = EDIT(struct preferences_page, page);
    const uint32_t *holds = VIEW(uint32_t, ANYONE_HOLDS);
    if (!(*holds & ANY_PRESSED)) {
        SPEND(23);
        return 0;
    }
    if (*holds & BUTTON_UP && p->row) {
        p->row--;
        swd_menu_sound(c, 1, 0);
    } else if (*holds & BUTTON_DOWN && p->row < PREFERENCES - 1) {
        p->row++;
        swd_menu_sound(c, 1, 0);
    }
    if (*holds & (BUTTON_LEFT | BUTTON_RIGHT)) {
        p->options ^= 1u << p->row;
        swd_menu_sound(c, 1, 3);
    }
    uint32_t both = TRIGGER_LEFT | TRIGGER_RIGHT;
    if ((*holds & both) == both && *holds & PRESSED(both)) {
        swd_send(c, swd_topmost(c, page), FIGURE_MOVES, DANCER_DANCES);
        swd_menu_sound(c, 1, 7);
        memset(p->secret, 0, sizeof p->secret);
        p->typing = 1;
        p->tries = TRIES;
    }
    if (!is_left(*holds)) {
        SPEND(117);
        return 0;
    }
    int accepted = is_accepted(*holds);
    if (accepted) *EDIT(uint32_t, OPTIONS) = p->options;
    return leave(c, page, accepted);
}
static int32_t preferences_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c063660u);
    FRAME(180);
    struct preferences_page *p = EDIT(struct preferences_page, object);
    switch (message) {
    case TICK:
        return p->typing ? type_secret(c, object) : change_preferences(c, object);
    case IS_DRAWN:
        draw_preferences(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:
        p->options = *VIEW(uint32_t, OPTIONS);
        begin(c, object);
        return 0;
    case END:
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c063660) { c->r[0] = (uint32_t)preferences_page(c, c->r[4], c->r[5]); }

/* ---- controllers ------------------------------------------------------------------------------------------------------------------------ */

/* Its rows are the 16 buttons, of which Start has whether the controller shall rumble, and then how the stick moves. There were to be
 * steering wheels too, with pedals: that is why each kind of controller has its own rows, and texts that nobody sees. */
enum { LAST_BUTTON = 15, X_ROW, Y_ROW, WHEEL = 3, A_WHEELS_NAMES_AFTER = 4 };
struct controller_kind {
    uint32_t name;                                  /* texts, */
    uint32_t for_button, for_axis;                  /* where lists of them are that end with 0: what a row can be set to */
    int8_t model;                                   /* below 0 if it has none */
    uint8_t unused[3];
    uint32_t rows;                                  /* bits: which there are */
};
_Static_assert(sizeof(struct controller_kind) == 20, "a kind of controller");
static struct controller_kind *kind_at(int32_t kind) { return EDIT(struct controller_kind, 0x8C0E856Cu + 20u * (uint32_t)kind); }
struct controllers_page {
    struct object is;                               /* Its only child is a model of the controller. */
    uint8_t name[256];                              /* struct message */
    uint32_t shown;                                 /* a piece of the model: what the row is about, */
    uint32_t arrow;                                 /* and an object that points to it */
    int8_t port, kind, has_motor, row;
    uint8_t unused;
    uint8_t asks_for_start;                         /* Nobody sets it. */
    uint8_t buttons[16];                            /* as SET_BUTTONS and SET_AXES */
    uint16_t axes;
};
_Static_assert(offsetof(struct controllers_page, shown) == 0x1A8 && offsetof(struct controllers_page, axes) == 0x1C6 &&
               sizeof(struct controllers_page) == 456, "a page");
#define CONTROLLERS_KIT (*VIEW(uint32_t, KITS + 16u))
enum { ITS_MODEL, ITS_CABLE, THE_ARROW };           /* pieces of that */
enum { VIEW_SELECT = 7 };                           /* what a button can be set to, but only with OPTION_VIEWS */
#define NOT_OFFERED 0x181080u                       /* bits: this one, and others that no list has, from 16 on for axes */
#define CONTROLLERS_TITLE 0x8C0DBEFCu               /* texts */
#define ARROW_UP          0x8C0DBF08u
#define ARROW_DOWN        0x8C0DBF0Cu
#define ARROW_LEFT        0x8C0DBF10u
#define ARROW_RIGHT       0x8C0DBF14u
#define START_WHEN_DONE   0x8C0DBF18u
#define IT_IS_GONE        0x8C0DBF28u               /* "Controller in Port %c has been removed." */
#define JUST_A_TEXT       0x8C0DBF50u               /* "%s" */
#define NO_BUTTON         0x8C0E847Cu
#define ON_OR_OFF_TOO     0x8C0E8594u               /* uint32_t[2] */
#define NAMES_OF_ROWS     0x8C0E859Cu               /* uint32_t[], with a wheel's behind the others */
#define COLOURS_OF_ROWS   0x8C0E85F4u               /* uint32_t[]: red, green and blue, from the lowest byte on */
#define ROW_BOX           0x8C0E846Au               /* int16_t[4] each */
#define SETTING_BOX       0x8C0E8472u

static uint32_t rows_it_has(uint32_t port) {
    uint32_t can = *VIEW(uint32_t, CAN_DO + 4u * port);
    return (can & 0x3FFFu) | (can & HAS_LEFT_TRIGGER ? 1u << 14 : 0u) | (can & HAS_RIGHT_TRIGGER ? 1u << LAST_BUTTON : 0u) |
           (can & HAS_X ? 1u << X_ROW : 0u) | (can & HAS_Y ? 1u << Y_ROW : 0u);
}
/* The original only looks for the number that the first controller's motor has, so nobody else could choose. */
static int has_motor(uint32_t port) { return swd_motor_of(port)->unit == 6u * port + A_MOTOR; }
static uint32_t shift_of(int32_t row) { return 4u * (uint32_t)(row - X_ROW); }
static uint32_t setting_of(const struct controllers_page *p, int32_t row) {
    return row > LAST_BUTTON ? p->axes >> shift_of(row) & 15u : p->buttons[row];
}

static void point_at_row(kr_ctx *c, uint32_t page, uint32_t model) {
    struct controllers_page *p = EDIT(struct controllers_page, page);
    uint32_t on = swd_find_mark(c, model, (uint32_t)p->row + 0x8000u, page + (uint32_t)offsetof(struct controllers_page, shown));
    if (!on) return;
    swd_hang_on_piece(c, on, p->shown, p->arrow);
    EDIT(struct object, p->arrow)->angles = (vector){0, 0, 0};
}
static void take_arrow_off(kr_ctx *c, const struct controllers_page *p) {
    if (VIEW(struct object, p->arrow)->before) swd_take_off(c, p->arrow);
}

/* The next one that the list has, or the one before, round and round */
static uint32_t next_setting(kr_ctx *c, uint32_t list, uint32_t now, int back) {
    if (!back) return text_of(list, now + 1u) ? now + 1u : 0;
    if (now) return now - 1u;
    for (now = 0; text_of(list, now + 1u); now++) SPEND(12);
    return now;
}
static void change_setting(kr_ctx *c, struct controllers_page *p, int32_t kind, int back) {
    int32_t row = p->row;
    int is_axis = row > LAST_BUTTON;
    uint32_t list = is_axis ? kind_at(kind)->for_axis : kind_at(kind)->for_button, now = setting_of(p, row);
    uint32_t hidden = *VIEW(uint32_t, OPTIONS) & OPTION_VIEWS ? 0 : NOT_OFFERED;
    while (now = next_setting(c, list, now, back), hidden >> ((is_axis ? 16u : 0u) + now) & 1u) SPEND(96);
    if (is_axis) p->axes = (uint16_t)((p->axes & ~(15u << shift_of(row))) | now << shift_of(row));
    else p->buttons[row] = (uint8_t)now;
    swd_menu_sound(c, 1, 3);
}
/* Returns 1 if the page is left. */
static int change_controller(kr_ctx *c, uint32_t page, uint32_t held, int32_t kind, uint32_t has, uint32_t model) {
    struct controllers_page *p = EDIT(struct controllers_page, page);
    uint32_t port = (uint32_t)p->port;
    if (held & PRESSED(BUTTON_UP | BUTTON_DOWN)) {
        swd_menu_sound(c, 1, 0);
        int32_t by = !!(held & PRESSED(BUTTON_DOWN)) - !!(held & PRESSED(BUTTON_UP)), row = p->row;
        for (uint32_t rows = kind_at(kind)->rows;;) {
            row = (row + by) & 31;
            if (!rows) break;
            if (!(rows >> row & 1u)) SPEND(14);
            else if (!(has >> row & 1u)) SPEND(17);
            else break;
        }
        p->row = (int8_t)row;
    }
    if ((kind != WHEEL || p->row <= LAST_BUTTON) && held & PRESSED(BUTTON_LEFT | BUTTON_RIGHT))
        change_setting(c, p, kind, (held & PRESSED(BUTTON_LEFT)) != 0);
    if (is_accepted(held) || *VIEW(uint32_t, ANYONE_HOLDS) & PRESSED(BUTTON_B)) {
        if (is_accepted(held)) {
            swd_copy(c, SET_BUTTONS + 16u * port, page + (uint32_t)offsetof(struct controllers_page, buttons), 16);
            *EDIT(uint16_t, SET_AXES + 2u * port) = p->axes;
        }
        return 1;
    }
    take_arrow_off(c, p);
    if (model) point_at_row(c, page, model);
    return 0;
}
/* Its parts without a number are the stick. The whole turns so that one can see what the row is about, or else on and on. */
static void move_model(kr_ctx *c, const struct controllers_page *p, uint32_t model) {
    const struct pad *pad = VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * (uint32_t)p->port);
    for (uint32_t part = VIEW(struct object, model)->child, next; part; part = next) {
        struct object *o = EDIT(struct object, part);
        if (!o->number) {
            o->angles.z = (float)(pad->x * 64);
            o->angles.x = (float)(-pad->y * 64);
            swd_put_in_place(c, part);
        }
        swd_put_in_place(c, part);
        next = o->sibling;
        if (next) SPEND(40);
    }
    float *turned = &EDIT(struct object, model)->angles.y;
    if (p->shown) *turned += (float)((int16_t)(int32_t)(VIEW(struct piece, p->shown)->angles.y - *turned) / 64);
    else *turned += 273.0f;
    swd_put_in_place(c, model);
}
/* 0x8C063DC0 */
static int32_t look_at_controller(kr_ctx *c, uint32_t page) {
    struct controllers_page *p = EDIT(struct controllers_page, page);
    uint32_t port = (uint32_t)p->port, model = p->is.child, held = *VIEW(uint32_t, PLAYERS_HOLD + 4u * port);
    int32_t kind = *VIEW(uint32_t, CAN_DO + 4u * port) ? p->kind : 0;
    if (held & ANY_PRESSED && change_controller(c, page, held, kind, rows_it_has(port), model)) return leave(c, page, is_accepted(held));
    if (model) move_model(c, p, model);
    if (VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * port)->connected != kind ||
        has_motor(port) != p->has_motor) swd_send(c, page, CHANGES, 0);
    return 0;
}
/* For the mouse: the row's name goes to the one before it and to the next, above and below its middle, and its setting to the left and right. */
static void point_at_controller(const int16_t *row, const int16_t *setting, uint32_t port) {
    struct spot at = {.x = row[0], .y = row[1], .width = row[2], .height = row[3] / 2, .button = BUTTON_UP, .player = port + 1u};
    swd_can_point_at_pairs(at);
    at.y += at.height;
    at.button = BUTTON_DOWN;
    swd_can_point_at_pairs(at);
    at = (struct spot){.x = setting[0], .y = setting[1], .width = setting[2] / 2, .height = setting[3], .button = BUTTON_LEFT, .player = port + 1u};
    swd_can_point_at_pairs(at);
    at.x += at.width;
    at.button = BUTTON_RIGHT;
    swd_can_point_at_pairs(at);
}
static void draw_controllers(kr_ctx *c, uint32_t page) {
    const struct controllers_page *p = VIEW(struct controllers_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), port = (uint32_t)p->port, room = IN_FRAME(8);
    int32_t kind = p->kind, row = p->row;
    uint32_t now = setting_of(p, row);
    swd_write_title(c, CONTROLLERS_TITLE);
    FRAME(4);
    const int16_t *title_box = kr_port_view(TITLE_BOX, 8), *row_box = kr_port_view(ROW_BOX, 8), *setting_box = kr_port_view(SETTING_BOX, 8);
    swd_set_blue(font);
    swd_write(c, font, swd_name_of_player(c, port), title_box, 6);
    swd_set_blue(font);
    if (kind) {
        point_at_controller(row_box, setting_box, port);
        swd_write(c, font, ARROW_UP, row_box, 2);
        swd_write(c, font, ARROW_DOWN, row_box, 6);
        if (!p->asks_for_start) {
            swd_write(c, font, ARROW_LEFT, setting_box, 8);
            swd_write(c, font, ARROW_RIGHT, setting_box, 9);
        }
        swd_set_grey(font, 128);
        const struct controller_kind *k = kind_at(kind);
        uint32_t setting = p->asks_for_start ? START_WHEN_DONE : row == START_BIT ? text_of(ON_OR_OFF_TOO, now & 1u) :
                           text_of(row > LAST_BUTTON ? k->for_axis : k->for_button, now);
        swd_write(c, font, setting, setting_box, 10);
        const uint8_t *colour = kr_port_view(COLOURS_OF_ROWS + 4u * (uint32_t)row, 4);
        struct font *f = EDIT(struct font, font);
        f->set_red = colour[0];
        f->set_green = colour[1];
        f->set_blue = colour[2];
        uint32_t name = row > LAST_BUTTON ? text_of(NAMES_OF_ROWS, (uint32_t)(kind == WHEEL ? row + A_WHEELS_NAMES_AFTER : row)) :
                        k->rows >> row & 1u ? text_of(NAMES_OF_ROWS, (uint32_t)row) : NO_BUTTON;
        swd_write(c, font, name, row_box, 10);
    } else {
        int16_t *box = kr_port_edit(room, 8);
        memcpy(box, title_box, 8);
        box[1] = 140;
        swd_set_grey(font, 128);
        swd_print(c, room + 8u, IT_IS_GONE, 1, (uint32_t[]){'A' + port});
        swd_write(c, font, room + 8u, box, 2);
    }
    swd_set_dark(font);
    swd_go_on_typing(c, page + (uint32_t)offsetof(struct controllers_page, name), font, 2);
}
/* Something has been plugged in or taken out. */
static void begin_with_controller(kr_ctx *c, uint32_t page) {
    struct controllers_page *p = EDIT(struct controllers_page, page);
    uint32_t port = (uint32_t)p->port, room = IN_FRAME(272);
    p->has_motor = (int8_t)has_motor(port);
    p->kind = *VIEW(uint32_t, CAN_DO + 4u * port) ? (int8_t)VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * port)->connected : 0;
    struct controller_kind *k = kind_at(p->kind);
    swd_print(c, room, JUST_A_TEXT, 1, (uint32_t[]){k->name});
    swd_begin_typing(c, page + (uint32_t)offsetof(struct controllers_page, name), room, 160, 128, CENTRED | NO_FADING);
    k->rows &= ~(1u << START_BIT);
    if (p->has_motor && p->kind) k->rows |= 1u << START_BIT;
    uint32_t has = rows_it_has(port);
    int32_t row = 0;
    for (; k->rows; row++) {
        if (!(k->rows >> row & 1u)) SPEND(15);
        else if (!(has >> row & 1u)) SPEND(16);
        else break;
    }
    p->row = (int8_t)row;
    p->asks_for_start = 0;
    swd_copy(c, page + (uint32_t)offsetof(struct controllers_page, buttons), SET_BUTTONS + 16u * port, 16);
    p->axes = *VIEW(uint16_t, SET_AXES + 2u * port);
    take_arrow_off(c, p);
    if (p->is.child) {
        uint32_t before = p->is.child;
        swd_take_off(c, before);
        swd_free_objects(c, before);
    }
    if (k->model < 0) return;
    uint32_t model = swd_make(c, CONTROLLERS_KIT, p->kind ? ITS_MODEL : ITS_CABLE, sizeof(struct object), 0);
    struct object *m = EDIT(struct object, model);
    m->place = (vector){0, 0, -0.75f};
    m->angles.x = 5461.0f;                          /* 30 degrees */
    swd_put_in_place(c, model);
    swd_hang_last(c, page, model);
    point_at_row(c, page, model);
}
static int32_t controllers_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c063dc0u);
    FRAME(616);
    struct controllers_page *p = EDIT(struct controllers_page, object);
    switch (message) {
    case TICK:
        return look_at_controller(c, object);
    case IS_DRAWN:
        draw_controllers(c, object);
        return 0;
    case CHANGES:
        begin_with_controller(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN:                                     /* It is about the controller of the player who has chosen it. */
        swd_set_hints(c, 3, CHANGE_ACCEPT_BACK);
        for (p->port = 0; !is_accepted(*VIEW(uint32_t, PLAYERS_HOLD + 4u * (uint32_t)p->port)); p->port++)
            if (p->port) SPEND(10);
        p->kind = -1;
        p->has_motor = 0;
        p->row = 1;
        p->shown = 0;
        swd_put_in_place(c, object);
        swd_wake_page(c, object);
        p->arrow = swd_make(c, CONTROLLERS_KIT, THE_ARROW, sizeof(struct object), WITH_MOVEMENT);
        EDIT(struct object, p->arrow)->flags |= FACES_US | FACES_US_AS_IT_IS;
        swd_send(c, object, CHANGES, 0);
        return 0;
    case END:
        if (!VIEW(struct object, p->arrow)->before) swd_free_objects(c, p->arrow);
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c063dc0) { c->r[0] = (uint32_t)controllers_page(c, c->r[4], c->r[5]); }

/* ---- sound ------------------------------------------------------------------------------------------------------------------------------- */

enum { MUSIC_ROW, EFFECTS_ROW, OUTPUT_ROW, SONGS_ROW, SOUND_ROWS };
enum { FULL_VOLUME = 0x3FFF, SONG_CHOICES = 3 };
struct sound_page {                                 /* `sound`: an example of how loud effects are */
    struct object is;
    uint8_t row;
    uint8_t stereo_before, stereo;
    uint8_t songs_before, songs;                    /* SONG_AFTER */
    uint8_t unused;
    uint16_t music_before, effects_before;          /* volumes */
    uint16_t music, effects;
};
_Static_assert(offsetof(struct sound_page, music) == 0xB2 && sizeof(struct sound_page) == 184, "a page");
#define SOUND_TITLE    0x8C0DBFB4u                  /* texts */
#define NAMES_OF_ROWS_OF_SOUND 0x8C0E8658u          /* uint32_t[4] */
#define NAMES_OF_OUTPUT 0x8C0E8668u                 /* uint32_t[2] */
#define NAMES_OF_SONGS  0x8C0E8670u                 /* uint32_t[3] */
#define A_NUMBER       0x8C0DBFBCu                  /* "%i" */

static void hear_new_volumes(kr_ctx *c) {
    for (uint32_t i = 0; i < 4; i++) swd_set_volume(c, (uint32_t)*VIEW(int8_t, KEPT_SOUNDS + i), 1.0f);
}
static void set_sound(kr_ctx *c, const struct sound_page *p) { swd_set_sound(c, p->stereo, p->music, p->effects); }

/* 0x8C064A00 */
static int32_t change_sound(kr_ctx *c, uint32_t page) {
    struct sound_page *p = EDIT(struct sound_page, page);
    const uint32_t *holds = VIEW(uint32_t, ANYONE_HOLDS);
    int32_t way = way_held(*holds), chosen = -1;
    if (way && p->row <= EFFECTS_ROW) {             /* as long as it is held */
        uint16_t *volume = p->row == MUSIC_ROW ? &p->music : &p->effects;
        int32_t much = *volume + 64 * way;
        *volume = (uint16_t)(much < 0 ? 0 : much > FULL_VOLUME ? FULL_VOLUME : much);
        set_sound(c, p);
        swd_set_volume(c, p->is.sound, 1.0f);
        hear_new_volumes(c);
    }
    if (!(*holds & ANY_PRESSED)) return 0;
    if (*holds & PRESSED(BUTTON_UP) && p->row) {
        chosen = --p->row;
        swd_menu_sound(c, 1, 0);
    }
    if (*holds & PRESSED(BUTTON_DOWN) && p->row < SOUND_ROWS - 1) {
        chosen = ++p->row;
        swd_menu_sound(c, 1, 0);
    }
    if (chosen == EFFECTS_ROW && !p->is.sound) {
        p->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, MENU_SOUNDS), 9, 0, 0);
    } else if (chosen >= 0) {
        swd_stop_sound(c, p->is.sound);
        p->is.sound = 0;
    }
    if (way) {
        if (p->row == OUTPUT_ROW) {
            p->stereo = !p->stereo;
            set_sound(c, p);
        } else if (p->row == SONGS_ROW) {
            p->songs = (uint8_t)((p->songs + way + SONG_CHOICES) % SONG_CHOICES);
        }
        swd_menu_sound(c, 1, 3);
    }
    if (!is_left(*holds)) return 0;
    int accepted = is_accepted(*holds);
    if (accepted) {
        *EDIT(uint8_t, SONG_AFTER) = p->songs;
    } else {
        swd_set_sound(c, p->stereo_before, p->music_before, p->effects_before);
        hear_new_volumes(c);
    }
    return leave(c, page, accepted);
}
static void draw_sound(kr_ctx *c, uint32_t page) {
    const struct sound_page *p = VIEW(struct sound_page, page);
    swd_flicker(c);
    uint32_t font = *VIEW(uint32_t, LINE_FONT), box = IN_FRAME(0), text = box + 8u;
    swd_write_title(c, SOUND_TITLE);
    int32_t height = swd_line_height(VIEW(struct font, font));
    int16_t *at = kr_port_edit(box, 8);
    memcpy(at, (int16_t[]){168, 48, 96, 0}, 8);
    for (uint32_t i = 0; i < SOUND_ROWS; i++) {
        if (i) SPEND(154);
        struct spot name = {.x = 48, .y = at[1], .width = 104, .height = height, .down = (int32_t)i - p->row};
        swd_can_point_at_pairs(name);
        for (int32_t half = 0; half < 2; half++)    /* a volume for as long as it is held */
            swd_can_point_at_pairs((struct spot){.x = 152 + 64 * half, .y = name.y, .width = 64, .height = height, .down = name.down,
                                                 .button = half ? BUTTON_RIGHT : BUTTON_LEFT, .stays = i <= EFFECTS_ROW});
        if (i == p->row) swd_set_grey(font, 128);
        else swd_set_dark(font);
        swd_draw_text_at(c, font, text_of(NAMES_OF_ROWS_OF_SOUND, i), 56, at[1]);
        uint32_t what = i == OUTPUT_ROW ? text_of(NAMES_OF_OUTPUT, p->stereo) : i == SONGS_ROW ? text_of(NAMES_OF_SONGS, p->songs) : text;
        if (i <= EFFECTS_ROW)
            swd_print(c, text, A_NUMBER, 1, (uint32_t[]){(uint32_t)((i == MUSIC_ROW ? p->music : p->effects) * 100 + 0x2000) >> 14});
        swd_write(c, font, what, at, 2);
        at[1] = (int16_t)(at[1] + height);
    }
    swd_set_grey(font, 128);
    swd_draw_text_at(c, font, ARROWS_AROUND, 168, 48 + height * p->row);
}
static int32_t sound_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c064a00u);
    FRAME(132);
    struct sound_page *p = EDIT(struct sound_page, object);
    switch (message) {
    case TICK:
        return change_sound(c, object);
    case IS_DRAWN:
        draw_sound(c, object);
        return 0;
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        uint32_t stereo;
        int32_t music, effects;
        swd_get_sound(c, &stereo, &music, &effects);
        p->songs_before = p->songs = *VIEW(uint8_t, SONG_AFTER);
        p->stereo_before = p->stereo = (uint8_t)stereo;
        p->music_before = p->music = (uint16_t)music;
        p->effects_before = p->effects = (uint16_t)effects;
        begin(c, object);
        return 0;
    }
    case END:
        swd_stop_sound(c, p->is.sound);
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c064a00) { c->r[0] = (uint32_t)sound_page(c, c->r[4], c->r[5]); }

/* ---- who has made it ------------------------------------------------------------------------------------------------------------------------ */

struct credits_page {
    struct object is;
    struct scroll scroll;
};
_Static_assert(sizeof(struct credits_page) == 200, "a page");
#define CREDITS_FILE 0x8C0DC0D4u                    /* "Shell\\Credits.txt" */
#define CREDITS_BOX  0x8C0DC0E6u                    /* int16_t[4] */
#define ONLY_BACK    0x8C0DC0F0u                    /* a hint */
enum { MENU_SONG = 0, CREDITS_SONG = 10 };

/* 0x8C0656C0 */
static int32_t credits_page(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c0656c0u);
    FRAME(44);
    struct credits_page *p = EDIT(struct credits_page, object);
    uint32_t scroll = object + (uint32_t)offsetof(struct credits_page, scroll), font = *VIEW(uint32_t, LINE_FONT);
    switch (message) {
    case TICK: {
        if (!is_left(*VIEW(uint32_t, ANYONE_HOLDS))) return 0;
        int32_t gone = swd_leave_page(c, object);
        swd_menu_sound(c, 1, 1);
        swd_repeat_song(c, MENU_SONG);
        return gone;
    }
    case IS_DRAWN: {
        swd_flicker(c);
        swd_set_dark(font);
        swd_click_does(BUTTON_B);
        swd_draw_scroll_in_front(c, scroll);
        *EDIT(int32_t, QUIET_FOR) = 0;
        if (!p->scroll.first) swd_scroll_again(c, scroll);
        else if (*VIEW(uint32_t, FRAMES) & 1) p->scroll.down--;
        return 0;
    }
    case HOW_LARGE:
        return sizeof *p;
    case BEGIN: {
        uint32_t size = IN_FRAME(16), text = swd_load_sized(c, CREDITS_FILE, size);
        swd_repeat_song(c, CREDITS_SONG);
        swd_set_dark(font);
        swd_begin_scroll(c, scroll, font, kr_port_view(CREDITS_BOX, 8), text, *VIEW(uint32_t, size));
        swd_free(c, text);
        swd_wake_page(c, object);
        swd_set_hints(c, 1, ONLY_BACK);
        return 0;
    }
    case END:
        swd_end_scroll(c, scroll);
        swd_put_page_to_sleep(c, object);
        return 0;
    }
    return 0;
}
PORT(8c0656c0) { c->r[0] = (uint32_t)credits_page(c, c->r[4], c->r[5]); }
