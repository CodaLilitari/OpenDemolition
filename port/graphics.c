/* OpenDemolition's port: how the game puts points on the screen and sends polygons to the tile accelerator.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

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

#define ALL_VISIBLE   0x8C0E8C50u                   /* uint32_t */
#define VIEW_LIMITS   0x8C20BDF4u                   /* matrix: three directions in which one can look past the picture */

/* 0x8C0751E0: whether something at a place, of a size, can be in the picture */
int swd_visible(kr_ctx *c, const vector *place, float radius) {
    ENTER(0x8c0751e0u);
    if (*VIEW(uint32_t, ALL_VISIBLE)) return 1;
    const float *camera = &VIEW(matrix, CAMERA)->m[12];
    vector from_camera = {place->x - camera[0], place->y - camera[1], place->z - camera[2]}, outside;
    swd_turn(c, VIEW(matrix, VIEW_LIMITS), &from_camera, &outside);
    return radius > outside.x && radius > outside.y && radius > outside.z;
}
PORT(8c0751e0) { c->r[0] = (uint32_t)swd_visible(c, VIEW(vector, c->r[4]), kr_f(c, 4)); }

/* ---- headers and strips --------------------------------------------------------------------------------- */

void swd_describe(kr_ctx *c, uint32_t description) {
    c->r[4] = description;
    CALL(0x8C0C48E8u);
}

void swd_describe_texture(kr_ctx *c, uint32_t description, uint32_t texture) {
    c->r[4] = description;
    c->r[5] = texture;
    CALL(0x8C0B9A80u);
}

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
