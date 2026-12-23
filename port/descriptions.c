/* OpenDemolition's port: how each kind of polygon is drawn. The game makes all of these descriptions one after the other,
 * before a match and before the menus: it begins with one of a few and changes what is different.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "graphics.h"
#include "loading.h"
#include "models.h"

/* What can be changed. The number is that of its bit in a description's `set`: Kamui looks at nothing else then. */
enum field {
    DEPTH_TEST = 0, CULLING = 1, SHADING = 3, NO_DEPTH_WRITE = 5, SOURCE = 6, TARGET = 7, FOG = 8, OFFSET_COLOUR = 9, HAS_ALPHA = 10,
    NO_TEXTURE_ALPHA = 11, CLAMPED = 12, FILTER = 14, MIPMAP_BIAS = 16, EFFECT = 17, WHICH_PALETTE = 19, LIST = 21, SHORT_PLACES = 23,
};
static const uint8_t places[] = {
    [DEPTH_TEST] = offsetof(struct description, depth_test),
    [CULLING] = offsetof(struct description, culling),
    [SHADING] = offsetof(struct description, shading),
    [NO_DEPTH_WRITE] = offsetof(struct description, no_depth_write),
    [SOURCE] = offsetof(struct description, blend_source),
    [TARGET] = offsetof(struct description, blend_target),
    [FOG] = offsetof(struct description, fog),
    [OFFSET_COLOUR] = offsetof(struct description, offset_colour),
    [HAS_ALPHA] = offsetof(struct description, alpha),
    [NO_TEXTURE_ALPHA] = offsetof(struct description, no_texture_alpha),
    [CLAMPED] = offsetof(struct description, clamp),
    [FILTER] = offsetof(struct description, filter),
    [MIPMAP_BIAS] = offsetof(struct description, mipmap_bias),
    [EFFECT] = offsetof(struct description, texture_effect),
    [WHICH_PALETTE] = offsetof(struct description, palette),
    [LIST] = offsetof(struct description, list),
    [SHORT_PLACES] = offsetof(struct description, short_places),
};
struct change { uint8_t field, value; };

static void set_fields(uint32_t description, const struct change *to, size_t count) {
    uint32_t set = 0;
    for (size_t i = 0; i < count; i++) {
        *EDIT(uint32_t, description + places[to[i].field]) = to[i].value;
        set |= 1u << to[i].field;
    }
    EDIT(struct description, description)->set = set;
}
#define SET(description, ...) do {                                              \
        const struct change to[] = {__VA_ARGS__};                               \
        set_fields(description, to, sizeof to / sizeof *to);                    \
    } while (0)
#define CHANGE(description, ...) do {                                           \
        SET(description, __VA_ARGS__);                                          \
        swd_describe(c, description);                                           \
    } while (0)

enum { NO_FOG = 2, WITH_FOG = 0, EVERY_SIDE = 0, BACK_ONLY = 3, FLAT = 1, SMOOTH = 3 };
enum { IF_NEARER = 6, ALWAYS = 7 };                 /* or as near */
enum { COLOURED_TOO = 3, REPLACED = 0 };            /* what a texture does with the colour of a vertex */

/* The same header can be in more than one place, with all ones after it. */
static void put_header(uint32_t to) {
    uint32_t *words = kr_port_edit(to, 32);
    memcpy(words, VIEW(struct header, VIEW(struct strips, STRIPS)->header), sizeof(struct header));
    memset(words + 4, 0xFF, 16);
}

static void set_texture(uint32_t description, uint32_t texture) { EDIT(struct description, description)->texture = texture; }

/* ---- all of them --------------------------------------------------------------------------------------------------------------- */

#define WATER_PALETTE   0x8C1B60C8u                 /* int32_t: the first colour of the pictures that every arena uses, */
#define WATER_TEXTURE   0x8C1B6260u                 /* and the first of these: struct texture */
#define SHINE_TEXTURE   0x8C1B60C0u
#define MIRROR_TEXTURE  0x8C0E55A4u                 /* what is mirrored in shiny things: the picture behind an arena */
#define MIRROR_PALETTE  0x8C1F9AB0u
#define HAS_BEHIND      0x8C0E4CB0u                 /* int32_t: if the arena's colour behind everything is to be seen */

/* 0x8C04DD60 */
void swd_describe_all(kr_ctx *c) {
    ENTER(0x8c04dd60u);
    FRAME(52);
    c->r[4] = 3;
    CALL(0x8C0C3A2Cu);                              /* Palettes have 32 bits for each colour. */
    swd_use_palettes(c);
    c->r[4] = 255;
    CALL(0x8C0C4EA4u);                              /* for a kind of picture with alpha in it, which this game has not */

    static const uint32_t like_these[] = {
        TEXTURED_MATERIAL, PLAIN_MATERIAL, MIXED_MATERIAL, SHINY_MATERIAL, SHINE_ON_TOP, BLENDED_MATERIAL, ADDED_MATERIAL, THROUGH_MATERIAL,
    };
    for (size_t i = 0; i < sizeof like_these / sizeof *like_these; i++) swd_describe_with_holes(c, like_these[i]);
    swd_describe_see_through(c, SECOND_TEXTURE);
    swd_describe_solid(c, THE_GROUND);
    swd_describe_solid(c, NO_TEXTURE);
    swd_describe_solid(c, ROAD);
    swd_describe_with_holes(c, NEAR_WATER);
    swd_describe_with_holes(c, FAR_WATER);

    CHANGE(NO_TEXTURE, {SHADING, FLAT}, {FOG, WITH_FOG}, {CULLING, EVERY_SIDE});
    CHANGE(THE_GROUND, {CLAMPED, 3});
    CHANGE(ROAD, {SHORT_PLACES, 0}, {CLAMPED, 0}, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA}, {DEPTH_TEST, IF_NEARER}, {CULLING, BACK_ONLY},
           {LIST, SEE_THROUGH}, {MIPMAP_BIAS, 1});
    CHANGE(FAR_WATER, {SHADING, FLAT}, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA}, {CULLING, EVERY_SIDE}, {LIST, SEE_THROUGH}, {HAS_ALPHA, 1});
    uint32_t water = *VIEW(uint32_t, WATER_TEXTURE);
    set_texture(NEAR_WATER, water);
    CHANGE(NEAR_WATER, {SHORT_PLACES, 0}, {CLAMPED, 0}, {WHICH_PALETTE, (uint8_t)(*VIEW(int32_t, WATER_PALETTE) >> 4)}, {SOURCE, ALPHA},
           {TARGET, INVERSE_ALPHA}, {CULLING, EVERY_SIDE}, {LIST, SEE_THROUGH}, {HAS_ALPHA, 1}, {OFFSET_COLOUR, 0}, {NO_TEXTURE_ALPHA, 0},
           {EFFECT, COLOURED_TOO});
    if (water) swd_describe_texture(c, NEAR_WATER, water);

    CHANGE(MIXED_MATERIAL, {LIST, WITH_HOLES}, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA}, {NO_DEPTH_WRITE, 1}, {DEPTH_TEST, IF_NEARER}, {HAS_ALPHA, 0});
    CHANGE(PLAIN_MATERIAL, {SHADING, FLAT});
    set_texture(SHINE_ON_TOP, *VIEW(uint32_t, SHINE_TEXTURE));
    CHANGE(SHINE_ON_TOP, {SOURCE, OTHER}, {TARGET, ALL}, {LIST, SEE_THROUGH}, {NO_DEPTH_WRITE, 1}, {SHORT_PLACES, 0}, {CLAMPED, 0}, {OFFSET_COLOUR, 0});
    swd_make_header(c, STRIPS, SHINE_ON_TOP);
    put_header(SHINE_ON_HEADER);
    uint32_t mirror = *VIEW(uint32_t, MIRROR_TEXTURE);
    set_texture(SHINY_MATERIAL, mirror);
    CHANGE(SHINY_MATERIAL, {SOURCE, ALL}, {TARGET, NONE}, {SHORT_PLACES, 0}, {CLAMPED, 0},
           {WHICH_PALETTE, (uint8_t)(*VIEW(int32_t, MIRROR_PALETTE) >> 4)}, {OFFSET_COLOUR, 0});
    swd_describe_texture(c, SHINY_MATERIAL, mirror);
    swd_make_header(c, STRIPS, SHINY_MATERIAL);
    put_header(SHINE_HEADER);
    put_header(GLOW_HEADER);
    CHANGE(BLENDED_MATERIAL, {SOURCE, ALPHA}, {TARGET, ALL}, {LIST, SEE_THROUGH}, {FOG, NO_FOG}, {NO_DEPTH_WRITE, 1}, {EFFECT, COLOURED_TOO});
    CHANGE(ADDED_MATERIAL, {SOURCE, NONE}, {TARGET, INVERSE_OTHER}, {LIST, SEE_THROUGH}, {FOG, NO_FOG}, {NO_DEPTH_WRITE, 1});
    CHANGE(THROUGH_MATERIAL, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA}, {LIST, SEE_THROUGH}, {FOG, NO_FOG}, {NO_DEPTH_WRITE, 1},
           {EFFECT, COLOURED_TOO});
    EDIT(struct description, SHINY_MATERIAL)->set = 0;
    EDIT(struct description, PLAIN_MATERIAL)->set = 0;
    EDIT(struct description, TEXTURED_MATERIAL)->set = 0;
    swd_make_header(c, STRIPS, TEXTURED_MATERIAL);

    swd_make_fog(c);
    if (*VIEW(int32_t, HAS_BEHIND)) {
        const uint8_t *colour = kr_port_view(COLOUR_BEHIND, 3);
        uint8_t behind[12] = {0};                   /* for three corners */
        for (int i = 0; i < 12; i++) if (i % 4 < 3) behind[i] = colour[2 - i % 4];
        swd_fill_behind(c, behind);
    }

    for (uint32_t i = 0; i < 4; i++) swd_describe_letters(c, OF_FONTS + 192u * i, i);
    swd_describe_flat(c, WITH_ALPHA);
    swd_describe_flat(c, FLAT_LIGHT);
    swd_describe_flat(c, IN_COLOURS);
    swd_describe_flat(c, FLAT_LIGHT_TOO);
    CHANGE(FLAT_LIGHT, {CULLING, EVERY_SIDE}, {SOURCE, ALL}, {TARGET, ALL});
    CHANGE(FLAT_LIGHT_TOO, {CULLING, EVERY_SIDE}, {SOURCE, ALL}, {TARGET, ALL});
    swd_describe_flat(c, PLAIN_LIGHT);
    CHANGE(PLAIN_LIGHT, {SHADING, FLAT}, {SOURCE, ALL}, {TARGET, ALL});
    swd_describe_flat(c, GLARE);
    CHANGE(GLARE, {SHADING, SMOOTH}, {SOURCE, ALL}, {TARGET, ALL}, {FOG, NO_FOG});
    swd_describe_flat(c, PLAIN_FIRST);
    CHANGE(PLAIN_FIRST, {SHADING, SMOOTH}, {LIST, SOLID}, {EFFECT, REPLACED}, {SOURCE, ALL}, {TARGET, NONE}, {FOG, NO_FOG}, {DEPTH_TEST, ALWAYS},
           {NO_DEPTH_WRITE, 0});

    swd_describe_with_holes(c, PICTURE_ON_TOP);
    swd_describe_with_holes(c, PICTURE_BEHIND);
    swd_describe_with_holes(c, PLAIN_LATE);
    CHANGE(PICTURE_ON_TOP, {DEPTH_TEST, IF_NEARER}, {SHORT_PLACES, 0}, {CULLING, EVERY_SIDE}, {FOG, NO_FOG}, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA},
           {LIST, SEE_THROUGH}, {FILTER, 0}, {CLAMPED, 1}, {EFFECT, COLOURED_TOO});
    SET(PICTURE_BEHIND, {DEPTH_TEST, IF_NEARER}, {SHORT_PLACES, 0}, {CULLING, EVERY_SIDE}, {FOG, NO_FOG}, {SOURCE, ALL}, {TARGET, NONE},
        {LIST, SOLID}, {FILTER, 0}, {CLAMPED, 1}, {EFFECT, COLOURED_TOO});
    swd_describe(c, PICTURE_ON_TOP);                /* A slip: this was meant for the other, whose header stays as it was. */
    CHANGE(PLAIN_LATE, {DEPTH_TEST, ALWAYS}, {SHADING, FLAT}, {CULLING, EVERY_SIDE}, {FOG, NO_FOG}, {SOURCE, ALPHA}, {TARGET, INVERSE_ALPHA},
           {LIST, SEE_THROUGH});
    c->r[4] = 127;
    CALL(0x8C0C6448u);                              /* What has holes is there where it is more than half solid. */
}
PORT(8c04dd60) { swd_describe_all(c); }
