/* OpenDemolition's port: text on the screen (text.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_TEXT_H
#define SWD_TEXT_H

#include "graphics.h"

struct letter { uint8_t u, v, width, advance; int8_t bearing; };
struct font_file {
    uint32_t texture;                               /* how far behind this it begins */
    uint8_t letters, first;                         /* how many, and which byte the first one is */
    uint8_t height, line;                           /* of a letter, and from one line to the next */
    struct letter letter[];
};
struct font {
    struct header header;                           /* for its sprites, */
    uint8_t blue, green, red, alpha;                /* with their colour */
    uint32_t added, unused[2];
    uint32_t file;
    int16_t width, height;                          /* of its texture */
    uint8_t set_red, set_green, set_blue, set_alpha;        /* the colour as the game sets it: 128 is all of it */
    uint16_t tab;
    uint8_t align, flags;
    uint32_t kind;                                  /* how it mixes with what is there, and one bit more */
    uint32_t texture[8];                            /* for Kamui */
};
_Static_assert(sizeof(struct letter) == 5 && sizeof(struct font) == 84, "a font");

#define TEXT_TOP  0x8C0E559Cu                       /* float: nothing of a letter shows above this */
#define MAIN_FONT 0x8C1E8C14u                       /* uint32_t: struct font, the one for almost everything */
uint32_t swd_make_font(kr_ctx *c, uint32_t file, uint32_t kind);
/* In a box: x, y, width, height. `how`: 0 left, 1 right, 2 in the middle, 4 at its bottom, 8 half way down, 64 with a shadow */
void swd_draw_text_in_box(kr_ctx *c, uint32_t font, uint32_t text, const int16_t *box, uint32_t how);
void swd_draw_text_in_window(kr_ctx *c, uint32_t font, uint32_t text, int32_t x, int32_t y);          /* in the menus */
void swd_write(kr_ctx *c, uint32_t font, uint32_t text, const int16_t *box, uint32_t how);      /* the same, for menus */
void swd_set_opacity(kr_ctx *c, uint32_t font, uint32_t alpha);                 /* up to 255 */
void swd_free_font(kr_ctx *c, uint32_t font);                                   /* and its file, */
void swd_free_font_only(kr_ctx *c, uint32_t font);                              /* or without that */
void swd_double_font(kr_ctx *c, uint32_t font);                                 /* makes it twice as large on the screen */
void swd_draw_text_at(kr_ctx *c, uint32_t font, uint32_t text, int32_t x, int32_t y);
uint32_t swd_line_width(kr_ctx *c, const struct font *f, uint32_t text);       /* of the first line of a text, or */
uint32_t swd_width_ahead(kr_ctx *c, const struct font *f, uint32_t text);      /* up to anything but letters and colours */
/* For the mouse (pointer.h), and not a thing that the game does, so it takes no time: how wide the last line of a text is, and in
 * `behind` how much of that comes after its last comma, or 0 if there is none */
int32_t swd_last_line_width(const struct font *f, uint32_t text, int32_t *behind);
enum { IN_PAIRS = 4 };                              /* flags of a font: its places and widths are in pairs of pixels */
static inline int32_t swd_line_height(const struct font *f) {
    int32_t line = VIEW(struct font_file, f->file)->line;
    return f->flags & IN_PAIRS ? line >> 1 : line;
}
/* Breaks a text into lines of a width. Returns how many it became. */
uint32_t swd_break_lines(kr_ctx *c, const struct font *f, uint32_t text, uint32_t result, int32_t width);

/* A message that is typed letter by letter */
struct message {
    int16_t left;                                   /* for how much longer it shows; it fades out at the end */
    int16_t typed;                                  /* four for each letter */
    int16_t x, y;
    uint8_t flags;
    uint8_t unused[3];
    uint8_t text[];
};
enum { CENTRED = 1, NO_FADING = 2, ON_SCREEN = 8 };     /* flags: each line, it does not fade, and not counted from a window */
void swd_begin_message(kr_ctx *c, uint32_t at, uint32_t text, int32_t x, int32_t y, uint32_t flags);
/* Shows it as far as it is typed, so many ticks later. Returns 0 once it is over. */
uint32_t swd_show_message(kr_ctx *c, uint32_t at, uint32_t font, int32_t time);

#endif
