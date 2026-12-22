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

/* 0x8C0D9232: the compiler's own, for assigning a structure */
void swd_copy_blocks(kr_ctx *c, void *to, const void *from, uint32_t blocks) {
    ENTER(0x8c0d9232u);
    SPEND(12);
    for (uint32_t i = 0; i < blocks; i++) {
        if (i) SPEND(13);
        memcpy((uint8_t *)to + 16u * i, (const uint8_t *)from + 16u * i, 16);
    }
}

uint32_t swd_allocate(kr_ctx *c, uint32_t bytes) {
    c->r[4] = bytes;
    CALL(0x8C0BDBE0u);
    return c->r[0];
}
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t bytes) {
    c->r[4] = bytes;
    c->r[5] = 1;                                    /* so many times */
    CALL(0x8C0BDC80u);
    return c->r[0];
}
void swd_free(kr_ctx *c, uint32_t memory) {
    c->r[4] = memory;
    CALL(0x8C0BDC40u);
}

void swd_open(kr_ctx *c, uint32_t name) {
    c->r[4] = name;
    CALL(0x8C0BCAA0u);
}
void swd_read(kr_ctx *c, uint32_t to, uint32_t bytes) {
    c->r[4] = to;
    c->r[5] = bytes;
    CALL(0x8C0BCCA0u);
}
void swd_close(kr_ctx *c) { CALL(0x8C0BCB80u); }

uint32_t swd_timer(kr_ctx *c) {
    ENTER(0x8c02d09eu);
    return ~kr_read32(c, TIMER);
}
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after) {
    ENTER(0x8c02d0a8u);
    return after - before;
}
