/* OpenDemolition's port: small routines of the libraries that the game was linked with, for numbers, memory and time. Texts are in
 * texts.c, and memory.c gives out memory.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "swd_port_revision.h"

#include <math.h>

PORT_REVISION(SWD_PORT_REVISION)                    /* two players run it only if both have the same */

#define ERROR_NUMBER 0x8C1B40E8u                    /* the C library's errno */
#define SEED         0x8C0EBD20u                    /* uint32_t: where the random numbers are */

/* 0x8C0CD12C, around the one that does the work */
float swd_floor(kr_ctx *c, float x) {
    ENTER(0x8c0cd12cu);
    ENTER(0x8c0ce594u);
    if (!isfinite(x)) *EDIT(int32_t, ERROR_NUMBER) = isnan(x) ? 1101 : 1100;
    return floorf(x);
}
/* 0x8C0CD08C, likewise */
float swd_ceiling(kr_ctx *c, float x) {
    ENTER(0x8c0cd08cu);
    ENTER(0x8c0ce534u);
    if (!isfinite(x)) *EDIT(int32_t, ERROR_NUMBER) = isnan(x) ? 1101 : 1100;
    return ceilf(x);
}

/* 0x8C0CD314: in words, halves or bytes, whatever fits everything, and from the end if `to` is behind `from` */
void swd_copy(kr_ctx *c, uint32_t to, uint32_t from, uint32_t bytes) {
    ENTER(0x8c0cd314u);
    if (to == from || !bytes) return;
    uint32_t all = to | from | bytes, size = all & 1u ? 1u : all & 3u ? 2u : 4u;
    int backwards = to > from;
    const uint8_t *source = kr_port_view(from, bytes);
    uint8_t *target = kr_port_edit(to, bytes);
    for (uint32_t done = 0; done < bytes; done += size) {
        if (done) SPEND(backwards ? 5 : 6);
        uint32_t at = backwards ? bytes - done - size : done;
        memcpy(target + at, source + at, size);
    }
}

/* 0x8C0CD3D4 */
void swd_fill(kr_ctx *c, uint32_t to, uint8_t byte, uint32_t bytes) {
    ENTER(0x8c0cd3d4u);
    if (!bytes) return;
    uint8_t *target = kr_port_edit(to, bytes);
    for (uint32_t i = 0; i < bytes; i++) {
        if (i) SPEND(5);
        target[i] = byte;
    }
}

/* 0x8C0D9232: the compiler's own, for assigning a structure */
void swd_copy_blocks(kr_ctx *c, void *to, const void *from, uint32_t blocks) {
    ENTER(0x8c0d9232u);
    SPEND(12);
    for (uint32_t i = 0; i < blocks; i++) {
        if (i) SPEND(13);
        memcpy((uint8_t *)to + 16u * i, (const uint8_t *)from + 16u * i, 16);
    }
}

/* 0x8C0CD3EC: the C library's rand */
void swd_seed(kr_ctx *c, uint32_t seed) {
    ENTER(0x8c0cd4bcu);
    *EDIT(uint32_t, SEED) = seed;
}
int32_t swd_random(kr_ctx *c) {
    ENTER(0x8c0cd3ecu);
    uint32_t *seed = EDIT(uint32_t, SEED);
    *seed = *seed * 0x41C64E6Du + 0x3039u;
    return (int32_t)(*seed >> 16 & 0x7FFFu);
}

/* 0x8C0D924E: the compiler's division, which goes through doubles */
int32_t swd_quotient(kr_ctx *c, int32_t a, int32_t b) {
    ENTER(0x8c0d924eu);
    return b ? (int32_t)((int64_t)a / b) : a < 0 ? INT32_MIN : INT32_MAX;
}

/* 0x8C0D9288 */
uint32_t swd_unsigned_quotient(kr_ctx *c, uint32_t a, uint32_t b) {
    ENTER(0x8c0d9288u);
    return b > 1u ? a / b : a;
}

/* 0x8C0D91C0: a float to a number without a sign, by the compiler */
uint32_t swd_unsigned(kr_ctx *c, float f) {
    ENTER(0x8c0d91c0u);
    return 2147483648.0f > f ? (uint32_t)whole(f) : (uint32_t)whole(f + -2147483648.0f) - 0x80000000u;
}

/* ---- time ------------------------------------------------------------------------------------------------- */

/* 781,250 a second, since the console was switched on */
uint32_t swd_timer(kr_ctx *c) {
    ENTER(0x8c02d09eu);
    return (uint32_t)(kr_cycles / (KR_CPU_HZ / 781250u));
}
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after) {
    ENTER(0x8c02d0a8u);
    return after - before;
}
PORT(8c02d09e) { c->r[0] = swd_timer(c); }
PORT(8c02d0a8) { c->r[0] = swd_timer_between(c, c->r[4], c->r[5]); }
