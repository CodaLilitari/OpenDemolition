/* OpenDemolition's port: what one sees before the menus: a slogan with its film, and the title.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "menus.h"
#include "movies.h"
#include "pointer.h"
#include "screen.h"
#include "text.h"

#define TITLE_SONG 8
#define SONG       0x8C0EBBE9u                      /* int8_t: the one that is played (music.c) */
#define ITS_BOX    0x8C0E8398u                      /* int16_t[4]: where Press Start stands */
enum { IN_THE_MIDDLE = 2, HOW_IT_STANDS = 0x4446 }; /* how a text stands in its box. Only the lowest seven bits are used. */

static void draw_only_picture(kr_ctx *c, const struct backdrop *b) {
    swd_open_picture(c);
    swd_show_backdrop(c, b);
    swd_close_picture(c);
}

/* 0x8C0614A0: one of seventeen, over the film of the company that made the game */
#define TOO_LONG_TEXT 0x8C0DBAB3u                   /* 256 bytes that the game copies and never looks at */
#define SLOGAN_FONT   0x8C0DBBB4u                   /* "Shell\\Slogan.fnt" */
#define SLOGANS       0x8C0E8354u                   /* uint32_t[17]: texts */
#define SLOGAN_BOX    0x8C0DBBC6u                   /* int16_t[4]: where it stands, */
#define FILM_BOX      0x8C0DBBCEu                   /* and the film */
#define LUXOFLUX_FILM 0x8C0DBBD8u                   /* "Movies\\Luxoflux.sfd" */
static void draw_only(kr_ctx *c, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) {
    c->r[4] = left;
    c->r[5] = top;
    c->r[6] = right;
    c->r[7] = bottom;
    CALL(0x8C0C642Cu);                              /* only these pixels of the screen are drawn */
}
void swd_show_slogan(kr_ctx *c) {
    ENTER(0x8c0614a0u);
    FRAME(300);
    uint32_t room = IN_FRAME(0);
    UNSET_ROOM(room + 256u, 44);                    /* Of the two colours below the game never sets the last byte. */
    swd_copy(c, room, TOO_LONG_TEXT, 256);
    ENTER(0x8c058820u);                             /* do nothing (nothing.c) */
    ENTER(0x8c058800u);
    uint32_t font = swd_make_font(c, swd_load(c, SLOGAN_FONT), 0);
    ENTER(0x8c05f5e0u);                             /* and nor does this. */
    uint8_t *grey = kr_port_edit(room + 256u, 4), *black = kr_port_edit(room + 260u, 4);
    grey[0] = grey[1] = grey[2] = 6;
    swd_fill_behind(c, grey);
    uint32_t which = (uint32_t)(swd_random(c) * 17) >> 15;
    for (int i = 0; i < 2; i++) {                   /* into both of the pictures that are shown in turn */
        if (i) SPEND(13);
        swd_open_picture(c);
        swd_draw_text_in_box(c, font, *VIEW(uint32_t, SLOGANS + 4u * which), kr_port_view(SLOGAN_BOX, 8), IN_THE_MIDDLE);
        swd_close_picture(c);
    }
    draw_only(c, 80, 84, 640, 395);
    swd_place_movie(c, kr_port_view(FILM_BOX, 8));
    swd_play_movie(c, LUXOFLUX_FILM);
    black[0] = black[1] = black[2] = 0;
    swd_fill_behind(c, black);
    draw_only(c, 0, 0, 640, 480);
    swd_open_picture(c);
    ENTER(0x8c05f5e0u);
    swd_close_picture(c);
    swd_free_font(c, font);
}
PORT(8c0614a0) { swd_show_slogan(c); }
PORT(8c05f5e0) { ENTER(0x8c05f5e0u); }

/* 0x8C061640: that one can press Start comes and goes, for half a minute or until somebody does. Returns whether. */
#define PRESS_START 0x8C0DBBECu                     /* "PRESS START BUTTON" */
static uint32_t wait_for_start(kr_ctx *c, int32_t frames, unsigned cycles) {
    for (int32_t i = 1;; i++) {
        swd_next_frame(c);
        uint32_t pressed = swd_look_at_controllers(c) >> 19 & 1u;
        CALL(0x8C0299D4u);                          /* the disc library has something to do as well */
        if (pressed || i > frames) return pressed;
        SPEND(cycles);
    }
}
uint32_t swd_show_title(kr_ctx *c) {
    ENTER(0x8c061640u);
    FRAME(64);
    struct backdrop *b = EDIT(struct backdrop, IN_FRAME(0));
    uint32_t resources = *VIEW(uint32_t, RESOURCES), picture = resources + *VIEW(uint32_t, resources + ITS_PICTURE);
    swd_end_to_load(c, 0);
    ENTER(0x8c058820u);
    ENTER(0x8c058800u);
    swd_load_backdrop(c, picture, 0, 0, b);
    draw_only_picture(c, b);
    ENTER(0x8c058880u);
    if (*VIEW(int8_t, SONG) != TITLE_SONG) swd_repeat_song(c, TITLE_SONG);

    uint32_t pressed = 0;
    for (int32_t times = 0;;) {
        resources = *VIEW(uint32_t, RESOURCES);
        uint32_t font = swd_make_font(c, resources + *VIEW(uint32_t, resources + FONT_OF_TITLE), 1);
        CALL(0x8C0299D4u);
        swd_open_picture(c);
        swd_show_backdrop(c, b);
        struct font *f = EDIT(struct font, font);
        f->set_red = f->set_green = 128;
        f->set_blue = 117;
        swd_draw_text_in_box(c, font, PRESS_START, kr_port_view(ITS_BOX, 8), HOW_IT_STANDS);
        swd_escape_does(ENDS_THE_GAME);
        swd_close_picture(c);
        swd_free_font_only(c, font);
        times++;
        if (!pressed) pressed = wait_for_start(c, 44, 17);
        CALL(0x8C0299D4u);
        draw_only_picture(c, b);
        if (!pressed) pressed = wait_for_start(c, 14, 18);
        if (pressed || times > 29) break;
        SPEND(109);
    }
    swd_free(c, 0);
    swd_free_backdrop(c, b->texture);
    return pressed;
}
PORT(8c061640) { c->r[0] = swd_show_title(c); }

/* 0x8C061800: the same picture with some text, while the game does something else. `font`: 0 is the title's, and so on */
#define RESOURCE_FILE 0x8C0DBC00u                   /* "Shell\\Resource.tbl" */
void swd_show_only_text(kr_ctx *c, uint32_t text, uint32_t which) {
    ENTER(0x8c061800u);
    FRAME(328);
    uint32_t lines = IN_FRAME(0);
    struct backdrop *b = EDIT(struct backdrop, lines + 256u);
    uint32_t before = *VIEW(uint32_t, RESOURCES), picture = before + *VIEW(uint32_t, before + ITS_PICTURE);
    swd_end_to_load(c, 0);
    ENTER(0x8c058820u);
    ENTER(0x8c058800u);
    if (!before) {                                  /* The picture above would be from nowhere then. It never happens. */
        uint32_t file = swd_load(c, RESOURCE_FILE);
        *EDIT(uint32_t, RESOURCES) = file;
    }
    uint32_t resources = *VIEW(uint32_t, RESOURCES);
    uint32_t font = swd_make_font(c, resources + *VIEW(uint32_t, resources + FONT_OF_TITLE + 4u * which), 1);
    struct font *f = EDIT(struct font, font);
    f->align = IN_THE_MIDDLE;
    swd_load_backdrop(c, picture, 0, 0, b);
    swd_open_picture(c);
    swd_show_backdrop(c, b);
    const int16_t *box = kr_port_view(ITS_BOX, 8);
    int32_t count = (int32_t)swd_break_lines(c, f, text, lines, 576);
    int32_t line = VIEW(struct font_file, f->file)->line;
    swd_draw_text_at(c, font, lines, box[0] + box[2] / 2, box[1] + (box[3] - count * line) / 2);
    swd_free_font_only(c, font);
    if (!before) {
        swd_free(c, *VIEW(uint32_t, RESOURCES));
        *EDIT(uint32_t, RESOURCES) = before;
    }
    ENTER(0x8c058820u);
    swd_close_picture(c);
    swd_free_backdrop(c, b->texture);
}
PORT(8c061800) { swd_show_only_text(c, c->r[4], c->r[5]); }
