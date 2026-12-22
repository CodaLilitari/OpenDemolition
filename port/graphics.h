/* OpenDemolition's port: how the game draws (graphics.c, late.c).
 *
 * The game describes a polygon to Kamui, Sega's graphics library, which makes the tile accelerator's
 * header from that. The game then sends it and the vertices itself, through the SH-4's store queues.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_GRAPHICS_H
#define SWD_GRAPHICS_H

#include "maths.h"

#include <stddef.h>

typedef struct { float x, y; } spot;                /* on the screen, or on a texture */
typedef struct { float a, r, g, b; } argb;          /* a colour, each part from 0 to 1 unless it says otherwise */

/* ---- the camera -------------------------------------------------------------------------------------- */

#define CAMERA      0x8C20BF74u                     /* matrix: from the camera's directions to the world's */
#define VIEW_MATRIX 0x8C20C03Cu                     /* and from the world to the picture */

/* The part of the screen that a player's view is drawn in. A thing appears where the line from the eye to it goes
 * through this, `distance` pixels away. */
#define VIEW_COUNT 0x8C0E5400u                      /* uint32_t: 0 if the screen is one picture, 1 if it has two parts, 3 with four */
#define WINDOW 0x8C1E879Cu
struct window {
    float width, height, distance;
    spot middle, corner;
    float half_width, half_height, unknown;
    float wide, high;                               /* how far to the side something still shows, for each unit of distance */
};

/* A matrix for the SH-4 to put points on the screen with. It gives for each point its scale, its distance, its x
 * and its y; the last two still have to be divided by the first. */
typedef struct { float m[16]; } lens;
#define FAR_AWAY (1.0f / 512.0f)                    /* the scale of a distance: windows are 512 pixels away */
void swd_make_lens(const matrix *m, lens *result);
static inline void swd_through(const lens *l, const vector *v, float *seen) {
    for (int i = 0; i < 4; i++) seen[i] = l->m[i] * v->x + l->m[4 + i] * v->y + l->m[8 + i] * v->z + l->m[12 + i];
}

int swd_visible(kr_ctx *c, const vector *place, float radius);

/* The matrix the SH-4 multiplies vectors by is in its second bank of floats (XMTRX), and stays there
 * from one routine to the next. This is one of the four sums: x, y, z and 1 times column `n`. */
static inline float turned(const kr_ctx *c, int n, float x, float y, float z) {
    return kr_xf(c, n) * x + kr_xf(c, n + 4) * y + kr_xf(c, n + 8) * z + kr_xf(c, n + 12);
}

/* ---- what is sent ------------------------------------------------------------------------------------- */

/* A vertex as the tile accelerator takes it. What is not written keeps what the store queue had. */
struct vertex {
    uint32_t control;                               /* VERTEX, or LAST_VERTEX at the end of a strip */
    float x, y, depth;                              /* on the screen; the depth is 1 over the distance */
    union { uint32_t packed; spot at; } texture;    /* 16 bits for each of u and v, or two floats */
    uint32_t colour, added;
};
_Static_assert(sizeof(struct vertex) == 32, "a vertex");
#define VERTEX      0xE0000000u
#define LAST_VERTEX 0xF0000000u

struct header { uint32_t words[4]; };               /* of a polygon; four more words are all ones */

/* The game draws into five lists, one for each kind of polygon. */
#define STRIPS 0x8C1B8640u
struct strips {
    uint32_t places;                                /* where the next block of each list goes */
    uint32_t header;                                /* the header Kamui made, */
    uint32_t made;                                  /* and for which list it is, and its size: two words */
};
enum { SOLID = 0, SEE_THROUGH = 2 };                /* two of the lists */
static inline uint32_t place_in(int list) { return VIEW(struct strips, STRIPS)->places + 4u * (uint32_t)list; }

struct description {                                /* of a polygon; `set` says which fields count */
    uint32_t set;
    uint32_t kind, list, colour, short_places;      /* for the header's first word */
    uint32_t depth_test, culling, unknown, shading, volume, no_depth_write;             /* its second */
    uint32_t blend_source, blend_target, source_second, target_second, fog;             /* its third */
    uint32_t offset_colour, alpha, no_texture_alpha, clamp, flip, filter, super_sample;
    uint32_t mipmap_bias, texture_effect, colour_clamp;
    int32_t palette;                                /* its fourth: which sixteen colours */
    uint32_t texture;
    argb face, unknown_too;                         /* the colour of a sprite, among others */
    struct header header;                           /* what Kamui makes of it, */
    uint32_t more_header[4], unknown_b0[3];         /* and more of that for other kinds */
    uint32_t always_2;
};
_Static_assert(offsetof(struct description, header) == 0x90 && sizeof(struct description) == 192, "a polygon's description");
void swd_describe(kr_ctx *c, uint32_t description);                     /* works out its header */
void swd_describe_texture(kr_ctx *c, uint32_t description, uint32_t texture);
void swd_make_header(kr_ctx *c, uint32_t strips, uint32_t description);

/* `place` is where a list's next place is kept. A queue is the address of the store queue to fill next. */
uint32_t swd_open_queue(kr_ctx *c, uint32_t place);
void swd_close_queue(uint32_t place, uint32_t queue);
uint32_t swd_send_header(kr_ctx *c, uint32_t queue, const struct header *header);       /* all give the next queue */
uint32_t swd_open_strip(kr_ctx *c, uint32_t strips);                    /* with the header made last, */
uint32_t swd_send_strip_header(kr_ctx *c, uint32_t strips, uint32_t queue);     /* which can also be sent in between */
void swd_close_strip(kr_ctx *c, uint32_t strips, uint32_t queue);
void swd_send_made_header(kr_ctx *c, uint32_t strips);                  /* Kamui's own way, which closes it too */

/* ---- textures and palettes (textures.c) ------------------------------------------------------------------- */

struct texture { uint32_t unknown[2], kind; int32_t width, height; uint32_t unknown_too[2], address; };        /* Kamui's own */
struct picture_in_file {
    uint32_t pixels, words, width, height, kind;
    uint32_t palette;                               /* which colour it begins with, if it has one */
};
/* Reads the chunks of a file, as many bytes as there are. Returns how many pictures it found, and tells of each. */
uint32_t swd_pictures_in(kr_ctx *c, uint32_t file, uint32_t result, int32_t bytes);
void swd_first_picture_in(kr_ctx *c, uint32_t file, uint32_t result);
/* The same, and loads them: puts the address of each struct texture into `textures`. A palette's first colour goes to
 * `palette`, how many it has to `colours`. */
uint32_t swd_load_pictures(kr_ctx *c, uint32_t file, int32_t bytes, uint32_t palette, uint32_t colours, uint32_t textures);
void swd_load_texture(kr_ctx *c, uint32_t texture, uint32_t pixels, uint32_t kind, uint32_t width, uint32_t height);
void swd_free_texture(kr_ctx *c, uint32_t texture);
void swd_describe_with_holes(kr_ctx *c, uint32_t description);                  /* something to begin with, for what is solid */
uint32_t swd_next_texture(kr_ctx *c);               /* one of the arena's or the menus', all of which are freed together */
uint32_t swd_next_palette(kr_ctx *c, int32_t colours, uint32_t *first);         /* where its colours go */

uint32_t swd_pack(kr_ctx *c, const argb *colour);                       /* as a vertex has it: a byte each */

void swd_fog_colour(kr_ctx *c, uint32_t colour);
void swd_fog_density(kr_ctx *c, uint32_t density);                      /* in the graphics chip's own format */
void swd_fog_table(kr_ctx *c, const float *thick);                      /* 129 of them, from 0 to 1 */

/* 0x8C05DCA0: a model, from a matrix that takes it before the camera (models.c) */
void swd_draw_thing(kr_ctx *c, uint32_t thing, matrix *m);
uint32_t swd_make_model(kr_ctx *c, uint32_t kit, uint32_t shape);       /* of a shape of a kit (objects.h) */
void swd_free_model(kr_ctx *c, uint32_t model);
void swd_set_texture(kr_ctx *c, uint32_t model, uint32_t which, uint32_t texture);      /* one of its moving textures */

void swd_set_glow(kr_ctx *c, uint32_t which, uint32_t texture);         /* the picture over models that glow in one of three ways */

/* The light on models: up to four with a direction, and one that is always there */
void swd_light_always(kr_ctx *c, uint32_t red, uint32_t green, uint32_t blue);

void swd_draw_sky(kr_ctx *c);
void swd_draw_ground(kr_ctx *c);
void swd_draw_roads(kr_ctx *c);

/* ---- flat pictures (flat.c) ------------------------------------------------------------------------------- */

#define NEXT_ON_TOP 0x8C1B7008u                     /* float: how near the next thing is that is drawn over the picture */
struct overlay {                                    /* what is shown over a player's view */
    uint32_t unknown;
    float x, y, width, height;                      /* from the corner of the player's window */
    spot from, size;                                /* on its texture */
    float depth;
};
void swd_show_overlay(kr_ctx *c, uint32_t description, uint32_t texture, const struct overlay *o, uint32_t colour);
void swd_fill_overlay(kr_ctx *c, uint32_t description, const struct overlay *o, uint32_t colour);        /* without a texture */

/* ---- what can be seen through (late.c) ------------------------------------------------------------------ */

/* This is not sent at once but kept in main memory with how near it is, and sent from far to near. */
#define LATE 0x8C0EB2A0u                            /* where the next of it goes, like a list's place */
void swd_keep(kr_ctx *c, uint32_t from, uint32_t to, float nearness);   /* a distance below zero */

#endif
