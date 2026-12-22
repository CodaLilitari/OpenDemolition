/* OpenDemolition's port: numbers in the game's files.
 *
 * The game keeps what an arena or a menu needs in files that are made of chunks, as on the PlayStation:
 * four letters, a size, and the content, with the largest digit of a number first. docs/containers.md
 * describes them. Reading the files themselves stays recompiled for now: frames go by while the game
 * waits for the disc, and online nothing can go back to a frame with C in the middle of something
 * (docs/port.md).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"

/* 0x8C0793E0, 0x8C079400 and 0x8C079440: takes one, two or four bytes from the place that `at` holds */
static uint32_t next_byte(kr_ctx *c, uint32_t at) {
    ENTER(0x8c0793e0u);
    uint32_t place = *VIEW(uint32_t, at);
    uint32_t byte = *VIEW(uint8_t, place);
    *EDIT(uint32_t, at) = place + 1u;
    return byte;
}
static uint32_t next_half(kr_ctx *c, uint32_t at) {
    ENTER(0x8c079400u);
    uint32_t high = next_byte(c, at);
    return high << 8 | next_byte(c, at);
}
uint32_t swd_next_number(kr_ctx *c, uint32_t at) {
    ENTER(0x8c079440u);
    uint32_t high = next_half(c, at);
    return high << 16 | next_half(c, at);
}
PORT(8c0793e0) { c->r[0] = next_byte(c, c->r[4]); }
PORT(8c079400) { c->r[0] = next_half(c, c->r[4]); }
PORT(8c079440) { c->r[0] = swd_next_number(c, c->r[4]); }
