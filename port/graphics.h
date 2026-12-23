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
/* The window: how large, and either where its middle or where its corner is */
void swd_set_window(kr_ctx *c, int32_t width, int32_t height, int32_t x, int32_t y);
void swd_set_corner(kr_ctx *c, int32_t x, int32_t y);
void swd_look_from(kr_ctx *c, const matrix *from, int32_t away);                /* where the eye is, and how far from the picture */
void swd_set_views(kr_ctx *c, uint32_t views);      /* the first of so many, as VIEW_COUNT has it */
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
    uint32_t header;                                /* the header made last, */
    uint32_t made;                                  /* and for which list it is, and its size: two words */
    uint32_t unused[3];
    uint32_t pass;                                  /* what the settings say of the one that comes next (struct pass in screen.h) */
};
enum { SOLID = 0, SEE_THROUGH = 2, WITH_HOLES = 4 };         /* three of the lists */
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
enum {                                              /* what is multiplied: a new colour with `source`, the old one with `target` */
    INVERSE_ALPHA = 6, INVERSE_OTHER = 7, ALPHA = 8, OTHER = 9, ALL = 10, NONE = 11
};
void swd_describe(kr_ctx *c, uint32_t description);                     /* works out its header */
void swd_describe_texture(kr_ctx *c, uint32_t description, uint32_t texture);
void swd_make_header(kr_ctx *c, uint32_t strips, uint32_t description);

/* All that the game has, one after the other. It makes them before a match and before the menus (descriptions.c). */
#define TEXTURED_MATERIAL 0x8C1B7140u               /* for the materials of models: */
#define PLAIN_MATERIAL    0x8C1B7200u
#define MIXED_MATERIAL    0x8C1B72C0u
#define SHINY_MATERIAL    0x8C1B7380u
#define SHINE_ON_TOP      0x8C1B7440u
#define BLENDED_MATERIAL  0x8C1B7500u
#define ADDED_MATERIAL    0x8C1B75C0u
#define THROUGH_MATERIAL  0x8C1B7680u
#define THE_GROUND        0x8C1B7740u               /* for arenas: */
#define NO_TEXTURE        0x8C1B7800u
#define ROAD              0x8C1B78C0u
#define FAR_WATER         0x8C1B7980u
#define NEAR_WATER        0x8C1B7A40u
#define SECOND_TEXTURE    0x8C1B7B00u               /* what a part of a model with two textures is drawn with again */
#define OF_FONTS          0x8C1B7BC0u               /* four: of any font, and of one that covers, one that adds, one that makes darker */
#define WITH_ALPHA        0x8C1B7EC0u               /* for what is flat on the screen: */
#define FLAT_LIGHT        0x8C1B7F80u
#define PLAIN_LIGHT       0x8C1B8040u               /* without a texture */
#define IN_COLOURS        0x8C1B8100u
#define FLAT_LIGHT_TOO    0x8C1B81C0u
#define PICTURE_ON_TOP    0x8C1B8280u
#define PICTURE_BEHIND    0x8C1B8340u
#define PLAIN_LATE        0x8C1B8400u
#define PLAIN_FIRST       0x8C1B84C0u
#define GLARE             0x8C1B8580u
#define HEADER_OF(description) ((description) + 0x90u)
void swd_describe_all(kr_ctx *c);

/* `place` is where a list's next place is kept. A queue is the address of the store queue to fill next. */
uint32_t swd_open_queue(kr_ctx *c, uint32_t place);
void swd_close_queue(uint32_t place, uint32_t queue);
uint32_t swd_send_header(kr_ctx *c, uint32_t queue, const struct header *header);       /* all give the next queue */
uint32_t swd_open_strip(kr_ctx *c, uint32_t strips);                    /* with the header made last, */
uint32_t swd_send_strip_header(kr_ctx *c, uint32_t strips, uint32_t queue);     /* which can also be sent in between */
void swd_close_strip(kr_ctx *c, uint32_t strips, uint32_t queue);
void swd_send_made_header(kr_ctx *c, uint32_t strips);                  /* Kamui's own way, which closes it too */

/* ---- textures and palettes (textures.c) ------------------------------------------------------------------- */

struct texture {                                    /* what is known about one (console_picture.c) */
    uint32_t is, unknown;
    uint32_t format;                                /* of its colours, as the chip wants to know it */
    int32_t width, height;
    uint32_t bytes;
    uint32_t looks;                                 /* how it lies in memory, and how large it is for the chip */
    uint32_t address;                               /* in the chip's memory; 0: there is none */
};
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
void swd_free_last_texture(kr_ctx *c);              /* the one that was made last */
/* Descriptions to begin with: for what is solid, has holes or lets light through, and for what is flat on the screen */
void swd_describe_solid(kr_ctx *c, uint32_t description);
void swd_describe_with_holes(kr_ctx *c, uint32_t description);
void swd_describe_see_through(kr_ctx *c, uint32_t description);
void swd_describe_flat(kr_ctx *c, uint32_t description);
void swd_describe_letters(kr_ctx *c, uint32_t description, uint32_t how);       /* how: 0 and 1 cover, 2 adds, 3 darkens */
void swd_forget_textures(kr_ctx *c);                /* all of them, and the palettes */
#define PICTURE_KIND   0x8C2EFDC8u                  /* uint32_t: how the last picture is without what fills it up, if it says so */
#define PICTURE_WIDTH  0x8C2EFDD8u
#define PICTURE_HEIGHT 0x8C29FDC0u
#define PALETTE_RAM    0x8C2FBDE8u                  /* uint32_t[1024]: what the chip gets */
#define ONLY_THERE     0x8C0EB2E4u                  /* int32_t: if it is not below 0, every palette goes there, */
#define ONLY_SO_MANY   0x8C0EB2E8u                  /* and as many of its colours */
void swd_copy_colours(kr_ctx *c, int32_t to, int32_t from, int32_t count);      /* within that memory */
void swd_keep_textures(kr_ctx *c, uint32_t count);  /* So many stay when the others are freed. */
uint32_t swd_next_texture(kr_ctx *c);               /* one of the arena's or the menus', all of which are freed together */
uint32_t swd_next_palette(kr_ctx *c, int32_t colours, uint32_t *first);         /* where its colours go */
void swd_use_palettes(kr_ctx *c);
void swd_blacken_palettes(kr_ctx *c);

uint32_t swd_pack(kr_ctx *c, const argb *colour);                       /* as a vertex has it: a byte each */

void swd_fill_behind(kr_ctx *c, const uint8_t *colour);                 /* what is behind everything: blue, green, red and alpha */
/* The fog, from the next picture on: its colour and density, and how thick it is at 128 distances */
#define FOG_COLOUR_NOW  0x8C1B409Cu
#define FOG_DENSITY_NOW 0x8C1B40A0u
#define FOG_TABLE_NOW   0x8C1B3E94u                     /* uint32_t[128] */
void swd_make_fog(kr_ctx *c);                       /* from here on (sky.c) */
void swd_fog_colour(kr_ctx *c, uint32_t colour);
void swd_fog_density(kr_ctx *c, uint32_t density);                      /* in the graphics chip's own format */
void swd_fog_table(kr_ctx *c, const float *thick);                      /* 129 of them, from 0 to 1 */

/* 0x8C05DCA0: a model, from a matrix that takes it before the camera (models.c) */
void swd_draw_thing(kr_ctx *c, uint32_t thing, matrix *m);
uint32_t swd_make_model(kr_ctx *c, uint32_t kit, uint32_t shape);       /* of a shape of a kit (objects.h) */
void swd_free_model(kr_ctx *c, uint32_t model);
void swd_set_texture(kr_ctx *c, uint32_t model, uint32_t which, uint32_t texture);      /* one of its moving textures */
void swd_never_hidden(kr_ctx *c, uint32_t model);   /* From now on it is drawn over what is nearer, too. */

void swd_set_glow(kr_ctx *c, uint32_t which, uint32_t texture);         /* the picture over models that glow in one of three ways */
void swd_describe_glow(kr_ctx *c, uint32_t which);  /* works its header out again, once there are descriptions */

/* The light on models: up to four with a direction, and one that is always there */
void swd_put_lights_out(kr_ctx *c);
void swd_light_always(kr_ctx *c, uint32_t red, uint32_t green, uint32_t blue);
void swd_set_light(kr_ctx *c, uint32_t light, const vector *from, uint32_t colour);     /* three bytes: red, green and blue */
void swd_light_for_good(kr_ctx *c, uint32_t model, const matrix *to_world);     /* on a model that never moves */

void swd_draw_sky(kr_ctx *c);
void swd_draw_ground(kr_ctx *c);
void swd_draw_roads(kr_ctx *c);
void swd_begin_roads(kr_ctx *c, uint32_t kinds, uint32_t ends);                 /* before they are read (crossings.c), */
void swd_end_roads(kr_ctx *c);                      /* and when the arena is left */

/* ---- flat pictures (flat.c) ------------------------------------------------------------------------------- */

#define NEXT_ON_TOP 0x8C1B7008u                     /* float: how near the next thing is that is drawn over the picture */
struct overlay {                                    /* what is shown over a player's view */
    uint32_t unknown;
    float x, y, width, height;                      /* from the corner of the player's window */
    spot from, size;                                /* on its texture */
    float depth;
};
struct rectangle { float x, y, width, height; };     /* from the same corner */
void swd_fill_rectangle(kr_ctx *c, uint32_t description, const struct rectangle *r, uint32_t colour);
void swd_show_overlay(kr_ctx *c, uint32_t description, uint32_t texture, const struct overlay *o, uint32_t colour);
void swd_fill_overlay(kr_ctx *c, uint32_t description, const struct overlay *o, uint32_t colour);        /* without a texture */

struct picture {                                    /* on the whole screen, */
    float x, y, width, height;
    spot from;                                      /* and which part of its texture */
    float depth;
    spot size;
    uint32_t colour;
};
void swd_show_picture(kr_ctx *c, uint32_t description, uint32_t texture, const struct picture *p);
void swd_fill_late(kr_ctx *c, const struct picture *p);                         /* without a texture, among what can be seen through */
struct panel { int16_t x, y, width, height; };      /* on the screen, on top of everything: */
void swd_fill_panel(kr_ctx *c, const struct panel *p, uint32_t colour);
void swd_frame_panel(kr_ctx *c, const struct panel *p, uint32_t colour);        /* just the frame of one, a pixel wide */
#define QUIET_FOR 0x8C0E5544u                       /* int32_t: for so many frames nobody has pressed anything */
#define QUIET_TOO_LONG (4 * 60 * 60)                /* four minutes, after which the screen */
void swd_spare_the_screen(kr_ctx *c);               /* makes it darker, when nobody has pressed anything for a while */

/* What a light looks like that one looks into (glare.c): only with one view, and once all else is drawn */
void swd_show_glares(kr_ctx *c);
void swd_forget_glares(kr_ctx *c);

/* ---- what can be seen through (late.c) ------------------------------------------------------------------ */

/* This is not sent at once but kept in main memory with how near it is, and sent from far to near. */
#define LATE 0x8C0EB2A0u                            /* where the next of it goes, like a list's place */
void swd_keep(kr_ctx *c, uint32_t from, uint32_t to, float nearness);   /* a distance below zero */
/* There are two trees of it, one for each view of a picture, or for half of four. */
void swd_empty_trees(kr_ctx *c);
void swd_choose_tree(kr_ctx *c, uint32_t tree);
void swd_send_tree(kr_ctx *c, uint32_t tree);

#endif
