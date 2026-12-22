/* OpenDemolition's port: how the game sends polygons to the tile accelerator.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

#define QUEUES        0xE0000000u                   /* the two store queues, over and over */
#define QUEUE_TARGET  0xFF000038u                   /* two registers: the top of the address each queue goes to */
#define PLACE         0x03FFFFFFu                   /* what of a place in a list a queue's own address can say */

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

/* 0x8C039FCA copies eight bytes at a time, here into the store queues. */
static void copy_header(kr_ctx *c, uint32_t queue, uint32_t header, uint32_t bytes) {
    ENTER(0x8c039fcau);
    const uint8_t *from = VIEW(uint8_t, header);
    for (uint32_t i = 0; i < bytes; i += 8) {
        if (i) SPEND(5);
        memcpy(&c->sq[(queue + i) >> 2 & 15u], from + i, 8);
    }
}

uint32_t swd_open_strip(kr_ctx *c, uint32_t strips) {
    const struct strips *s = VIEW(struct strips, strips);
    uint32_t list = *VIEW(uint32_t, s->made), bytes = *VIEW(uint32_t, s->made + 4u);
    uint32_t place = *VIEW(uint32_t, s->places + 4u * list), queue = QUEUES | (place & PLACE);
    kr_write32(c, QUEUE_TARGET + 4u, place >> 24);
    kr_write32(c, QUEUE_TARGET, place >> 24);
    copy_header(c, queue, s->header, bytes);
    SEND(queue);
    if (bytes == 64) SEND(queue + 32u);
    return queue + (bytes & ~3u);
}

void swd_close_strip(kr_ctx *c, uint32_t strips, uint32_t queue) {
    (void)c;
    const struct strips *s = VIEW(struct strips, strips);
    uint32_t *place = EDIT(uint32_t, s->places + 4u * *VIEW(uint32_t, s->made));
    *place = (*place & ~PLACE) + (queue & PLACE);
}
