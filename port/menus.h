/* OpenDemolition's port: the menus (menus.c, and page_*.c for each of their pages).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MENUS_H
#define SWD_MENUS_H

#include "controllers.h"
#include "graphics.h"
#include "text.h"

/* ---- what they load ---------------------------------------------------------------------------------------------------------------- */

#define RESOURCES 0x8C0EC9C4u                       /* uint32_t: Shell\Resource.tbl, which begins with where these are in it: */
enum { FONT_OF_TITLE = 4, FONT_OF_WINDOWS = 8, FONT_OF_LINES = 12, FONT_OF_PAGES = 16, ITS_PICTURE = 20 };
#define MENU_SOUNDS 0x8C0EC9C8u                     /* uint32_t: Shell\Sounds.SND (sound.h) */
#define KEPT_SOUNDS 0x8C0EC9CCu                     /* int8_t[4]: numbers for four of them at once */
void swd_keep_menu_sounds(kr_ctx *c);
void swd_menu_sound(kr_ctx *c, uint32_t number, uint32_t which);                /* `number`: which of the four, from 1 on */
void swd_menu_sound_of(kr_ctx *c, uint32_t number, uint32_t sounds, uint32_t which);            /* another file's */
void swd_menu_sound_varied(kr_ctx *c, uint32_t number, uint32_t which);         /* at another pitch each time */

#define WINDOW_FONT 0x8C20492Cu                     /* uint32_t: struct font, one for each of the three kinds */
#define LINE_FONT   0x8C203AE4u
#define PAGE_FONT   0x8C20BD74u

/* ---- pictures behind them (backdrops.c) ---------------------------------------------------------------------------------------------- */

struct backdrop { float x, y, width, height; uint32_t unknown, texture, known; };
_Static_assert(sizeof(struct backdrop) == 28, "a picture behind the menus");
#define MENU_BACKDROP 0x8C20BD78u                   /* struct backdrop: behind windows without a menu, */
#define DRAW_BACKDROP 0x8C05E700u                   /* and the routine that draws it, for DRAWS_BEHIND (windows.h) */
#define AFTER_PICTURE 0x8C05E620u                   /* for BEFORE_NEXT (screen.h): frees what is not shown any more */
void swd_begin_backdrops(kr_ctx *c);
void swd_after_picture(kr_ctx *c);
void swd_load_backdrop(kr_ctx *c, uint32_t file, int32_t x, int32_t y, struct backdrop *b);
void swd_show_backdrop(kr_ctx *c, const struct backdrop *b);
void swd_free_backdrop(kr_ctx *c, uint32_t texture);
void swd_free_backdrops(kr_ctx *c);
void swd_show_makers_logo(kr_ctx *c);

/* ---- before them (title.c) ------------------------------------------------------------------------------------------------------------ */

void swd_show_slogan(kr_ctx *c);
uint32_t swd_show_title(kr_ctx *c);                 /* Returns 1 when somebody presses Start, 0 if nobody does. */
void swd_show_only_text(kr_ctx *c, uint32_t text, uint32_t font);

/* ---- a match's setting, and the players' profiles (profiles.c) ------------------------------------------------------------------------ */

struct setting {
    int8_t mode, arena;                             /* match.h */
    uint8_t views;
    int8_t vehicles[8];                             /* as VEHICLE_OF */
    uint8_t is_there[6];                            /* if each of the computer's vehicles is */
};
_Static_assert(sizeof(struct setting) == 17, "a match's setting");
#define LAST_SETTING 0x8C1E8C20u                    /* struct setting: what was chosen the last time */
void swd_keep_setting(kr_ctx *c, uint32_t to);
void swd_take_setting(kr_ctx *c, uint32_t from);
void swd_choose_others(kr_ctx *c, struct setting *s, int32_t count, uint32_t taken);

void swd_begin_profiles(kr_ctx *c);
void swd_clear_profile(kr_ctx *c, uint32_t number);
uint32_t swd_unknown_vehicles(kr_ctx *c, uint32_t number);                      /* a bit for each of the last three */
uint32_t swd_name_of_player(kr_ctx *c, uint32_t player);                        /* in brackets; until the next one is asked for */
int32_t swd_secret_name(kr_ctx *c, uint32_t name);
void swd_plan_tournament(kr_ctx *c, uint32_t vehicle, uint32_t together);

/* ---- the menus themselves (menus.c) --------------------------------------------------------------------------------------------------- */

/* Until a match is chosen. Returns 0 if there is to be none. */
uint32_t swd_run_menus(kr_ctx *c);
/* The two frames and the page loop are also the way back into a saved menu. */
enum { MENU_FRAME = 1060, PAGE_FRAME = 1064 };
#define SAVED_PAGE 0x8C06A4A6u
uint32_t swd_resume_menus(kr_ctx *c);

/* They are a room with a few figures in it, and each page is a screen of light that hangs there: an object (objects.h) that shows
 * itself when it is told IS_DRAWN and looks at the controllers at every TICK. What it hangs on is told what has been chosen, with
 * the same message in all of them. A page can have one of its own for something that is asked in between. */
enum { CHOSEN = 10, FIGURE_MOVES = 19, CHANGES = 19 };          /* messages: the last one is for a page, when it is to show something else */
enum { DANCER_MOVES, HUNTER_MOVES, DANCER_DANCES }; /* argument of the second one */
enum { IS_OPEN = 0, CLOSES = 1 };                   /* `what` of a page, and its two movements */
enum { THE_LAST_MATCH = 14 };                       /* what the main menu answers if that is wanted once more, instead of a mode (match.h) */
enum { IS_OVER = -2 };                              /* what an object answers that is no longer there */
#define MENU_KIT(which) (*VIEW(uint32_t, KITS + 4u * (which)))                  /* of Shell\Shell.exp: */
enum { ROOM_KIT, ARENA_KIT, VEHICLE_KIT, DRIVER_KIT };
#define SETTING_OF_ROOM 0xB4u                       /* in the room itself, their parent: struct setting, what has been chosen so far */
uint32_t swd_open_page(kr_ctx *c, uint32_t parent, uint32_t mark, uint32_t method);             /* at one of the parent's pieces */
void swd_answer(kr_ctx *c, uint32_t page, uint32_t answer);                     /* Its parent is told; the page is not drawn any more. */
void swd_close_page(kr_ctx *c, uint32_t page);      /* It goes away by itself, once it is folded up. */
void swd_answer_and_close(kr_ctx *c, uint32_t page, uint32_t answer);
void swd_show_page(kr_ctx *c, uint32_t page);       /* It is drawn from now on, */
void swd_hide_page(kr_ctx *c, uint32_t page);       /* or not any more. */
void swd_wake_page(kr_ctx *c, uint32_t page);       /* The same, and with that it looks at the controllers, */
void swd_put_page_to_sleep(kr_ctx *c, uint32_t page);                           /* or not, while another page is over it. */
static inline int swd_is_connected(uint32_t player) { return VIEW(struct pad, PADS + (uint32_t)sizeof(struct pad) * player)->connected != 0; }

/* What the buttons do, at the bottom of the screen: so many texts, one behind the other, with a picture of the button in each */
#define CHOOSE_ACCEPT_BACK 0x8C0DC9BCu              /* three: up and down, */
void swd_set_hints(kr_ctx *c, int32_t count, uint32_t texts);
void swd_no_hints(kr_ctx *c);

/* A text that is typed letter by letter, with a sound for each (struct message in text.h) */
void swd_begin_typing(kr_ctx *c, uint32_t at, uint32_t text, int32_t x, int32_t y, uint32_t flags);
void swd_go_on_typing(kr_ctx *c, uint32_t at, uint32_t font, int32_t time);
void swd_type_on(kr_ctx *c, uint32_t at);           /* the same for one frame, in the font for lines */

/* What every page does before it draws. As long as it is new it comes and goes: returns whether it is to be seen this time. */
int swd_page_shows(kr_ctx *c, uint32_t page);
/* A page that opens over another one is there at once, so it does this instead. When it is left, that other one is told, and it
 * is gone: returns what it has to answer then. */
void swd_flicker(kr_ctx *c);
int32_t swd_leave_page(kr_ctx *c, uint32_t page);
#define TITLE_BOX 0x8C0E83A0u                       /* int16_t[4]: where its title stands */
void swd_write_title(kr_ctx *c, uint32_t text);
#define SELECT_ACCEPT_BACK 0x8C0DC1FCu              /* hints: three, */
#define ACCEPT_BACK        0x8C0DC24Cu              /* and two */
static inline void swd_set_blue(uint32_t font) {   /* its colour, as for names and headings, */
    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = 64;
    f->set_blue = 128;
}
static inline void swd_set_dark(uint32_t font) {   /* for what is not chosen, */
    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = 48;
    f->set_blue = 64;
}
static inline void swd_set_grey(uint32_t font, uint8_t much) {                 /* and for the rest: 128 is all of it */
    struct font *f = EDIT(struct font, font);
    f->set_red = f->set_green = f->set_blue = much;
}
uint32_t swd_say_in_turn(kr_ctx *c, uint32_t kit, uint32_t list);               /* a kit's sounds one after the other: bytes, 255 ends them */

/* Each vehicle but the last three has two films for how a tournament ends. */
enum { WITH_FILMS = 10 };
void swd_name_film(kr_ctx *c, uint32_t path, uint32_t vehicle, int won);        /* `path`: room for the name of its file */

#endif
