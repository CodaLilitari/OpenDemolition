/* OpenDemolition's port: what a model is made of (models.c, kits.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MODELS_H
#define SWD_MODELS_H

#include "graphics.h"

struct shape {
    uint32_t flags;
    uint32_t part_count, parts;                     /* addresses of struct part */
    uint32_t point_room;                            /* for so many of them: at least one more than there are if that is odd */
    uint32_t point_count, points;
    uint32_t normals;                               /* vector, one for each point */
    uint32_t lights;                                /* argb for each, if that never changes */
    uint32_t unknown_too[3];                        /* for skins (scene.c) */
    uint32_t materials;
    uint32_t lamps;                                 /* struct lamp, or none */
    uint8_t unknown_three, unknown_four[3];
    uint32_t radius;                                /* float */
};
enum { OF_SKIN = 1, OF_BONE = 2, OWN_LIGHT = 0xC0 };        /* flags of a shape */
struct part {
    uint16_t material;                              /* 12 bits */
    uint16_t strip_count;
    uint32_t strips;                                /* for each: a word, the number of its points, and those */
    uint32_t unknown[3];
    uint32_t places;                                /* on the texture: 32 bits for each point of each strip */
    uint32_t unknown_too;
};
struct material {
    struct header header, header_too;               /* the second if it has two textures, else all ones */
    uint32_t unknown[4];
    argb colour;
    argb shine;                                     /* how strong the reflection is */
    uint16_t texture_too, unknown_too;
    float strength;                                 /* of what can be seen through */
    uint16_t moving, texture;                       /* which of the model's moving textures it has; its texture */
    uint32_t flags;
};
enum {                                              /* flags of a material */
    SHINY_TOO = 0x100, SHINY = 0x200, TEXTURED = 0x40, UNLIT = 0x400, TEXTURE_MOVES = 0x10000,
    ADDED = 0x800, BLENDED = 0x1000, MIXED = 0x4000, THROUGH = 0x9800
};

/* Memory for the points of a model with many of them, once */
void swd_make_store(kr_ctx *c);

/* The headers for what is shiny */
#define SHINE_HEADER    0x8C1B60D4u                 /* struct header: for all of it, */
#define GLOW_HEADER     0x8C1B6218u                 /* in a colour of its own, */
#define SHINE_ON_HEADER 0x8C1B7110u                 /* and on top of something else, or a changing glow */

#endif
