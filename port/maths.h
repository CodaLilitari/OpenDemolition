/* OpenDemolition's port: vectors, angles and matrices (maths.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MATHS_H
#define SWD_MATHS_H

#include "kr/kr_port.h"

typedef struct { float x, y, z; } vector;           /* y points down */
typedef struct { float x, z; } point;               /* on the map */
typedef struct { float m[16]; } matrix;             /* three rows for its axes, one for its place */

/* A float becomes a whole number as the SH-4 does it, which has an answer for every float. */
static inline int32_t whole(float f) { return (int32_t)kr_ftrc_f(f); }
static inline float within(float x, float most) { return -most > x ? -most : x > most ? most : x; }

static inline vector swd_moved(const matrix *m, const vector *v) {       /* as swd_place does it, but in no time */
    vector result;
    float *to = &result.x;
    for (int i = 0; i < 3; i++) to[i] = m->m[i] * v->x + m->m[4 + i] * v->y + m->m[8 + i] * v->z + m->m[12 + i];
    return result;
}

/* What a matrix does to a vector is said from the thing whose place and axes it holds: swd_place takes
 * a place as that thing sees it to where it is in the world, swd_place_back does the opposite, and
 * swd_turn and swd_turn_back do the same for a direction. `result` may be one of the others. */
void swd_turn(kr_ctx *c, const matrix *m, const vector *v, vector *result);
void swd_turn_back(kr_ctx *c, const matrix *m, const vector *v, vector *result);
void swd_place(kr_ctx *c, const matrix *m, const vector *v, vector *result);
void swd_place_back(kr_ctx *c, const matrix *m, const vector *v, vector *result);
void swd_combine(kr_ctx *c, const matrix *a, const matrix *b, matrix *result);          /* b as a part of a */
void swd_seen_from(kr_ctx *c, const matrix *a, const matrix *b, matrix *result);        /* b as a sees it */
void swd_turn_seen_from(kr_ctx *c, const matrix *a, const matrix *b, matrix *result);   /* without its place */
void swd_back(kr_ctx *c, const matrix *m, matrix *result);                              /* the way back */
void swd_transpose(kr_ctx *c, const matrix *m, matrix *result);                         /* its turn back */
void swd_box_turned(kr_ctx *c, const matrix *m, const vector *box, vector *result);

void swd_no_turn(kr_ctx *c, matrix *m);
void swd_set_place(kr_ctx *c, matrix *m, const vector *place);
void swd_turn_by_angles(kr_ctx *c, const vector *angles, matrix *m);
void swd_angles_of(kr_ctx *c, const matrix *m, vector *angles);
void swd_face(kr_ctx *c, matrix *m, const vector *ahead);
void swd_stand(kr_ctx *c, matrix *m, const vector *up);
void swd_stand_facing(kr_ctx *c, matrix *m, const vector *ahead, const vector *up);
void swd_stand_along(kr_ctx *c, matrix *m, const vector *ahead, const vector *up);      /* the same, if `ahead` is not nothing */
void swd_keep_upright(kr_ctx *c, matrix *m);
void swd_copy_turn(kr_ctx *c, matrix *to, const matrix *from, unsigned each, unsigned each_column);     /* and what it costs */

void swd_turn_both(kr_ctx *c, const matrix *a, const matrix *b, matrix *result);        /* only the axes of b as a part of a */
void swd_turn_own(kr_ctx *c, matrix *m, const matrix *by);                              /* by its own axes */
void swd_turn_world(kr_ctx *c, const matrix *by, matrix *m);                            /* by the world's */
void swd_turn_around_x(kr_ctx *c, int32_t angle, matrix *m);                            /* these too */
void swd_turn_around_y(kr_ctx *c, int32_t angle, matrix *m);
void swd_turn_a_little(kr_ctx *c, matrix *m, float x, float y, float z);
void swd_straighten(kr_ctx *c, matrix *m);
void swd_stretch(kr_ctx *c, matrix *m, const vector *by);
void swd_stretch_world(kr_ctx *c, matrix *m, const vector *by);
void swd_stretched(kr_ctx *c, const matrix *m, const vector *by, matrix *result);

/* Angles are 65,536 to a full turn. */
int32_t swd_angle(kr_ctx *c, float y, float x);
int32_t swd_turn_x(kr_ctx *c, const matrix *m);
int32_t swd_turn_y(kr_ctx *c, const matrix *m);
int32_t swd_turn_z(kr_ctx *c, const matrix *m);

float swd_root(kr_ctx *c, float x);
float swd_squared(kr_ctx *c, const vector *v);
float swd_length(kr_ctx *c, const vector *v);
float swd_distance(kr_ctx *c, const vector *a, const vector *b);
float swd_unit(kr_ctx *c, const vector *v, vector *unit);                               /* returns the squared length */
float swd_unit_of(kr_ctx *c, const vector *v, vector *unit);                            /* the same, entered twice */
float swd_direction(kr_ctx *c, const vector *v, vector *unit);                          /* returns the length */
float swd_direction_of(kr_ctx *c, const vector *v, vector *unit);                       /* the same, entered twice */
void swd_direction_to(kr_ctx *c, vector *unit, const vector *from, const vector *to);
void swd_cross(kr_ctx *c, vector *result, const vector *a, const vector *b);
void swd_between(kr_ctx *c, const vector *a, const vector *b, vector *result, float part);
void swd_between_angles(kr_ctx *c, const vector *a, const vector *b, vector *result, float part);

#endif
