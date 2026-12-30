/* OpenDemolition's port: a picture from its beginning to its end, but for those of a match, and how the last one leaves while
 * the game loads.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "faster.h"
#include "frame.h"
#include "pointer.h"
#include "screen.h"
#include "wide.h"

#include "kr/kr_picture.h"

/* ---- what Kamui is told ------------------------------------------------------------------------------------------------------ */


static void of_strips(kr_ctx *c, uint32_t routine) {
    c->r[4] = STRIPS;
    kr_port_call(c, routine);
}
void swd_begin_pass(kr_ctx *c) { of_strips(c, 0x8C0C1A90u); }
void swd_end_pass(kr_ctx *c) { of_strips(c, 0x8C0C1DB4u); }

void swd_begin_scene(kr_ctx *c) {
    c->r[4] = SETTINGS;
    CALL(0x8C0C1BE8u);
}
void swd_draw_picture(kr_ctx *c, int32_t half) {
    swd_spots_are_up();
    c->r[4] = (uint32_t)half;
    CALL(0x8C0C1F28u);
    *EDIT(uint32_t, PICTURE) = c->r[0];
    c->r[4] = SETTINGS;
    CALL(0x8C0C203Cu);
}

void swd_set_border(kr_ctx *c, uint32_t colour) {
    FRAME(4);
    *EDIT(uint32_t, IN_FRAME(0)) = colour;
    CALL(0x8C0C6160u);
}
void swd_let_stay(kr_ctx *c, uint32_t blanks) {
    c->r[4] = blanks;
    CALL(0x8C0C1A68u);
}

/* Three or four views, or two one above the other, are two pictures, one for each half of the screen. The console gave itself two
 * blanks for them, so there are 30 a second. A PC has them at every blank. A match goes on by ticks, one or two for a picture then,
 * as it does where a picture took longer, so it is as fast. */
uint32_t swd_blanks_in_match(int has_halves) { return has_halves && !swd_has_full_rate() ? 2 : 1; }

void swd_draw_only(kr_ctx *c, int32_t left, int32_t top, int32_t right, int32_t bottom) {
    c->r[4] = (uint32_t)left;
    c->r[5] = (uint32_t)top;
    c->r[6] = (uint32_t)right;
    c->r[7] = (uint32_t)bottom;
    CALL(0x8C0C642Cu);
}

void swd_cut_lists(kr_ctx *c, const struct tiles *t, uint32_t how, unsigned cycles) {
    for (uint32_t list = 0; list <= 4; list += 2) {
        if (list) SPEND(cycles);
        uint32_t at = IN_FRAME(0);
        *EDIT(struct tiles, at) = *t;
        c->r[4] = STRIPS;
        c->r[5] = how;
        c->r[6] = list;
        c->r[7] = at;
        CALL(0x8C0C6488u);
    }
}
void swd_cut_to_window(kr_ctx *c, unsigned cycles) {
    const struct window *w = VIEW(struct window, WINDOW);
    struct tiles t = {whole(w->corner.x) >> 5, whole(w->corner.y) >> 5,
                      whole(w->corner.x + w->width - 32.0f) >> 5, whole(w->corner.y + w->height - 32.0f) >> 5};
    if (swd_margin()) t.left = 0, t.right = 19;     /* Those at the edges go on beside the console's picture. */
    swd_cut_lists(c, &t, NOT_CUT, cycles);
}

/* ---- a picture ------------------------------------------------------------------------------------------------------------------ */

#define IS_OPEN    0x8C0E7BB8u                      /* uint32_t: a picture has begun */
#define WIPED      0x8C221FA0u                      /* what WIPE clears: so many bytes of the store of what can be seen through (late.c) */
#define WIPE_BYTES 0x4000u

static void whole_screen(kr_ctx *c) {
    swd_set_corner(c, 0, 0);
    swd_set_window(c, 640, 480, 320, 240);
}

/* 0x8C05E780 and 0x8C05E8A0 */
void swd_open_picture(kr_ctx *c) {
    ENTER(0x8c05e780u);
    FRAME(48);
    *EDIT(float, NEXT_ON_TOP) = 0.0f;
    *EDIT(uint32_t, IS_OPEN) = 1;
    const int16_t *part = kr_port_view(DRAWN_PART, 8);
    swd_draw_only(c, part[0], part[1], part[2] + part[0] - 1, part[3] + part[1] - 1);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    swd_begin_pass(c);
    whole_screen(c);
    swd_cut_to_window(c, 37);
}
PORT(8c05e780) { swd_open_picture(c); }

void swd_close_picture(kr_ctx *c) {
    ENTER(0x8c05e8a0u);
    FRAME(12);
    swd_end_pass(c);
    swd_wait_for_picture(c);
    uint32_t routine = *VIEW(uint32_t, BEFORE_NEXT);
    if (routine) {
        c->r[4] = 0;
        CALL(routine);
    }
    swd_begin_pass(c);
    whole_screen(c);
    if (*VIEW(uint32_t, WIPE)) {
        *EDIT(uint32_t, WIPE) = 0;
        swd_fill(c, WIPED, 0, WIPE_BYTES);
        swd_next_frame(c);
    }
    swd_send_tree(c, 0);
    swd_end_pass(c);
    swd_draw_picture(c, 0);
    swd_empty_trees(c);
    *EDIT(uint32_t, IS_OPEN) = 0;
    CALL(0x8C02B746u);
}
PORT(8c05e8a0) { swd_close_picture(c); }

/* ---- the last picture as a texture ------------------------------------------------------------------------------------------------ */

/* It is 640 pixels wide and textures are as wide as a power of two: hence two of them, next to each other. */
#define LEFT_PART  0x8C1EC910u                      /* struct texture, both */
#define RIGHT_PART 0x8C1EC930u
#define SHOWS_B    0x8C1B2098u                      /* uint32_t: which of the two pictures in the chip's memory is on the screen */
#define PICTURE_A  0x8C1B60F4u                      /* struct texture, both */
#define PICTURE_B  0x8C1B700Cu
#define VIDEO      0xA5000000u                      /* where the CPU sees that memory, 32 bits at a time */
#define SIZES      0x8C0EC990u                      /* uint32_t[5]: the picture's, the widths of the two parts, and their height */
#define FULL_COLOUR 0x900u                          /* a kind of texture: 16 bits for a pixel, in rows */

/* 0x8C057B20: where they are */
static void find_pictures(kr_ctx *c, uint32_t hidden, uint32_t shown) {
    ENTER(0x8c057b20u);
    FRAME(16);
    c->r[4] = SHOWS_B;
    c->r[5] = 4;
    CALL(0x8C02DAEAu);                              /* so that it is not an old one from the CPU's cache */
    uint32_t a = VIEW(struct texture, PICTURE_A)->address | VIDEO, b = VIEW(struct texture, PICTURE_B)->address | VIDEO;
    int shows_b = *VIEW(uint32_t, SHOWS_B) != 0;
    *EDIT(uint32_t, hidden) = shows_b ? a : b;
    *EDIT(uint32_t, shown) = shows_b ? b : a;
}
PORT(8c057b20) { find_pictures(c, c->r[4], c->r[5]); }

/* How often one has to double 1 to come to a number, as a float */
static float doublings(kr_ctx *c, float x) {
    float logarithm = swd_logarithm(c, x);
    return logarithm / swd_logarithm(c, 2.0f);
}

/* 0x8C057EC0 */
static void copy_picture(kr_ctx *c, uint32_t left, uint32_t right, int is_shown) {
    ENTER(0x8c057ec0u);
    FRAME(56);
    uint32_t before = swd_block(c), from = IN_FRAME(0);
    find_pictures(c, is_shown ? from + 4u : from, is_shown ? from : from + 4u);
    uint32_t wide = 1u << whole(swd_floor(c, doublings(c, 640.0f))), words = wide / 2u, more_words = (640u - wide) / 2u;
    uint32_t memory = swd_allocate(c, words << 11), more_memory = swd_allocate(c, more_words << 11);
    uint32_t *to = kr_port_edit(memory, 480u * 4u * words), *more_to = kr_port_edit(more_memory, 480u * 4u * more_words);
    uint32_t at = *VIEW(uint32_t, from);
    if (is_shown) kr_picture_keep(at);
    for (uint32_t row = 0; row < 480; row++) {
        if (row) SPEND(30);
        for (uint32_t i = 0; i < words; i++, at += 4) {
            if (i) SPEND(8);
            *to++ = kr_read32(c, at) | 0x80008000u;
        }
        for (uint32_t i = 0; i < more_words; i++, at += 4) {
            if (i) SPEND(8);
            *more_to++ = kr_read32(c, at) | 0x80008000u;
        }
    }
    swd_unblock(c, before);
    c->r[4] = left;
    c->r[5] = memory;
    CALL(0x8C0C3E0Cu);
    c->r[4] = right;
    c->r[5] = more_memory;
    CALL(0x8C0C3E0Cu);
    swd_free(c, memory);
    swd_free(c, more_memory);
}
PORT(8c057ec0) { copy_picture(c, c->r[4], c->r[5], c->r[6] != 0); }

static void make_part(kr_ctx *c, uint32_t texture, uint32_t width, uint32_t height) {
    c->r[4] = texture;
    c->r[5] = width;
    c->r[6] = height;
    c->r[7] = FULL_COLOUR;
    CALL(0x8C0C1FA0u);
}

/* 0x8C058000 and 0x8C058200 */
void swd_keep_picture(kr_ctx *c) {
    ENTER(0x8c058000u);
    FRAME(40);
    if (!VIEW(struct texture, LEFT_PART)->address) {
        uint32_t *sizes = kr_port_edit(SIZES, 20);
        sizes[0] = 640;
        sizes[1] = 480;
        sizes[2] = 1u << whole(swd_floor(c, doublings(c, 640.0f)));
        sizes[3] = 640u - sizes[2];
        sizes[4] = 1u << whole(swd_ceiling(c, doublings(c, 480.0f)));
        make_part(c, LEFT_PART, sizes[2], sizes[4]);
        if (sizes[3]) make_part(c, RIGHT_PART, sizes[3], sizes[4]);
    }
    copy_picture(c, LEFT_PART, RIGHT_PART, 1);
}
PORT(8c058000) { swd_keep_picture(c); }

static void forget_picture(kr_ctx *c) {
    ENTER(0x8c058200u);
    FRAME(28);
    for (uint32_t part = LEFT_PART; part <= RIGHT_PART; part += 32u) {
        if (part != LEFT_PART) SPEND(11);
        if (!VIEW(struct texture, part)->address) continue;
        c->r[4] = part;
        CALL(0x8C0C39E0u);
        EDIT(struct texture, part)->address = 0;
    }
}
PORT(8c058200) { forget_picture(c); }

/* ---- how it leaves ------------------------------------------------------------------------------------------------------------------- */

/* It stands on its lower edge, falls over backwards, and what is left of it goes off into the distance. */
#define LEAVING 0x8C305E24u
struct leaving {
    float turned;                                   /* 65,536 is a full turn */
    float far;
    float frames;                                   /* since it lies */
    float unknown;
    uint32_t was_open;                              /* A picture had begun when this did. */
    uint32_t step;                                  /* 0: it falls, 1: it is pulled long, 2: it goes */
    uint32_t drawn;                                 /* at which vertical blank */
    uint32_t state;
    uint32_t unknown_too;
};
enum { NOT_AT_ALL, GOES, GONE };                    /* state */
#define CORNERS       0x8C0EBB14u                   /* vector[6]: of the two parts */
#define CORNER_OF     0x8C0EBB7Cu                   /* uint32_t[8]: which of them each vertex is */
#define PLACES_ON_IT  0x8C0EBB5Cu                   /* spot[4] */

/* The window has it all the way to its edges (wide.h), and as sharp as it was. So it leaves there like that, in one part. */
static const uint8_t outer_corners[4] = {0, 4, 2, 5};
static float farther_out(float x) { return x < -319.0f ? x - (float)swd_margin() : x > 319.0f ? x + (float)swd_margin() : x; }
static void go_on_leaving(kr_ctx *c);
static void leave_as_it_was(kr_ctx *c, void *user) {
    (void)user;
    go_on_leaving(c);
}

/* 0x8C0BFD20: once a frame, however often it is called */
#define STEP_ROUTINE 0x8C0BFD20u
static void go_on_leaving(kr_ctx *c) {
    ENTER(0x8c0bfd20u);
    FRAME(352);
    struct leaving *l = EDIT(struct leaving, LEAVING);
    vector angles = {l->turned, 0.0f, 0.0f};
    float light = 4095.0f - l->far;
    uint32_t grey = (uint32_t)whole(0.0625f * (light > 0.0f ? light : 0.0f)) & 255u, blanks = *VIEW(uint32_t, BLANKS);
    if (l->drawn == blanks) return;
    if (kr_picture_is_kept()) kr_picture_aside(c, leave_as_it_was, NULL);
    l->drawn = blanks;
    matrix m;
    swd_no_turn(c, &m);
    swd_turn_by_angles(c, &angles, &m);
    if (l->step == 0) {
        l->far = 0.0f;
        l->turned -= 546.0f;
        if (!(l->turned > -16384.0f)) {
            l->turned = -16384.0f;
            l->frames = 0.0f;
            l->step = 1;
        }
    } else if (l->step == 1) {
        float longer = l->frames * 0.23333334922790527f + 1.0f;
        if (!(30.0f > l->frames)) l->step = 2;
        l->frames += 1.0f;
        for (int i = 4; i < 7; i++) m.m[i] *= longer;
    } else if (l->step == 2) {
        for (int i = 4; i < 7; i++) m.m[i] *= 8.0f;
        l->far += 128.0f;
        if (!(4096.0f > l->far)) {
            l->state = GONE;
            swd_set_meanwhile(c, 0);
        }
    }
    m.m[12] = 0.0f;
    m.m[13] = 240.0f;
    m.m[14] = l->far + 512.0f;
    memcpy(c->xf, &m, sizeof c->xf);

    const struct window *w = VIEW(struct window, WINDOW);
    struct { float x, y, depth; } seen[6];
    for (uint32_t i = 0; i < 6; i++) {
        if (i) SPEND(72);
        const vector *v = VIEW(vector, CORNERS + 12u * i);
        float across = farther_out(v->x);
        float x = turned(c, 0, across, v->y, v->z), y = turned(c, 1, across, v->y, v->z), z = turned(c, 2, across, v->y, v->z);
        if (0.001f > z) z = 0.001f;
        float root = 1.0f / sqrtf(z), scale = root * root * w->distance;
        seen[i].x = x * scale + w->middle.x;
        seen[i].y = y * scale + w->middle.y;
        seen[i].depth = scale;
    }

    swd_open_picture(c);
    struct description *d = EDIT(struct description, ROAD);
    d->set = 0x2001C2u;
    d->culling = 0;
    d->fog = 2;
    d->blend_source = 10;
    d->blend_target = 11;
    d->list = SOLID;
    uint32_t queue = 0;
    for (uint32_t i = 0; i < (kr_aside ? 4u : 8u); i++) {
        if (i) SPEND(158);
        if ((i & 3u) == 0) {                        /* the left part, and then the right one */
            if (i) swd_close_strip(c, STRIPS, queue);
            d->texture = i ? RIGHT_PART : LEFT_PART;
            swd_describe(c, ROAD);
            if (kr_aside) d->header.words[3] = KR_PICTURE_KEPT;
            swd_make_header(c, STRIPS, ROAD);
            swd_send_made_header(c, STRIPS);
            queue = i ? swd_send_strip_header(c, STRIPS, queue) : swd_open_strip(c, STRIPS);
        }
        uint32_t corner = kr_aside ? outer_corners[i] : *VIEW(uint32_t, CORNER_OF + 4u * i);
        spot place = *VIEW(spot, PLACES_ON_IT + 8u * (i & 3u));
        if (kr_aside && place.y > 0.0f) place.y = 1.0f;                             /* not only as far as 480 rows of 512 */
        struct vertex *v = QUEUE(struct vertex, queue);
        *v = (struct vertex){(i & 3u) == 3 ? LAST_VERTEX : VERTEX, seen[corner].x, seen[corner].y, seen[corner].depth,
                             {.at = place}, 0xFF000000u | grey * 0x010101u, 0};
        SEND(queue);
        queue += 32u;
    }
    swd_close_strip(c, STRIPS, queue);
    swd_close_picture(c);
    if (!kr_aside) swd_look_at_controllers(c);
}
PORT(8c0bfd20) { go_on_leaving(c); }

/* 0x8C0C0220 */
static void begin_to_leave(kr_ctx *c) {
    ENTER(0x8c0c0220u);
    FRAME(4);
    struct leaving *l = EDIT(struct leaving, LEAVING);
    *l = (struct leaving){.unknown = 4.0f, .was_open = *VIEW(uint32_t, IS_OPEN), .state = GOES};
    if (l->was_open) {
        swd_draw_only(c, 0, 0, 2, 2);
        swd_close_picture(c);
    }
    whole_screen(c);
    swd_set_meanwhile(c, STEP_ROUTINE);
}
PORT(8c0c0220) { begin_to_leave(c); }

/* 0x8C0C0380 and 0x8C0C0420 */
static void leave(kr_ctx *c) {
    ENTER(0x8c0c0380u);
    FRAME(40);
    for (int i = 0; i < 3; i++) swd_next_frame(c);
    static const uint8_t black[4];
    swd_fill_behind(c, black);
    swd_keep_picture(c);
    begin_to_leave(c);
}
PORT(8c0c0380) { leave(c); }
void swd_begin_to_load(kr_ctx *c) {
    ENTER(0x8c0c0420u);
    FRAME(4);
    leave(c);
}
PORT(8c0c0420) { swd_begin_to_load(c); }

/* 0x8C0C02E0 */
void swd_end_to_load(kr_ctx *c, int at_once) {
    ENTER(0x8c0c02e0u);
    FRAME(32);
    struct leaving *l = EDIT(struct leaving, LEAVING);
    if (!at_once && l->state != NOT_AT_ALL && l->state != GONE) {
        for (;;) {
            go_on_leaving(c);
            swd_next_frame(c);
            if (l->state == GONE) break;
            SPEND(7);
        }
    }
    l->state = NOT_AT_ALL;
    if (l->was_open) swd_open_picture(c);
    swd_set_meanwhile(c, 0);
    swd_draw_only(c, 0, 0, 639, 479);
    forget_picture(c);
}
PORT(8c0c02e0) { swd_end_to_load(c, c->r[4] != 0); }
