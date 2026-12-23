/* OpenDemolition's port: vectors, angles and matrices.
 *
 * A matrix is four rows of four. The first three rows are where the axes of a thing point, the
 * fourth is its place, and the last column stays 0, 0, 0, 1. Turning a vector is therefore its x
 * times the first row and so on. An angle is 65,536 to a full turn.
 *
 * Most of these routines were written for the SH-4's instructions for sums of four products, which
 * is why a turned vector has a fourth term even where it is 0. It is kept because it decides the
 * sign of a zero.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

#include <math.h>

static float cosine(int32_t angle) { return kr_turn_sine((uint32_t)angle + 0x4000u); }
static float sine(int32_t angle) { return kr_turn_sine((uint32_t)angle); }

/* ---- lengths -------------------------------------------------------------------------------------------- */

static float square(const vector *v) { return v->x * v->x + v->y * v->y + v->z * v->z + 0.0f; }

/* 0x8C0BEDA0: a square root. The SH-4 is quicker with one over a root. */
float swd_root(kr_ctx *c, float x) {
    ENTER(0x8c0beda0u);
    return 1.0f / (1.0f / sqrtf(x));
}
PORT(8c0beda0) { kr_setf(c, 0, swd_root(c, kr_f(c, 4))); }

/* 0x8C0BED00: the same direction, one long. Returns the square of the length. */
float swd_unit(kr_ctx *c, const vector *v, vector *unit) {
    ENTER(0x8c0bed00u);
    vector from = *v;
    float squared = square(&from), shrink = 1.0f / sqrtf(squared);
    unit->x = from.x * shrink;
    unit->y = from.y * shrink;
    unit->z = from.z * shrink;
    return squared;
}
PORT(8c0bed00) { kr_setf(c, 0, swd_unit(c, VIEW(vector, c->r[4]), EDIT(vector, c->r[5]))); }

/* 0x8C0BED80, and 0x8C0BED60, which passes the result on */
float swd_unit_of(kr_ctx *c, const vector *v, vector *unit) {
    ENTER(0x8c0bed80u);
    FRAME(4);
    return swd_unit(c, v, unit);
}
PORT(8c0bed80) { swd_unit_of(c, VIEW(vector, c->r[4]), EDIT(vector, c->r[5])); }
PORT(8c0bed60) { kr_setf(c, 0, swd_unit_of(c, VIEW(vector, c->r[4]), EDIT(vector, c->r[5]))); }

/* 0x8C070980 and 0x8C070A00 */
float swd_squared(kr_ctx *c, const vector *v) {
    ENTER(0x8c070980u);
    return square(v);
}
PORT(8c070980) { kr_setf(c, 0, swd_squared(c, VIEW(vector, c->r[4]))); }
PORT(8c070a00) { kr_setf(c, 0, swd_squared(c, VIEW(vector, c->r[4]))); }

/* 0x8C0709C0 and 0x8C070A40 */
float swd_length(kr_ctx *c, const vector *v) {
    ENTER(0x8c0709c0u);
    FRAME(12);
    return swd_root(c, swd_squared(c, v));
}
PORT(8c0709c0) { kr_setf(c, 0, swd_length(c, VIEW(vector, c->r[4]))); }
PORT(8c070a40) { kr_setf(c, 0, swd_length(c, VIEW(vector, c->r[4]))); }

/* 0x8C070A80 */
PORT(8c070a80) {
    ENTER(0x8c070a80u);
    const vector *v = VIEW(vector, c->r[4]);
    kr_setf(c, 0, v->z * v->z + (v->x * v->x + v->y * v->y));
}

/* 0x8C070AE0: from one place to another */
float swd_distance(kr_ctx *c, const vector *a, const vector *b) {
    ENTER(0x8c070ae0u);
    FRAME(20);
    vector between = {a->x - b->x, a->y - b->y, a->z - b->z};
    return swd_length(c, &between);
}
PORT(8c070ae0) { kr_setf(c, 0, swd_distance(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5]))); }

/* 0x8C070B20: the same direction, one long, or nothing if there is hardly any length. Returns the length. */
float swd_direction(kr_ctx *c, const vector *v, vector *unit) {
    ENTER(0x8c070b20u);
    vector from = *v;
    float length = sqrtf(from.z * from.z + (from.x * from.x + from.y * from.y));
    if (length > 0.00001f) {
        float shrink = 1.0f / length;
        *unit = (vector){from.x * shrink, from.y * shrink, from.z * shrink};
    } else {
        *unit = (vector){0.0f, 0.0f, 0.0f};
    }
    return length;
}
PORT(8c070b20) { kr_setf(c, 0, swd_direction(c, VIEW(vector, c->r[4]), EDIT(vector, c->r[5]))); }
float swd_direction_of(kr_ctx *c, const vector *v, vector *unit) {
    ENTER(0x8c070b80u);
    FRAME(4);
    return swd_direction(c, v, unit);
}
PORT(8c070b80) { kr_setf(c, 0, swd_direction_of(c, VIEW(vector, c->r[4]), EDIT(vector, c->r[5]))); }

/* 0x8C070BA0: which way it is from one place to another */
void swd_direction_to(kr_ctx *c, vector *unit, const vector *from, const vector *to) {
    ENTER(0x8c070ba0u);
    FRAME(20);
    vector between = {to->x - from->x, to->y - from->y, to->z - from->z};
    swd_direction(c, &between, unit);
}
PORT(8c070ba0) { swd_direction_to(c, EDIT(vector, c->r[4]), VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C070C00: at a right angle to both */
void swd_cross(kr_ctx *c, vector *result, const vector *a, const vector *b) {
    ENTER(0x8c070c00u);
    vector v = {a->y * b->z - a->z * b->y, a->z * b->x - b->z * a->x, a->x * b->y - a->y * b->x};
    *result = v;
}
PORT(8c070c00) { swd_cross(c, EDIT(vector, c->r[4]), VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C0BFA60: sets a vector to a direction, one long */
static void set_unit(kr_ctx *c, vector *unit, float x, float y, float z) {
    ENTER(0x8c0bfa60u);
    float shrink = 1.0f / sqrtf(z * z + (x * x + y * y));
    *unit = (vector){x * shrink, y * shrink, shrink * z};
}
PORT(8c0bfa60) { set_unit(c, EDIT(vector, c->r[4]), kr_f(c, 4), kr_f(c, 5), kr_f(c, 6)); }

/* ---- between two of them ---------------------------------------------------------------------------------- */

/* 0x8C0BEDC0: a part of the way from one to the other */
void swd_between(kr_ctx *c, const vector *a, const vector *b, vector *result, float part) {
    ENTER(0x8c0bedc0u);
    result->x = part * (b->x - a->x) + a->x;
    result->y = part * (b->y - a->y) + a->y;
    result->z = part * (b->z - a->z) + a->z;
}
PORT(8c0bedc0) { swd_between(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6]), kr_f(c, 4)); }

/* 0x8C0BEE00: the same for three angles, each the shorter way round */
void swd_between_angles(kr_ctx *c, const vector *a, const vector *b, vector *result, float part) {
    ENTER(0x8c0bee00u);
    result->x = part * (float)(int16_t)whole(b->x - a->x) + a->x;
    result->y = part * (float)(int16_t)whole(b->y - a->y) + a->y;
    result->z = part * (float)(int16_t)whole(b->z - a->z) + a->z;
}
PORT(8c0bee00) { swd_between_angles(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6]), kr_f(c, 4)); }

/* ---- angles ------------------------------------------------------------------------------------------------- */

#define ANGLES 0x8C0EB310u                          /* the angle for every 1024th of a slope from 0 to 1 */

/* 0x8C0BEE60: the angle of a slope of y over x */
int32_t swd_angle(kr_ctx *c, float y, float x) {
    ENTER(0x8c0bee60u);
    int left = 0.0f > x, down = 0.0f > y;
    if (left) x = -x;
    if (down) y = -y;
    if (y == 0.0f) return left << 15;
    int32_t angle = x > y ? *VIEW(int16_t, ANGLES + 2u * (uint32_t)whole(y * 1024.0f / x))
                          : 0x4000 - *VIEW(int16_t, ANGLES + 2u * (uint32_t)whole(x * 1024.0f / y));
    if (left) angle = 0x8000 - angle;
    return down ? -angle : angle;
}
PORT(8c0bee60) { c->r[0] = (uint32_t)swd_angle(c, kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C070C40: how far a matrix is turned around x, 0x8C070C60 around y, 0x8C070C80 around z */
int32_t swd_turn_x(kr_ctx *c, const matrix *m) {
    ENTER(0x8c070c40u);
    FRAME(4);
    return (int16_t)-swd_angle(c, m->m[9], m->m[10]);
}
int32_t swd_turn_y(kr_ctx *c, const matrix *m) {
    ENTER(0x8c070c60u);
    FRAME(4);
    return (int16_t)swd_angle(c, m->m[8], m->m[10]);
}
int32_t swd_turn_z(kr_ctx *c, const matrix *m) {
    ENTER(0x8c070c80u);
    FRAME(4);
    return (int16_t)-swd_angle(c, m->m[1], m->m[0]);
}
PORT(8c070c40) { c->r[0] = (uint32_t)swd_turn_x(c, VIEW(matrix, c->r[4])); }
PORT(8c070c60) { c->r[0] = (uint32_t)swd_turn_y(c, VIEW(matrix, c->r[4])); }
PORT(8c070c80) { c->r[0] = (uint32_t)swd_turn_z(c, VIEW(matrix, c->r[4])); }

/* ---- turning and moving ------------------------------------------------------------------------------------ */

static vector turned_by(const matrix *m, const vector *v) {
    const float *a = m->m;
    return (vector){a[0] * v->x + a[4] * v->y + a[8] * v->z + 0.0f,
                    a[1] * v->x + a[5] * v->y + a[9] * v->z + 0.0f,
                    a[2] * v->x + a[6] * v->y + a[10] * v->z + 0.0f};
}
static vector turned_back_by(const matrix *m, const vector *v) {
    const float *a = m->m;
    return (vector){a[0] * v->x + a[1] * v->y + a[2] * v->z + 0.0f,
                    a[4] * v->x + a[5] * v->y + a[6] * v->z + 0.0f,
                    a[8] * v->x + a[9] * v->y + a[10] * v->z + 0.0f};
}
static vector *place_of(matrix *m) { return (vector *)(void *)&m->m[12]; }

/* 0x8C0BF2A0, 0x8C0BF2E0 and 0x8C0BF240 */
void swd_turn(kr_ctx *c, const matrix *m, const vector *v, vector *result) {
    ENTER(0x8c0bf2a0u);
    *result = turned_by(m, v);
}
PORT(8c0bf2a0) { swd_turn(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }
PORT(8c0bf2e0) { swd_turn(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }
PORT(8c0bf240) { swd_turn(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }

/* 0x8C0BF380: from a thing's own place and directions to the world's */
void swd_place(kr_ctx *c, const matrix *m, const vector *v, vector *result) {
    ENTER(0x8c0bf380u);
    const float *a = m->m;
    *result = (vector){a[0] * v->x + a[4] * v->y + a[8] * v->z + a[12],
                       a[1] * v->x + a[5] * v->y + a[9] * v->z + a[13],
                       a[2] * v->x + a[6] * v->y + a[10] * v->z + a[14]};
}
PORT(8c0bf380) {
    swd_place(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6]));
    c->r[0] = c->r[6];
}

/* 0x8C0BF960: turns the other way: rows and columns change places */
void swd_transpose(kr_ctx *c, const matrix *m, matrix *result) {
    ENTER(0x8c0bf960u);
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) result->m[row * 4 + column] = m->m[column * 4 + row];
}
PORT(8c0bf960) { swd_transpose(c, VIEW(matrix, c->r[4]), EDIT(matrix, c->r[5])); }

/* 0x8C0BF3C0, 0x8C0BF420 and 0x8C0BF480: from the world's directions to a thing's own */
void swd_turn_back(kr_ctx *c, const matrix *m, const vector *v, vector *result) {
    ENTER(0x8c0bf3c0u);
    FRAME(76);
    ENTER(0x8c0bf960u);
    *result = turned_back_by(m, v);
}
PORT(8c0bf3c0) { swd_turn_back(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }
PORT(8c0bf420) { swd_turn_back(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }
PORT(8c0bf480) { swd_turn_back(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }

/* 0x8C0BF4E0: from a place in the world to where that is for a thing */
void swd_place_back(kr_ctx *c, const matrix *m, const vector *v, vector *result) {
    ENTER(0x8c0bf4e0u);
    vector from_here = {v->x - m->m[12], v->y - m->m[13], v->z - m->m[14]};
    *result = turned_back_by(m, &from_here);
}
PORT(8c0bf4e0) { swd_place_back(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }

/* 0x8C0BFC20: how far a box that lies turned reaches along the world's axes */
void swd_box_turned(kr_ctx *c, const matrix *m, const vector *box, vector *result) {
    ENTER(0x8c0bfc20u);
    const float *a = m->m;
    vector v = *box;
    result->x = fabsf(a[8]) * v.z + (fabsf(a[0]) * v.x + fabsf(a[4]) * v.y);
    result->y = fabsf(a[9]) * v.z + (fabsf(a[1]) * v.x + fabsf(a[5]) * v.y);
    result->z = fabsf(a[10]) * v.z + (fabsf(a[2]) * v.x + fabsf(a[6]) * v.y);
}
PORT(8c0bfc20) { swd_box_turned(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(vector, c->r[6])); }

/* ---- making matrices ----------------------------------------------------------------------------------------- */

/* 0x8C070D20: no turn, at the origin */
void swd_no_turn(kr_ctx *c, matrix *m) {
    ENTER(0x8c070d20u);
    FRAME(8);
    ENTER(0x8c0d9232u);                             /* the compiler's copy of a structure: 16 bytes, four times */
    SPEND(12);
    for (int i = 0; i < 3; i++) SPEND(13);
    *m = (matrix){{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
}
PORT(8c070d20) { swd_no_turn(c, EDIT(matrix, c->r[4])); }

/* 0x8C0BF7A0 */
void swd_set_place(kr_ctx *c, matrix *m, const vector *place) {
    ENTER(0x8c0bf7a0u);
    *place_of(m) = *place;
    m->m[15] = 1.0f;
}
PORT(8c0bf7a0) { swd_set_place(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5])); }

/* 0x8C0BF560: from three angles */
void swd_turn_by_angles(kr_ctx *c, const vector *angles, matrix *m) {
    ENTER(0x8c0bf560u);
    int32_t x = whole(angles->x), y = whole(angles->y), z = whole(angles->z);
    float cos_x = cosine(x), sin_x = sine(x), cos_y = cosine(y), sin_y = sine(y), cos_z = cosine(z), sin_z = sine(z);
    float *a = m->m;
    a[0] = sin_z * sin_x * sin_y + cos_z * cos_y;
    a[1] = cos_x * sin_z;
    a[2] = sin_z * sin_x * cos_y - cos_z * sin_y;
    a[4] = cos_z * sin_x * sin_y - sin_z * cos_y;
    a[5] = cos_x * cos_z;
    a[6] = cos_z * sin_x * cos_y + sin_z * sin_y;
    a[8] = cos_x * sin_y;
    a[9] = -sin_x;
    a[10] = cos_x * cos_y;
    a[3] = a[7] = a[11] = 0.0f;
}
PORT(8c0bf560) { swd_turn_by_angles(c, VIEW(vector, c->r[4]), EDIT(matrix, c->r[5])); }

/* Turns the axes in two columns of a matrix by an angle. */
static void turn_columns(matrix *m, int one, int other, int32_t angle) {
    angle = whole((float)angle);
    float cos = cosine(angle), sin = sine(angle);
    for (float *row = m->m; row < m->m + 12; row += 4) {
        float a = row[one], b = row[other];
        row[one] = cos * a - sin * b;
        row[other] = sin * a + cos * b;
    }
}

/* 0x8C0BF620: turns it around the world's x */
void swd_turn_around_x(kr_ctx *c, int32_t angle, matrix *m) {
    ENTER(0x8c0bf620u);
    turn_columns(m, 1, 2, angle);
}
/* 0x8C0BF6A0: around the world's y */
void swd_turn_around_y(kr_ctx *c, int32_t angle, matrix *m) {
    ENTER(0x8c0bf6a0u);
    turn_columns(m, 2, 0, angle);
}
PORT(8c0bf620) { swd_turn_around_x(c, (int32_t)c->r[4], EDIT(matrix, c->r[5])); }
PORT(8c0bf6a0) { swd_turn_around_y(c, (int32_t)c->r[4], EDIT(matrix, c->r[5])); }

/* 0x8C0BF7E0: longer or shorter along its own axes */
void swd_stretch(kr_ctx *c, matrix *m, const vector *by) {
    ENTER(0x8c0bf7e0u);
    const float *factor = &by->x;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) m->m[row * 4 + column] *= factor[row];
}
PORT(8c0bf7e0) { swd_stretch(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5])); }

/* 0x8C0BF840: along the world's */
void swd_stretch_world(kr_ctx *c, matrix *m, const vector *by) {
    ENTER(0x8c0bf840u);
    const float *factor = &by->x;
    for (int column = 0; column < 3; column++)
        for (int row = 0; row < 3; row++) m->m[row * 4 + column] *= factor[column];
}
PORT(8c0bf840) { swd_stretch_world(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5])); }

/* 0x8C0BF900 and 0x8C0BF8A0: a copy that is longer or shorter along its own axes */
void swd_stretched(kr_ctx *c, const matrix *m, const vector *by, matrix *result) {
    ENTER(0x8c0bf900u);
    const float *factor = &by->x;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) result->m[row * 4 + column] = m->m[row * 4 + column] * factor[row];
}
PORT(8c0bf900) { swd_stretched(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(matrix, c->r[6])); }
PORT(8c0bf8a0) { swd_stretched(c, VIEW(matrix, c->r[4]), VIEW(vector, c->r[5]), EDIT(matrix, c->r[6])); }

/* ---- one after the other --------------------------------------------------------------------------------------- */

/* A structure of 64 bytes copied by the compiler's helper */
static matrix copied(kr_ctx *c, const matrix *m) {
    ENTER(0x8c0d9232u);
    SPEND(12);
    for (int i = 0; i < 3; i++) SPEND(13);
    return *m;
}

/* 0x8C0BEEE0: turned by b and then by a. The result keeps the place it had. */
void swd_turn_both(kr_ctx *c, const matrix *first, const matrix *second, matrix *result) {
    ENTER(0x8c0beee0u);
    FRAME(184);
    matrix a = copied(c, first), b = copied(c, second);
    for (int row = 0; row < 3; row++) {
        vector v = turned_by(&a, (const vector *)(const void *)&b.m[row * 4]);
        memcpy(&result->m[row * 4], &v, sizeof v);
        result->m[row * 4 + 3] = 0.0f;
    }
}
PORT(8c0beee0) { swd_turn_both(c, VIEW(matrix, c->r[4]), VIEW(matrix, c->r[5]), EDIT(matrix, c->r[6])); }

/* 0x8C0BF060: turned by b and then back by a, that is, b as a sees it */
void swd_turn_seen_from(kr_ctx *c, const matrix *a, const matrix *second, matrix *result) {
    ENTER(0x8c0bf060u);
    FRAME(168);
    matrix b = copied(c, second), back;
    swd_transpose(c, a, &back);
    for (int row = 0; row < 3; row++) {
        vector v = turned_by(&back, (const vector *)(const void *)&b.m[row * 4]);
        memcpy(&result->m[row * 4], &v, sizeof v);
        result->m[row * 4 + 3] = 0.0f;
    }
}
PORT(8c0bf060) { swd_turn_seen_from(c, VIEW(matrix, c->r[4]), VIEW(matrix, c->r[5]), EDIT(matrix, c->r[6])); }

/* Copies the nine numbers of a turn, a column at a time. */
void swd_copy_turn(kr_ctx *c, matrix *to, const matrix *from, unsigned each, unsigned each_column) {
    for (int column = 0; column < 3; column++) {
        if (column) SPEND(each_column);
        for (int row = 0; row < 3; row++) {
            if (row) SPEND(each);
            to->m[row * 4 + column] = from->m[row * 4 + column];
        }
    }
}

/* 0x8C0BF1C0: m turned by its own axes as `by` says; 0x8C0BF200 puts the result in `by` instead */
void swd_turn_own(kr_ctx *c, matrix *m, const matrix *by) {
    ENTER(0x8c0bf1c0u);
    FRAME(72);
    matrix both = {{0}};
    swd_turn_both(c, m, by, &both);
    swd_copy_turn(c, m, &both, 5, 14);
}
PORT(8c0bf1c0) { swd_turn_own(c, EDIT(matrix, c->r[4]), VIEW(matrix, c->r[5])); }
void swd_turn_world(kr_ctx *c, const matrix *by, matrix *m) {
    ENTER(0x8c0bf200u);
    FRAME(72);
    matrix both = {{0}};
    swd_turn_both(c, by, m, &both);
    swd_copy_turn(c, m, &both, 5, 14);
}
PORT(8c0bf200) { swd_turn_world(c, VIEW(matrix, c->r[4]), EDIT(matrix, c->r[5])); }

/* 0x8C0BF9C0: places and turns by b and then by a: what b holds on to stays with it when a moves */
void swd_combine(kr_ctx *c, const matrix *first, const matrix *second, matrix *result) {
    ENTER(0x8c0bf9c0u);
    matrix a = *first, b = *second;
    for (int row = 0; row < 4; row++) {
        const float *v = &b.m[row * 4];
        float w = row == 3 ? 1.0f : 0.0f;
        for (int i = 0; i < 3; i++)
            result->m[row * 4 + i] = a.m[i] * v[0] + a.m[4 + i] * v[1] + a.m[8 + i] * v[2] + a.m[12 + i] * w;
        result->m[row * 4 + 3] = w;
    }
}
PORT(8c0bf9c0) {
    swd_combine(c, VIEW(matrix, c->r[4]), VIEW(matrix, c->r[5]), EDIT(matrix, c->r[6]));
    c->r[0] = c->r[6];
}

/* 0x8C070D40: the way back. The result's last column is that of a matrix without a turn. */
void swd_back(kr_ctx *c, const matrix *m, matrix *result) {
    ENTER(0x8c070d40u);
    FRAME(36);
    swd_no_turn(c, result);
    swd_transpose(c, m, result);
    vector place = {m->m[12], m->m[13], m->m[14]};
    swd_turn(c, result, &place, &place);
    *place_of(result) = (vector){-place.x, -place.y, -place.z};
}
PORT(8c070d40) {
    swd_back(c, VIEW(matrix, c->r[4]), EDIT(matrix, c->r[5]));
    c->r[0] = c->r[5];
}

/* 0x8C070DC0: b as a sees it, with its place */
void swd_seen_from(kr_ctx *c, const matrix *a, const matrix *b, matrix *result) {
    ENTER(0x8c070dc0u);
    FRAME(16);
    swd_turn_seen_from(c, a, b, result);
    swd_place_back(c, a, (const vector *)(const void *)&b->m[12], place_of(result));
}
PORT(8c070dc0) { swd_seen_from(c, VIEW(matrix, c->r[4]), VIEW(matrix, c->r[5]), EDIT(matrix, c->r[6])); }

/* 0x8C070CA0: the three angles of a matrix */
void swd_angles_of(kr_ctx *c, const matrix *m, vector *angles) {
    ENTER(0x8c070ca0u);
    FRAME(72);
    matrix left = copied(c, m);
    angles->y = (float)swd_turn_y(c, &left);
    swd_turn_around_y(c, whole(-angles->y), &left);
    angles->x = (float)swd_turn_x(c, &left);
    swd_turn_around_x(c, whole(-angles->x), &left);
    angles->z = (float)swd_turn_z(c, &left);
}
PORT(8c070ca0) { swd_angles_of(c, VIEW(matrix, c->r[4]), EDIT(vector, c->r[5])); }

/* 0x8C0BFAA0: right angles and lengths of one again, after many small turns. The columns are the axes here: the second
 * keeps its direction. */
void swd_straighten(kr_ctx *c, matrix *m) {
    ENTER(0x8c0bfaa0u);
    FRAME(76);
    float *a = m->m;
    vector y = {a[1], a[5], a[9]};
    vector z = {a[4] * a[9] - a[8] * a[5], a[8] * a[1] - a[0] * a[9], a[0] * a[5] - a[4] * a[1]}, unit;
    set_unit(c, &unit, z.z * y.y - y.z * z.y, z.x * y.z - z.z * y.x, y.x * z.y - z.x * y.y);
    a[0] = unit.x, a[4] = unit.y, a[8] = unit.z;
    set_unit(c, &unit, y.x, y.y, y.z);
    a[1] = unit.x, a[5] = unit.y, a[9] = unit.z;
    set_unit(c, &unit, z.x, z.y, z.z);
    a[2] = unit.x, a[6] = unit.y, a[10] = unit.z;
}
PORT(8c0bfaa0) { swd_straighten(c, EDIT(matrix, c->r[4])); }

/* 0x8C0BFBA0: a small turn around its own axes, by so much that the sines are the angles */
void swd_turn_a_little(kr_ctx *c, matrix *m, float x, float y, float z) {
    ENTER(0x8c0bfba0u);
    FRAME(68);
    matrix little = {{1.0f, z, -y, 0, -z, 1.0f, x, 0, y, -x, 1.0f, 0, 0, 0, 0, 0}};
    swd_turn_own(c, m, &little);
}
PORT(8c0bfba0) { swd_turn_a_little(c, EDIT(matrix, c->r[4]), kr_f(c, 4), kr_f(c, 5), kr_f(c, 6)); }

/* ---- which way a thing faces ----------------------------------------------------------------------------------- */

static void set_axes(matrix *m, const vector *x, const vector *y, const vector *z) {
    memcpy(&m->m[0], x, sizeof *x);
    memcpy(&m->m[4], y, sizeof *y);
    memcpy(&m->m[8], z, sizeof *z);
}
static vector across(const vector *a, const vector *b) {
    return (vector){a->y * b->z - a->z * b->y, a->z * b->x - b->z * a->x, a->x * b->y - a->y * b->x};
}

/* 0x8C070F60: looks along `ahead`, without leaning to a side */
void swd_face(kr_ctx *c, matrix *m, const vector *ahead) {
    ENTER(0x8c070f60u);
    FRAME(60);
    vector z = *ahead, x = {1.0f, 0.0f, 0.0f};
    if (z.z != 0.0f || z.x != 0.0f) {
        x = (vector){z.z, 0.0f, -z.x};
        swd_unit(c, &x, &x);
    }
    vector y = across(&z, &x);
    set_axes(m, &x, &y, &z);
}
PORT(8c070f60) {
    swd_face(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5]));
    c->r[0] = c->r[4];
}

/* 0x8C070E00: something flat that stands upright and is turned to the viewer: only up and down stay as they are */
void swd_keep_upright(kr_ctx *c, matrix *m) {
    ENTER(0x8c070e00u);
    FRAME(12);
    float *a = m->m, length = swd_root(c, a[0] * a[0] + a[2] * a[2]);
    float cos = a[0] * (1.0f / length), sin = a[2] * (1.0f / length), above = a[1];
    if (0.0f > a[5]) cos = -cos;
    a[10] = length;
    a[2] = 0.0f;
    a[1] = cos * a[1] - a[9] * sin;
    a[9] = above * sin + a[9] * cos;
    a[0] = cos * a[0] - sin * a[8];
    a[8] = 0.0f;
}
PORT(8c070e00) { swd_keep_upright(c, EDIT(matrix, c->r[4])); }

/* 0x8C070E80: stands on a slope: `up` is where the slope faces */
void swd_stand(kr_ctx *c, matrix *m, const vector *up) {
    ENTER(0x8c070e80u);
    FRAME(60);
    vector y = {-up->x, -up->y, -up->z}, x = {1.0f, 0.0f, 0.0f};
    if (up->y != 0.0f || up->x != 0.0f) {
        x = (vector){-up->y, up->x, 0.0f};
        swd_unit(c, &x, &x);
    }
    vector z = across(&x, &y);
    set_axes(m, &x, &y, &z);
}
PORT(8c070e80) { swd_stand(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5])); }

static void stand_facing(kr_ctx *c, matrix *m, const vector *ahead, const vector *up) {
    vector y = {-up->x, -up->y, -up->z};
    vector x = {y.y * ahead->z, y.z * ahead->x - y.x * ahead->z, -y.y * ahead->x};
    swd_unit(c, &x, &x);
    vector z = across(&x, &y);
    set_axes(m, &x, &y, &z);
}

/* 0x8C071040: stands on a slope and looks as far along `ahead` as the slope allows */
void swd_stand_facing(kr_ctx *c, matrix *m, const vector *ahead, const vector *up) {
    ENTER(0x8c071040u);
    FRAME(76);
    vector level = {ahead->x, 0.0f, ahead->z};
    if (ahead->x == 0.0f && ahead->y == 0.0f && ahead->z == 0.0f) level.z = 1.0f;
    stand_facing(c, m, &level, up);
}
PORT(8c071040) { swd_stand_facing(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C071180: the same for a direction that is never nothing */
void swd_stand_along(kr_ctx *c, matrix *m, const vector *ahead, const vector *up) {
    ENTER(0x8c071180u);
    FRAME(76);
    vector to = *ahead;
    stand_facing(c, m, &to, up);
}
PORT(8c071180) { swd_stand_along(c, EDIT(matrix, c->r[4]), VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C070880: how far one vector goes the way of another. Both have a fourth word, which does not count. */
PORT(8c070880) {
    ENTER(0x8c070880u);
    const vector *a = VIEW(vector, c->r[4]), *b = VIEW(vector, c->r[5]);
    kr_setf(c, 0, a->x * b->x + a->y * b->y + a->z * b->z + 0.0f);
}
