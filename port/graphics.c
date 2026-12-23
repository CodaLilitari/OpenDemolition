/* OpenDemolition's port: how the game puts points on the screen and sends polygons to the tile accelerator.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"

#define QUEUES        0xE0000000u                   /* the two store queues, over and over */
#define QUEUE_TARGET  0xFF000038u                   /* two registers: the top of the address each queue goes to */
#define PLACE         0x03FFFFFFu                   /* what of a place in a list a queue's own address can say */

/* ---- the camera -------------------------------------------------------------------------------------- */

void swd_make_lens(const matrix *m, lens *result) {
    for (int row = 0; row < 4; row++) {
        const float *from = &m->m[row * 4];
        float *to = &result->m[row * 4];
        to[0] = from[2] * FAR_AWAY;
        to[1] = from[2];
        to[2] = from[0];
        to[3] = from[1];
    }
}

/* 0x8C074F20 and 0x8C074EE0: a player's part of the screen: how large, and where its middle or its corner is */
#define VIEW_WIDTH    0x8C20C038u                   /* int32_t, both */
#define VIEW_HEIGHT   0x8C20C0C8u
void swd_set_window(kr_ctx *c, int32_t wide, int32_t high, int32_t x, int32_t y) {
    ENTER(0x8c074f20u);
    struct window *w = EDIT(struct window, WINDOW);
    float width = (float)wide, height = (float)high;
    *EDIT(int32_t, VIEW_WIDTH) = wide;
    *EDIT(int32_t, VIEW_HEIGHT) = high;
    w->unknown = 0.001f;
    w->width = width;
    w->height = height;
    w->half_width = width * 0.5f;
    w->half_height = height * 0.5f;
    w->middle = (spot){(float)x, (float)y};
    w->corner = (spot){w->middle.x - w->half_width, w->middle.y - w->half_height};
    w->wide = width * 0.0009765625f;
    w->high = height * 0.0009765625f;
}
void swd_set_corner(kr_ctx *c, int32_t x, int32_t y) {
    ENTER(0x8c074ee0u);
    struct window *w = EDIT(struct window, WINDOW);
    w->corner = (spot){(float)x, (float)y};
    w->middle = (spot){w->half_width + w->corner.x, w->half_height + w->corner.y};
}
PORT(8c074f20) { swd_set_window(c, (int32_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* 0x8C04E560 */
void swd_set_views(kr_ctx *c, uint32_t views) {
    ENTER(0x8c04e560u);
    FRAME(4);
    if (views > 3) return;
    int32_t width = views & 2u ? 320 : 640, height = views & 1u ? 240 : 480;
    swd_set_window(c, width, height, width / 2, height / 2);
}
PORT(8c04e560) { swd_set_views(c, c->r[4]); }
PORT(8c074ee0) { swd_set_corner(c, (int32_t)c->r[4], (int32_t)c->r[5]); }

/* 0x8C074DC0, 0x8C074E40 and 0x8C074E80: the light on models */
#define LIGHT_FROM    0x8C1B8668u                   /* vector[4] */
#define LIGHT_COLOURS 0x8C1B8698u                   /* argb[4] */
#define LIGHT_ALWAYS  0x8C1B86D8u                   /* argb */
#define PART          0.003921569f                  /* of 255 */
void swd_set_light(kr_ctx *c, uint32_t light, const vector *from, uint32_t colour) {
    ENTER(0x8c074dc0u);
    *EDIT(vector, LIGHT_FROM + 12u * light) = *from;
    *EDIT(argb, LIGHT_COLOURS + 16u * light) =
        (argb){1.0f, (float)*VIEW(uint8_t, colour) * PART, (float)*VIEW(uint8_t, colour + 1u) * PART,
               (float)*VIEW(uint8_t, colour + 2u) * PART};
}
PORT(8c074dc0) { swd_set_light(c, c->r[4], VIEW(vector, c->r[5]), c->r[15]); }
void swd_put_lights_out(kr_ctx *c) {
    ENTER(0x8c074e40u);
    for (uint32_t light = 0; light < 4; light++) {
        if (light) SPEND(11);
        *EDIT(argb, LIGHT_COLOURS + 16u * light) = (argb){0, 0, 0, 0};
    }
}
PORT(8c074e40) { swd_put_lights_out(c); }
void swd_light_always(kr_ctx *c, uint32_t red, uint32_t green, uint32_t blue) {
    ENTER(0x8c074e80u);
    argb *light = EDIT(argb, LIGHT_ALWAYS);
    light->r = (float)(int32_t)red * PART;
    light->g = (float)(int32_t)green * PART;
    light->b = (float)(int32_t)blue * PART;
}
PORT(8c074e80) { swd_light_always(c, c->r[4], c->r[5], c->r[6]); }

#define ALL_VISIBLE   0x8C0E8C50u                   /* uint32_t */
#define VIEW_LIMITS   0x8C20BDF4u                   /* matrix: three directions in which one can look past the picture */

/* 0x8C0751E0: whether something at a place, of a size, can be in the picture */
int swd_visible(kr_ctx *c, const vector *place, float radius) {
    ENTER(0x8c0751e0u);
    FRAME(44);
    if (*VIEW(uint32_t, ALL_VISIBLE)) return 1;
    const float *camera = &VIEW(matrix, CAMERA)->m[12];
    vector from_camera = {place->x - camera[0], place->y - camera[1], place->z - camera[2]}, outside;
    swd_turn(c, VIEW(matrix, VIEW_LIMITS), &from_camera, &outside);
    return radius > outside.x && radius > outside.y && radius > outside.z;
}
PORT(8c0751e0) { c->r[0] = (uint32_t)swd_visible(c, VIEW(vector, c->r[4]), kr_f(c, 4)); }

/* 0x8C075000: the limits of a picture, which are the planes at its left, its right and its top */
static void set_limits(kr_ctx *c, const matrix *view) {
    ENTER(0x8c075000u);
    FRAME(160);
    const struct window *w = VIEW(struct window, WINDOW);
    vector sides[3] = {{w->distance, 0.0f, -w->half_width}, {-w->distance, 0.0f, -w->half_width},
                       {0.0f, -w->distance, -w->half_height}};
    matrix planes = {{0}};
    for (int i = 0; i < 3; i++) swd_unit(c, &sides[i], &sides[i]);
    for (int i = 0; i < 3; i++) {
        planes.m[i] = sides[i].x;
        planes.m[4 + i] = sides[i].y;
        planes.m[8 + i] = sides[i].z;
    }
    swd_turn_both(c, &planes, view, EDIT(matrix, VIEW_LIMITS));
}
PORT(8c075000) { set_limits(c, VIEW(matrix, c->r[4])); }

/* 0x8C075100: looks at the world from somewhere, through a picture that is `away` pixels from the eye */
#define CAMERA_TOO    0x8C20BFF8u                   /* matrix: the same as CAMERA */
#define FACING_US     0x8C20BFB4u                   /* matrix: the turn of something upright that faces the camera */
#define VIEW_AWAY     0x8C20C0C0u                   /* int32_t */
void swd_look_from(kr_ctx *c, const matrix *from, int32_t away) {
    ENTER(0x8c075100u);
    FRAME(24);
    swd_copy_blocks(c, EDIT(matrix, CAMERA), from, 4);
    swd_copy_blocks(c, EDIT(matrix, CAMERA_TOO), VIEW(matrix, CAMERA), 4);
    matrix *view = EDIT(matrix, VIEW_MATRIX);
    swd_transpose(c, VIEW(matrix, CAMERA), view);
    vector place;
    swd_turn(c, view, (const vector *)(const void *)&from->m[12], &place);
    view->m[12] = -place.x;
    view->m[13] = -place.y;
    view->m[14] = -place.z;
    if (IN_MENUS)
        for (int row = 0; row < 4; row++) view->m[row * 4 + 2] *= 512.0f / (float)away;
    set_limits(c, view);
    *EDIT(int32_t, VIEW_AWAY) = away;
    swd_copy_blocks(c, EDIT(matrix, FACING_US), view, 4);
    swd_keep_upright(c, EDIT(matrix, FACING_US));
}
PORT(8c075100) { swd_look_from(c, VIEW(matrix, c->r[4]), (int32_t)c->r[5]); }

/* ---- headers and strips --------------------------------------------------------------------------------- */

void swd_describe(kr_ctx *c, uint32_t description) {
    c->r[4] = description;
    CALL(0x8C0C48E8u);
}

/* 0x8C0B9A80 */
void swd_describe_texture(kr_ctx *c, uint32_t description, uint32_t texture) {
    ENTER(0x8c0b9a80u);
    FRAME(12);
    struct description *d = EDIT(struct description, description);
    d->texture = texture;
    if (!texture) return;
    d->set |= 0x10000000u;
    d->always_2 = 2;
    swd_describe(c, description);
    uint32_t kind = VIEW(struct texture, texture)->kind & 0x38000000u;
    if (kind == 0x28000000u || kind == 0x30000000u) d->header.words[3] |= (uint32_t)d->palette << 21;       /* it has a palette */
}
PORT(8c0b9a80) { swd_describe_texture(c, c->r[4], c->r[5]); }

void swd_make_header(kr_ctx *c, uint32_t strips, uint32_t description) {
    c->r[4] = strips;
    c->r[5] = description;
    CALL(0x8C0C6604u);
}

/* 0x8C039FCA, and 0x8C039FC0 just before it, copy eight bytes at a time, here into the store queues. */
static void copy_header(kr_ctx *c, uint32_t queue, uint32_t header, uint32_t bytes) {
    ENTER(0x8c039fcau);
    const uint8_t *from = VIEW(uint8_t, header);
    for (uint32_t i = 0; i < bytes; i += 8) {
        if (i) SPEND(5);
        memcpy(&c->sq[(queue + i) >> 2 & 15u], from + i, 8);
    }
}

uint32_t swd_open_queue(kr_ctx *c, uint32_t place) {
    uint32_t to = *VIEW(uint32_t, place);
    kr_write32(c, QUEUE_TARGET + 4u, to >> 24);
    kr_write32(c, QUEUE_TARGET, to >> 24);
    return QUEUES | (to & PLACE);
}

void swd_close_queue(uint32_t place, uint32_t queue) {
    uint32_t *to = EDIT(uint32_t, place);
    *to = (*to & ~PLACE) + (queue & PLACE);
}

uint32_t swd_send_header(kr_ctx *c, uint32_t queue, const struct header *header) {
    struct header *to = QUEUE(struct header, queue);
    to[0] = *header;
    memset(&to[1], 0xFF, sizeof to[1]);
    SEND(queue);
    return queue + 32u;
}

uint32_t swd_send_strip_header(kr_ctx *c, uint32_t strips, uint32_t queue) {
    const struct strips *s = VIEW(struct strips, strips);
    uint32_t bytes = *VIEW(uint32_t, s->made + 4u);
    copy_header(c, queue, s->header, bytes);
    SEND(queue);
    if (bytes == 64) SEND(queue + 32u);
    return queue + (bytes & ~3u);
}

uint32_t swd_open_strip(kr_ctx *c, uint32_t strips) {
    const struct strips *s = VIEW(struct strips, strips);
    return swd_send_strip_header(c, strips, swd_open_queue(c, s->places + 4u * *VIEW(uint32_t, s->made)));
}

void swd_close_strip(kr_ctx *c, uint32_t strips, uint32_t queue) {
    (void)c;
    const struct strips *s = VIEW(struct strips, strips);
    swd_close_queue(s->places + 4u * *VIEW(uint32_t, s->made), queue);
}

void swd_send_made_header(kr_ctx *c, uint32_t strips) {
    ENTER(0x8c0c67c4u);
    const struct strips *s = VIEW(struct strips, strips);
    uint32_t place = s->places + 4u * *VIEW(uint32_t, s->made), bytes = *VIEW(uint32_t, s->made + 4u);
    uint32_t queue = swd_open_queue(c, place);
    copy_header(c, queue, s->header, bytes);
    SEND(queue);
    if (bytes == 64) SEND(queue + 32u);
    *EDIT(uint32_t, place) += bytes & ~3u;
}

/* ---- colours ---------------------------------------------------------------------------------------------- */

/* 0x8C0566C0 */
static uint32_t byte_of(float part) { return 1.0f > part ? (uint32_t)whole(part * 255.5f) : 255u; }
uint32_t swd_pack(kr_ctx *c, const argb *colour) {
    ENTER(0x8c0566c0u);
    return ((byte_of(colour->a) << 8 | byte_of(colour->r)) << 8 | byte_of(colour->g)) << 8 | byte_of(colour->b);
}
PORT(8c0566c0) { c->r[0] = swd_pack(c, VIEW(argb, c->r[4])); }

/* ---- fog --------------------------------------------------------------------------------------------------- */

/* What Kamui has been told and hands on to the chip with the next frame: */
#define TOLD         0x8C1B4094u                    /* 1: the colour, 2: the density, 4: the table */
#define TOLD_TABLE   0x8C1B3E90u                    /* uint32_t[129], without the first */
#define TOLD_COLOUR  0x8C1B409Cu
#define TOLD_DENSITY 0x8C1B40A0u

void swd_fog_colour(kr_ctx *c, uint32_t colour) {
    ENTER(0x8c0c63f8u);
    *EDIT(uint32_t, TOLD_COLOUR) = colour;
    *EDIT(uint32_t, TOLD) |= 1u;
}

void swd_fog_density(kr_ctx *c, uint32_t density) {
    ENTER(0x8c0c6388u);
    *EDIT(uint32_t, TOLD_DENSITY) = density;
    *EDIT(uint32_t, TOLD) |= 2u;
}

/* The chip goes from each of 128 thicknesses to the next, so each entry has two: a byte for each. */
void swd_fog_table(kr_ctx *c, const float *thick) {
    ENTER(0x8c0c63a0u);
    uint32_t next = (uint32_t)whole(thick[127] * 255.0f) & 255u;
    for (uint32_t i = 128; i; i--) {
        if (i < 128) SPEND(18);
        uint32_t here = (uint32_t)whole(thick[i - 1u] * 255.0f) & 255u;
        *EDIT(uint32_t, TOLD_TABLE + i * 4u) = here << 8 | next;
        next = here;
    }
    *EDIT(uint32_t, TOLD) |= 4u;
}
