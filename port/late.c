/* OpenDemolition's port: what can be seen through, drawn from far to near.
 *
 * The strips of such a thing are not sent to the tile accelerator but written to main memory in the
 * same form, through the same store queues. What belongs together is one piece with one nearness, and
 * the pieces hang in a tree: to one side of each what is nearer, to the other what is further away.
 * There can be several trees, for the views of two players and what lies over them. Once everything is
 * in, a tree is gone through and its pieces are sent.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

struct piece {
    float nearness;                                 /* a distance below zero */
    uint32_t unused;
    int16_t from, to;                               /* in the store, in blocks of 32 bytes */
    uint32_t further, nearer;                       /* struct piece, or none */
};
_Static_assert(sizeof(struct piece) == 20, "a piece");

#define TREES      0x8C0EB294u                      /* the first piece of each tree */
#define TREE       0x8C0EB29Cu                      /* where that is for the tree that grows now */
#define PIECES     0x8C29AFA0u                      /* struct piece[] */
#define PIECE_COUNT 0x8C21DF80u
#define TREE_BEGAN 0x8C21DF88u                      /* where in the store each tree began */
#define STORE      0x8C21DFA0u
#define WAITING    0x8C21CFE0u                      /* pieces whose turn comes after the ones further away */
#define NOT_CACHED 0x8C0EB304u                      /* set if the store is never in the CPU's cache */

/* 0x8C0B97C0: nothing yet */
void swd_empty_trees(kr_ctx *c) {
    ENTER(0x8c0b97c0u);
    *EDIT(uint32_t, LATE) = STORE | 0x20000000u;    /* past the cache, as the store queues go */
    *EDIT(uint32_t, PIECE_COUNT) = 0;
    *EDIT(uint32_t, TREES + 4u) = 0;
    *EDIT(uint32_t, TREES) = 0;
}
PORT(8c0b97c0) { swd_empty_trees(c); }

/* 0x8C0B9780 */
void swd_choose_tree(kr_ctx *c, uint32_t tree) {
    ENTER(0x8c0b9780u);
    *EDIT(uint32_t, TREE) = TREES + tree * 4u;
    *EDIT(uint32_t, TREE_BEGAN + tree * 4u) = *VIEW(uint32_t, LATE);
}
PORT(8c0b9780) { swd_choose_tree(c, c->r[4]); }

static int16_t block_at(uint32_t address) { return (int16_t)((address - STORE) / 32u); }

/* The game never looks whether there is room for more, and in its own pictures there always is. One for a very wide window (wide.h)
 * goes without what is too much. */
#define ROOM_FOR_PIECES 1000u
#define ROOM_FOR_BLOCKS 14000                       /* of 16,000, so that the piece that is too much still fits in */

/* 0x8C0B9680: what has been written from one place in the store to another is one piece. Returns 0 if it is left out. Then the next
 * one goes there. */
int swd_keep(kr_ctx *c, uint32_t from, uint32_t to, float nearness) {
    ENTER(0x8c0b9680u);
    FRAME(8);
    to = (to & 0x00FFFFFFu) | (from & 0xFF000000u);
    if (to == from) return 1;
    if (kr_aside && (*VIEW(uint32_t, PIECE_COUNT) == ROOM_FOR_PIECES || block_at(to) > ROOM_FOR_BLOCKS)) return 0;
    uint32_t link = *VIEW(uint32_t, TREE);
    for (uint32_t at = *VIEW(uint32_t, link); at;) {
        link = at + (nearness > VIEW(struct piece, at)->nearness ? offsetof(struct piece, nearer)
                                                                 : offsetof(struct piece, further));
        at = *VIEW(uint32_t, link);
        if (at) SPEND(10);
    }
    uint32_t number = *VIEW(uint32_t, PIECE_COUNT), new = PIECES + number * sizeof(struct piece);
    *EDIT(uint32_t, link) = new;
    *EDIT(uint32_t, PIECE_COUNT) = number + 1u;
    struct piece *p = EDIT(struct piece, new);
    p->nearness = nearness;
    p->from = block_at(from);
    p->to = block_at(to);
    p->further = p->nearer = 0;
    return 1;
}
PORT(8c0b9680) { swd_keep(c, c->r[4], c->r[5], kr_f(c, 4)); }

/* 0x8C0B9800: sends a tree. */
void swd_send_tree(kr_ctx *c, uint32_t tree) {
    ENTER(0x8c0b9800u);
    FRAME(36);
    uint32_t at = *VIEW(uint32_t, TREES + tree * 4u), place = place_in(SEE_THROUGH);
    if (!*VIEW(uint32_t, NOT_CACHED)) CALL(0x8C02DD78u);            /* writes the CPU's cache to memory */
    uint32_t queue = swd_open_queue(c, place), waiting = WAITING;
    *EDIT(uint32_t, waiting) = 0;
    waiting += 4u;
    for (int back = 0; at;) {
        const struct piece *p = VIEW(struct piece, at);
        if (!back && p->further) {
            *EDIT(uint32_t, waiting) = at;
            waiting += 4u;
            at = p->further;
        } else {
            for (uint32_t from = STORE + (uint32_t)p->from * 32u, to = STORE + (uint32_t)p->to * 32u;;) {
                memcpy(QUEUE(struct vertex, queue), VIEW(struct vertex, from), 32);
                SEND(queue);
                from += 32u;
                queue += 32u;
                if (to <= from) break;
                SPEND(17);
            }
            at = p->nearer;
            back = !at;
            if (back) {
                waiting -= 4u;
                at = *VIEW(uint32_t, waiting);
            }
        }
        if (at) SPEND(54);
    }
    swd_close_queue(place, queue);
    *EDIT(uint32_t, TREES + tree * 4u) = 0;
}
PORT(8c0b9800) { swd_send_tree(c, c->r[4]); }
