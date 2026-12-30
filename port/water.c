/* OpenDemolition's port: water, and whatever else lies level in an arena.
 *
 * All of it lies at one height, up to a line across the map. Near the camera the game draws a net of
 * squares on which two waves run crosswise, half see-through, with a picture that the slopes of the
 * waves push about. From there on it is one strip across the screen, in a plain colour.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "loading.h"
#include "terrain.h"
#include "wide.h"

#include <math.h>

#define TICKS       0x8C0E53FCu                     /* int32_t: time goes by */

#define MOST        32                              /* corners of the net in each direction */
#define COVERED     0x8C1E9510u                     /* uint8_t[MOST][MOST], [z][x]: 1 where the ground is higher */
#define WAVES       0x8C1E9910u                     /* float[MOST][MOST]: how far down the waves push each corner */

/* 0x8C055A00: how high it is in an arena, and where it ends */
void swd_set_water(kr_ctx *c, float height, float end) {
    ENTER(0x8c055a00u);
    *EDIT(float, LIQUID) = 47.96875f - height;
    *EDIT(float, LIQUID_END) = end;
}
PORT(8c055a00) { swd_set_water(c, kr_f(c, 4), kr_f(c, 5)); }

/* The water is where down . p = under, for a place p as the camera sees it: `down` is which way is down for the
 * camera, and `under` how much further down the water is.
 *
 * 0x8C054960: the far part. What lies on it where a unit is `scale` pixels long is a line across the picture, from
 * side to side or, if the camera leans too much for that, from top to bottom. The strip is between two of these. */
static void far_water(kr_ctx *c, const vector *down, float under) {
    ENTER(0x8c054960u);
    FRAME(68);
    const struct window *w = VIEW(struct window, WINDOW);
    const uint8_t *rgb = kr_port_view(FAR_COLOUR, 3);
    uint32_t colour = 0xB0000000u | (uint32_t)rgb[0] << 16 | (uint32_t)rgb[1] << 8 | rgb[2];
    float distance = w->distance, width = w->width, height = w->height;
    swd_make_header(c, STRIPS, FAR_WATER);
    uint32_t queue = swd_open_strip(c, STRIPS);
    for (int i = 0; i < 4; i++, queue += 32u) {
        float scale = i < 2 ? 41.666668f : 7.8124995f;
        struct vertex *v = QUEUE(struct vertex, queue);
        v->control = i == 3 ? LAST_VERTEX : VERTEX;
        if (fabsf(down->y) > fabsf(down->x)) {
            float side = i & 1 ? width : -width;
            v->x = i & 1 ? w->corner.x + width : w->corner.x;
            v->y = w->middle.y + (scale * under - down->x * 0.5f * side - down->z * distance) / down->y;
        } else {
            float side = i & 1 ? height : -height;
            v->x = w->middle.x + (scale * under - down->y * 0.5f * side - down->z * distance) / down->x;
            v->y = i & 1 ? w->corner.y + height : w->corner.y;
        }
        v->depth = i < 2 ? 37.5f : 7.0312495f;
        v->colour = colour;
        SEND(queue);
    }
    swd_close_strip(c, STRIPS, queue);
}
PORT(8c054960) { far_water(c, VIEW(vector, c->r[4]), kr_f(c, 4)); }

static float larger(float a, float b) { return b > a ? b : a; }
static float smaller(float a, float b) { return b > a ? a : b; }

/* How far a wave has come: once round in so many ticks */
static float phase(int32_t ticks_round) {
    return (float)((int32_t)(*VIEW(uint32_t, TICKS) << 16) / ticks_round);
}
static float at_turn(float turn) { return kr_turn_sine((uint32_t)whole(turn)); }

/* The waves: one of 4.7 units in 240 ticks, and on it a smaller one of 2.8 in 420 */
static const struct { float turn, height; int32_t ticks; } kinds[2] = {{13981.014f, 0.15625f, 240}, {23301.69f, 0.03125f, 420}};

/* A picture that is wider (wide.h) can have more of the net than the game has memory for. What the waves do there is a product of
 * two numbers, one for the column and one for the row. So these are kept, from one before the first corner to one after the last. */
enum { MOST_ASIDE = 96 };
static struct { float column[2][MOST_ASIDE + 2], row[2][MOST_ASIDE + 2]; } aside;
static void make_waves_aside(float from_x, float from_z) {
    for (int kind = 0; kind < 2; kind++) {
        for (int i = 0; i < MOST_ASIDE + 2; i++) {
            aside.column[kind][i] = at_turn(phase(kinds[kind].ticks) + (from_x + (float)(i - 1)) * kinds[kind].turn) * kinds[kind].height;
            aside.row[kind][i] = at_turn(phase(kinds[kind].ticks) + (from_z + (float)(i - 1)) * kinds[kind].turn);
        }
    }
}

/* How far down they push a corner */
static float wave_at(int32_t column, int32_t row) {
    if (!kr_aside) return *VIEW(float, WAVES + 4u * (uint32_t)(row * MOST + column));
    return aside.column[0][column + 1] * aside.row[0][row + 1] + aside.column[1][column + 1] * aside.row[1][row + 1];
}

static void send_corner(kr_ctx *c, uint32_t queue, uint32_t control, float from_x, float from_z, int32_t column, int32_t row) {
    const matrix *view = VIEW(matrix, VIEW_MATRIX);
    const struct window *w = VIEW(struct window, WINDOW);
    float x = (float)column + from_x, y = *VIEW(float, LIQUID) + wave_at(column, row), z = (float)row + from_z, seen[3];
    for (int i = 0; i < 3; i++) seen[i] = view->m[i] * x + view->m[4 + i] * y + view->m[8 + i] * z + view->m[12 + i];
    float shrink = 1.0f / sqrtf(0.001f > seen[2] ? 0.001f : seen[2]), scale = shrink * shrink * w->distance;
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = control;
    v->x = seen[0] * scale + w->middle.x;
    v->y = seen[1] * scale + w->middle.y;
    v->depth = scale * 0.9f;
    v->texture.at.x = fabsf(wave_at(column + 1, row) - wave_at(column - 1, row)) * 2.6666667f;
    v->texture.at.y = fabsf(wave_at(column, row + 1) - wave_at(column, row - 1)) * 2.6666667f;
    v->colour = 0x80FFFFFFu;
    SEND(queue);
}

/* All corners of the net, at most MOST by MOST */
static void make_waves(kr_ctx *c, float from_x, float from_z, float to_x, float to_z) {
    float width = to_x - from_x, length = to_z - from_z;
    /* Where the ground is higher. Nothing comes of this: the game draws all squares. */
    float level = *VIEW(float, LIQUID) * A_CELL_WIDTH;
    for (int32_t row = 0; row <= whole(to_z) - whole(from_z); row++) {
        if (row) SPEND(107);
        for (int32_t column = 0; column ? !((float)column > width) : !(0.0f > width); column++) {
            if (column) SPEND(83);
            uint32_t cell = *VIEW(uint32_t, cell_at(whole((float)column + from_x), whole((float)row + from_z)));
            *EDIT(uint8_t, COVERED + (uint32_t)(row * MOST + column)) = level > (float)(cell & HEIGHT);
        }
    }

    for (int kind = 0; kind < 2; kind++) {
        float turn = kinds[kind].turn, turn_z = from_z * turn + phase(kinds[kind].ticks);
        for (int32_t row = 0; row ? !((float)row > length) : !(0.0f > length); row++, turn_z += turn) {
            if (row) SPEND(kind ? 62 : 80);
            float turn_x = phase(kinds[kind].ticks) + from_x * turn;
            for (int32_t column = 0; column ? !((float)column > width) : !(0.0f > width); column++, turn_x += turn) {
                if (column) SPEND(kind ? 24 : 39);
                uint32_t corner = (uint32_t)(row * MOST + column);
                float wave = at_turn(turn_x) * at_turn(turn_z) * kinds[kind].height;
                if (kind) {
                    *EDIT(float, WAVES + 4u * corner) += wave;
                    continue;
                }
                const uint8_t *covered = kr_port_view(COVERED + corner, MOST + 2);
                if (covered[MOST + 1] & covered[0] & covered[1] & covered[MOST]) *EDIT(uint8_t, COVERED + corner) |= 0x80;
                *EDIT(float, WAVES + 4u * corner) = wave;
            }
        }
    }
}

/* 0x8C054C80: the near part: at most 31 by 31 squares, those around what the camera sees of it. The slopes at the
 * edges of the net come from whatever lies next to it in memory. */
static void near_water(kr_ctx *c, const vector *down, float under) {
    ENTER(0x8c054c80u);
    FRAME(292);
    const struct window *w = VIEW(struct window, WINDOW);
    const matrix *camera = VIEW(matrix, CAMERA);
    float x_seen[4], z_seen[4];
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? w->width : -w->width, y = i & 2 ? w->height : -w->height, z;
        if (down->z > 0.9f) {                       /* The camera looks down on it: the corners of the picture, twice as large. */
            z = under * w->distance / (w->distance * down->z + (down->x * x * 0.5f + down->y * y * 0.5f));
            x = z * x / w->distance;
            y = z * y / w->distance;
        } else {                                    /* Or along it: where it is close to the eye and where the far part begins */
            float aside = i < 2 ? 0.001f : 0.012f;
            z = (i < 2 ? 0.002f : 0.024f) * w->distance;
            if (fabsf(down->y) > fabsf(down->x)) {
                x = aside * x;
                y = (under - down->x * x - down->z * z) / down->y;
            } else {
                y = aside * (i & 1 ? w->height : -w->height);
                x = (under - down->y * y - down->z * z) / down->x;
            }
        }
        x_seen[i] = camera->m[0] * x + camera->m[4] * y + camera->m[8] * z + camera->m[12];
        z_seen[i] = camera->m[2] * x + camera->m[6] * y + camera->m[10] * z + camera->m[14];
    }
    float from_x = x_seen[0], to_x = x_seen[0], from_z = z_seen[0], to_z = z_seen[0];
    for (int i = 1; i < 4; i++) {
        from_x = smaller(from_x, x_seen[i]);
        to_x = larger(to_x, x_seen[i]);
        from_z = smaller(from_z, z_seen[i]);
        to_z = larger(to_z, z_seen[i]);
    }
    from_x = swd_floor(c, from_x);
    from_z = swd_floor(c, from_z);
    to_x = swd_ceiling(c, to_x);
    to_z = swd_ceiling(c, to_z);
    float end = *VIEW(float, LIQUID_END);
    if (to_z > end) {
        to_z = end;
        if (!(end > from_z)) return;
    }
    int32_t most = kr_aside ? MOST_ASIDE : MOST;
    if (whole(to_x - from_x) > most - 1) to_x = (float)most + from_x - 1.0f;
    if (whole(to_z - from_z) > most - 1) to_z = (float)most + from_z - 1.0f;
    int32_t rows = whole(to_z) - whole(from_z), columns = whole(to_x) - whole(from_x);

    if (kr_aside) make_waves_aside(from_x, from_z);
    else make_waves(c, from_x, from_z, to_x, to_z);
    swd_make_header(c, STRIPS, NEAR_WATER);
    uint32_t queue = swd_open_strip(c, STRIPS);
    for (int32_t row = 0; row < rows; row++) {
        if (row) SPEND(371);
        for (int32_t column = 0; column <= columns; column++, queue += 64u) {
            if (column) SPEND(327);
            send_corner(c, queue, VERTEX, from_x, from_z, column, row);
            send_corner(c, queue + 32u, column == columns ? LAST_VERTEX : VERTEX, from_x, from_z, column, row + 1);
        }
    }
    swd_close_strip(c, STRIPS, queue);
}
PORT(8c054c80) { near_water(c, VIEW(vector, c->r[4]), kr_f(c, 4)); }

/* 0x8C055980: all of it, unless the camera is far above it or looks away */
void swd_draw_water(kr_ctx *c) {
    ENTER(0x8c055980u);
    FRAME(24);
    const matrix *camera = VIEW(matrix, CAMERA);
    vector down = {camera->m[1], camera->m[5], camera->m[9]};
    float under = *VIEW(float, LIQUID) - camera->m[13];
    if (!(60.0f > under) || (0.0f > down.z * under && !(0.4f > fabsf(down.z)))) return;
    far_water(c, &down, under);
    near_water(c, &down, under);
}
PORT(8c055980) { swd_draw_water(c); }
