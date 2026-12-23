/* OpenDemolition's port: movies. A library of CRI's plays them from the disc and draws them with the graphics chip, a picture of
 * the game's own for each of theirs. It wants the CPU's cache as a cache, of which the game uses half as memory otherwise.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "movies.h"
#include "controllers.h"
#include "disc.h"
#include "frame.h"
#include "screen.h"
#include "sound.h"
#include "text.h"

/* ---- how it is shown ------------------------------------------------------------------------------------------------------------- */

struct place { int16_t x, y, width, height; };      /* on the screen; the movie's own size if the width is below 1 */
#define PLACE      0x8C0EB2F8u

/* 0x8C0BE540 and 0x8C0BE560 */
static void anywhere(kr_ctx *c) {
    ENTER(0x8c0be540u);
    *EDIT(struct place, PLACE) = (struct place){0, 0, -1, -1};
}
PORT(8c0be540) { anywhere(c); }
void swd_place_movie(kr_ctx *c, const int16_t *place) {
    ENTER(0x8c0be560u);
    memcpy(kr_port_edit(PLACE, 8), place, 8);
}
PORT(8c0be560) { swd_place_movie(c, kr_port_view(c->r[4], 8)); }

/* ---- a picture ---------------------------------------------------------------------------------------------------------------------- */

#define PICTURES   0x8C2FDDECu                      /* uint32_t[2]: Kamui's numbers for the last two */
enum { WAITS_TO_BE_DRAWN = 102 };

/* 0x8C0BE5C0 and 0x8C0BE680 */
static void open_picture(kr_ctx *c) {
    ENTER(0x8c0be5c0u);
    FRAME(48);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    swd_begin_pass(c);
    CALL(0x8C02B746u);                              /* The library asks the controllers for their next reading. */
    swd_cut_to_window(c, 37);
}
PORT(8c0be5c0) { open_picture(c); }
static void close_picture(kr_ctx *c) {
    ENTER(0x8c0be680u);
    FRAME(12);
    swd_end_pass(c);
    swd_begin_pass(c);
    if (*VIEW(uint32_t, MOVIE_WITH_TEXT)) swd_send_tree(c, 0);
    swd_end_pass(c);
    uint32_t *pictures = kr_port_edit(PICTURES, 8);
    pictures[1] = pictures[0];
    c->r[4] = 0;
    CALL(0x8C0C1F28u);
    pictures[0] = c->r[0];
    c->r[4] = SETTINGS;
    CALL(0x8C0C203Cu);
    swd_empty_trees(c);
}
PORT(8c0be680) { close_picture(c); }

/* 0x8C0BE400: three empty ones, so that nothing of before is left anywhere */
static void show_nothing(kr_ctx *c) {
    ENTER(0x8c0be400u);
    FRAME(12);
    for (int i = 0; i < 3; i++) {
        open_picture(c);
        close_picture(c);
    }
}
PORT(8c0be400) { show_nothing(c); }

/* 0x8C0BE580: until the one before the last is being drawn */
static void wait_for_picture(kr_ctx *c) {
    ENTER(0x8c0be580u);
    FRAME(16);
    for (;;) {
        c->r[4] = *VIEW(uint32_t, PICTURES + 4u);
        CALL(0x8C0C3C4Cu);
        if (c->r[0] != WAITS_TO_BE_DRAWN) return;
        CALL(0x8C0C6E30u);                          /* Kamui waits for a vertical blank. */
        SPEND(8);
    }
}
PORT(8c0be580) { wait_for_picture(c); }

/* ---- the CPU's cache ------------------------------------------------------------------------------------------------------------------ */

#define CACHE_CONTROL 0xFF00001Cu
enum { HALF_IS_MEMORY = 0x20 };
static void write_cache_back(kr_ctx *c) { CALL(0x8C02DD78u); }
static void set_cache(kr_ctx *c, uint32_t how) {    /* The library's own routine for it, past the cache */
    c->r[4] = how;
    CALL(0xAC02D534u);
}

/* 0x8C0BE4E0, called past the cache too, by 0x8C0BE520 */
static void take_all_as_cache(kr_ctx *c) {
    ENTER(0x8c0be4e0u);
    FRAME(12);
    write_cache_back(c);
    set_cache(c, 0x105);
    uint32_t control = kr_read32(c, CACHE_CONTROL);
    kr_write32(c, CACHE_CONTROL, control & ~(uint32_t)HALF_IS_MEMORY);
    write_cache_back(c);
}
PORT(8c0be4e0) { take_all_as_cache(c); }
static void begin_cache(kr_ctx *c) {
    ENTER(0x8c0be520u);
    FRAME(4);
    take_all_as_cache(c);
}
PORT(8c0be520) { begin_cache(c); }
static void end_cache(kr_ctx *c) {
    write_cache_back(c);
    set_cache(c, 0x121);
    uint32_t control = kr_read32(c, CACHE_CONTROL);
    kr_write32(c, CACHE_CONTROL, control | HALF_IS_MEMORY);
    write_cache_back(c);
}

/* ---- playing one ----------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0BE480: what the library calls if something is wrong. The game stops here, if a debugger is there to see it. */
#define ERRORS 0x8C0EB2F4u                          /* uint32_t: how many */
PORT(8c0be480) {
    ENTER(0x8c0be480u);
    ++*EDIT(uint32_t, ERRORS);
    kr_trapa(c, 0, 0x8C0BE488u);
}

struct settings {                                   /* what the library is told about a movie */
    uint32_t kind, bits_per_second, width, height;  /* as much as it can be, at most */
    uint32_t pictures;                              /* how many it can have ready ahead */
    uint32_t work_area, work_bytes;
    uint32_t unused[2];
};
/* A movie is an object: the address of its class comes first, and there these routines are, among others. */
enum { ENDS = 0x14, STARTS = 0x18, STOPS = 0x1C, HOW_IS_IT = 0x20, SET_VOLUME = 0x2C };
enum { IS_OVER = 3, HAS_FAILED = 4 };               /* what HOW_IS_IT can say */
static uint32_t tell(kr_ctx *c, uint32_t movie, uint32_t what, uint32_t argument) {
    c->r[4] = movie;
    c->r[5] = argument;
    CALL(*VIEW(uint32_t, *VIEW(uint32_t, movie) + what));
    return c->r[0];
}
static void put_in_place(kr_ctx *c, uint32_t movie) {
    const struct place *p = VIEW(struct place, PLACE);
    c->r[4] = movie;
    kr_setf(c, 4, p->x);
    kr_setf(c, 5, p->y);
    CALL(0x8C012208u);
    c->r[4] = movie;
    kr_setf(c, 4, p->width);
    kr_setf(c, 5, p->height);
    CALL(0x8C012254u);
}
static void set_brightness(kr_ctx *c, uint32_t movie, float brightness) {
    c->r[4] = movie;
    kr_setf(c, 4, brightness);
    CALL(0x8C01233Cu);
}
static float logarithm(kr_ctx *c, float x) {
    kr_setf(c, 4, x);
    CALL(0x8C0CD21Cu);
    return kr_f(c, 0);
}

#define VOLUME     0x8C2FDDF8u                      /* int32_t: a hundred for each decibel */
#define FONT       0x8C2FDDE8u                      /* uint32_t: struct font */
#define NOT_CACHED 0x8C0EB304u                      /* uint32_t: what late.c keeps need not be written back */
#define PRESS_START 0x8C0DF0E4u

/* 0x8C0BE700: until it is over or somebody presses A or Start */
static void play(kr_ctx *c, uint32_t name) {
    ENTER(0x8c0be700u);
    FRAME(72);
    float loud = logarithm(c, (float)*VIEW(int16_t, FOR_MUSIC) * (1.0f / 16383.0f));
    float ten = logarithm(c, 10.0f);
    *EDIT(int32_t, VOLUME) = whole(loud * 1000.0f / ten);
    *EDIT(uint32_t, NOT_CACHED) = 1;
    memset(kr_port_edit(PICTURES, 8), 0, 8);
    swd_let_stay(c, 1);
    uint32_t settings = IN_FRAME(0);
    struct settings *s = EDIT(struct settings, settings);
    *s = (struct settings){.kind = 1, .bits_per_second = 0x384000, .width = 320, .height = 480,
                           .pictures = *VIEW(uint32_t, MOVIE_IS_LONG) ? 10 : 8};
    c->r[4] = settings;
    CALL(0x8C012A7Eu);
    s->work_bytes = c->r[4] = c->r[0];
    CALL(0x8C0C14A0u);
    s->work_area = c->r[0];
    if (!s->work_area) kr_trapa(c, 0, 0x8C0BE7B4u);
    c->r[4] = settings;
    CALL(0x8C010B50u);
    uint32_t movie = c->r[0];
    if (!movie) kr_trapa(c, 0, 0x8C0BE7C2u);
    tell(c, movie, STARTS, name);
    put_in_place(c, movie);
    set_brightness(c, movie, 1.0f);
    for (;;) {
        CALL(0x8C011F80u);                          /* The library begins its part of a picture, */
        open_picture(c);
        CALL(0x8C01015Cu);                          /* reads on, */
        tell(c, movie, SET_VOLUME, *VIEW(uint32_t, VOLUME));
        if (VIEW(struct place, PLACE)->width > 0) put_in_place(c, movie);
        set_brightness(c, movie, 1.0f);
        CALL(0x8C011FDCu);                          /* and ends it */
        if (*VIEW(uint32_t, MOVIE_WITH_TEXT) && *VIEW(uint32_t, BLANKS) & 0x60u)
            swd_draw_text_in_window(c, *VIEW(uint32_t, FONT), PRESS_START, 320, 420);
        close_picture(c);
        uint32_t how = tell(c, movie, HOW_IS_IT, 0);
        uint32_t held = swd_look_at_controllers(c);
        if (held & (PRESSED(BUTTON_A) | PRESSED(BUTTON_START)) || how == IS_OVER || how == HAS_FAILED) break;
        wait_for_picture(c);
        SPEND(86);
    }
    tell(c, movie, STOPS, 0);
    tell(c, movie, SET_VOLUME, (uint32_t)-999);
    tell(c, movie, ENDS, 0);
    c->r[4] = s->work_area;
    CALL(0x8C0C156Cu);
    *EDIT(uint32_t, NOT_CACHED) = 0;
}
PORT(8c0be700) { play(c, c->r[4]); }

/* 0x8C0BE9A0, through 0x8C0BEBC0 */
#define TELEVISION_KIND 0x8C0EBBA8u                 /* uint32_t: which kind goes to the television (start.c) */
#define ROOT_FOLDER  0x8C0DF0F8u                    /* "\" */
static void play_from(kr_ctx *c, uint32_t path) {
    ENTER(0x8c0be9a0u);
    FRAME(224);
    uint32_t init = IN_FRAME(0), name = init + 32u, folder = init + 64u;
    if (*VIEW(uint32_t, MOVIE_WITH_TEXT)) {
        uint32_t resources = *VIEW(uint32_t, MOVIE_RESOURCES);
        uint32_t font = swd_make_font(c, resources + *VIEW(uint32_t, resources + 8u), 1);
        *EDIT(uint32_t, FONT) = font;
    }
    swd_next_frame(c);
    swd_stop_music(c);
    swd_next_frame(c);
    swd_take_apart(c, path, folder, name);
    swd_go_to_folder(c, folder);
    uint32_t before = swd_block(c);
    begin_cache(c);
    swd_unblock(c, before);
    show_nothing(c);
    show_nothing(c);
    uint32_t *how = kr_port_edit(init, 32);
    memset(how, 0, 32);
    how[0] = *VIEW(uint32_t, TELEVISION_KIND);
    how[1] = 3;
    how[2] = 1;
    how[3] = 2;
    c->r[4] = init;
    CALL(0x8C01259Au);                              /* begins that library */
    c->r[4] = STRIPS;
    CALL(0x8C0107FAu);
    c->r[4] = 0x8C0BE480u;
    c->r[5] = 0;
    CALL(0x8C010162u);
    play(c, name);
    CALL(0x8C01272Au);                              /* and ends it */
    if (*VIEW(uint32_t, ANYONE_HOLDS) & (PRESSED(BUTTON_A) | PRESSED(BUTTON_START))) show_nothing(c);
    swd_draw_only(c, 0, 0, 2, 2);
    show_nothing(c);
    show_nothing(c);
    before = swd_block(c);
    end_cache(c);
    swd_unblock(c, before);
    swd_let_stay(c, 1);
    anywhere(c);
    swd_draw_only(c, 0, 0, 640, 480);
    swd_go_to_folder(c, ROOT_FOLDER);
    if (*VIEW(uint32_t, MOVIE_WITH_TEXT)) {
        swd_free_font_only(c, *VIEW(uint32_t, FONT));   /* Its file is among the menus'. */
        *EDIT(uint32_t, FONT) = 0;
    }
}
PORT(8c0be9a0) { play_from(c, c->r[4]); }
void swd_play_movie(kr_ctx *c, uint32_t path) {
    ENTER(0x8c0bebc0u);
    FRAME(4);
    play_from(c, path);
}
PORT(8c0bebc0) { swd_play_movie(c, c->r[4]); }
