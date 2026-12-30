/* OpenDemolition's port: pictures and textures, in place of Kamui, the graphics library that came with the console.
 *
 * The game makes its polygons in the graphics chip's own format. The solid ones it sends as it goes along, and those of the four
 * other lists it writes into a buffer in main memory, from where they are sent when a pass ends. What is here keeps the books:
 * where in that buffer each list goes on, which picture is drawn or shown when, and where in the chip's memory each texture is.
 * Katana draws (kr_picture.h).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"
#include "frame.h"
#include "screen.h"
#include "start.h"

#include "kr/kr_picture.h"

#include <stdlib.h>

/* ---- what is kept, where the library kept its own -------------------------------------------------------------------------------- */

enum { LISTS = 5, PASSES = 2 };
enum { COLUMNS = 20, ROWS = 15 };                   /* tiles of 32 by 32 pixels */
#define PLACES 0x8C1B0944u                          /* uint32_t[PASSES][LISTS]: where the next block of each list goes */
#define MADE   0x8C1B08C8u
struct made { uint32_t list, bytes, unused[2], pass, passes, unused_too; };     /* the first two are of the header made last */
#define HEADER 0x8C1B0900u                          /* uint32_t[16]: that header */
#define UNUSED_PLACES 0x8C1B09E4u                   /* where the library kept some of what is in struct kept now */
#define COLOURS 0x8C1B29D4u                         /* uint32_t[1024]: all palettes, one after the other */

/* What is behind everything: how near, and what the chip is told of it, a header without its first word and three corners */
enum { PLANE_WORDS = 3 + 3 * 4 };
struct behind { float near; uint32_t plane[PLANE_WORDS]; };

/* A picture on its way to the screen */
struct coming {
    uint32_t number, state;
    uint32_t place;                                 /* Two pictures can be sent while another is drawn: which of the two this is, */
    uint32_t frame;                                 /* and into which of two frame buffers it is drawn */
    uint32_t is_part;                               /* Another follows that is drawn over it. This one is never shown by itself. */
    int32_t stays;                                  /* for so many more blanks */
    int32_t left, top, right, bottom;
};
enum { IS_SENT = 3, WAITS, IS_DRAWN_NOW, IS_READY, IS_SHOWN, IS_GONE };
enum { COMING_MOST = 8, TWO = 2, NEITHER = 2 };

#define KEPT 0x8C1B1064u
struct kept {
    uint32_t begun;                                 /* a picture is: 1 until it is to be drawn, and 2 then */
    uint32_t next_number, next_frame, frame_shown;
    int32_t stays;
    int32_t left, top, right, bottom;
    uint32_t from[LISTS], bytes[LISTS];             /* of each list in this pass */
    uint32_t blanks;                                /* since the start */
    uint32_t when_drawn;                            /* a routine of the game's */
    uint32_t palette_format, solid_from, texture_row;
    float smallest;
    struct behind proposed, behind;                 /* shared by the pictures still waiting to be drawn */
    uint32_t new_corners, count;
    struct coming coming[COMING_MOST];              /* the oldest first */
};
_Static_assert(KEPT + sizeof(struct kept) <= 0x8C1B2098u, "room for it, below what the game looks at (screen.c)");
static struct kept *edit_kept(void) { return EDIT(struct kept, KEPT); }

/* ---- a picture is drawn, and shown -------------------------------------------------------------------------------------------------- */

#define FRAME_B    0x8C1B700Cu                      /* struct texture, both: the frame buffers, the second one first */
#define FRAME_A    0x8C1B60F4u
#define PLANE_AT   0x1666A8u                        /* where in the chip's memory it can have what is behind everything, */
#define OTHER_HALF 0x400000u                        /* and the same again for the other picture that waits */
enum { WITH_DITHERING = 0x00FF000B, ROW_BYTES = 1280 };                         /* 16 bits for a pixel */

/* Submitting a picture makes the new corners available to all waiting pictures. Starting a draw clears the request,
 * even when an older picture starts while the game is still waiting for room to submit its own (docs/libraries.md). */
static void start_to_draw(struct kept *k, struct coming *p) {
    k->new_corners = 0;
    kr_picture_draw(p->place, &(kr_picture_look){
        .to = VIEW(struct texture, p->frame ? FRAME_A : FRAME_B)->address, .row_bytes = ROW_BYTES, .format = WITH_DITHERING,
        .left = (uint16_t)(p->left & 2047), .right = (uint16_t)((p->right - 1) & 2047),
        .top = (uint16_t)(p->top & 2047), .bottom = (uint16_t)((p->bottom - 1) & 2047),
        .smallest = k->smallest, .sampled_at = 7, .solid_from = k->solid_from,
        .fog_colour = *VIEW(uint32_t, FOG_COLOUR_NOW), .vertex_fog_colour = 0x7F7F7F, .fog_density = *VIEW(uint32_t, FOG_DENSITY_NOW),
        .fog = kr_port_view(FOG_TABLE_NOW, 512), .brightest = 0xFFFFFFFFu,
        .palette_format = k->palette_format, .palette = kr_port_view(COLOURS, 4096), .texture_row = k->texture_row / 32u,
        .behind = k->behind.near, .plane_at = PLANE_AT + OTHER_HALF * p->place, .plane_words = PLANE_WORDS, .plane = k->behind.plane});
    p->state = IS_DRAWN_NOW;
}

static struct coming *find(struct kept *k, uint32_t state) {
    for (uint32_t i = 0; i < k->count; i++)
        if (k->coming[i].state == state) return &k->coming[i];
    return NULL;
}
static int is_used(const struct kept *k, uint32_t frame) {
    for (uint32_t i = 0; i < k->count; i++)
        if (k->coming[i].frame == frame && k->coming[i].state >= IS_DRAWN_NOW && k->coming[i].state <= IS_SHOWN) return 1;
    return frame == k->frame_shown;
}

/* One after the other. A picture is drawn as soon as nothing else is, if its frame buffer is free, and the next blank shows it. */
static void go_on(struct kept *k, int at_blank) {
    for (uint32_t i = 0; i < k->count;) {
        struct coming *p = &k->coming[i];
        if (p->state == (p->is_part ? IS_READY : IS_GONE)) {
            memmove(p, p + 1, (--k->count - i) * sizeof *p);
            continue;
        }
        if (p->state == WAITS && !find(k, IS_DRAWN_NOW) && !is_used(k, p->frame)) {
            start_to_draw(k, p);
        } else if (p->state == IS_READY && at_blank && !find(k, IS_SHOWN)) {
            p->state = IS_SHOWN;
            k->frame_shown = p->frame;
        }
        i++;
    }
}

void swd_blank_for_pictures(void) {
    struct kept *k = edit_kept();
    struct coming *p = find(k, IS_SHOWN);
    if (p && --p->stays < 0) p->state = IS_GONE;
    go_on(k, 1);
    k->blanks++;
}

void swd_picture_is_drawn(kr_ctx *c) {
    struct kept *k = edit_kept();
    struct coming *p = find(k, IS_DRAWN_NOW);
    if (!p) return;
    p->state = IS_READY;
    p->place = NEITHER;
    go_on(k, 0);
    if (k->when_drawn) CALL(k->when_drawn);
}
PORT(8c0c6358) { edit_kept()->when_drawn = c->r[4]; }

/* 0x8C0C3C4C: what has become of one */
PORT(8c0c3c4c) {
    const struct kept *k = VIEW(struct kept, KEPT);
    uint32_t number = c->r[4];
    c->r[0] = IS_ON_SCREEN;                         /* or was, or never came */
    for (uint32_t i = 0; i < k->count; i++) {
        if (k->coming[i].number != number) continue;
        switch (k->coming[i].state) {
        case IS_SENT: c->r[0] = 256; break;
        case WAITS: c->r[0] = 257; break;
        case IS_DRAWN_NOW: c->r[0] = 102; break;
        case IS_READY: c->r[0] = IS_DRAWN_ALREADY; break;
        case IS_SHOWN: c->r[0] = 104; break;
        }
        return;
    }
}

uint32_t swd_count_blanks(void) { return VIEW(struct kept, KEPT)->blanks; }

/* 0x8C0C6E30: until the next blank. 0x8C0C4E74: until all pictures are gone */
PORT(8c0c6e30) {
    uint32_t before = swd_count_blanks();
    while (swd_count_blanks() == before) IDLE(8);
}
PORT(8c0c4e74) {
    while (VIEW(struct kept, KEPT)->count) IDLE(8);
}

/* 0x8C0C1A68 and 0x8C0C642C: for each picture that follows */
PORT(8c0c1a68) {
    int32_t blanks = (int32_t)c->r[4];
    edit_kept()->stays = (blanks > 0 ? blanks : -blanks) - 1;
}
PORT(8c0c642c) {
    struct kept *k = edit_kept();
    k->left = (int32_t)c->r[4];
    k->top = (int32_t)c->r[5];
    k->right = (int32_t)c->r[6];
    k->bottom = (int32_t)c->r[7];
}

/* ---- what it is made of --------------------------------------------------------------------------------------------------------------- */

/* Puts a block at the end of a list. What it leaves out is whatever the store queue had: nobody looks at that. */
static void add_block(kr_ctx *c, uint32_t place, const uint32_t *words, uint32_t count) {
    uint32_t queue = swd_open_queue(c, place);
    memcpy(QUEUE(uint32_t, queue), words, 4u * count);
    SEND(queue);
    *EDIT(uint32_t, place) += 32u;
}

static uint32_t free_place(const struct kept *k) {
    for (uint32_t place = 0; place < TWO; place++) {
        uint32_t i = 0;
        while (i < k->count && k->coming[i].place != place) i++;
        if (i == k->count) return place;
    }
    return NEITHER;
}

/* Where the lists of a picture begin. The solid ones go to the chip at once. The others share the buffer: each has as much as it needs
 * on average in both passes. */
#define TO_CHIP 0x10000000u
static void first_places(struct kept *k) {
    const struct picture_settings *s = VIEW(struct picture_settings, SETTINGS);
    uint32_t at = s->buffer;
    k->from[SOLID] = TO_CHIP;
    for (uint32_t list = 1; list < LISTS; list++) {
        k->from[list] = at;
        at += s->buffer_bytes / 100u * (uint32_t)(s->pass[0].share[list] + s->pass[1].share[list]) / PASSES;
    }
}

/* 0x8C0C1BE8: as soon as there is room for another one */
enum { HAS_BEGUN = 0xEEEE };
PORT(8c0c1be8) {
    struct kept *k = edit_kept();
    c->r[0] = HAS_BEGUN;
    if (k->begun) return;
    k->begun = 1;
    struct made *made = EDIT(struct made, MADE);
    made->list = made->pass = 0;
    EDIT(struct strips, STRIPS)->pass = SETTINGS + (uint32_t)offsetof(struct picture_settings, pass);
    first_places(k);
    uint32_t place;
    while ((place = free_place(k)) == NEITHER) IDLE(8);
    k->coming[k->count++] = (struct coming){.number = k->next_number++ & 0x7FFFFFFFu, .state = IS_SENT, .place = place, .frame = NEITHER};
    c->r[0] = 0;
}

/* 0x8C0C1A90 and 0x8C0C1DB4: a pass of it. Each list begins with a header that nothing follows, so none is ever empty. */
PORT(8c0c1a90) {
    const struct kept *k = VIEW(struct kept, KEPT);
    uint32_t pass = VIEW(struct made, MADE)->pass, places = PLACES + 4u * LISTS * pass;
    EDIT(struct strips, STRIPS)->places = places;
    memcpy(kr_port_edit(places, sizeof k->from), k->from, sizeof k->from);
    kr_picture_pass(k->coming[k->count - 1u].place, !pass, COLUMNS, ROWS, (int)VIEW(struct picture_settings, SETTINGS)->pass[pass].as_sent);
    for (uint32_t list = 0; list < LISTS; list++)
        add_block(c, places + 4u * list, (uint32_t[]){0x808C0002u | list << 24, 0x80000000u, 0x20800000u}, 3);
}

static void send_lists(kr_ctx *c, const struct kept *k) {
    static const uint32_t end[8];
    kr_picture_send(c, end, 1);                     /* of the solid ones, which are there already */
    for (uint32_t list = 1; list < LISTS; list++) kr_picture_send(c, kr_port_view(k->from[list], k->bytes[list]), k->bytes[list] / 32u);
}
PORT(8c0c1db4) {
    struct kept *k = edit_kept();
    struct made *made = EDIT(struct made, MADE);
    uint32_t places = PLACES + 4u * LISTS * made->pass;
    for (uint32_t list = 0; list < LISTS; list++) {
        uint32_t place = places + 4u * list;
        if (list) add_block(c, place, (uint32_t[]){0}, 1);
        else *EDIT(uint32_t, place) += 32u;
        k->bytes[list] = *VIEW(uint32_t, place) - k->from[list];
    }
    EDIT(struct strips, STRIPS)->pass += (uint32_t)sizeof(struct pass);
    if (++made->pass == PASSES) return;             /* These are sent when it is to be drawn, */
    send_lists(c, k);                               /* and the next pass goes on where this one ends. */
    for (uint32_t list = 1; list < LISTS; list++) k->from[list] += k->bytes[list];
}

/* 0x8C0C1F28: it shall be drawn, all of it or a first part. Returns its number. 0x8C0C203C: another one can begin. */
PORT(8c0c1f28) {
    struct kept *k = edit_kept();
    c->r[0] = (uint32_t)-1;
    if (k->begun != 1) return;
    k->begun = 2;
    send_lists(c, k);
    struct coming *p = &k->coming[k->count - 1u];
    p->state = WAITS;
    p->is_part = c->r[4] == 1;
    p->frame = k->next_frame;
    if (!p->is_part) k->next_frame ^= 1u;
    p->stays = k->stays;
    p->left = k->left;
    p->top = k->top;
    p->right = k->right;
    p->bottom = k->bottom;
    if (k->new_corners) {
        k->behind = k->proposed;
        k->new_corners = 0;
    }
    c->r[0] = p->number;
    go_on(k, 0);
}
PORT(8c0c203c) {
    (void)c;
    edit_kept()->begun = 0;
}

/* ---- what holds for all pictures that follow ---------------------------------------------------------------------------------------- */

PORT(8c0c61fc) { edit_kept()->smallest = kr_f(c, 4); }          /* triangles, among those that are only seen from one side */
PORT(8c0c6448) { edit_kept()->solid_from = c->r[4]; }           /* What has holes is there where it is at least this solid. */
PORT(8c0c4ea4) { (void)c; }                                     /* the same for a kind of picture that this game has not */
PORT(8c0c6160) { (void)c; }                                     /* the colour around the picture on a television */
/* the kind of television. Until its picture was steady, the library waited for two blanks, and so do we as long as the two are compared. */
#define SECOND_BLANK (2u * KR_FRAME_CYCLES - 285823u)
PORT(8c0c623c) {
    while (kr_cycles < SECOND_BLANK) IDLE(8);
}
PORT(8c0c6370) { (void)c; }                                     /* what is called when the library is wrong about something */
void swd_texture_rows(uint32_t width) { edit_kept()->texture_row = width; }

/* The colours of all palettes: 0x8C0C3A2C how many bits each has, 0x8C0C3A54 all of them, 0x8C0C3A7E some, from the first one on */
PORT(8c0c3a2c) { edit_kept()->palette_format = c->r[4]; }
PORT(8c0c3a54) { memcpy(kr_port_edit(COLOURS, 4096), kr_port_view(c->r[4], 4096), 4096); }
PORT(8c0c3a7e) {
    uint32_t first = c->r[4] & 1023u, count = c->r[5], all = c->r[6];
    if (count > 1024u - first) count = 1024u - first;
    memcpy(kr_port_edit(COLOURS + 4u * first, 4u * count), kr_port_view(all + 4u * first, 4u * count), 4u * count);
}

void swd_picture_differs(uint32_t first, uint32_t count, uint32_t colours) {
    uint32_t all[1024];
    memcpy(all, kr_port_view(COLOURS, sizeof all), sizeof all);
    memcpy(all + first, kr_port_view(colours, 4u * count), 4u * count);
    kr_picture_differs(all, 0, 0, 639, 479);
}

/* What is behind everything: 0x8C0C50C8 what it is made of, 0x8C0C51DC its corners, each with a colour from 0 to 1 */
PORT(8c0c50c8) {
    const uint32_t *header = VIEW(struct description, c->r[4])->header.words;
    uint32_t *plane = edit_kept()->proposed.plane;
    plane[0] = (header[1] & 0xFC300000u) | (header[0] & 15u) << 22;
    plane[1] = header[2];
    plane[2] = header[3];
}
struct corner { uint32_t what; float x, y, near; argb colour; };
PORT(8c0c51dc) {
    const uint32_t *corners = kr_port_view(c->r[4], 12);
    struct kept *k = edit_kept();
    struct behind *b = &k->proposed;
    k->new_corners = 1;
    for (uint32_t i = 0; i < 3; i++) {
        const struct corner *v = VIEW(struct corner, corners[i]);
        uint32_t *to = &b->plane[3u + 4u * i];
        memcpy(to, &v->x, 12);
        to[3] = (uint32_t)(v->colour.a * 255.0f) << 24 | (uint32_t)(v->colour.r * 255.0f) << 16 | (uint32_t)(v->colour.g * 255.0f) << 8 |
                (uint32_t)(v->colour.b * 255.0f);
        if (!i) b->near = v->near;
    }
}

/* ---- textures ------------------------------------------------------------------------------------------------------------------------------ */

/* The chip's memory for textures: which pieces of it are free, the one that came free last first, and which are used. */
#define PIECES 0x8C1B8780u
enum { FIRST_BYTE = 0x400000, ALL_BYTES = 0x400000, FREE_MOST = 2048, USED_MOST = 8192, UNIT = 32 };
struct pieces {
    uint32_t free_count, used_count;
    struct { uint32_t at, bytes; } free[FREE_MOST];
    struct used { uint32_t at, bytes, texture; } used[USED_MOST];
};
_Static_assert(sizeof(struct pieces) <= 0x8C1E8780u - PIECES, "room for it");
static struct pieces *edit_pieces(void) { return EDIT(struct pieces, PIECES); }

static void forget_free(struct pieces *p, uint32_t i) { memmove(&p->free[i], &p->free[i + 1u], (--p->free_count - i) * sizeof p->free[0]); }
static void add_free(struct pieces *p, uint32_t at, uint32_t bytes) {
    memmove(&p->free[1], &p->free[0], p->free_count++ * sizeof p->free[0]);
    p->free[0].at = at;
    p->free[0].bytes = bytes;
}

/* The first one that is large enough, from its beginning */
static int take_piece(uint32_t texture, uint32_t bytes) {
    struct pieces *p = edit_pieces();
    uint32_t i = 0;
    bytes = (bytes + UNIT - 1u) & ~(UNIT - 1u);
    while (i < p->free_count && p->free[i].bytes < bytes) i++;
    if (i == p->free_count || p->used_count == USED_MOST) return 0;
    uint32_t at = p->free[i].at;
    p->used[p->used_count++] = (struct used){at, bytes, texture};
    p->free[i].at += bytes;
    p->free[i].bytes -= bytes;
    if (!p->free[i].bytes) forget_free(p, i);
    EDIT(struct texture, texture)->address = at;
    return 1;
}

/* With what is free next to it */
static int give_back(uint32_t at) {
    struct pieces *p = edit_pieces();
    uint32_t which = 0;
    while (which < p->used_count && p->used[which].at != at) which++;
    if (which == p->used_count) return 0;
    uint32_t bytes = p->used[which].bytes;
    p->used[which] = p->used[--p->used_count];
    for (uint32_t i = 0; i < p->free_count;) {
        uint32_t other = p->free[i].at, others = p->free[i].bytes;
        if (other + others != at && at + bytes != other) {
            i++;
            continue;
        }
        if (other < at) at = other;
        bytes += others;
        forget_free(p, i);
    }
    add_free(p, at, bytes);
    return 1;
}

/* 0x8C0C3A18: moves all down, one after the other, so that what is free is in one piece */
static int by_address(const void *a, const void *b) {
    uint32_t x = ((const struct used *)a)->at, y = ((const struct used *)b)->at;
    return (x > y) - (x < y);
}
PORT(8c0c3a18) {
    (void)c;
    struct pieces *p = edit_pieces();
    qsort(p->used, p->used_count, sizeof p->used[0], by_address);
    uint32_t to = FIRST_BYTE;
    for (uint32_t i = 0; i < p->used_count; to += p->used[i++].bytes) {
        struct used *u = &p->used[i];
        if (u->at == to) continue;
        kr_vram_move(to, u->at, u->bytes);
        u->at = EDIT(struct texture, u->texture)->address = to;
    }
    p->free_count = 0;
    if (to < FIRST_BYTE + ALL_BYTES) add_free(p, to, FIRST_BYTE + ALL_BYTES - to);
}

/* 0x8C0C3C38: how much is free, and in the largest piece */
PORT(8c0c3c38) {
    const struct pieces *p = VIEW(struct pieces, PIECES);
    uint32_t all = 0, most = 0;
    for (uint32_t i = 0; i < p->free_count; i++) {
        all += p->free[i].bytes;
        if (p->free[i].bytes > most) most = p->free[i].bytes;
    }
    *EDIT(uint32_t, c->r[4]) = all;
    *EDIT(uint32_t, c->r[5]) = most;
}

/* A kind of texture is how it lies in memory, times 256, and how many bits a colour has. Those marked SMALLER have the same picture
 * half as large, a quarter and so on in front of it. */
enum {
    IN_SQUARES = 0x100, IN_SQUARES_SMALLER = 0x200, IN_BLOCKS = 0x300, IN_BLOCKS_SMALLER = 0x400, SIXTEEN = 0x500, SIXTEEN_SMALLER = 0x600,
    MANY = 0x700, MANY_SMALLER = 0x800, IN_ROWS = 0x900, ROWS_OF_ANY_LENGTH = 0xB00, RECTANGLE = 0xD00
};
enum { FORMAT_SIXTEEN = 5u << 27, FORMAT_MANY = 6u << 27 };     /* four or eight bits that say which colour of a palette */
#define HAS_SMALLER 0x80000000u                                 /* in `looks`, as the chip has them */
#define HAS_BLOCKS  0x40000000u                                 /* four pixels each, from a list of 256 */
#define HAS_ROWS    0x04000000u
#define ANY_LENGTH  0x02000000u
#define HAS_PALETTE 0x00008000u                                 /* not for the chip */

static uint32_t size_code(uint32_t side) {                      /* 8 is 0, and each that is twice as large one more */
    uint32_t code = 0;
    while (code < 8u && 8u << code < side) code++;
    return code;
}
static int is_a_size(uint32_t side) { return side >= 8u && side <= 1024u && !(side & (side - 1u)); }
static uint32_t with_smaller(uint32_t width, uint32_t height) { /* how many pixels the smaller ones have together */
    uint32_t pixels = 0;
    while (width > 1u && height > 1u) pixels += (width /= 2u) * (height /= 2u);
    return pixels;
}
static uint32_t bytes_of(const struct texture *t) {
    uint32_t width = (uint32_t)t->width, height = (uint32_t)t->height, pixels = width * height;
    int smaller = (t->looks & HAS_SMALLER) != 0;
    if (t->looks & HAS_BLOCKS) return 2048u + pixels / 4u + (smaller ? with_smaller(width / 2u, height / 2u) + 11u : 0);
    if (smaller) pixels += with_smaller(width, height);
    if (t->format == (uint32_t)FORMAT_SIXTEEN) return (pixels + (smaller ? 43u : 0)) / 2u;
    if (t->format == (uint32_t)FORMAT_MANY) return pixels + (smaller ? 11u : 0);
    return 2u * (pixels + (smaller ? 3u : 0));
}

/* 0x8C0C1FA0: makes room for one. Returns 0, or what is wrong. */
enum { NO_ROOM = 3, NO_SUCH_TEXTURE = 4 };
static uint32_t make_texture(uint32_t at, uint32_t width, uint32_t height, uint32_t kind) {
    struct texture *t = EDIT(struct texture, at);
    uint32_t lies = kind & 0xFF00u, bits = kind & 0xFFu;
    t->is = 2;
    t->unknown = 1;
    t->format = lies == SIXTEEN || lies == SIXTEEN_SMALLER ? (uint32_t)FORMAT_SIXTEEN : lies == MANY || lies == MANY_SMALLER ? (uint32_t)FORMAT_MANY : bits << 27;
    t->width = (int32_t)width;
    t->height = (int32_t)height;
    t->looks = size_code(width) << 3 | size_code(height) |
               (lies == IN_SQUARES_SMALLER || lies == IN_BLOCKS_SMALLER || lies == SIXTEEN_SMALLER || lies == MANY_SMALLER ? HAS_SMALLER : 0) |
               (lies == IN_BLOCKS || lies == IN_BLOCKS_SMALLER ? HAS_BLOCKS : 0) |
               (lies == IN_ROWS || lies == ROWS_OF_ANY_LENGTH ? HAS_ROWS : 0) | (lies == ROWS_OF_ANY_LENGTH ? ANY_LENGTH : 0) |
               (lies >= SIXTEEN && lies <= MANY_SMALLER ? HAS_PALETTE : 0);
    t->bytes = bytes_of(t);
    int may_differ = lies == IN_ROWS || lies == ROWS_OF_ANY_LENGTH || lies == RECTANGLE || lies == SIXTEEN || lies == MANY;
    if ((width != height && !may_differ) || (lies != ROWS_OF_ANY_LENGTH && !(is_a_size(width) && is_a_size(height)))) return NO_SUCH_TEXTURE;
    return take_piece(at, t->bytes) ? 0 : NO_ROOM;
}
PORT(8c0c1fa0) { c->r[0] = make_texture(c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0C39E0: the room is free again. 0x8C0C3E0C: puts the pixels there */
PORT(8c0c39e0) { c->r[0] = give_back(VIEW(struct texture, c->r[4])->address) ? 0 : 7; }
PORT(8c0c3e0c) {
    const struct texture *t = VIEW(struct texture, c->r[4]);
    uint32_t at = t->address;
    /* With smaller ones of 16 bits, a file leaves out the first two pixels, which nobody needs. The library put the rest where it goes, but
     * as much as if there were all: two pixels too many, which are the next texture's until that is loaded. */
    if ((t->looks & (HAS_SMALLER | HAS_BLOCKS | HAS_ROWS | HAS_PALETTE)) == HAS_SMALLER) at += 4u;
    kr_vram_put(at, kr_port_view(c->r[5], t->bytes), t->bytes / 4u);
    c->r[0] = 0;
}

/* ---- headers ------------------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0C48E8: works out a description's header. Only what `set` names is changed. */
static void put(uint32_t *word, int is_set, uint32_t value, uint32_t bits, uint32_t at) {
    if (is_set) *word = (*word & ~(bits << at)) | (value & bits) << at;
}
/* How a colour is multiplied, for the chip. The first two are a mistake: they change more than one of the two and mean something else. */
static void put_factor(uint32_t *word, int is_set, uint32_t factor, uint32_t at) {
    static const uint8_t code[] = {0, 0, 6, 2, 7, 3, 5, 3, 4, 2, 1, 0};
    if (is_set && factor > 1u) put(word, 1, code[factor], 7, at);
    else if (is_set) *word = (factor ? 0x94000000u : 0xB0000000u) | (*word & 0x03FFFFFFu);
}
/* A bit that the chip does not look at: which of the ways to lay out a header and its vertices this is */
enum { NO_LAYOUT = 7, PLAIN = 8, WITH_FACE, WITH_TWO_FACES, WITH_SECOND, WITH_FACE_AND_SECOND, IS_SPRITE, IS_VOLUME };
static uint32_t layout_of(uint32_t first) {
    static const uint8_t by_colours[8] = {PLAIN, PLAIN, WITH_FACE, PLAIN, WITH_SECOND, NO_LAYOUT, WITH_FACE_AND_SECOND, WITH_SECOND};
    int is_sprite = (first >> 29 & 1u) != 0, is_volume = (first >> 24 & 1u) != 0;
    uint32_t layout = is_sprite ? is_volume ? NO_LAYOUT : IS_SPRITE : is_volume ? IS_VOLUME : by_colours[first >> 4 & 7u];
    return 1u << (layout == WITH_FACE && (first & 4u) ? WITH_TWO_FACES : layout);
}
PORT(8c0c48e8) {
    static const uint32_t kinds[] = {4, 4, 5, 0}, shadings[] = {0, 2, 8, 10};
    struct description *d = EDIT(struct description, c->r[4]);
    uint32_t *first = &d->header.words[0], *depth = &d->header.words[1], *mix = &d->header.words[2], *texture = &d->header.words[3], set = d->set;
#define IS_SET(bit) ((set >> (bit) & 1u) != 0)
    put(depth, IS_SET(1), d->culling, 3, 27);
    if (d->kind == 1) {
        put(depth, 1, d->more_header[0] >> 29, 7, 29);
    } else {
        put(depth, IS_SET(0), d->depth_test, 7, 29);
        put(depth, IS_SET(5), d->no_depth_write, 1, 26);
        put(depth, IS_SET(26), d->unknown_b0[1], 1, 20);
    }
    put_factor(mix, IS_SET(6), d->blend_source, 29);
    put_factor(mix, IS_SET(7), d->blend_target, 26);
    put(mix, IS_SET(24), d->source_second, 1, 25);
    put(mix, IS_SET(25), d->target_second, 1, 24);
    put(mix, IS_SET(8), d->fog, 3, 22);
    put(mix, IS_SET(18), d->colour_clamp, 1, 21);
    put(mix, IS_SET(10), d->alpha, 1, 20);
    put(mix, IS_SET(11), d->no_texture_alpha, 1, 19);
    put(mix, IS_SET(13), d->flip, 3, 17);
    put(mix, IS_SET(12), d->clamp, 3, 15);
    put(mix, IS_SET(14), d->filter, 3, 13);
    put(mix, IS_SET(15), d->super_sample, 1, 12);
    put(mix, IS_SET(16), d->mipmap_bias & 15u ? d->mipmap_bias : 4u, 15, 8);
    put(mix, IS_SET(17), d->texture_effect, 3, 6);
    if ((d->shading & 2u) && d->texture) {
        const struct texture *t = VIEW(struct texture, d->texture);
        put(mix, 1, t->looks, 63, 0);
        *texture = (t->looks | t->format) & 0xFFE00000u;
        put(texture, (t->looks & HAS_PALETTE) != 0, (uint32_t)d->palette, 63, 21);
        put(texture, 1, t->address >> 3, 0x1FFFFF, 0);
    }
    put(first, IS_SET(20), kinds[d->kind & 3u], 7, 29);
    put(first, IS_SET(21), d->list, 7, 24);
    *first |= 0x8C0000u;
    if (IS_SET(28)) *first = (*first & 0xFF7CFFFFu) | (d->always_2 & 3u) << 16 | 0x800000u;
    put(first, 1, (d->more_header[0] & 0x60000000u) && (d->list & 1u) ? 1 : 0, 3, 6);
    put(first, IS_SET(4), d->volume & 1u ? 3 : 0, 3, 6);
    put(first, IS_SET(22), d->colour, 3, 4);
    if (IS_SET(3)) *first = (*first & ~10u) | shadings[d->shading & 3u];
    put(first, IS_SET(9), d->offset_colour, 1, 2);
    put(first, IS_SET(23), d->short_places, 1, 0);
#undef IS_SET
    *first = (*first & 0xFFFF80FFu) | layout_of(*first);
    c->r[0] = 0;
}

/* 0x8C0C6604: the header to be sent next, which for some layouts has colours in it too */
static uint32_t in_bytes(const argb *colour) {
    return (uint32_t)whole(colour->a * 255.0f) << 24 | (uint32_t)whole(colour->r * 255.0f) << 16 | (uint32_t)whole(colour->g * 255.0f) << 8 |
           (uint32_t)whole(colour->b * 255.0f);
}
PORT(8c0c6604) {
    const struct strips *s = VIEW(struct strips, c->r[4]);
    const struct description *d = VIEW(struct description, c->r[5]);
    uint32_t *header = kr_port_edit(s->header, 64);
    struct made *made = EDIT(struct made, s->made);
    memcpy(header, &d->header, sizeof d->header);
    if (header[0] & 0x80u) header[0] |= 0x40u;
    made->list = header[0] >> 24 & 7u;
    made->bytes = 32;
#define IS(layout) ((d->header.words[0] & 1u << (layout)) != 0)
    if (IS(PLAIN) || IS(WITH_SECOND) || IS(IS_VOLUME)) return;
    if (IS(WITH_FACE)) {
        memcpy(&header[4], &d->face, 16);
    } else if (IS(WITH_TWO_FACES) || IS(WITH_FACE_AND_SECOND)) {
        made->bytes = 64;
        memcpy(&header[8], &d->face, 16);
        if (IS(WITH_TWO_FACES)) memcpy(&header[12], &d->unknown_too, 16);
    } else if (IS(IS_SPRITE)) {
        header[4] = in_bytes(&d->face);
        header[5] = in_bytes(&d->unknown_too);
    }
#undef IS
}

/* 0x8C0C6488: From here on a list only shows in some tiles, or everywhere again. The chip takes this between two strips, and the library
 * sends two of its own before, which are outside the picture. */
PORT(8c0c6488) {
    static const uint32_t outside[16] = {0xF0000000u, 0xBFC00000u, 0xBF800000u, 0x3DCCCCCDu, 0xBF000000u, 0xBF800000u, 0x3DCCCCCDu, 0xBF000000u,
                                         0xBF000000u, 0x3DCCCCCDu, 0xBFC00000u, 0xBF000000u, ~0u, ~0u, ~0u, ~0u};
    uint32_t how = c->r[5], list = c->r[6], place = VIEW(struct strips, c->r[4])->places + 4u * list;
    const struct tiles *t = VIEW(struct tiles, c->r[7]);
    add_block(c, place, (uint32_t[8]){(list & 1u ? 0x81000040u : 0xA0000000u) | how << 16 | 0x800000u, 0x01000000u, 0x00800440u, 0, 0, 0, ~0u, ~0u}, 8);
    for (int i = 0; i < 2; i++) {
        add_block(c, place, outside, 8);
        add_block(c, place, outside + 8, 8);
    }
    add_block(c, place, (uint32_t[8]){0x20000000u, 0, 0, 0, (uint32_t)t->left, (uint32_t)t->top, (uint32_t)t->right, (uint32_t)t->bottom}, 8);
}

/* ---- its beginning --------------------------------------------------------------------------------------------------------------------------------- */

static void frame_buffer(uint32_t at, uint32_t address) {
    *EDIT(struct texture, at) = (struct texture){.is = 1, .unknown = 1, .format = 3, .width = 640, .height = 480, .bytes = 640 * 480 * 2, .address = address};
}

/* 0x8C0C3CDE and 0x8C0C186C */
PORT(8c0c3cde) {
    (void)c;
    *edit_kept() = (struct kept){.frame_shown = NEITHER, .right = 640, .bottom = 480, .smallest = 1.0f, .solid_from = 255};
    memset(kr_port_edit(COLOURS, 4096), 0, 4096);
    memset(kr_port_edit(FOG_TABLE_NOW, 512), 0, 512);
    *EDIT(uint32_t, FOG_COLOUR_NOW) = 0x7F7F7F;
    *EDIT(uint32_t, FOG_DENSITY_NOW) = 0;
}
PORT(8c0c186c) {
    uint32_t settings = c->r[4];
    *EDIT(struct strips, VIEW(struct picture_settings, settings)->strips) = (struct strips){
        .places = PLACES, .header = HEADER, .made = MADE, .unused = {UNUSED_PLACES, PLACES, 1}, .pass = settings + (uint32_t)offsetof(struct picture_settings, pass)};
    *EDIT(struct made, MADE) = (struct made){.passes = PASSES};
    frame_buffer(FRAME_B, 0x16A000u);
    frame_buffer(FRAME_A, 0x56A000u);
    struct pieces *p = edit_pieces();
    p->free_count = p->used_count = 0;
    add_free(p, FIRST_BYTE, ALL_BYTES);
    c->r[0] = 0;
}
