/* OpenDemolition's port: what lies behind everything else: the sky, and the fog in between.
 *
 * The sky is a picture that stands upright before the camera and never comes nearer. It moves by as
 * much as the camera turns and tilts, and leans when the camera leans. It is drawn twice, side by
 * side, so that there is always enough of it. What it leaves free above and below is filled with two
 * triangles as wide as the screen, one in the colour of the sky's upper edge and one in the fog's.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

#include <math.h>
#include <string.h>

/* What becomes of the arena's file */
#define PICTURE_HEADER   0x8C1F64E0u                /* 32 bytes for the tile accelerator */
#define PICTURE_CORNERS  0x8C1F7600u                /* vector[4], in the picture's own units */
#define PICTURE_PLACES   0x8C20BDA4u                /* uint32_t[4]: where those are in the texture */
#define PICTURE          0x8C1F8EECu                /* matrix: how large it is and where its middle lies */
#define SECOND_PICTURE   0x8C1F8EACu                /* matrix: one width further */
#define PLAIN_HEADER     0x8C1F22A0u
#define FILLED           0x8C0E55C4u                /* vector[6]: the corners of the two triangles */
#define FILLED_ORDER     0x8C0E560Cu                /* uint32_t[6] */
#define ABOVE            0x8C1F8654u                /* the two colours */
#define BELOW            0x8C1F7F94u
#define SHOWN            0x8C1F22C0u                /* struct shown[6] */

#define PER_TURN 0.001220703125f                    /* the sky goes round five times in a full turn, 80 units each time */

struct shown { float x, y, depth, z; };             /* a point on the screen, and how far away it was */

/* 0x8C058940: puts points on the screen */
static void show(kr_ctx *c, const lens *l, uint32_t from, uint32_t to, uint32_t result, const spot *middle) {
    ENTER(0x8c058940u);
    float x = middle->x, y = middle->y;
    const vector *v = VIEW(vector, from), *end = VIEW(vector, to);
    for (struct shown *s = kr_port_edit(result, (to - from) / sizeof *v * sizeof *s);; s++) {
        float seen[4];
        swd_through(l, v, seen);
        float depth = 1.0f / seen[0];
        *s = (struct shown){depth * seen[2] + x, depth * seen[3] + y, depth, seen[1]};
        if (++v >= end) break;
        SPEND(22);
    }
}
PORT(8c058940) {
    lens l;
    memcpy(&l, c->xf, sizeof l);
    show(c, &l, c->r[4], c->r[5], c->r[6], VIEW(spot, c->r[7]));
}

/* a and then m, where every row of a counts in full */
static matrix after(const matrix *m, const matrix *a) {
    matrix result;
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 4; i++) {
            const float *v = &a->m[row * 4];
            result.m[row * 4 + i] = m->m[i] * v[0] + m->m[4 + i] * v[1] + m->m[8 + i] * v[2] + m->m[12 + i] * v[3];
        }
    return result;
}

/* The four corners as one strip */
static uint32_t send_picture(kr_ctx *c, uint32_t queue, int white, unsigned turn) {
    for (uint32_t i = 0; i < 4; i++, queue += 32u) {
        if (i) SPEND(turn);
        const struct shown *s = VIEW(struct shown, SHOWN + i * 16u);
        struct vertex *v = QUEUE(struct vertex, queue);
        v->control = i == 3 ? LAST_VERTEX : VERTEX;
        v->x = s->x;
        v->y = s->y;
        v->depth = s->depth;
        v->texture.packed = *VIEW(uint32_t, PICTURE_PLACES + i * 4u);
        if (white) v->colour = 0xFFFFFFFFu;         /* and it stays that in both queues */
        SEND(queue);
    }
    return queue;
}

static uint32_t send_header(kr_ctx *c, uint32_t queue, uint32_t header) {
    memcpy(QUEUE(struct vertex, queue), VIEW(struct vertex, header), 32);
    SEND(queue);
    return queue + 32u;
}

/* 0x8C05A360 */
void swd_draw_sky(kr_ctx *c) {
    ENTER(0x8c05a360u);
    uint32_t places = VIEW(struct strips, STRIPS)->places;
    const struct window *w = VIEW(struct window, WINDOW);
    matrix camera;
    swd_back(c, VIEW(matrix, VIEW_MATRIX), &camera);
    int32_t turn = swd_turn_y(c, &camera);
    swd_turn_around_y(c, -turn, &camera);
    int32_t tilt = swd_turn_x(c, &camera);
    if (fabsf((float)tilt) > 16384.0f) tilt = 0x8000 - tilt;
    swd_turn_around_x(c, -tilt, &camera);
    int32_t lean = swd_turn_z(c, &camera);

    /* The camera as the picture sees it: it looks straight on, 64 units away. */
    float cos = kr_turn_sine((uint32_t)lean + 0x4000u), sin = kr_turn_sine((uint32_t)lean);
    matrix before = {{cos, -sin, 0, 0, sin, cos, 0, 0, 0, 0, 1.0f, 0,
                      (float)(turn * 5 & 0xFFFF) * PER_TURN, (float)(tilt * -5) * PER_TURN, -64.0f, 0}};
    matrix seen;
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++) seen.m[row * 4 + i] = before.m[i * 4 + row];
    for (int i = 0; i < 3; i++) {
        const float *a = &before.m[i * 4], *place = &before.m[12];
        seen.m[12 + i] = a[0] * -place[0] + a[1] * -place[1] + a[2] * -place[2] + 0.0f;
    }
    seen.m[3] = seen.m[7] = seen.m[11] = seen.m[15] = 0.0f;
    seen = after(&seen, VIEW(matrix, PICTURE));

    uint32_t queue = send_header(c, swd_open_queue(c, places), PICTURE_HEADER);
    lens l;
    swd_make_lens(&seen, &l);
    show(c, &l, PICTURE_CORNERS, PICTURE_CORNERS + 48u, SHOWN, &w->middle);
    queue = send_picture(c, queue, 1, 68);
    seen = after(&seen, VIEW(matrix, SECOND_PICTURE));
    swd_make_lens(&seen, &l);
    show(c, &l, PICTURE_CORNERS, PICTURE_CORNERS + 48u, SHOWN, &w->middle);
    queue = send_picture(c, queue, 0, 53);

    /* Above and below it, a little nearer than the end of the world */
    float wide = w->width * 64.0f / w->distance;
    vector *corners = kr_port_edit(FILLED, 6 * sizeof *corners);
    corners[3].x = corners[2].x = wide;
    corners[1].x = corners[0].x = -wide;
    queue = send_header(c, queue, PLAIN_HEADER);
    before.m[12] = 0.0f;
    before.m[14] = -64.0f;
    swd_back(c, &before, &seen);
    swd_make_lens(&seen, &l);
    show(c, &l, FILLED, FILLED + 48u, SHOWN, &w->middle);
    float depth = w->distance * 0.01484375f;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(4);
        EDIT(struct shown, SHOWN + i * 16u)->depth = depth;
    }
    memset(&l.m[12], 0, 4 * sizeof l.m[0]);         /* the third corners have no place, only a direction */
    show(c, &l, FILLED + 48u, FILLED + 72u, SHOWN + 64u, &w->middle);
    for (uint32_t i = 4; i < 6; i++) {
        if (i > 4) SPEND(4);
        EDIT(struct shown, SHOWN + i * 16u)->depth = depth;
    }
    for (uint32_t i = 0; i < 6; i++, queue += 32u) {
        if (i) SPEND(104);
        const struct shown *s = VIEW(struct shown, SHOWN + *VIEW(uint32_t, FILLED_ORDER + i * 4u) * 16u);
        struct vertex *v = QUEUE(struct vertex, queue);
        v->control = i % 3 == 2 ? LAST_VERTEX : VERTEX;
        v->x = s->x;
        v->y = s->y;
        v->depth = s->depth;
        v->colour = *VIEW(uint32_t, i > 2 ? BELOW : ABOVE);
        SEND(queue);
    }
    /* The game counts in words here, where everything else counts in bytes. The tile accelerator takes any place. */
    *EDIT(uint32_t, places) = (*VIEW(uint32_t, places) & 0xFC000000u) + ((queue & 0x03FFFFFFu) << 2);
}
PORT(8c05a360) { swd_draw_sky(c); }

/* ---- the fog ------------------------------------------------------------------------------------------------ */

#define FOG_COLOUR 0x8C1F1A44u                      /* uint8_t[3], from the arena's file */
#define FOG_TABLE  0x8C1F8048u                      /* float[129]: how thick it is, from far to near */

/* 0x8C0589E0: a number as the graphics chip has it: eight bits and a power of two */
static uint32_t in_chip_format(kr_ctx *c, float x) {
    ENTER(0x8c0589e0u);
    uint32_t bits = kr_f_bits(x);
    return ((bits & 0x7F0000u) | 0x800000u) >> 8 | (((bits >> 23 & 255u) - 127u) & 255u);
}
PORT(8c0589e0) { c->r[0] = in_chip_format(c, kr_f(c, 4)); }

/* 0x8C058A20: begins and becomes complete at two distances. The chip counts these from far to near: 16 to every power
 * of two. */
static void make_fog(kr_ctx *c) {
    ENTER(0x8c058a20u);
    const uint8_t *colour = kr_port_view(FOG_COLOUR, 3);
    swd_fog_colour(c, (uint32_t)colour[0] << 16 | (uint32_t)colour[1] << 8 | colour[2]);
    swd_fog_density(c, in_chip_format(c, 0.252f));
    float *thick = kr_port_edit(FOG_TABLE, 129 * sizeof *thick);
    for (uint32_t i = 0; i < 129; i++) {
        if (i) SPEND(28);
        float far = 4.032f / (float)((i % 16u + 16u) << i / 16u);
        thick[i] = 0.068f > far ? 0.0f : far > 0.126f ? 1.0f : (far - 0.068f) * 17.24138f;
    }
    swd_fog_table(c, thick);
}
PORT(8c058a20) { make_fog(c); }

/* ---- with an arena -------------------------------------------------------------------------------------- */

#define PICTURE_HEIGHT  0x8C1F7FBCu                 /* int32_t: how large the picture is that the file has, in pixels, */
#define PICTURE_WIDTH   0x8C1EC9E0u
#define HORIZON         0x8C1F1A68u                 /* and which row of it is as high as the camera */
#define PICTURE_TEXTURE 0x8C0E55A4u                 /* uint32_t: struct texture, */
#define TEXTURE_WIDTH   0x8C1F8E9Cu                 /* int32_t: and how large that is */
#define TEXTURE_HEIGHT  0x8C1F8EA8u
#define PICTURE_PALETTE 0x8C1F9AB0u                 /* int32_t */
#define PICTURE_COLOURS 0x8C1F8040u
#define PICTURE_MOVED   0x8C1F1A00u                 /* matrix: its middle, seen from its corner */

/* 0x8C06F080: a place on a texture as a vertex has it: the upper half of a float */
static uint16_t half_of(kr_ctx *c, float place) {
    ENTER(0x8c06f080u);
    uint32_t bits;
    memcpy(&bits, &place, 4);
    return (uint16_t)(bits >> 16);
}
PORT(8c06f080) { c->r[0] = half_of(c, kr_f(c, 4)); }

static int32_t turned_round(uint32_t at) {          /* The file has the most significant byte first. */
    const uint8_t *b = VIEW(uint8_t, at);
    return (int32_t)((uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]);
}
static void keep_header(uint32_t to, uint32_t description) {
    struct header *h = kr_port_edit(to, 32);
    h[0] = VIEW(struct description, description)->header;
    memset(&h[1], 0xFF, sizeof h[1]);
}

/* 0x8C070240 */
PORT(8c070240) {
    ENTER(0x8c070240u);
    FRAME(248);                                     /* The two descriptions below keep a field that nobody sets. */
    uint32_t file = c->r[4];
    int32_t bytes = (int32_t)c->r[5];
    int32_t height = turned_round(file), width = turned_round(file + 4u), horizon = turned_round(file + 8u);
    *EDIT(int32_t, PICTURE_HEIGHT) = height;
    *EDIT(int32_t, PICTURE_WIDTH) = width;
    *EDIT(int32_t, HORIZON) = horizon;
    *EDIT(uint32_t, PICTURE_TEXTURE) = 0;
    swd_load_pictures(c, file + 12u, bytes - 12, PICTURE_PALETTE, PICTURE_COLOURS, PICTURE_TEXTURE);
    const struct texture *t = VIEW(struct texture, *VIEW(uint32_t, PICTURE_TEXTURE));
    *EDIT(int32_t, TEXTURE_WIDTH) = t->width;
    *EDIT(int32_t, TEXTURE_HEIGHT) = t->height;

    /* Half a pixel in from the edges */
    uint16_t (*place)[2] = kr_port_edit(PICTURE_PLACES, 16);            /* the one downwards, and the one across */
    float across = (float)t->width + (float)t->width, down = (float)t->height + (float)t->height;
    place[1][1] = place[3][1] = half_of(c, 1.0f - 1.0f / across);
    place[2][0] = place[3][0] = half_of(c, 1.0f - 1.0f / down);
    place[2][1] = place[0][1] = half_of(c, 1.0f / across);
    place[1][0] = place[0][0] = half_of(c, 1.0f / down);

    matrix *picture = EDIT(matrix, PICTURE), *moved = EDIT(matrix, PICTURE_MOVED), *second = EDIT(matrix, SECOND_PICTURE);
    swd_no_turn(c, picture);
    swd_no_turn(c, moved);
    swd_no_turn(c, second);
    const struct window *w = VIEW(struct window, WINDOW);
    float size = w->width * 64.0f / (w->distance * (float)width);
    vector sizes = {size, size, 1.0f};
    swd_stretch(c, picture, &sizes);
    moved->m[12] = (float)(-width / 2);
    moved->m[13] = (float)(height - horizon);
    moved->m[14] = 0.0f;
    second->m[12] = (float)width;
    second->m[13] = second->m[14] = 0.0f;
    vector *corner = kr_port_edit(PICTURE_CORNERS, 4 * sizeof(vector));
    corner[0].x = corner[2].x = 0.0f;
    corner[1].x = corner[3].x = (float)width;
    corner[0].y = corner[1].y = 0.0f;
    corner[2].y = corner[3].y = (float)horizon;
    vector *filled = kr_port_edit(FILLED, 4 * sizeof(vector));
    filled[0].y = filled[2].y = (float)(height - horizon) * size;
    filled[1].y = filled[3].y = (float)height * size - 1.0f;
    *picture = after(picture, moved);

    uint32_t description = c->r[15] + 16u;
    struct description *d = EDIT(struct description, description);
    swd_describe_with_holes(c, description);
    d->set = 0x1102;
    d->palette = *VIEW(int32_t, PICTURE_PALETTE) >> 4;
    d->culling = 0;
    d->clamp = 3;
    d->fog = 2;
    swd_describe_texture(c, description, *VIEW(uint32_t, PICTURE_TEXTURE));
    keep_header(PICTURE_HEADER, description);
    swd_describe_with_holes(c, description);
    d->set = 0x10A;
    d->shading = 1;
    d->culling = 0;
    d->fog = 2;
    swd_describe(c, description);
    keep_header(PLAIN_HEADER, description);
}
