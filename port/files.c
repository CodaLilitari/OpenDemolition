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
#include "files.h"
#include "disc.h"
#include "objects.h"
#include "sound.h"

#define FORM FOUR('F', 'O', 'R', 'M')
#define XOBF FOUR('X', 'O', 'B', 'F')
#define BIN  FOUR('B', 'I', 'N', ' ')
#define ANM  FOUR('A', 'N', 'M', ' ')
#define SND  FOUR('S', 'N', 'D', ' ')
#define A_FORM 0xFFFFFFFFu                          /* in place of a size: other chunks follow */

/* ---- numbers in a chunk -------------------------------------------------------------------------------------------- */

/* 0x8C0793E0, 0x8C079400 and 0x8C079440: takes one, two or four bytes from the place that `at` holds */
uint32_t swd_next_byte(kr_ctx *c, uint32_t at) {
    ENTER(0x8c0793e0u);
    uint32_t place = *VIEW(uint32_t, at);
    uint32_t byte = *VIEW(uint8_t, place);
    *EDIT(uint32_t, at) = place + 1u;
    return byte;
}
uint32_t swd_next_half(kr_ctx *c, uint32_t at) {
    ENTER(0x8c079400u);
    FRAME(16);
    uint32_t high = swd_next_byte(c, at);
    return high << 8 | swd_next_byte(c, at);
}
uint32_t swd_next_number(kr_ctx *c, uint32_t at) {
    ENTER(0x8c079440u);
    FRAME(16);
    uint32_t high = swd_next_half(c, at);
    return high << 16 | swd_next_half(c, at);
}
PORT(8c0793e0) { c->r[0] = swd_next_byte(c, c->r[4]); }
PORT(8c079400) { c->r[0] = swd_next_half(c, c->r[4]); }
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
    k->size = swd_turned_round(k->size);
    uint32_t bytes = (k->size + 1u) & ~1u;
    *EDIT(uint32_t, left) -= sizeof(struct chunk) + bytes;
    if (swd_turned_round(k->letters) != FORM) return bytes;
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
uint32_t swd_read_chunk(kr_ctx *c, uint32_t chunk, uint32_t left) {
    ENTER(0x8c079560u);
    FRAME(12);
    uint32_t bytes = next_chunk(c, chunk, left);
    if (bytes == A_FORM) return 0;
    uint32_t memory = swd_allocate(c, bytes ? bytes : 4u);
    swd_read(c, memory, bytes);
    return memory;
}
PORT(8c079560) { c->r[0] = swd_read_chunk(c, c->r[4], c->r[5]); }

/* ---- kits -------------------------------------------------------------------------------------------------------------- */

/* 0x8C0795C0: the kit in an XOBF of so many bytes */
uint32_t swd_read_kit(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c0795c0u);
    FRAME(48);
    uint32_t kit = 0;                               /* An empty one would give what a register happens to hold. */
    if (!bytes) return kit;
    uint32_t room = IN_FRAME(0), left = room + 8u;
    *EDIT(uint32_t, left) = bytes;
    for (;;) {
        uint32_t size = next_chunk(c, room, left), memory;
        switch (LETTERS_OF(room)) {
        case BIN:
            kit = swd_unpack_kit(c, read_all(c, size), 0);
            break;
        case ANM:
            memory = swd_allocate(c, size);
            EDIT(struct kit, kit)->movements = memory;
            swd_read(c, memory, size);
            break;
        case SND:
            memory = read_all(c, size);
            uint32_t sounds = swd_copy_sounds(c, memory, size);
            swd_free(c, memory);
            EDIT(struct kit, kit)->sounds = sounds;
            break;
        }
        if (!*VIEW(uint32_t, left)) break;
        SPEND(110);
    }
    return kit;
}
PORT(8c0795c0) { c->r[0] = swd_read_kit(c, c->r[4]); }

/* 0x8C079720: those kits of a file that are asked for: a bit for each, the first one lowest */
void swd_load_kits(kr_ctx *c, uint32_t name, uint32_t result, uint32_t wanted) {
    ENTER(0x8c079720u);
    FRAME(56);
    wanted &= 0x7FFFFFFFu;
    if (!wanted) return;
    uint32_t room = IN_FRAME(0), left = room + 8u;
    const struct chunk *k = VIEW(struct chunk, room);
    swd_open(c, name);
    swd_read_chunk(c, room, left);
    *EDIT(uint32_t, left) = k->size;
    while (*VIEW(uint32_t, left) && wanted) {
        uint32_t memory = swd_read_chunk(c, room, left);
        if (memory) {
            swd_free(c, memory);
        } else if (swd_turned_round(k->letters) == XOBF) {
            if (wanted & 1u) {
                uint32_t kit = swd_read_kit(c, k->size);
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
PORT(8c079720) { swd_load_kits(c, c->r[4], c->r[5], c->r[6]); }
