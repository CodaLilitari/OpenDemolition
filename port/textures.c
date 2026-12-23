/* OpenDemolition's port: textures, the palettes that some of them need, and descriptions of polygons to begin with.
 *
 * A file with pictures is a row of chunks: four letters, how many bytes follow, and those. PVRT is a picture as the graphics
 * chip has it, CLUT and CL32 are palettes, IMSZ says how large a picture is without what fills it up to a power of two, and
 * GBIX is a number that nobody needs.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

#include <string.h>

/* ---- palettes ------------------------------------------------------------------------------------------------------------------ */

#define NEXT_256     0x8C0EB2CCu                    /* int32_t: from here on there is room for palettes of up to 256 colours, */
#define NEXT_16      0x8C0EB2D0u                    /* and below here for those with 16 */

/* 0x8C0BC860 */
static void forget_palettes(kr_ctx *c) {
    ENTER(0x8c0bc860u);
    *EDIT(int32_t, NEXT_256) = 256;
    *EDIT(int32_t, NEXT_16) = 240;
}
PORT(8c0bc860) { forget_palettes(c); }

/* 0x8C0BC9A0 */
uint32_t swd_next_palette(kr_ctx *c, int32_t colours, uint32_t *first) {
    ENTER(0x8c0bc9a0u);
    int32_t at;
    if (colours > 16) {
        at = (*VIEW(int32_t, NEXT_256) + 255) & 0xFF00;
        *EDIT(int32_t, NEXT_256) = at + colours;
    } else {
        at = (*VIEW(int32_t, NEXT_16) + 15) & 0xFFF0;
        *EDIT(int32_t, NEXT_16) = at - colours;
    }
    *first = (uint32_t)at;
    return PALETTE_RAM + 4u * (uint32_t)at;
}
PORT(8c0bc9a0) { c->r[0] = swd_next_palette(c, (int32_t)c->r[4], EDIT(uint32_t, c->r[5])); }

/* 0x8C0BCA20, 0x8C0BCA40 and 0x8C0BCA60 */
void swd_use_palettes(kr_ctx *c) {
    ENTER(0x8c0bca20u);
    FRAME(4);
    c->r[4] = PALETTE_RAM;
    CALL(0x8C0C3A54u);                              /* Kamui gives it to the chip with the next frame. */
}
void swd_blacken_palettes(kr_ctx *c) {
    ENTER(0x8c0bca40u);
    for (uint32_t i = 0; i < 256; i++) {
        if (i) SPEND(4);
        *EDIT(uint32_t, PALETTE_RAM + 4u * i) = 0;
    }
}
PORT(8c0bca20) { swd_use_palettes(c); }
PORT(8c0bca40) { swd_blacken_palettes(c); }
void swd_copy_colours(kr_ctx *c, int32_t to, int32_t from, int32_t count) {
    ENTER(0x8c0bca60u);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(5);
        *EDIT(uint32_t, PALETTE_RAM + 4u * (uint32_t)(to + i)) = *VIEW(uint32_t, PALETTE_RAM + 4u * (uint32_t)(from + i));
    }
}
PORT(8c0bca60) { swd_copy_colours(c, (int32_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* ---- textures ------------------------------------------------------------------------------------------------------------------- */

#define TEXTURES      0x8C2EFDE8u                   /* struct texture[2048], */
#define TEXTURE_COUNT 0x8C2EFDD0u                   /* int32_t: so many are used, */
#define KEPT_TEXTURES 0x8C0EB2E0u                   /* and so many stay when an arena or a menu ends */
#define LAST_ERROR    0x8C2EFDCCu                   /* Kamui's */

/* 0x8C0BC960 */
uint32_t swd_next_texture(kr_ctx *c) {
    ENTER(0x8c0bc960u);
    int32_t *count = EDIT(int32_t, TEXTURE_COUNT);
    uint32_t at = TEXTURES + 32u * (uint32_t)(*count)++;
    memset(EDIT(struct texture, at), 0, sizeof(struct texture));
    return at;
}
PORT(8c0bc960) { c->r[0] = swd_next_texture(c); }

void swd_free_texture(kr_ctx *c, uint32_t texture) {
    c->r[4] = texture;
    CALL(0x8C0C39E0u);
}
/* 0x8C0BC8A0 */
void swd_free_last_texture(kr_ctx *c) {
    ENTER(0x8c0bc8a0u);
    FRAME(8);
    int32_t *count = EDIT(int32_t, TEXTURE_COUNT);
    swd_free_texture(c, TEXTURES + 32u * (uint32_t)--*count);
}
PORT(8c0bc8a0) { swd_free_last_texture(c); }
/* 0x8C0BC8E0 */
static void free_textures(kr_ctx *c) {
    ENTER(0x8c0bc8e0u);
    FRAME(28);
    for (int32_t i = *VIEW(int32_t, KEPT_TEXTURES); i < *VIEW(int32_t, TEXTURE_COUNT);) {
        swd_free_texture(c, TEXTURES + 32u * (uint32_t)i);
        if (++i < *VIEW(int32_t, TEXTURE_COUNT)) SPEND(7);
    }
    *EDIT(int32_t, TEXTURE_COUNT) = *VIEW(int32_t, KEPT_TEXTURES);
}
PORT(8c0bc8e0) { free_textures(c); }
/* 0x8C0BC880 and 0x8C0BC940 */
void swd_keep_textures(kr_ctx *c, uint32_t count) {
    ENTER(0x8c0bc880u);
    *EDIT(uint32_t, KEPT_TEXTURES) = count;
}
PORT(8c0bc880) { swd_keep_textures(c, c->r[4]); }
void swd_forget_textures(kr_ctx *c) {
    ENTER(0x8c0bc940u);
    FRAME(4);
    forget_palettes(c);
    free_textures(c);
}
PORT(8c0bc940) { swd_forget_textures(c); }

void swd_note_texture_memory(kr_ctx *c) {
    c->r[4] = 0x8C1B6AE4u;
    c->r[5] = 0x8C1B60D0u;
    CALL(0x8C0C3C38u);
}

/* 0x8C0BD5A0 */
void swd_load_texture(kr_ctx *c, uint32_t texture, uint32_t pixels, uint32_t kind, uint32_t width, uint32_t height) {
    ENTER(0x8c0bd5a0u);
    FRAME(16);
    c->r[4] = texture;
    c->r[5] = width;
    c->r[6] = height;
    c->r[7] = kind;
    CALL(0x8C0C1FA0u);                              /* makes room in the chip's memory */
    *EDIT(uint32_t, LAST_ERROR) = c->r[0];
    if (c->r[0]) {
        swd_note_texture_memory(c);
        kr_trapa(c, 0u, 0x8C0BD5CAu);
    }
    c->r[4] = texture;
    c->r[5] = pixels;
    CALL(0x8C0C3E0Cu);
    *EDIT(uint32_t, LAST_ERROR) = c->r[0];
    if (c->r[0]) kr_trapa(c, 0u, 0x8C0BD5DAu);
}
PORT(8c0bd5a0) {
    swd_load_texture(c, c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15]));
    c->r[0] = 0;
}

/* ---- files with pictures ----------------------------------------------------------------------------------------------------------- */

struct chunk {
    char name[4];
    uint32_t bytes;                                 /* of what follows this */
    uint32_t kind;
    uint16_t width, height;                         /* `width` is how many colours a palette has. */
};
enum { AFTER_HEADER = 16 };

static int is(kr_ctx *c, uint32_t chunk, uint32_t name) {       /* memcmp */
    c->r[4] = chunk;
    c->r[5] = name;
    c->r[6] = 4;
    CALL(0x8C0CD2E0u);
    return !c->r[0];
}
static int is_too(kr_ctx *c, uint32_t chunk, uint32_t name) {   /* strncmp */
    c->r[4] = chunk;
    c->r[5] = name;
    c->r[6] = 4;
    CALL(0x8C0CD53Cu);
    return !c->r[0];
}

static void begin_reading(void) {
    *EDIT(uint32_t, PICTURE_KIND) = 0;
    *EDIT(uint32_t, PICTURE_WIDTH) = 0;
    *EDIT(uint32_t, PICTURE_HEIGHT) = 0;
}
static void note_size(uint32_t width, uint32_t height) {        /* the first one's */
    if (!*VIEW(uint32_t, PICTURE_WIDTH)) *EDIT(uint32_t, PICTURE_WIDTH) = width;
    if (!*VIEW(uint32_t, PICTURE_HEIGHT)) *EDIT(uint32_t, PICTURE_HEIGHT) = height;
}
static void take_size(const struct chunk *k) {
    *EDIT(uint32_t, PICTURE_KIND) = k->kind;
    *EDIT(uint32_t, PICTURE_WIDTH) = k->width;
    *EDIT(uint32_t, PICTURE_HEIGHT) = k->height;
}

/* A palette. The two routines that read one have loops of their own, which take different times. */
struct costs { unsigned narrow, wide, no_wide; };
static uint32_t palette_place(kr_ctx *c, const struct chunk *k, uint32_t *first, int32_t *count) {
    int32_t only_there = *VIEW(int32_t, ONLY_THERE), only = *VIEW(int32_t, ONLY_SO_MANY);
    uint32_t to = only_there >= 0 ? PALETTE_RAM + 4u * (uint32_t)only_there : swd_next_palette(c, k->width, first);
    *count = only >= 0 ? only : k->width;
    if (only_there >= 0) *first = (uint32_t)only_there;
    return to;
}
static void read_colours(kr_ctx *c, const struct chunk *k, uint32_t from, uint32_t to, int32_t count, struct costs costs) {
    if (k->kind == 8) {                             /* four bytes: nothing, red, green, blue */
        if (count <= 0) SPEND(costs.no_wide);
        for (int32_t i = 0; i < count; i++, from += 4, to += 4) {
            if (i) SPEND(costs.wide);
            const uint8_t *colour = kr_port_view(from, 4);
            uint8_t *result = kr_port_edit(to, 4);
            result[3] = *VIEW(uint32_t, from) ? 255 : 0;
            result[2] = colour[1];
            result[1] = colour[2];
            result[0] = colour[3];
        }
    } else {                                        /* five bits for each */
        for (int32_t i = 0; i < count; i++, from += 2, to += 4) {
            if (i) SPEND(costs.narrow);
            uint16_t colour = *VIEW(uint16_t, from);
            uint8_t *result = kr_port_edit(to, 4);
            result[3] = colour ? 255 : 0;
            result[2] = (uint8_t)((colour >> 10 & 31) << 3);
            result[1] = (uint8_t)((colour >> 5 & 31) << 3);
            result[0] = (uint8_t)((colour & 31) << 3);
        }
    }
}
static void copy_colours(kr_ctx *c, uint32_t from, uint32_t to, int32_t count) {
    for (int32_t i = 0; i < count; i++, from += 4, to += 4) {
        if (i) SPEND(5);
        *EDIT(uint32_t, to) = *VIEW(uint32_t, from);
    }
}
#define CLUT 0x8C0DF0BCu
#define CL32 0x8C0DF0C4u
#define PVRT 0x8C0DF0CCu
#define IMSZ 0x8C0DF0D4u
#define GBIX 0x8C0DF0DCu

static void tell_of(struct picture_in_file *p, const struct chunk *k, uint32_t at) {
    p->pixels = at + AFTER_HEADER;
    p->width = k->width;
    p->height = k->height;
    p->kind = k->kind;
    p->words = (k->bytes - 8u) >> 1;
}

/* 0x8C0BD160 */
uint32_t swd_pictures_in(kr_ctx *c, uint32_t file, uint32_t result, int32_t bytes) {
    static const struct costs costs = {35, 21, 16};
    ENTER(0x8c0bd160u);
    FRAME(60);
    begin_reading();
    uint32_t count = 0;
    while (bytes > 0) {
        uint32_t at = file;
        if (file & 3u) {                            /* The header is read from the stack then, and the pixels, wrongly, too. */
            swd_copy(c, IN_FRAME(0), file, AFTER_HEADER);
            at = IN_FRAME(0);
        }
        struct chunk *k = EDIT(struct chunk, at);
        struct picture_in_file *p = EDIT(struct picture_in_file, result);
        if (k->bytes & 3u) k->bytes = (k->bytes + 3u) & ~3u;
        bytes -= 8;
        int32_t colours;
        if (is(c, at, CLUT)) {
            uint32_t to = palette_place(c, k, &p->palette, &colours);
            read_colours(c, k, file + AFTER_HEADER, to, colours, costs);
        } else if (is(c, at, CL32)) {
            uint32_t to = palette_place(c, k, &p->palette, &colours);
            copy_colours(c, at + AFTER_HEADER, to, colours);
        } else if (!is_too(c, file, GBIX)) {
            if (is_too(c, file, PVRT)) {
                tell_of(p, k, at);
                note_size(k->width, k->height);
                result += sizeof *p;
                count++;
            } else if (is(c, at, IMSZ)) {
                take_size(k);
            }
        }
        bytes -= (int32_t)k->bytes;
        file += k->bytes + 8u;
        if (bytes > 0) SPEND(341);
    }
    return count;
}
PORT(8c0bd160) { c->r[0] = swd_pictures_in(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C0BD4A0 */
void swd_first_picture_in(kr_ctx *c, uint32_t file, uint32_t result) {
    ENTER(0x8c0bd4a0u);
    FRAME(36);
    begin_reading();
    for (;;) {
        const struct chunk *k = VIEW(struct chunk, file);
        if (!is_too(c, file, GBIX)) {
            if (is_too(c, file, PVRT)) {
                tell_of(EDIT(struct picture_in_file, result), k, file);
                note_size(k->width, k->height);
                return;
            }
            if (is(c, file, IMSZ)) take_size(k);
        }
        file += k->bytes + 8u;
        SPEND(65);
    }
}
PORT(8c0bd4a0) { swd_first_picture_in(c, c->r[4], c->r[5]); }

/* 0x8C0BCE40 */
uint32_t swd_load_pictures(kr_ctx *c, uint32_t file, int32_t bytes, uint32_t palette, uint32_t colours, uint32_t textures) {
    static const struct costs costs = {34, 23, 12};
    ENTER(0x8c0bce40u);
    FRAME(72);
    begin_reading();
    uint32_t count = 0;
    while (bytes > 0) {
        struct chunk *k = EDIT(struct chunk, file);
        if (k->bytes & 3u) k->bytes = (k->bytes + 3u) & ~3u;
        int32_t so_many;
        if (is(c, file, CLUT)) {
            uint32_t to = palette_place(c, k, EDIT(uint32_t, palette), &so_many);
            *EDIT(uint32_t, colours) = k->width;
            read_colours(c, k, file + AFTER_HEADER, to, so_many, costs);
        } else if (is(c, file, CL32)) {
            uint32_t to = palette_place(c, k, EDIT(uint32_t, palette), &so_many);
            *EDIT(uint32_t, colours) = k->width;
            copy_colours(c, file + AFTER_HEADER, to, so_many);
        } else if (is(c, file, PVRT)) {
            uint32_t texture = swd_next_texture(c), at = IN_FRAME(0);
            swd_pictures_in(c, file, at, (int32_t)(k->bytes + 8u));
            const struct picture_in_file *p = VIEW(struct picture_in_file, at);
            ON_STACK(4) swd_load_texture(c, texture, p->pixels, p->kind, p->width, p->height);
            *EDIT(uint32_t, textures + 4u * count++) = texture;
            note_size(p->width, p->height);
        } else if (is(c, file, IMSZ)) {
            take_size(k);
        }
        bytes -= 8 + (int32_t)k->bytes;
        file += k->bytes + 8u;
        if (bytes > 0) SPEND(324);
    }
    return count;
}
PORT(8c0bce40) {
    uint32_t *textures = EDIT(uint32_t, c->r[15]);
    c->r[0] = swd_load_pictures(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7], *textures);
    *textures += 4u * c->r[0];                      /* The original counts with the argument itself. */
}

/* 0x8C0705C0: an XWAT in an arena's file (loading.c) */
void swd_read_water(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c0705c0u);
    FRAME(8);
    swd_load_pictures(c, data, bytes, 0x8C1B60C8u, 0x8C1E8780u, 0x8C1B6260u);
}
PORT(8c0705c0) { swd_read_water(c, c->r[4], (int32_t)c->r[5]); }

/* ---- descriptions to begin with ------------------------------------------------------------------------------------------------------ */

#define WHITE {1.0f, 1.0f, 1.0f, 1.0f}

static void start_from(uint32_t at, const struct description *t) {
    struct description *d = EDIT(struct description, at);
    uint32_t unknown = d->unknown;
    memcpy(d, t, offsetof(struct description, header));
    d->unknown = unknown;
    d->always_2 = 2;
}

/* 0x8C0BD880, 0x8C0BD920, 0x8C0BD9C0 and 0x8C0BDB40: for what is solid, has holes, lets light through, and is flat on the screen */
void swd_describe_solid(kr_ctx *c, uint32_t at) {
    static const struct description solid = {
        .set = 0x13F3FFFFu, .short_places = 1, .depth_test = 4, .culling = 2, .shading = 3, .blend_source = ALL, .blend_target = NONE,
        .clamp = 3, .filter = 1, .mipmap_bias = 4, .texture_effect = 1, .face = WHITE,
    };
    ENTER(0x8c0bd880u);
    FRAME(8);
    start_from(at, &solid);
    swd_describe(c, at);
}
PORT(8c0bd880) { swd_describe_solid(c, c->r[4]); }
void swd_describe_with_holes(kr_ctx *c, uint32_t at) {
    static const struct description with_holes = {
        .set = 0x17F3FFFFu, .short_places = 1, .depth_test = 4, .culling = 2, .shading = 3, .blend_source = ALL, .blend_target = NONE,
        .alpha = 1, .clamp = 3, .filter = 1, .mipmap_bias = 3, .texture_effect = 1, .face = WHITE,
    };
    ENTER(0x8c0bd920u);
    FRAME(8);
    start_from(at, &with_holes);
    EDIT(struct description, at)->unknown_b0[1] = 0;
    swd_describe(c, at);
}
PORT(8c0bd920) { swd_describe_with_holes(c, c->r[4]); }
void swd_describe_see_through(kr_ctx *c, uint32_t at) {
    static const struct description see_through = {
        .set = 0x13F3FFFFu, .list = 2, .short_places = 1, .depth_test = 6, .culling = 2, .shading = 2, .blend_source = NONE,
        .blend_target = INVERSE_ALPHA, .offset_colour = 1, .alpha = 1, .clamp = 3, .filter = 1, .mipmap_bias = 4, .texture_effect = 3,
        .face = WHITE,
    };
    ENTER(0x8c0bd9c0u);
    FRAME(4);
    start_from(at, &see_through);
    swd_describe(c, at);
}
PORT(8c0bd9c0) { swd_describe_see_through(c, c->r[4]); }
void swd_describe_flat(kr_ctx *c, uint32_t at) {
    static const struct description flat = {
        .set = 0x13F3FFFFu, .list = 2, .depth_test = 7, .shading = 2, .no_depth_write = 1, .blend_source = ALPHA,
        .blend_target = INVERSE_ALPHA, .fog = 2, .alpha = 1, .clamp = 3, .filter = 1, .mipmap_bias = 4, .texture_effect = 3,
        .face = WHITE, .unknown_too = WHITE,
    };
    ENTER(0x8c0bdb40u);
    FRAME(4);
    start_from(at, &flat);
    swd_describe(c, at);
}
PORT(8c0bdb40) { swd_describe_flat(c, c->r[4]); }

/* 0x8C0BDA60: for the sprites of fonts: 0 and 1 cover what is behind them, 2 adds to it, and 3 makes it darker. */
void swd_describe_letters(kr_ctx *c, uint32_t at, uint32_t how) {
    static const struct description sprites = {
        .set = 0x13F3FFFFu, .kind = 2, .list = 2, .short_places = 1, .depth_test = 7, .shading = 2, .no_depth_write = 1, .fog = 2,
        .alpha = 1, .mipmap_bias = 4, .texture_effect = 3, .palette = 240, .face = WHITE, .unknown_too = WHITE,
    };
    ENTER(0x8c0bda60u);
    FRAME(8);
    struct description *d = EDIT(struct description, at);
    uint32_t source = d->blend_source, target = d->blend_target;
    start_from(at, &sprites);
    d->blend_source = how > 3 ? source : how == 3 ? NONE : ALPHA;
    d->blend_target = how > 3 ? target : how == 2 ? ALL : INVERSE_ALPHA;
    swd_describe(c, at);
    d->header.words[3] |= 0x1E00000u;               /* the last of all palettes */
}
PORT(8c0bda60) { swd_describe_letters(c, c->r[4], c->r[5]); }

/* 0x8C0BD640: what is behind everything has one colour: blue, green, red and alpha. */
struct corner { uint32_t what; float x, y, z; argb colour; };
void swd_fill_behind(kr_ctx *c, const uint8_t *colour) {
    ENTER(0x8c0bd640u);
    FRAME(312);
    uint32_t material = IN_FRAME(0), corners = material + sizeof(struct description), places = corners + 96u;
    swd_fill(c, material, 0, sizeof(struct description));
    struct description *d = EDIT(struct description, material);
    d->set = 0x13F3FF7Fu;
    d->colour = 1;
    d->depth_test = 4;
    d->shading = 1;
    d->blend_source = ALL;
    d->fog = 2;
    d->mipmap_bias = 4;
    d->texture_effect = 1;
    d->face = d->unknown_too = (argb)WHITE;
    d->always_2 = 2;
    swd_describe(c, material);
    c->r[4] = material;
    CALL(0x8C0C50C8u);
    argb parts = {(float)colour[3] * 0.003921568859368563f, (float)colour[2] * 0.003921568859368563f,
                  (float)colour[1] * 0.003921568859368563f, (float)colour[0] * 0.003921568859368563f};
    struct corner *v = kr_port_edit(corners, 3 * sizeof(struct corner));
    v[0] = (struct corner){VERTEX, 0.0f, 16.0f, 1.0000000116860974e-07f, parts};
    v[1] = (struct corner){VERTEX, 639.0f, 16.0f, 1.0000000116860974e-07f, parts};
    v[2] = (struct corner){LAST_VERTEX, 0.0f, 495.0f, 1.0000000116860974e-07f, parts};
    for (uint32_t i = 0; i < 3; i++) *EDIT(uint32_t, places + 4u * i) = corners + 32u * i;
    c->r[4] = places;
    c->r[5] = 1;
    CALL(0x8C0C51DCu);
}
PORT(8c0bd640) { swd_fill_behind(c, kr_port_view(c->r[4], 4)); }
