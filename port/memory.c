/* OpenDemolition's port: memory for whatever needs some while the game runs.
 *
 * All that is free is in a ring, by address, and each piece says how large it is. What is given out has the same 32 bytes in front
 * of it. The game puts something of its own around that: what it gets begins at 32 bytes, and the two before it say that it is in
 * use and how far before it the library's piece begins.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

enum { UNIT = 32 };
struct piece { uint32_t next, units; };             /* with these 32 bytes */
#define RING        0x8C1B0864u                     /* struct piece: the first one, which is empty */
#define LAST_PLACE  0x8C1B0884u                     /* uint32_t: the one to go on from */
#define ALL_OF_IT   0x8C1B0888u                     /* uint32_t[3]: where it begins, how many bytes, and again where it begins */
#define HOW_TO      0x8C1B0860u                     /* uint32_t: three routines, for the libraries: to take, to give back, and to */
#define THE_USUAL   0x8C0DF158u                     /* take memory that is zero */

#define NEXT(at)  (VIEW(struct piece, at)->next)
#define UNITS(at) (VIEW(struct piece, at)->units)

/* 0x8C0C14B4: the first piece that is large enough, or the end of it. 0 if there is none. */
uint32_t swd_take_memory(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c0c14b4u);
    uint32_t units = ((bytes + UNIT - 1u) / UNIT) + 1u, from = *VIEW(uint32_t, LAST_PLACE), before = from, at = NEXT(from);
    while (UNITS(at) < units) {
        if (at == from) return 0;
        before = at;
        at = NEXT(at);
    }
    if (UNITS(at) == units) {
        EDIT(struct piece, before)->next = NEXT(at);
    } else {
        uint32_t left = EDIT(struct piece, at)->units -= units;
        at += left * UNIT;
        EDIT(struct piece, at)->units = units;
    }
    *EDIT(uint32_t, LAST_PLACE) = before;
    return at + UNIT;
}

/* 0x8C0C1580: puts it back between those before and behind it, and makes one of them if they touch. */
void swd_return_memory(kr_ctx *c, uint32_t memory) {
    ENTER(0x8c0c1580u);
    if (!memory) return;
    uint32_t at = memory - UNIT, before = *VIEW(uint32_t, LAST_PLACE);
    for (;; before = NEXT(before)) {
        uint32_t next = NEXT(before);
        if (at > before && at < next) break;
        if (before >= next && (at > before || at < next)) break;                        /* behind the last or before the first */
    }
    struct piece *p = EDIT(struct piece, at), *b = EDIT(struct piece, before);
    if (at + p->units * UNIT == b->next) {
        p->units += UNITS(b->next);
        p->next = NEXT(b->next);
    } else {
        p->next = b->next;
    }
    if (before + b->units * UNIT == at) {
        b->units += p->units;
        b->next = p->next;
    } else {
        b->next = at;
    }
    *EDIT(uint32_t, LAST_PLACE) = before;
}

/* 0x8C0C17C8 */
static uint32_t take_cleared(kr_ctx *c, uint32_t count, uint32_t bytes) {
    ENTER(0x8c0c17c8u);
    uint32_t all = (count * bytes + 3u) & ~3u, memory = swd_take_memory(c, count * bytes);
    if (memory && all) memset(kr_port_edit(memory, all), 0, all);
    return memory;
}

PORT(8c0c14a0) { c->r[0] = swd_take_memory(c, c->r[4]); }
PORT(8c0c156c) { swd_return_memory(c, c->r[4]); }
PORT(8c0c17be) { c->r[0] = take_cleared(c, c->r[4], c->r[5]); }

/* 0x8C0C13D0: this is what there is. */
void swd_start_memory(kr_ctx *c, uint32_t first, uint32_t bytes) {
    ENTER(0x8c0c13d0u);
    first = (first + UNIT - 1u) & ~(uint32_t)(UNIT - 1);
    bytes &= ~(uint32_t)(UNIT - 1);
    uint32_t *all = kr_port_edit(ALL_OF_IT, 12);
    all[0] = all[2] = first;
    all[1] = bytes;
    *EDIT(uint32_t, LAST_PLACE) = RING;
    *EDIT(struct piece, RING) = (struct piece){RING, 0};
    *EDIT(uint32_t, HOW_TO) = THE_USUAL;
    EDIT(struct piece, first)->units = bytes / UNIT;
    swd_return_memory(c, first + UNIT);
}
PORT(8c0c13d0) { swd_start_memory(c, c->r[4], c->r[5]); }
PORT(8c0c142c) { ENTER(0x8c0c142cu); }              /* the end of it: there is nothing to do */

/* 0x8C0C1430: how much is free, and how much of it in one piece */
static void look_at_memory(kr_ctx *c, uint32_t all, uint32_t largest) {
    ENTER(0x8c0c1430u);
    uint32_t last = *VIEW(uint32_t, LAST_PLACE), sum = 0, most = 0;
    for (uint32_t at = NEXT(last);; at = NEXT(at)) {
        uint32_t units = UNITS(at);
        if (units) {
            sum += units - 1u;
            if (most < units - 1u) most = units - 1u;
        }
        if (at == last) break;
    }
    *EDIT(uint32_t, all) = sum * UNIT;
    *EDIT(uint32_t, largest) = most * UNIT;
}
PORT(8c0c1430) { look_at_memory(c, c->r[4], c->r[5]); }
void swd_note_memory(kr_ctx *c) { look_at_memory(c, 0x8C1E87E8u, 0x8C1E8784u); }

/* ---- as the game has it -------------------------------------------------------------------------------------------------------- */

enum { IN_USE = 123, FREED };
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
    return with_tag(c, swd_take_memory(c, ((bytes + 31u) & ~31u) + 32u), 0x8C0BDC02u);
}
PORT(8c0bdbe0) { c->r[0] = swd_allocate(c, c->r[4]); }

/* 0x8C0BDC80 */
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t count, uint32_t bytes) {
    ENTER(0x8c0bdc80u);
    FRAME(12);
    return with_tag(c, take_cleared(c, ((count + 31u) & ~31u) + 32u, bytes), 0x8C0BDCA2u);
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
    swd_return_memory(c, memory - (uint32_t)behind);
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
