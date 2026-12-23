/* OpenDemolition's port: sounds that are read from the disc while they play: voices, mostly.
 *
 * One is wanted, the disc's music ends, and then the sound library plays it: it reads the file by itself, piece by piece,
 * through a buffer in main memory into another one in the sound chip's.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "disc.h"
#include "sound.h"

#include <stddef.h>

/* The library wants 1,024 bytes for each. */
struct place { uint32_t used; uint8_t stream[1024]; };
#define PLACES      0x8C0E5694u                     /* struct place[8] */
#define STREAM_AT(i) (PLACES + (uint32_t)sizeof(struct place) * (i) + (uint32_t)offsetof(struct place, stream))
#define PLAYING     0x8C0E7AB8u                     /* uint32_t[8]: those that play, or 0 */
#define FAILURES    0x8C0E7ADCu                     /* uint32_t: nobody asks */

static uint32_t of_stream(kr_ctx *c, uint32_t routine, uint32_t stream) {
    c->r[4] = stream;
    kr_port_call(c, routine);
    return c->r[0];
}

/* 0x8C05CF00 */
static uint32_t find_place(kr_ctx *c, uint32_t result) {
    ENTER(0x8c05cf00u);
    FRAME(16);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(23);
        struct place *p = EDIT(struct place, PLACES + (uint32_t)sizeof(struct place) * i);
        if (p->used) continue;
        p->used = 1;
        swd_fill(c, STREAM_AT(i), 0, sizeof p->stream);
        *EDIT(uint32_t, result) = STREAM_AT(i);
        return 1;
    }
    return 0;
}
PORT(8c05cf00) { c->r[0] = find_place(c, c->r[4]); }

/* 0x8C05CEC0: which place that is. Returns 0 if it is none. */
static uint32_t number_of(kr_ctx *c, uint32_t stream, uint32_t result) {
    ENTER(0x8c05cec0u);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(9);
        if (stream != STREAM_AT(i)) continue;
        *EDIT(uint32_t, result) = i;
        return 1;
    }
    return 0;
}
PORT(8c05cec0) { c->r[0] = number_of(c, c->r[4], c->r[5]); }

/* 0x8C05CF80 */
static uint32_t give_place_back(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05cf80u);
    FRAME(12);
    uint32_t number = IN_FRAME(0);
    if (!number_of(c, stream, number)) return 0;
    EDIT(struct place, PLACES + (uint32_t)sizeof(struct place) * *VIEW(uint32_t, number))->used = 0;
    return 1;
}
PORT(8c05cf80) { c->r[0] = give_place_back(c, c->r[4]); }

/* 0x8C05CFC0 and 0x8C05D000 */
static uint32_t begin_to_serve(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05cfc0u);
    uint32_t *playing = kr_port_edit(PLAYING, 32);
    for (unsigned i = 0; i < 8; i++) {
        if (i) SPEND(10);
        if (playing[i]) continue;
        playing[i] = stream;
        return 1;
    }
    return 0;
}
static uint32_t end_to_serve(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05d000u);
    uint32_t *playing = kr_port_edit(PLAYING, 32);
    for (unsigned i = 0; i < 8; i++) {
        if (i) SPEND(15);
        if (!stream || playing[i] != stream) continue;
        playing[i] = 0;
        return 1;
    }
    return 0;
}
PORT(8c05cfc0) { c->r[0] = begin_to_serve(c, c->r[4]); }
PORT(8c05d000) { c->r[0] = end_to_serve(c, c->r[4]); }

/* 0x8C05D040: the library goes on with each. */
static void serve(kr_ctx *c) {
    ENTER(0x8c05d040u);
    FRAME(24);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(13);
        uint32_t stream = *VIEW(uint32_t, PLAYING + 4u * i);
        if (stream && !of_stream(c, 0x8C0D6818u, stream)) ++*EDIT(uint32_t, FAILURES);
    }
}
PORT(8c05d040) { serve(c); }

/* 0x8C05D0A0: a stream from a file, or 0 */
struct buffers { uint32_t memory, bytes, in_chip, bytes_in_chip; };
static uint32_t open_stream(kr_ctx *c, uint32_t name, uint32_t room, const struct buffers *b) {
    ENTER(0x8c05d0a0u);
    FRAME(20);
    uint32_t place = IN_FRAME(0), number = place + 4u;
    if (!find_place(c, place)) return 0;
    uint32_t stream = *VIEW(uint32_t, place);
    if (!number_of(c, stream, number)) return 0;
    c->r[5] = name;
    if (!of_stream(c, 0x8C0D6490u, stream)) return 0;
    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = b->bytes_in_chip;
        c->r[5] = b->memory;
        c->r[6] = b->bytes;
        c->r[7] = b->in_chip;
        if (!of_stream(c, 0x8C0D637Au, stream)) return 0;
    }
    c->r[5] = room;                                 /* for a sector, to find out what is in the file */
    if (!of_stream(c, 0x8C0D62B4u, stream)) return 0;
    return begin_to_serve(c, stream) ? stream : 0;
}
PORT(8c05d0a0) { c->r[0] = open_stream(c, c->r[4], c->r[7], VIEW(struct buffers, c->r[15])); }

/* 0x8C05D140 */
static void start_stream(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05d140u);
    FRAME(4);
    of_stream(c, 0x8C0D62ECu, stream);
}
PORT(8c05d140) { start_stream(c, c->r[4]); }

/* 0x8C05CEA0 */
static void set_volume(kr_ctx *c, uint32_t stream, uint8_t volume) {
    ENTER(0x8c05cea0u);
    FRAME(4);
    c->r[5] = volume;
    c->r[6] = 0;
    of_stream(c, 0x8C0D5FF0u, stream);
}
PORT(8c05cea0) { set_volume(c, c->r[4], (uint8_t)c->r[5]); }

/* 0x8C05CD60 */
static int is_over(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05cd60u);
    FRAME(12);
    uint32_t result = IN_FRAME(0);
    *EDIT(uint32_t, result) = 0;
    c->r[5] = result;
    return of_stream(c, 0x8C0D61E6u, stream) && *VIEW(uint32_t, result);
}
PORT(8c05cd60) { c->r[0] = is_over(c, c->r[4]) ? 1 : 0; }

/* 0x8C05CE40 */
static void close_stream(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c05ce40u);
    FRAME(8);
    of_stream(c, 0x8C0D6534u, stream);
    of_stream(c, 0x8C0D5F28u, stream);
    of_stream(c, 0x8C0D61B4u, stream);
    if (end_to_serve(c, stream)) give_place_back(c, stream);
}
PORT(8c05ce40) { close_stream(c, c->r[4]); }

/* ---- the one that the game has ----------------------------------------------------------------------------------------- */

#define WANTED      0x8C2014D0u                     /* text: its path */
#define WAITS       0x8C0E7AF8u                     /* int32_t: for how many frames the drive has been asked to stop, or 0 */
#define PATIENCE    90                              /* and how many it may take */
#define STREAM      0x8C0E7AF4u                     /* uint32_t, or 0 */
#define BUFFER      0x8C0E7AE0u                     /* uint32_t: in main memory, */
#define BUFFER_SIZE 0x8C0E7AE4u
#define IN_CHIP     0x8C0E7AE8u                     /* uint32_t: and in the sound chip's */
#define CHIP_SIZE   0x8C0E7AECu
#define ROOM        0x8C0E7AF0u                     /* uint32_t: for a sector */
#define EFFECTS     0x8C0E5634u                     /* float: how loud sounds are, 0 to 1 */
#define NO_FOLDER   0x8C0DB4B8u                     /* text: the disc's first */

static uint32_t find_memory(kr_ctx *c, uint32_t bytes) {
    c->r[4] = bytes;
    CALL(0x8C0C14A0u);
    return c->r[0];
}
static void free_memory(kr_ctx *c, uint32_t memory) {
    c->r[4] = memory;
    CALL(0x8C0C156Cu);
}

/* 0x8C05D160. Returns whether that went well. */
static uint32_t open_it(kr_ctx *c, uint32_t name) {
    ENTER(0x8c05d160u);
    FRAME(32);
    if (!swd_find_sound_memory(c, IN_CHIP, *VIEW(uint32_t, CHIP_SIZE))) return 0;
    uint32_t memory = *EDIT(uint32_t, BUFFER) = find_memory(c, *VIEW(uint32_t, BUFFER_SIZE));
    if (!memory) return 0;
    uint32_t room = *EDIT(uint32_t, ROOM) = find_memory(c, 2048);
    if (!room) return 0;
    uint32_t stream;
    /* its arguments are there */
    ON_STACK(20) {
        struct buffers *b = EDIT(struct buffers, IN_FRAME(0));
        *b = (struct buffers){memory, *VIEW(uint32_t, BUFFER_SIZE), *VIEW(uint32_t, IN_CHIP), *VIEW(uint32_t, CHIP_SIZE)};
        stream = *EDIT(uint32_t, STREAM) = open_stream(c, name, room, b);
    }
    if (!stream) return 0;
    set_volume(c, stream, (uint8_t)(int32_t)(*VIEW(float, EFFECTS) * 127.0f));
    return 1;
}
PORT(8c05d160) { c->r[0] = open_it(c, c->r[4]); }

/* 0x8C05D260 */
static void close_it(kr_ctx *c) {
    ENTER(0x8c05d260u);
    FRAME(16);
    close_stream(c, *VIEW(uint32_t, STREAM));
    uint32_t *in_chip = EDIT(uint32_t, IN_CHIP), *memory = EDIT(uint32_t, BUFFER), *room = EDIT(uint32_t, ROOM);
    if (*in_chip) {
        c->r[4] = *in_chip;
        CALL(0x8C0D4684u);
        if (!c->r[0]) return;
    }
    *in_chip = 0;
    if (*memory) free_memory(c, *memory);
    *memory = 0;
    if (*room) free_memory(c, *room);
    *room = 0;
    *EDIT(uint32_t, STREAM) = 0;
}
PORT(8c05d260) { close_it(c); }

/* 0x8C05D3A0 */
void swd_speak(kr_ctx *c, uint32_t path) {
    ENTER(0x8c05d3a0u);
    FRAME(168);
    swd_begin_to_stop_music(c);
    c->r[4] = WANTED;
    c->r[5] = path;
    CALL(0x8C0CD518u);
    *EDIT(int32_t, WAITS) = 1;
}
PORT(8c05d3a0) { swd_speak(c, c->r[4]); }

/* 0x8C05D2E0 */
void swd_go_on_speaking(kr_ctx *c) {
    ENTER(0x8c05d2e0u);
    FRAME(168);
    int32_t *waits = EDIT(int32_t, WAITS);
    if (!*waits) {
        serve(c);
    } else if (swd_has_music_stopped(c)) {
        *waits = 0;
        uint32_t name = IN_FRAME(0), folder = name + 32u;
        swd_take_apart(c, WANTED, folder, name);
        swd_go_to_folder(c, folder);
        if (open_it(c, name)) start_stream(c, *VIEW(uint32_t, STREAM));
    } else if (++*waits > PATIENCE) {               /* Then nothing is said. */
        *waits = 0;
        swd_stop_music(c);
    }
}
PORT(8c05d2e0) { swd_go_on_speaking(c); }

/* 0x8C05D3E0 */
void swd_stop_speaking(kr_ctx *c) {
    ENTER(0x8c05d3e0u);
    FRAME(4);
    swd_go_to_folder(c, NO_FOLDER);
    if (!*VIEW(uint32_t, STREAM)) return;
    *EDIT(int32_t, WAITS) = 0;
    close_it(c);
}
PORT(8c05d3e0) { swd_stop_speaking(c); }

/* 0x8C05D440 */
int swd_has_spoken(kr_ctx *c) {
    ENTER(0x8c05d440u);
    FRAME(4);
    if (*VIEW(int32_t, WAITS)) return 0;
    uint32_t stream = *VIEW(uint32_t, STREAM);
    return !stream || is_over(c, stream);
}
PORT(8c05d440) { c->r[0] = swd_has_spoken(c) ? 1 : 0; }
