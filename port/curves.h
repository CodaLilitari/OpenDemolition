/* OpenDemolition's port: curves (curves.c), for what moves along one.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_CURVES_H
#define SWD_CURVES_H

#include "maths.h"

/* A number that goes along a curve step by step: it grows by the next one, that by the next, and so on. */
struct stepper { float at, by, by_by, by_by_by; };
void swd_step(kr_ctx *c, int32_t count, struct stepper *s);
/* Steppers for as many numbers. The whole way takes 1 / step steps. */
struct both { float from, to; };                    /* a number at both ends, or how fast it changes there */
void swd_begin_steps(kr_ctx *c, const struct both *at, const struct both *speed, int32_t count, struct stepper *s, float step);

/* Between two points of the arena. How a curve leaves one and gets to the other is a third of the way. Curves with the
 * same number are one route, which comes back to where it began. */
struct curve_end {
    vector place;
    uint32_t unknown;
    uint8_t flags, count;                           /* flags: 64, it has `steps`; how many curves there are at this point */
    int16_t steps;
    uint32_t unknown_too[2], model;                 /* where roads meet: what they look like there, or 0 */
    uint32_t curves[];
};
#define END_COUNT 0x8C21C5D8u                       /* int32_t */
#define ENDS      0x8C21C5DCu                       /* uint32_t: where uint32_t[] are, struct curve_end each */
struct curve {
    uint32_t from, to;
    int16_t route, unknown;
    uint16_t flags, unknown_too;                    /* 1: over something one can stand on */
    point leaves, arrives;
    point three, two, one;                          /* the curve itself, in quarters of the way: what is multiplied with its cube, ... */
};
uint32_t swd_curve_of(kr_ctx *c, int32_t route);                                /* the first one with this number, or 0 */
uint32_t swd_next_curve(kr_ctx *c, uint32_t curve);                             /* of the same route */
uint32_t swd_curve_after(kr_ctx *c, uint32_t curve, int32_t count);             /* so many farther on */
int32_t swd_go_round(kr_ctx *c, uint32_t curve, int32_t *steps);                /* how many it has, and how many steps in all */
/* The next stretch of one, up to 256 steps: two steppers for x and z, and `count` for how many steps. `so_far` is where
 * it begins, and goes on to the end of it, or to 0 if that was the last one. */
void swd_next_stretch(kr_ctx *c, uint32_t curve, struct stepper *s, int32_t *so_far, int32_t *count);

/* How something goes along a route, step by step */
struct journey {
    int32_t left;                                   /* steps on this stretch */
    int32_t so_far;
    uint32_t curve;
    struct stepper x, z;
};
_Static_assert(sizeof(struct journey) == 44, "a journey");
enum { NEXT_STRETCH = 1, NEXT_CURVE };              /* what a step can lead to; else 0 */
int swd_travel(kr_ctx *c, struct journey *j);
/* The curve of a route that begins nearest to a place; `first` is one of them. Going through all of them costs `each`. */
uint32_t swd_nearest_curve(kr_ctx *c, uint32_t first, const vector *place, unsigned each);
uint32_t swd_curve_near(kr_ctx *c, uint32_t first, const vector *place, unsigned each);          /* the first that begins near it */
/* The curve of a route, or of any if that is -1, whose two ends have a place between them, or the nearest to that */
uint32_t swd_curve_at(kr_ctx *c, const vector *place, int32_t route);

#endif
