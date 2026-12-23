/* OpenDemolition's port: the game's files (files.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_FILES_H
#define SWD_FILES_H

#include "kr/kr_port.h"

/* A file is made of chunks: four letters, how many bytes follow, and those, with the largest digit of a number first. */
#define FOUR(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
struct chunk { uint32_t letters, size; };           /* the letters stay as they are in the file */
static inline uint32_t swd_turned_round(uint32_t x) { return x >> 24 | (x >> 8 & 0xFF00u) | (x & 0xFF00u) << 8 | x << 24; }
static inline uint32_t swd_half_at(uint32_t at) {
    const uint8_t *b = kr_port_view(at, 2);
    return (uint32_t)b[0] << 8 | b[1];
}
static inline uint32_t swd_number_at(uint32_t at) { return swd_turned_round(*VIEW(uint32_t, at)); }
#define LETTERS_OF(at) swd_turned_round(VIEW(struct chunk, (at))->letters)

/* Reads the next one of the open file into memory of its own, or returns 0 if it is a FORM, whose content is more chunks.
 * `chunk` and `left`, how many bytes there still are, are addresses. */
uint32_t swd_read_chunk(kr_ctx *c, uint32_t chunk, uint32_t left);
uint32_t swd_read_kit(kr_ctx *c, uint32_t bytes);   /* and what an XOBF of so many bytes holds */

/* Numbers in one: these take one, two or four bytes from the place that is kept at `at`. */
uint32_t swd_next_byte(kr_ctx *c, uint32_t at);
uint32_t swd_next_half(kr_ctx *c, uint32_t at);
uint32_t swd_next_number(kr_ctx *c, uint32_t at);

#endif
