/* OpenDemolition's port: what the game calls in the libraries it was linked with. The small ones are
 * written out here, with the time they take. The rest is called where it is.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "swd_port_revision.h"

#include <math.h>

PORT_REVISION(SWD_PORT_REVISION)                    /* two players run it only if both have the same */

#define ERROR_NUMBER 0x8C1B40E8u                    /* the C library's errno */
#define SEED         0x8C0EBD20u                    /* uint32_t: where the random numbers are */
#define TIMER        0xFFD8000Cu                    /* the SH-4's first timer, which counts down */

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

/* 0x8C0CD4E8: strchr */
uint32_t swd_find_byte(kr_ctx *c, uint32_t text, uint8_t byte) {
    ENTER(0x8c0cd4e8u);
    for (;; text++) {
        uint8_t here = *VIEW(uint8_t, text);
        if (here == byte) return text;
        SPEND(8);
        if (!here) return 0;
    }
}

/* 0x8C0CD52C: strlen */
uint32_t swd_text_length(kr_ctx *c, uint32_t text) {
    ENTER(0x8c0cd52cu);
    uint32_t length = 0;
    for (; *VIEW(uint8_t, text + length); length++) SPEND(4);
    return length;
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

/* 0x8C0CD17C: fmodf */
float swd_remainder(kr_ctx *c, float a, float b) {
    kr_setf(c, 4, a);
    kr_setf(c, 5, b);
    CALL(0x8C0CD17Cu);
    return kr_f(c, 0);
}

/* 0x8C0CD480: takes everything but the first argument from the stack */
void swd_print(kr_ctx *c, uint32_t to, uint32_t format, uint32_t count, const uint32_t *arguments) {
    ON_STACK(4u + 4u * count) {
        *EDIT(uint32_t, IN_FRAME(0)) = format;
        for (uint32_t i = 0; i < count; i++) *EDIT(uint32_t, IN_FRAME(4u + 4u * i)) = arguments[i];
        c->r[4] = to;
        CALL(0x8C0CD480u);
    }
}

static uint32_t of_text(kr_ctx *c, uint32_t routine, uint32_t a, uint32_t b) {
    c->r[4] = a;
    c->r[5] = b;
    CALL(routine);
    return c->r[0];
}
void swd_append(kr_ctx *c, uint32_t text, uint32_t more) { of_text(c, 0x8C0CD4C8u, text, more); }
void swd_copy_text(kr_ctx *c, uint32_t to, uint32_t from) { of_text(c, 0x8C0CD518u, to, from); }
uint32_t swd_find_last_byte(kr_ctx *c, uint32_t text, uint8_t byte) { return of_text(c, 0x8C0CD5ECu, text, byte); }
int swd_same_text(kr_ctx *c, uint32_t a, uint32_t b) { return !of_text(c, 0x8C0CD504u, a, b); }
int swd_same_bytes(kr_ctx *c, uint32_t a, uint32_t b, uint32_t count) {
    c->r[6] = count;
    return !of_text(c, 0x8C0CD2E0u, a, b);
}
int32_t swd_number_in(kr_ctx *c, uint32_t text) { return (int32_t)of_text(c, 0x8C0CD080u, text, 0); }

/* ---- memory -------------------------------------------------------------------------------------------- */

/* The game puts its own around the library's: what one gets begins at 32 bytes, and the two before it say that it is in use
 * and how far before it the library's piece begins. */
enum { IN_USE = 123, FREED };
void swd_note_memory(kr_ctx *c) {
    c->r[4] = 0x8C1E87E8u;
    c->r[5] = 0x8C1E8784u;
    CALL(0x8C0C1430u);
}
static uint32_t with_tag(kr_ctx *c, uint32_t at, uint32_t trap) {
    if (!at) {
        swd_note_memory(c);
        kr_trapa(c, 0u, trap);
    }
    uint32_t result = (at + 32u) & ~31u;
    uint8_t *tag = kr_port_edit(result - 2u, 2);
    tag[1] = (uint8_t)(result - at);
    tag[0] = IN_USE;
    return result;
}

/* 0x8C0BDBE0 */
uint32_t swd_allocate(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c0bdbe0u);
    FRAME(12);
    c->r[4] = ((bytes + 31u) & ~31u) + 32u;
    CALL(0x8C0C14A0u);
    return with_tag(c, c->r[0], 0x8C0BDC02u);
}
PORT(8c0bdbe0) { c->r[0] = swd_allocate(c, c->r[4]); }

/* 0x8C0BDC80 */
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t count, uint32_t bytes) {
    ENTER(0x8c0bdc80u);
    FRAME(12);
    c->r[4] = ((count + 31u) & ~31u) + 32u;
    c->r[5] = bytes;
    CALL(0x8C0C17BEu);
    return with_tag(c, c->r[0], 0x8C0BDCA2u);
}
PORT(8c0bdc80) { c->r[0] = swd_allocate_cleared(c, c->r[4], c->r[5]); }

/* 0x8C0BDC40 */
void swd_free(kr_ctx *c, uint32_t memory) {
    ENTER(0x8c0bdc40u);
    FRAME(4);
    if (!memory) return;
    const int8_t *tag = VIEW(int8_t, memory - 2u);
    int32_t behind = tag[1];
    if (tag[0] != IN_USE) kr_trapa(c, 0u, 0x8C0BDC56u);
    *EDIT(uint8_t, memory - 2u) = FREED;
    c->r[4] = memory - (uint32_t)behind;
    CALL(0x8C0C156Cu);
}
PORT(8c0bdc40) { swd_free(c, c->r[4]); }

/* 0x8C0BDCE0: gives something other memory. The game asks for more this way, and copies more than there was. */
uint32_t swd_reallocate(kr_ctx *c, uint32_t memory, uint32_t bytes) {
    ENTER(0x8c0bdce0u);
    FRAME(16);
    uint32_t result = swd_allocate(c, bytes);
    swd_copy(c, result, memory, bytes);
    swd_free(c, memory);
    return result;
}
PORT(8c0bdce0) { c->r[0] = swd_reallocate(c, c->r[4], c->r[5]); }

uint32_t swd_timer(kr_ctx *c) {
    ENTER(0x8c02d09eu);
    return ~kr_read32(c, TIMER);
}
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after) {
    ENTER(0x8c02d0a8u);
    return after - before;
}
