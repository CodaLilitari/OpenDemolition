/* OpenDemolition's port: files, and the kits in them.
 *
 * The game keeps what an arena or a menu needs in files that are made of chunks, as on the PlayStation:
 * four letters, a size, and the content, with the largest digit of a number first. A chunk called FORM
 * holds other chunks. An XOBF is a kit: BIN has its models and pieces, ANM its movements, SND its sounds.
 * docs/containers.md describes them. While the game waits for the disc, music and movies go on, and how
 * long these take depends on where the stack is: hence every FRAME here.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"

#define LETTERS(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
#define FORM LETTERS('F', 'O', 'R', 'M')
#define XOBF LETTERS('X', 'O', 'B', 'F')
#define BIN  LETTERS('B', 'I', 'N', ' ')
#define ANM  LETTERS('A', 'N', 'M', ' ')
#define SND  LETTERS('S', 'N', 'D', ' ')
#define A_FORM 0xFFFFFFFFu                          /* in place of a size: other chunks follow */

struct chunk { uint32_t letters, size; };           /* the letters stay as they are in the file */

static uint32_t turned_round(uint32_t x) { return x >> 24 | (x >> 8 & 0xFF00u) | (x & 0xFF00u) << 8 | x << 24; }

/* ---- numbers in a chunk -------------------------------------------------------------------------------------------- */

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

/* ---- chunks ---------------------------------------------------------------------------------------------------------- */

/* 0x8C079480: goes on to the next chunk. `chunk` and `left`, how many bytes there still are, are addresses. Returns how many
 * bytes it takes in the file, which is an even number. */
static uint32_t next_chunk(kr_ctx *c, uint32_t chunk, uint32_t left) {
    ENTER(0x8c079480u);
    FRAME(24);
    ENTER(0x8c055b60u);                             /* asks whether it has to wait; that is never so on the Dreamcast */
    swd_read(c, chunk, sizeof(struct chunk));
    struct chunk *k = EDIT(struct chunk, chunk);
    k->size = turned_round(k->size);
    uint32_t bytes = (k->size + 1u) & ~1u;
    *EDIT(uint32_t, left) -= sizeof(struct chunk) + bytes;
    if (turned_round(k->letters) != FORM) return bytes;
    swd_read(c, chunk, 4);                          /* what it is a FORM of */
    k->size -= 4u;
    return A_FORM;
}
PORT(8c079480) { c->r[0] = next_chunk(c, c->r[4], c->r[5]); }

static uint32_t read_all(kr_ctx *c, uint32_t bytes) {
    uint32_t memory = swd_allocate(c, bytes);
    swd_read(c, memory, bytes);
    return memory;
}

/* 0x8C079560: and reads it, or returns 0 for a FORM */
static uint32_t read_chunk(kr_ctx *c, uint32_t chunk, uint32_t left) {
    ENTER(0x8c079560u);
    FRAME(12);
    uint32_t bytes = next_chunk(c, chunk, left);
    if (bytes == A_FORM) return 0;
    uint32_t memory = swd_allocate(c, bytes ? bytes : 4u);
    swd_read(c, memory, bytes);
    return memory;
}
PORT(8c079560) { c->r[0] = read_chunk(c, c->r[4], c->r[5]); }

/* ---- kits -------------------------------------------------------------------------------------------------------------- */

/* 0x8C0795C0: the kit in an XOBF of so many bytes */
static uint32_t read_kit(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c0795c0u);
    FRAME(32);
    uint32_t kit = c->r[10];                        /* An empty one would give what a register happens to hold. */
    if (!bytes) return kit;
    WITH_ROOM(room, 12) {
        uint32_t left = room + 8u;
        *EDIT(uint32_t, left) = bytes;
        for (;;) {
            uint32_t size = next_chunk(c, room, left), memory;
            switch (turned_round(VIEW(struct chunk, room)->letters)) {
            case BIN:
                memory = read_all(c, size);
                c->r[4] = memory;
                c->r[5] = 0;
                CALL(0x8C05D580u);                  /* makes addresses of the offsets in it */
                kit = c->r[0];
                break;
            case ANM:
                memory = swd_allocate(c, size);
                EDIT(struct kit, kit)->movements = memory;
                swd_read(c, memory, size);
                break;
            case SND:
                memory = read_all(c, size);
                c->r[4] = memory;
                c->r[5] = size;
                CALL(0x8C05CCA0u);                  /* gives them to the sound processor */
                uint32_t sounds = c->r[0];
                swd_free(c, memory);
                EDIT(struct kit, kit)->sounds = sounds;
                break;
            }
            if (!*VIEW(uint32_t, left)) break;
            SPEND(110);
        }
    }
    return kit;
}
PORT(8c0795c0) { c->r[0] = read_kit(c, c->r[4]); }

/* 0x8C079720: those kits of a file that are asked for: a bit for each, the first one lowest */
PORT(8c079720) {
    ENTER(0x8c079720u);
    FRAME(40);
    uint32_t name = c->r[4], result = c->r[5], wanted = c->r[6] & 0x7FFFFFFFu;
    if (!wanted) return;
    WITH_ROOM(room, 12) {
        const struct chunk *k = VIEW(struct chunk, room);
        uint32_t left = room + 8u;
        swd_open(c, name);
        read_chunk(c, room, left);
        *EDIT(uint32_t, left) = k->size;
        while (*VIEW(uint32_t, left) && wanted) {
            uint32_t memory = read_chunk(c, room, left);
            if (memory) {
                swd_free(c, memory);
            } else if (turned_round(k->letters) == XOBF) {
                if (wanted & 1u) {
                    uint32_t kit = read_kit(c, k->size);
                    *EDIT(uint32_t, result) = kit;
                } else {
                    memory = read_all(c, k->size);
                    if (memory) swd_free(c, memory);
                }
                wanted >>= 1;
                result += 4u;
            }
            if (*VIEW(uint32_t, left) && wanted) SPEND(75);
        }
        swd_close(c);
    }
}
