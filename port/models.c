/* OpenDemolition's port: models: their points on the screen, the light on them, and their strips.
 *
 * A model is a shape with points and parts. A part has one material and a number of strips, which are
 * lists of points. First all points are put on the screen, then lit, and then part after part is sent.
 * Where something comes nearer to the eye than a tenth of a unit, its triangles have to be cut there,
 * because the screen has no place for what lies behind the eye. That is done one triangle at a time.
 *
 * A material can be plain, textured or shiny. A shiny one shows a texture that depends on where a
 * surface faces and not on its points, like a reflection. A textured one can have that on top.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "models.h"
#include "wide.h"

#include <math.h>

#define NEAREST 0.1f

/* A point as the camera sees it. Up to 255 of them are kept in the operand cache, more in main memory. */
struct seen {
    float x, y, depth, distance;                    /* on the screen, and how far away */
    argb light;                                     /* what falls on it, 0 to 255 */
};
/* The same before it was put on the screen, for cutting */
struct unseen { float x, y, distance, unused; };

struct model {
    uint32_t shape;
    uint32_t number, kit;                           /* which shape of which kit that is */
    uint32_t flags;
    uint32_t textures;                              /* struct texture */
    uint32_t points;                                /* vector */
    uint32_t unknown_too[4];
    uint32_t lights;                                /* argb for each point if that never changes, or none */
    uint32_t lamps;                                 /* struct lamp */
    float radius;
    uint16_t unknown_four;
    int16_t glow;                                   /* which colour it glows in, or none for a changing one */
    struct { uint16_t texture, unknown; } moving[]; /* where its moving textures are now */
};
enum { GLOWS = 0x80, HIDDEN = 0x800, LAST_OF_ALL = 0x1000 };       /* flags of a model */
struct lamp { uint32_t next, unknown; vector place; uint32_t unknown_too[3]; uint16_t count; };
_Static_assert(offsetof(struct shape, radius) == 0x38 && offsetof(struct part, places) == 20 && sizeof(struct material) == 96 &&
               offsetof(struct material, texture) == 0x5A && offsetof(struct model, lights) == 0x28 &&
               offsetof(struct model, moving) == 0x38, "a model");

#define SMALL_STORE   0x7C001000u                   /* for up to 255 points */
#define LARGE_STORE   0x8C0EB284u                   /* where the one for up to 2,560 is */
#define UNSEEN        0x8C0ED2C0u                   /* struct unseen[] */
#define LIGHT_FROM    0x8C1B8668u                   /* vector[4]: where the light comes from */
#define LIGHT_COLOURS 0x8C1B8698u                   /* matrix: a row for each light */
#define LIGHT_ALWAYS  0x8C1B86D8u                   /* argb */
#define LIT           0x8C2FDE00u                   /* how much of each light falls on up to 128 points */
#define GLOW          0x8C0EB28Cu                   /* 0: no glow, 1: a changing one, else 1 more than which */
#define GLOW_COLOUR   0x8C0EB290u
#define GLOW_TEXTURES 0x8C203A68u                   /* two header words each, 16 bytes apart */
#define FRAMES        0x8C0E53FCu                   /* counts them */

/* ---- points on the screen --------------------------------------------------------------------------------- */

/* 0x8C0C0460, and 0x8C0C04E0 where the light on each point is known. Two points at a time, so one more than there are if
 * their number is odd. */
static void show_points(kr_ctx *c, const lens *l, uint32_t points, uint32_t end, uint32_t to, uint32_t lights,
                        const spot *middle) {
    ENTER(lights ? 0x8c0c04e0u : 0x8c0c0460u);
    for (;;) {
        for (int i = 0; i < 2; i++, points += sizeof(vector), to += sizeof(struct seen)) {
            float seen[4];
            swd_through(l, VIEW(vector, points), seen);
            struct seen *s = EDIT(struct seen, to);
            s->distance = seen[1];
            s->depth = 1.0f / seen[0];
            s->y = s->depth * seen[3] + middle->y;
            s->x = s->depth * seen[2] + middle->x;
            if (lights) s->light = VIEW(argb, lights)[0], lights += sizeof(argb);
        }
        if (points >= end) break;
        SPEND(lights ? 52 : 36);
    }
}
PORT(8c0c0460) {
    lens l;
    memcpy(&l, c->xf, sizeof l);
    show_points(c, &l, c->r[4], c->r[5], c->r[6], 0, VIEW(spot, c->r[7]));
}
PORT(8c0c04e0) {
    lens l;
    memcpy(&l, c->xf, sizeof l);
    spot middle = {kr_f(c, 4), kr_f(c, 5)};
    show_points(c, &l, c->r[4], c->r[5], c->r[6], c->r[7], &middle);
}

/* 0x8C0C05E0: points that are all in front of the eye. The last column of the matrix is used for the scale. */
static void show_in_front(kr_ctx *c, matrix *m, uint32_t points, uint32_t count, uint32_t to, uint32_t lights) {
    ENTER(0x8c0c05e0u);
    FRAME(8);
    for (int row = 0; row < 4; row++) m->m[row * 4 + 3] = m->m[row * 4 + 2] * FAR_AWAY;
    lens l;
    swd_make_lens(m, &l);
    show_points(c, &l, points, points + count * sizeof(vector), to, lights, &VIEW(struct window, WINDOW)->middle);
}
PORT(8c0c05e0) {
    show_in_front(c, EDIT(matrix, c->r[4]), c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C0BEBE0: points that may also be too near or behind the eye. The result for those is of no use. */
static void show_anywhere(kr_ctx *c, const matrix *m, uint32_t points, uint32_t end, uint32_t unseen, uint32_t to,
                          uint32_t window) {
    ENTER(0x8c0bebe0u);
    struct { float distance; spot middle; } w;
    memcpy(&w, VIEW(vector, window), sizeof w);
    for (;;) {
        const vector *p = VIEW(vector, points);
        const float *a = m->m;
        vector v = {a[0] * p->x + a[4] * p->y + a[8] * p->z + a[12], a[1] * p->x + a[5] * p->y + a[9] * p->z + a[13],
                    a[2] * p->x + a[6] * p->y + a[10] * p->z + a[14]};
        float root = 1.0f / sqrtf(v.z > 0.0f ? v.z : 0.0f), depth = w.distance * (root * root);
        memcpy(EDIT(struct unseen, unseen), &v, sizeof v);
        struct seen *s = EDIT(struct seen, to);
        s->distance = v.z;
        s->depth = depth;
        s->y = v.y * depth + w.middle.y;
        s->x = v.x * depth + w.middle.x;
        points += sizeof(vector);
        unseen += sizeof(struct unseen);
        to += sizeof(struct seen);
        if (points >= end) break;
        SPEND(29);
    }
}
PORT(8c0bebe0) {
    matrix m;
    memcpy(&m, c->xf, sizeof m);
    show_anywhere(c, &m, c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C0C06A0 */
static void show_near(kr_ctx *c, const matrix *m, uint32_t points, uint32_t count, uint32_t unseen, uint32_t to,
                      uint32_t lights) {
    ENTER(0x8c0c06a0u);
    FRAME(24);
    ON_STACK(4) show_anywhere(c, m, points, points + count * sizeof(vector), unseen, to, WINDOW + offsetof(struct window, distance));
    if (!lights) return;
    for (uint32_t i = 0; i < count; i++) {
        if (i) SPEND(15);
        EDIT(struct seen, to + i * sizeof(struct seen))->light = *VIEW(argb, lights + i * sizeof(argb));
    }
}
PORT(8c0c06a0) {
    show_near(c, VIEW(matrix, c->r[4]), c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15]),
              *VIEW(uint32_t, c->r[15] + 4u));
}

/* ---- light -------------------------------------------------------------------------------------------------- */

/* 0x8C0C07E0: how much each of three lights falls on a surface that faces somewhere. `from` has the lights in its
 * columns. Two at a time, and always one pair more than it takes. */
static void meet_lights(kr_ctx *c, const matrix *from, uint32_t normals, uint32_t to, uint32_t end) {
    ENTER(0x8c0c07e0u);
    const float *a = from->m;
    for (;;) {
        for (int i = 0; i < 2; i++, normals += sizeof(vector), to += 16u) {
            const vector *n = VIEW(vector, normals);
            float meets[3];
            for (int light = 0; light < 3; light++) {
                float much = a[light] * n->x + a[4 + light] * n->y + a[8 + light] * n->z + a[12 + light] * 0.0f;
                meets[light] = much > 0.0f ? much : 0.0f;
            }
            memcpy(kr_port_edit(to, sizeof meets), meets, sizeof meets);
        }
        if (normals + sizeof(vector) >= end + 2 * sizeof(vector)) break;
        SPEND(38);
    }
}
PORT(8c0c07e0) {
    matrix from;
    memcpy(&from, c->xf, sizeof from);
    meet_lights(c, &from, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C0C0840 only loads the SH-4's matrix. */
PORT(8c0c0840) {
    ENTER(0x8c0c0840u);
    memcpy(c->xf, VIEW(matrix, c->r[4]), sizeof c->xf);
}

/* 0x8C0C0880, and 0x8C0C0900 for colours without the rest of a point: what colour the lights make together */
static void add_lights(kr_ctx *c, const matrix *colours, uint32_t met, uint32_t end, const argb *always, uint32_t to,
                       uint32_t apart) {
    ENTER(apart == sizeof(argb) ? 0x8c0c0900u : 0x8c0c0880u);
    const float *a = colours->m, more[4] = {always->a, always->r, always->g, always->b};
    for (;;) {
        const float *meets = VIEW(float, met);
        float sum[4], *light = &EDIT(argb, to)->a;
        for (int i = 0; i < 4; i++)
            sum[i] = a[i] * meets[0] + a[4 + i] * meets[1] + a[8 + i] * meets[2] + a[12 + i] * meets[3] + more[i];
        for (int i = 0; i < 4; i++) light[i] = sum[i] > 1.0f ? 255.0f : 255.0f * sum[i];
        met += 16u;
        to += apart;
        if (met >= end) break;
        SPEND(apart == sizeof(argb) ? 33 : 32);
    }
}
PORT(8c0c0880) {
    matrix colours;
    memcpy(&colours, c->xf, sizeof colours);
    add_lights(c, &colours, c->r[4], c->r[5], VIEW(argb, c->r[6]), c->r[7] + offsetof(struct seen, light), sizeof(struct seen));
}
PORT(8c0c0900) {
    matrix colours;
    memcpy(&colours, c->xf, sizeof colours);
    add_lights(c, &colours, c->r[4], c->r[5], VIEW(argb, c->r[6]), c->r[7], sizeof(argb));
}

/* 0x8C0C0980 for points, 0x8C0C09E0 for colours alone */
static void light_up(kr_ctx *c, const matrix *from, uint32_t normals, uint32_t count, const matrix *colours,
                     const argb *always, uint32_t to, uint32_t apart) {
    ENTER(apart == sizeof(argb) ? 0x8c0c09e0u : 0x8c0c0980u);
    FRAME(28);
    meet_lights(c, from, normals, LIT, normals + count * sizeof(vector));
    ENTER(0x8c0c0840u);
    add_lights(c, colours, LIT, LIT + count * 16u, always, to, apart);
}
PORT(8c0c0980) {
    matrix from;
    memcpy(&from, c->xf, sizeof from);
    light_up(c, &from, c->r[4], c->r[5], VIEW(matrix, c->r[6]), VIEW(argb, c->r[7]),
             *VIEW(uint32_t, c->r[15]) + offsetof(struct seen, light), sizeof(struct seen));
}
PORT(8c0c09e0) {
    matrix from;
    memcpy(&from, c->xf, sizeof from);
    light_up(c, &from, c->r[4], c->r[5], VIEW(matrix, c->r[6]), VIEW(argb, c->r[7]), *VIEW(uint32_t, c->r[15]), sizeof(argb));
}

/* ---- colours -------------------------------------------------------------------------------------------------- */

static uint32_t lit(const argb *light) {
    return ((uint32_t)whole(light->r) << 8 | (uint32_t)whole(light->g)) << 8 | (uint32_t)whole(light->b);
}

/* 0x8C0C0740: the light on something with a colour */
static uint32_t lit_colour(kr_ctx *c, const argb *light, const argb *colour) {
    ENTER(0x8c0c0740u);
    argb both = {0, light->r * colour->r, light->g * colour->g, light->b * colour->b};
    return lit(&both);
}
PORT(8c0c0740) { c->r[0] = lit_colour(c, VIEW(argb, c->r[4]), VIEW(argb, c->r[5])); }

/* 0x8C0B99A0: a colour as a vertex has it, twice as bright */
static uint32_t brighter_byte(float part) { return 0.5f > part ? (uint32_t)whole(part * 511.0f) : 255u; }
static uint32_t pack_brighter(kr_ctx *c, const argb *colour) {
    ENTER(0x8c0b99a0u);
    uint32_t a = 1.0f > colour->a ? (uint32_t)whole(colour->a * 255.5f) : 255u;
    return ((a << 8 | brighter_byte(colour->r)) << 8 | brighter_byte(colour->g)) << 8 | brighter_byte(colour->b);
}
PORT(8c0b99a0) { c->r[0] = pack_brighter(c, VIEW(argb, c->r[4])); }

static uint32_t alpha_of(const struct material *m) {
    return (1.0f > m->colour.a ? (uint32_t)whole(m->colour.a * 255.5f) : 255u) << 24;
}

/* ---- parts, all in front of the eye ---------------------------------------------------------------------------- */

static const struct seen *point_at(uint32_t points, uint32_t number) {
    return VIEW(struct seen, points + number * sizeof(struct seen));
}

/* The next strip: how many points it has. `*at` goes on to the first of them. */
static uint32_t next_strip(uint32_t *at) {
    uint32_t count = *VIEW(uint16_t, *at + 2u);
    *at += 4u;
    return count;
}

/* 0x8C0B9A60: the last word of a header with the address of another texture */
static uint32_t with_texture(kr_ctx *c, uint32_t word, const struct texture *texture) {
    ENTER(0x8c0b9a60u);
    return texture->address >> 3 | (word & 0xFFF00000u);
}
PORT(8c0b9a60) { c->r[0] = with_texture(c, c->r[4], VIEW(struct texture, c->r[5])); }

static void take_moving_texture(kr_ctx *c, struct material *m, uint32_t textures) {
    if (m->flags & TEXTURE_MOVES)
        m->header.words[3] = with_texture(c, m->header.words[3],
                                          VIEW(struct texture, textures + m->texture * sizeof(struct texture)));
}

/* 0x8C0BB7A0 */
static void send_plain(kr_ctx *c, const struct material *m, const struct part *part, uint32_t points) {
    ENTER(0x8c0bb7a0u);
    FRAME(52);
    uint32_t place = place_in(SOLID), queue = swd_send_header(c, swd_open_queue(c, place), &m->header);
    uint32_t at = part->strips;
    for (uint32_t strips = part->strip_count; strips; strips--) {
        uint32_t count = next_strip(&at) & 0x1FFFu;
        for (uint32_t left = count; left; left--, at += 2u, queue += 32u) {
            const struct seen *s = point_at(points, *VIEW(uint16_t, at));
            struct vertex *v = QUEUE(struct vertex, queue);
            v->x = s->x;
            v->y = s->y;
            v->depth = s->depth;
            v->colour = lit_colour(c, &s->light, &m->colour);
            v->control = left > 1 ? VERTEX : LAST_VERTEX;
            SEND(queue);
            if (left > 1) SPEND(35);
        }
        if (strips > 1) SPEND(58);
    }
    swd_close_queue(place, queue);
}
PORT(8c0bb7a0) { send_plain(c, VIEW(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6]); }

/* 0x8C0B87E0: the strips of a textured part */
static uint32_t send_textured_strips(kr_ctx *c, const struct part *part, uint32_t queue, uint32_t points, int unlit,
                                     uint32_t colour) {
    ENTER(0x8c0b87e0u);
    uint32_t at = part->strips;
    const uint32_t *place = VIEW(uint32_t, part->places);
    for (uint32_t strips = part->strip_count; strips; strips--) {
        for (uint32_t left = next_strip(&at); left; left--, at += 2u, queue += 32u) {
            const struct seen *s = point_at(points, *VIEW(uint16_t, at));
            struct vertex *v = QUEUE(struct vertex, queue);
            v->control = left > 1 ? VERTEX : LAST_VERTEX;
            v->x = s->x;
            v->y = s->y;
            v->depth = s->depth;
            v->texture.packed = *place++;
            v->colour = unlit ? colour : lit(&s->light) | colour;
            SEND(queue);
            if (left > 1) SPEND(52);
        }
        if (strips > 1) SPEND(62);
    }
    return queue;
}
PORT(8c0b87e0) {
    c->r[0] = send_textured_strips(c, VIEW(struct part, c->r[4]), c->r[5], c->r[6], (int)c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C0BB460 */
static void send_textured(kr_ctx *c, struct material *m, const struct part *part, uint32_t points, uint32_t textures) {
    ENTER(0x8c0bb460u);
    FRAME(36);
    uint32_t alpha = alpha_of(m), place = place_in(m->flags & (THROUGH | MIXED) ? SEE_THROUGH : SOLID);
    int unlit = (m->flags & UNLIT) != 0;
    take_moving_texture(c, m, textures);
    uint32_t queue = swd_send_header(c, swd_open_queue(c, place), &m->header);
    ON_STACK(4) queue = send_textured_strips(c, part, queue, points, unlit, unlit ? alpha | 0x0FFFFFFFu : alpha);
    swd_close_queue(place, queue);
}
PORT(8c0bb460) {
    send_textured(c, EDIT(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6], c->r[7]);
}

/* What is reflected at a point: it depends on where the surface faces in the world, and a little on where it is on the
 * screen. */
static spot reflected(const matrix *to_world, uint32_t normals, uint32_t number, const struct seen *s) {
    const vector *n = VIEW(vector, normals + number * sizeof(vector));
    const float *a = to_world->m;
    return (spot){s->x * 0.000390625f + (a[0] * n->x + a[4] * n->y + a[8] * n->z + a[12] * 0.0f),
                  s->y * 0.00052083336f + (a[1] * n->x + a[5] * n->y + a[9] * n->z + a[13] * 0.0f)};
}

/* How something shiny is drawn: by itself, on top of something, or as a glow */
struct shine { uint32_t place, header, colour; float nearer; };
static struct shine shine_of(kr_ctx *c, const struct material *m) {
    uint32_t glow = *VIEW(uint32_t, GLOW);
    if ((int32_t)glow > 1) return (struct shine){place_in(SOLID), GLOW_HEADER, 0xFFFFFFFFu, 1.015f};
    if ((m->flags & SHINY) && !glow)
        return (struct shine){place_in(SOLID), SHINE_HEADER, pack_brighter(c, &m->colour), 0.99f};
    uint32_t colour = glow ? *VIEW(uint32_t, GLOW_COLOUR) : swd_pack(c, &m->shine);
    return (struct shine){place_in(SEE_THROUGH), SHINE_ON_HEADER, colour, 1.015f};
}

/* 0x8C0BB5A0 */
static void send_shiny(kr_ctx *c, const matrix *to_world, const struct material *m, const struct part *part, uint32_t points,
                       uint32_t normals) {
    ENTER(0x8c0bb5a0u);
    FRAME(60);
    struct shine shine = shine_of(c, m);
    uint32_t queue = swd_send_header(c, swd_open_queue(c, shine.place), VIEW(struct header, shine.header));
    uint32_t at = part->strips;
    for (uint32_t strips = part->strip_count; strips; strips--) {
        for (uint32_t left = next_strip(&at); left; left--, at += 2u, queue += 32u) {
            uint32_t number = *VIEW(uint16_t, at);
            const struct seen *s = point_at(points, number);
            struct vertex *v = QUEUE(struct vertex, queue);
            v->control = left > 1 ? VERTEX : LAST_VERTEX;
            v->x = s->x;
            v->y = s->y;
            v->depth = s->depth * shine.nearer;
            v->texture.at = reflected(to_world, normals, number, s);
            v->colour = shine.colour;
            SEND(queue);
            if (left > 1) SPEND(56);
        }
        if (strips > 1) SPEND(80);
    }
    swd_close_queue(shine.place, queue);
}
PORT(8c0bb5a0) {
    matrix to_world;
    memcpy(&to_world, c->xf, sizeof to_world);
    send_shiny(c, &to_world, VIEW(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6], c->r[7]);
}

/* ---- cutting ------------------------------------------------------------------------------------------------- */

/* The triangle that is being cut */
#define CUT 0x7C002FC8u
struct cut {
    uint32_t points, unseen;                        /* struct seen[], struct unseen[] */
    uint32_t places;                                /* on the texture, for each corner 32 bits, */
    uint32_t corners;                               /* uint16_t[3]: which points */
    int16_t packed, unused;                         /* if this is set, else as here: */
    uint32_t colours[3];
    spot at[3];
};
_Static_assert(offsetof(struct cut, at) == 0x20, "a triangle to cut");
#define SCREEN_DISTANCE 0x8C0EB2A4u                 /* 5,000: one over the nearest distance times 500 */

static uint32_t corner(const struct cut *k, int i) { return *VIEW(uint16_t, k->corners + 2u * (uint32_t)i); }

/* 0x8C0B9C40, and with a texture 0x8C0B9EA0 */
static uint32_t send_corner(kr_ctx *c, uint32_t queue, const struct cut *k, int textured, int i, int last) {
    ENTER(textured ? 0x8c0b9ea0u : 0x8c0b9c40u);
    const struct seen *s = point_at(k->points, corner(k, i));
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = last ? LAST_VERTEX : VERTEX;
    v->x = s->x;
    v->y = s->y;
    v->depth = s->depth;
    if (textured && k->packed) v->texture.packed = VIEW(uint32_t, k->places)[i];
    else if (textured) v->texture.at = k->at[i];
    v->colour = k->colours[i];
    SEND(queue);
    return queue + 32u;
}
/* A corner below zero is a strip's last. */
PORT(8c0b9c40) {
    int i = (int)c->r[6];
    c->r[0] = send_corner(c, c->r[4], VIEW(struct cut, c->r[5]), 0, i < 0 ? -i : i, i < 0);
}
PORT(8c0b9ea0) {
    int i = (int)c->r[6];
    c->r[0] = send_corner(c, c->r[4], VIEW(struct cut, c->r[5]), 1, i < 0 ? -i : i, i < 0);
}

/* 0x8C0B9620 and 0x8C0B9640: the 16 bits of a place on a texture are the first half of a float. */
static float from_half(kr_ctx *c, uint32_t half) {
    ENTER(0x8c0b9620u);
    return kr_bits_f(half << 16);
}
static uint32_t to_half(kr_ctx *c, float f) {
    ENTER(0x8c0b9640u);
    return kr_f_bits(f) >> 16;
}
PORT(8c0b9620) { kr_setf(c, 0, from_half(c, c->r[4])); }
PORT(8c0b9640) { c->r[0] = to_half(c, kr_f(c, 4)); }

static uint32_t mixed_byte(uint32_t a, uint32_t b, int shift, float part) {
    uint32_t from = a >> shift & 255u, to = b >> shift & 255u;
    return ((uint32_t)whole((float)((int32_t)to - (int32_t)from) * part) + from) & 255u;
}

/* 0x8C0B9B00, and with a texture 0x8C0B9CA0: the place on the way from one corner to another where it becomes too near */
static uint32_t send_cut(kr_ctx *c, uint32_t queue, const struct cut *k, int textured, int i, int j, int last) {
    ENTER(textured ? 0x8c0b9ca0u : 0x8c0b9b00u);
    FRAME(textured ? 44 : 16);
    const struct unseen *a = VIEW(struct unseen, k->unseen + corner(k, i) * sizeof *a);
    const struct unseen *b = VIEW(struct unseen, k->unseen + corner(k, j) * sizeof *b);
    float part = (NEAREST - a->distance) / (b->distance - a->distance), scale = *VIEW(float, SCREEN_DISTANCE);
    spot middle = swd_middle_at_cut();
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = last ? LAST_VERTEX : VERTEX;
    v->x = (part * (b->x - a->x) + a->x) * scale + middle.x;
    v->y = (part * (b->y - a->y) + a->y) * scale + middle.y;
    v->depth = scale;
    uint32_t from = k->colours[i], to = k->colours[j];
    v->colour = mixed_byte(from, to, 16, part) << 16 | mixed_byte(from, to, 8, part) << 8 | mixed_byte(from, to, 0, part);
    if (textured && k->packed) {
        const uint32_t *places = VIEW(uint32_t, k->places);
        float low = from_half(c, places[i] & 0xFFFFu);
        uint32_t half = to_half(c, (from_half(c, places[j] & 0xFFFFu) - low) * part + low);
        float high = from_half(c, places[i] >> 16);
        v->texture.packed = half | to_half(c, (from_half(c, places[j] >> 16) - high) * part + high) << 16;
    } else if (textured) {
        v->texture.at.x = part * (k->at[j].x - k->at[i].x) + k->at[i].x;
        v->texture.at.y = part * (k->at[j].y - k->at[i].y) + k->at[i].y;
    }
    SEND(queue);
    return queue + 32u;
}
PORT(8c0b9b00) {
    int j = (int)c->r[7];
    c->r[0] = send_cut(c, c->r[4], VIEW(struct cut, c->r[5]), 0, (int)c->r[6], j < 0 ? -j : j, j < 0);
}
PORT(8c0b9ca0) {
    int j = (int)c->r[7];
    c->r[0] = send_cut(c, c->r[4], VIEW(struct cut, c->r[5]), 1, (int)c->r[6], j < 0 ? -j : j, j < 0);
}

/* What is left of a triangle A B C, by which of its corners are too near (1, 2 and 4 for each): a strip of corners and
 * of places on its sides. In a strip every other triangle is the wrong way round, so there are two tables. */
enum { NOTHING, A, B, C, AB, AC, BC };
static const uint8_t left_of_even[8][4] = {{0}, {AB, B, AC, C}, {A, AB, C, BC}, {AC, BC, C}, {A, B, AC, BC},
                                           {AB, B, BC}, {A, AB, AC}, {0}};
static const uint8_t left_of_odd[8][4] = {{A, C, B}, {AB, AC, B, C}, {AB, A, BC, C}, {BC, AC, C}, {B, A, BC, AC},
                                          {B, AB, BC}, {AB, A, AC}, {0}};

static uint32_t send_left(kr_ctx *c, uint32_t queue, const struct cut *k, int textured, const uint8_t *left) {
    for (int n = 0; n < 4 && left[n]; n++) {
        int last = n == 3 || !left[n + 1];
        if (left[n] <= C) queue = send_corner(c, queue, k, textured, left[n] - A, last);
        else queue = send_cut(c, queue, k, textured, left[n] == BC, left[n] == AB ? 1 : 2, last);
    }
    return queue;
}

/* The three ways to draw a part whose triangles have to be cut differ in what a vertex has besides its place on the
 * screen, and in the time they take. */
struct cutter {
    enum { CUT_PLAIN, CUT_TEXTURED, CUT_SHINY } kind;
    const argb *paint;                              /* plain */
    uint32_t places;                                /* textured: the next ones */
    int unlit;
    uint32_t colour;                                /* textured and shiny */
    const matrix *to_world;                         /* shiny */
    uint32_t normals;
};
static const struct { unsigned corner, triangle, last, strip; } takes[] = {{22, 559, 36, 668}, {32, 578, 59, 768}, {43, 609, 68, 810}};

static uint32_t send_whole_corner(kr_ctx *c, const struct cutter *how, uint32_t queue, const struct cut *k, uint32_t number,
                                  uint32_t places, int last) {
    const struct seen *s = point_at(k->points, number);
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = last ? LAST_VERTEX : VERTEX;
    v->x = s->x;
    v->y = s->y;
    v->depth = s->depth;
    if (how->kind == CUT_PLAIN) {
        v->colour = lit_colour(c, &s->light, how->paint);
    } else if (how->kind == CUT_TEXTURED) {
        v->texture.packed = *VIEW(uint32_t, places);
        v->colour = how->unlit ? how->colour : (lit(&s->light) & 0xFFFFFFu) | how->colour;
    } else {
        v->texture.at = reflected(how->to_world, how->normals, number, s);
        v->colour = how->colour;
    }
    SEND(queue);
    return queue + 32u;
}

/* What the corners of a triangle to be cut have besides their places */
static void prepare_corners(kr_ctx *c, const struct cutter *how, struct cut *k) {
    for (int i = 0; i < 3; i++) {
        if (how->kind == CUT_SHINY || (how->kind == CUT_TEXTURED && how->unlit)) k->colours[i] = how->colour;
    }
    if (how->kind == CUT_TEXTURED && how->unlit) return;
    for (int i = 0; i < 3; i++) {
        if (i) SPEND(takes[how->kind].corner);
        const struct seen *s = point_at(k->points, corner(k, i));
        if (how->kind == CUT_PLAIN) {
            k->colours[i] = lit_colour(c, &s->light, how->paint);
        } else if (how->kind == CUT_TEXTURED) {
            /* The compiler of 1999 went wrong here: it takes 12 from the red, which it meant to take from a pointer.
             * Where there is less red than that it becomes very red. */
            uint32_t red = (uint32_t)(whole(s->light.r) - 12), green = (uint32_t)whole(s->light.g);
            k->colours[i] = (((red << 8 | green) << 8 | (uint32_t)whole(s->light.b)) & 0xFFFFFFu) | how->colour;
        } else {
            k->at[i] = reflected(how->to_world, how->normals, corner(k, i), s);
        }
    }
}

static int too_near(const struct cut *k, uint32_t at) {
    return NEAREST > point_at(k->points, *VIEW(uint16_t, at))->distance;
}

/* Triangles that are whole go on as one strip. What is left of one that is not is a strip of its own. After that the
 * strip begins again, which it can only do at an even triangle, so an odd one in between is sent by itself too. */
static uint32_t send_cut_strips(kr_ctx *c, const struct cutter *how, uint32_t queue, struct cut *k, const struct part *part) {
    uint32_t at = part->strips, places = how->places;
    int textured = how->kind != CUT_PLAIN;
    for (uint32_t strips = part->strip_count; strips; strips--) {
        uint32_t count = next_strip(&at) & 0x1FFFu, last_two = at + 2u * count - 4u;
        unsigned near = (too_near(k, at) ? 2u : 0u) | (too_near(k, at + 2u) ? 4u : 0u);
        int odd = 0, alone = 0;
        while (at < last_two) {
            near = near >> 1 | (too_near(k, at + 4u) ? 4u : 0u);
            if (!alone && !near) {
                queue = send_whole_corner(c, how, queue, k, *VIEW(uint16_t, at), places, 0);
            } else {
                if (how->kind == CUT_TEXTURED) k->places = places;
                k->corners = at;
                if (near != 7) prepare_corners(c, how, k);
                if (alone && near == 7) SPEND(14);
                queue = send_left(c, queue, k, textured, alone ? left_of_odd[near] : left_of_even[near]);
                alone = !alone && !odd;
            }
            at += 2u;
            places += 4u;
            odd = !odd;
            if (at < last_two) SPEND(takes[how->kind].triangle);
        }
        if (!near) {
            queue = send_whole_corner(c, how, queue, k, *VIEW(uint16_t, at), places, 0);
            SPEND(takes[how->kind].last);
            queue = send_whole_corner(c, how, queue, k, *VIEW(uint16_t, at + 2u), places + 4u, 1);
        }
        at += 4u;
        places += 8u;
        if (strips > 1) SPEND(takes[how->kind].strip);
    }
    return queue;
}

#define PLAIN_CUT_LIST 0x8C0F6144u                  /* where the place in their list is */

/* 0x8C0BAE60 */
static void send_plain_cut(kr_ctx *c, const struct material *m, const struct part *part, uint32_t unseen, uint32_t points) {
    ENTER(0x8c0bae60u);
    FRAME(80);
    struct cut *k = CACHE(struct cut, CUT);
    k->points = points;
    k->unseen = unseen;
    swd_make_header(c, STRIPS, PLAIN_MATERIAL);
    swd_send_made_header(c, STRIPS);
    const struct strips *s = VIEW(struct strips, STRIPS);
    uint32_t place = s->places + 4u * *VIEW(uint32_t, s->made);
    *EDIT(uint32_t, PLAIN_CUT_LIST) = place;
    struct cutter how = {.kind = CUT_PLAIN, .paint = &m->colour};
    swd_close_queue(place, send_cut_strips(c, &how, swd_open_queue(c, place), k, part));
}
PORT(8c0bae60) {
    send_plain_cut(c, VIEW(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6], c->r[7]);
}

/* 0x8C0B9F20 */
static void send_textured_cut(kr_ctx *c, struct material *m, const struct part *part, uint32_t points, uint32_t unseen,
                              uint32_t textures) {
    ENTER(0x8c0b9f20u);
    FRAME(76);
    struct cut *k = CACHE(struct cut, CUT);
    k->points = points;
    k->unseen = unseen;
    k->packed = 1;
    uint32_t flags = m->flags, alpha = alpha_of(m), place = place_in(flags & (THROUGH | MIXED) ? SEE_THROUGH : SOLID);
    uint32_t description = !(flags & THROUGH) ? flags & MIXED ? MIXED_MATERIAL : TEXTURED_MATERIAL :
                           flags & BLENDED ? BLENDED_MATERIAL : flags & ADDED ? ADDED_MATERIAL : THROUGH_MATERIAL;
    take_moving_texture(c, m, textures);
    EDIT(struct description, description)->header = m->header;
    struct cutter how = {.kind = CUT_TEXTURED, .places = part->places, .unlit = (flags & UNLIT) != 0};
    how.colour = how.unlit ? alpha | 0xFFFFFFu : alpha;
    uint32_t queue = swd_send_header(c, swd_open_queue(c, place), &m->header);
    swd_close_queue(place, send_cut_strips(c, &how, queue, k, part));
}
PORT(8c0b9f20) {
    send_textured_cut(c, EDIT(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6], c->r[7],
                      *VIEW(uint32_t, c->r[15]));
}

/* 0x8C0BA6C0 */
static void send_shiny_cut(kr_ctx *c, const matrix *to_world, const struct material *m, const struct part *part,
                           uint32_t points, uint32_t unseen, uint32_t normals) {
    ENTER(0x8c0ba6c0u);
    FRAME(96);
    struct cut *k = CACHE(struct cut, CUT);
    k->points = points;
    k->unseen = unseen;
    k->packed = 0;
    k->places = CUT + offsetof(struct cut, at);
    struct shine shine = shine_of(c, m);
    struct cutter how = {.kind = CUT_SHINY, .colour = shine.colour, .to_world = to_world, .normals = normals};
    uint32_t queue = swd_send_header(c, swd_open_queue(c, shine.place), VIEW(struct header, shine.header));
    swd_close_queue(shine.place, send_cut_strips(c, &how, queue, k, part));
}
PORT(8c0ba6c0) {
    matrix to_world;
    memcpy(&to_world, c->xf, sizeof to_world);
    send_shiny_cut(c, &to_world, VIEW(struct material, c->r[4]), VIEW(struct part, c->r[5]), c->r[6], c->r[7],
                   *VIEW(uint32_t, c->r[15]));
}

/* ---- a whole model --------------------------------------------------------------------------------------------- */

/* 0x8C0BB8E0 */
void swd_make_store(kr_ctx *c) {
    ENTER(0x8c0bb8e0u);
    FRAME(8);
    if (!*VIEW(uint32_t, LARGE_STORE)) {
        uint32_t store = swd_allocate(c, 0x11D00u);
        *EDIT(uint32_t, LARGE_STORE) = store;
    }
}
PORT(8c0bb8e0) { swd_make_store(c); }

/* The four lights as something sees them whose axes these are, one in each column */
static void lights_from(kr_ctx *c, const matrix *to_world, matrix *from) {
    for (int light = 0; light < 4; light++) {
        if (light) SPEND(16);
        const vector *v = VIEW(vector, LIGHT_FROM + (uint32_t)light * sizeof *v);
        const float *a = to_world->m;
        for (int i = 0; i < 3; i++)
            from->m[i * 4 + light] = a[i * 4] * v->x + a[i * 4 + 1] * v->y + a[i * 4 + 2] * v->z + a[i * 4 + 3] * 0.0f;
        from->m[12 + light] = 0.0f;
    }
}

/* 0x8C06C200: the light on a model that never moves, once and for all */
void swd_light_for_good(kr_ctx *c, uint32_t model, const matrix *to_world) {
    ENTER(0x8c06c200u);
    FRAME(192);
    struct model *m = EDIT(struct model, model);
    const struct shape *shape = VIEW(struct shape, m->shape);
    if (m->lights || !shape->point_count) return;
    m->lights = swd_allocate(c, shape->point_count * (uint32_t)sizeof(argb));
    if (!m->lights) return;
    matrix from;
    lights_from(c, to_world, &from);
    light_up(c, &from, shape->normals, shape->point_count, VIEW(matrix, LIGHT_COLOURS), VIEW(argb, LIGHT_ALWAYS), m->lights,
             sizeof(argb));
}
PORT(8c06c200) { swd_light_for_good(c, c->r[4], VIEW(matrix, c->r[5])); }

/* Puts the points of a model on the screen and works out the light on them, 128 at a time if there are many. */
static void light_points(kr_ctx *c, const struct model *model, const struct shape *shape, matrix *m, const matrix *to_world,
                         uint32_t store, int cut) {
    matrix from;
    lights_from(c, to_world, &from);
    uint32_t points = model->points, normals = shape->normals, unseen = UNSEEN, left = shape->point_count;
    uint32_t count = left > 255 ? 128 : left;
    while (left) {
        if (cut) show_near(c, m, points, count, unseen, store, 0);
        else show_in_front(c, m, points, count, store, 0);
        light_up(c, &from, normals, count, VIEW(matrix, LIGHT_COLOURS), VIEW(argb, LIGHT_ALWAYS),
                 store + offsetof(struct seen, light), sizeof(struct seen));
        store += count * sizeof(struct seen);
        points += count * sizeof(vector);
        unseen += count * sizeof(struct unseen);
        normals += count * sizeof(vector);
        left -= count;
        count = left > 128 ? 128 : left;
        if (left) SPEND(127);
    }
}

/* A colour that comes and goes: each part of it at its own pace */
static uint32_t changing_colour(void) {
    int32_t frames = *VIEW(int32_t, FRAMES);
    int32_t red = (frames & 31) - 16, green = (frames & 63) - 32, blue = (frames & 127) - 64;
    red = red < 0 ? -red : red;
    green = green < 0 ? -green : green;
    blue = blue < 0 ? -blue : blue;
    return 0xFF000000u | (red > 15 ? 0xF00000u : (uint32_t)red << 20) | (green > 31 ? 0xF800u : (uint32_t)green << 11) |
           (blue > 63 ? 252u : (uint32_t)blue << 2);
}

/* 0x8C0BB920: draws a model. `m` takes it before the camera. */
static void draw_model(kr_ctx *c, const struct model *model, matrix *m) {
    ENTER(0x8c0bb920u);
    FRAME(376);
    const struct shape *shape = VIEW(struct shape, model->shape);
    const struct window *w = VIEW(struct window, WINDOW);
    uint32_t store = shape->point_count > 255 ? *VIEW(uint32_t, LARGE_STORE) : SMALL_STORE;
    if ((int32_t)shape->point_count > 2560) return;
    matrix to_world;
    swd_combine(c, VIEW(matrix, CAMERA), m, &to_world);
    float radius = model->radius, away = m->m[14] + radius, nearest = m->m[14] - radius;
    if (fabsf(m->m[12]) - radius > w->wide * away || fabsf(m->m[13]) - radius > w->high * away || nearest > 69.0f) return;
    int cut = !(nearest > NEAREST);
    if (!model->lights) light_points(c, model, shape, m, &to_world, store, cut);
    else if (cut) show_near(c, m, model->points, shape->point_count, UNSEEN, store, model->lights);
    else show_in_front(c, m, model->points, shape->point_count, store, model->lights);

    /* What can be seen through is kept for later. */
    uint32_t place = place_in(SEE_THROUGH), before = *VIEW(uint32_t, place), late = *VIEW(uint32_t, LATE);
    *EDIT(uint32_t, place) = late;
    int glows = (model->flags & GLOWS) != 0;
    if (glows) {
        *EDIT(int32_t, GLOW) = model->glow + 1;
        if (model->glow + 1 > 1) {
            struct header *header = EDIT(struct header, GLOW_HEADER);
            const uint32_t *words = VIEW(struct header, GLOW_TEXTURES + (uint32_t)model->glow * 16u)->words;
            header->words[2] = words[0];
            header->words[3] = words[1];
        } else {
            *EDIT(uint32_t, GLOW_COLOUR) = changing_colour();
        }
    }
    cut = !(m->m[14] - radius > NEAREST);
    uint32_t at = shape->parts, end = at + shape->part_count * 4u, normals = shape->normals;
    if (at >= end && cut && !glows) SPEND(12);
    while (at < end) {
        const struct part *part = VIEW(struct part, *VIEW(uint32_t, at));
        struct material *material = EDIT(struct material, shape->materials + (part->material & 4095u) * sizeof *material);
        uint32_t flags = material->flags;
        /* What glows keeps a texture that moves. One that is only unlit it keeps from afar, and not if it is cut off near the camera. */
        int textured = glows ? (flags & (cut ? TEXTURE_MOVES : TEXTURE_MOVES | UNLIT)) != 0 : (flags & (TEXTURED | SHINY)) != 0;
        int shiny = glows ? !textured : (flags & SHINY) != 0, both = !glows && (flags & SHINY_TOO);
        if (textured && (glows || (flags & TEXTURE_MOVES))) material->texture = model->moving[material->moving].texture;
        if (shiny && cut) send_shiny_cut(c, &to_world, material, part, store, UNSEEN, normals);
        else if (shiny) send_shiny(c, &to_world, material, part, store, normals);
        else if (textured && cut) send_textured_cut(c, material, part, store, UNSEEN, model->textures);
        else if (textured) send_textured(c, material, part, store, model->textures);
        else if (cut) send_plain_cut(c, material, part, UNSEEN, store);
        else send_plain(c, material, part, store);
        if (both && cut) send_shiny_cut(c, &to_world, material, part, store, UNSEEN, normals);
        else if (both) send_shiny(c, &to_world, material, part, store, normals);
        at += 4u;
        if (at < end) SPEND(glows ? cut ? 59 : 53 : cut ? 102 : 119);
    }
    if (glows) *EDIT(uint32_t, GLOW) = 0;

    float nearness = model->flags & LAST_OF_ALL ? -0.0001f : -m->m[14];
    if (nearness > -0.0001f) nearness = -0.0001f;
    if (swd_keep(c, late, *VIEW(uint32_t, place), nearness)) *EDIT(uint32_t, LATE) = *VIEW(uint32_t, place);
    *EDIT(uint32_t, place) = before;
}
PORT(8c0bb920) { draw_model(c, VIEW(struct model, c->r[4]), EDIT(matrix, c->r[5])); }

/* 0x8C05DCA0: and its lamps, but nothing is left in this version of the game that shows them */
#define WITH_LAMPS 0x8C0E540Bu                      /* uint8_t */
void swd_draw_thing(kr_ctx *c, uint32_t thing, matrix *m) {
    ENTER(0x8c05dca0u);
    FRAME(48);
    if (!thing) kr_trapa(c, 0u, 0x8C05DCBAu);
    const struct model *model = VIEW(struct model, thing);
    if (!(model->flags & HIDDEN)) draw_model(c, model, m);
    if (!*VIEW(uint8_t, WITH_LAMPS)) return;
    for (uint32_t lamp = model->lamps; lamp;) {
        const struct lamp *l = VIEW(struct lamp, lamp);
        vector place;
        swd_place(c, m, &l->place, &place);
        ENTER(0x8c05b0a0u);
        lamp = l->next;
        if (lamp) SPEND(21);
    }
}
PORT(8c05dca0) { swd_draw_thing(c, c->r[4], EDIT(matrix, c->r[5])); }

/* ---- making them ------------------------------------------------------------------------------------------- */

/* 0x8C05DAE0: how much memory a shape's lamps take */
static uint32_t lamps_size(kr_ctx *c, uint32_t lamps) {
    ENTER(0x8c05dae0u);
    uint32_t bytes = 0;
    while (lamps) {
        const struct lamp *l = VIEW(struct lamp, lamps);
        bytes += (l->count - 1u) * 10u + 44u;
        lamps = l->next;
        if (lamps) SPEND(12);
    }
    return bytes;
}
PORT(8c05dae0) { c->r[0] = lamps_size(c, c->r[4]); }

/* A model's own copy of something in its shape */
static uint32_t copy_of(kr_ctx *c, uint32_t from, uint32_t bytes) {
    uint32_t to = swd_allocate(c, bytes);
    swd_copy(c, to, from, bytes);
    return to;
}

/* 0x8C05DB20 */
#define MODEL_SIZE 2104u
uint32_t swd_make_model(kr_ctx *c, uint32_t kit, uint32_t number) {
    ENTER(0x8c05db20u);
    FRAME(28);
    uint32_t shape = *VIEW(uint32_t, *VIEW(uint32_t, kit + 24u) + 4u * number);
    const struct shape *s = VIEW(struct shape, shape);
    uint32_t model = swd_allocate(c, MODEL_SIZE);
    struct model *m = EDIT(struct model, model);
    m->flags = (s->flags & OWN_LIGHT) << 3 | 1u | (s->flags & OF_BONE ? 0x40u : 0u) | (s->flags & OF_SKIN ? 0x20u : 0u);
    m->number = number;
    m->kit = kit;
    m->shape = shape;
    m->textures = *VIEW(uint32_t, kit + 12u);
    m->points = s->points;
    memset(m->unknown_too, 0, sizeof m->unknown_too);
    m->lamps = s->lamps ? copy_of(c, s->lamps, lamps_size(c, s->lamps)) : 0;
    m->lights = s->lights && s->flags & OWN_LIGHT ? copy_of(c, s->lights, s->point_count << 4) : 0;
    memcpy(&m->radius, &s->radius, 4);
    m->unknown_four = s->unknown_three;
    swd_fill(c, model + offsetof(struct model, moving), 0, 512);
    return model;
}
PORT(8c05db20) { c->r[0] = swd_make_model(c, c->r[4], c->r[5] & 0xFFFFu); }

/* 0x8C05DC60 */
void swd_free_model(kr_ctx *c, uint32_t model) {
    ENTER(0x8c05dc60u);
    FRAME(12);
    if (!model) return;
    struct model *m = EDIT(struct model, model);
    if (m->lights) {
        swd_free(c, m->lights);
        m->lights = 0;
    }
    if (m->lamps) {
        swd_free(c, m->lamps);
        m->lamps = 0;
    }
    swd_free(c, model);
}
PORT(8c05dc60) { swd_free_model(c, c->r[4]); }

/* 0x8C0775A0: which picture one of its moving textures has now */
void swd_set_texture(kr_ctx *c, uint32_t model, uint32_t which, uint32_t texture) {
    ENTER(0x8c0775a0u);
    *EDIT(uint32_t, model + offsetof(struct model, moving) + 4u * which) = texture;
}
PORT(8c0775a0) { swd_set_texture(c, c->r[4], c->r[6], c->r[7]); }

/* 0x8C05E320: which picture models have over them that glow. `which`: 0 to 2 */
struct glow { uint32_t texture, how, header, which; };          /* the middle two are the last words of a polygon's header */
_Static_assert(sizeof(struct glow) == 16, "a glow");
#define GLOWS (GLOW_TEXTURES - 4u)
void swd_set_glow(kr_ctx *c, uint32_t which, uint32_t texture) {
    ENTER(0x8c05e320u);
    enum { HAS_SMALLER_ONES = 1, IS_TWIDDLED = 4, IS_COMPRESSED = 8, HAS_STRIDE = 16 };
    const struct texture *t = VIEW(struct texture, texture);
    struct glow *g = EDIT(struct glow, GLOWS + 16u * which);
    uint32_t flags = t->looks;
    g->texture = texture;
    g->header = (flags & HAS_SMALLER_ONES) << 31 | (flags & IS_COMPRESSED) << 27 | (t->format & 0x38000000u) |
                (~flags & IS_TWIDDLED) << 24 | (flags & HAS_STRIDE) << 21 | t->address >> 3;
    g->which = which;
}
PORT(8c05e320) { swd_set_glow(c, c->r[4], c->r[5]); }

/* 0x8C05E380 */
void swd_describe_glow(kr_ctx *c, uint32_t which) {
    ENTER(0x8c05e380u);
    FRAME(12);
    struct glow *g = EDIT(struct glow, GLOWS + 16u * which);
    EDIT(struct description, SHINY_MATERIAL)->texture = g->texture;
    swd_describe(c, SHINY_MATERIAL);
    const uint32_t *words = VIEW(struct header, HEADER_OF(SHINY_MATERIAL))->words;
    g->how = words[2];
    g->header = words[3];
}
PORT(8c05e380) { swd_describe_glow(c, c->r[4]); }

/* 0x8C0BC1A0 */
void swd_never_hidden(kr_ctx *c, uint32_t model) {
    ENTER(0x8c0bc1a0u);
    enum { ALWAYS = 7u };                           /* what the chip compares depths with */
    const struct shape *s = VIEW(struct shape, *VIEW(uint32_t, model));
    for (uint32_t i = 0; i < s->part_count; i++) {
        if (i) SPEND(7);
        EDIT(struct material, s->materials + i * (uint32_t)sizeof(struct material))->header.words[1] |= ALWAYS << 29;
    }
}
PORT(8c0bc1a0) { swd_never_hidden(c, c->r[4]); }
