/* OpenDemolition's port: stations, the places in an arena that fill up a vehicle's shield or its energy. They have only so
 * much of it. `energy` says which kind one is.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "stations.h"

#include <math.h>
#include <stdlib.h>

#define FULL_WITH_STRENGTH 1000
static uint32_t station_place(uint32_t station) { return station + (uint32_t)offsetof(struct object, at) + 48u; }

/* 0x8C07AB60: which of the places in the list of examples a station is, */
uint32_t swd_example_of_station(kr_ctx *c, uint32_t station, uint32_t energy) {
    ENTER(0x8c07ab60u);
    FRAME(4);
    return swd_nearest_good_for(c, EXAMPLES, energy ? FILLS_ENERGY : FILLS_SHIELD, PLACE_IN(&VIEW(struct object, station)->at));
}
PORT(8c07ab60) { c->r[0] = swd_example_of_station(c, c->r[4], c->r[5]); }

/* and 0x8C07ABA0: from now on nobody comes here for it any more */
void swd_close_station(kr_ctx *c, uint32_t station, uint32_t energy) {
    ENTER(0x8c07aba0u);
    FRAME(4);
    uint32_t example = swd_example_of_station(c, station, energy);
    if (example) EDIT(struct object, example)->flags &= ~(uint32_t)CAN_BE_SEEN;
}
PORT(8c07aba0) { swd_close_station(c, c->r[4], c->r[5]); }

/* 0x8C07A720: makes one of an object, if the match has stations. What it has to give is noted as its strength. */
uint32_t swd_begin_station(kr_ctx *c, uint32_t station, uint32_t energy) {
    ENTER(0x8c07a720u);
    FRAME(8);
    struct station *s = EDIT(struct station, station);
    if (!(*VIEW(uint32_t, OPTIONS) & OPTION_STATIONS)) {
        swd_close_station(c, station, energy);
        return 0;
    }
    s->left = s->full = s->is.strength;
    s->is.strength = s->is.full_strength = FULL_WITH_STRENGTH;
    uint32_t mark = swd_mark_on(c, station, 0x8000u);
    if (mark) swd_piece_place(c, &s->is.place, station, mark);
    return 1;
}
PORT(8c07a720) { c->r[0] = swd_begin_station(c, c->r[4], c->r[5]); }

/* Draws a vehicle that does not drive to its middle, and turns it so that it stands straight */
static void draw_in(kr_ctx *c, uint32_t station, uint32_t vehicle, uint32_t straight) {
    const struct station *s = VIEW(struct station, station);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector to = {s->is.place.x - v->is.at.m[12], 0.0f, s->is.place.z - v->is.at.m[14]};
    if (swd_direction_of(c, &to, &to) > 0.3125f) {
        v->speed.x += to.x * 0.00390625f - v->speed.x * 0.015625f;
        v->speed.z += to.z * 0.00390625f - v->speed.z * 0.015625f;
    } else {
        v->speed.x -= v->speed.x * 0.03125f;
        v->speed.z -= v->speed.z * 0.03125f;
    }
    if (!straight) return;
    matrix turn;
    swd_turn_seen_from(c, &v->is.at, &s->is.at, &turn);
    float aside = turn.m[8] - turn.m[2];
    if (0.0f > turn.m[10]) aside = -aside;
    if (fabsf(aside) > 0.0078125f) v->spin.y += aside > 0.0f ? 0.000732421875f : -0.000732421875f;
}

/* 0x8C07A7C0: a tick of one that is in use */
void swd_run_station(kr_ctx *c, uint32_t station, uint32_t energy, uint32_t straight) {
    ENTER(0x8c07a7c0u);
    FRAME(112);
    struct station *s = EDIT(struct station, station);
    int32_t now = *VIEW(int32_t, FRAMES);
    if (abs(s->touched - now) > 3 || !s->left) {    /* It has gone, or there is nothing left. */
        swd_is_not_told(c, station);
        swd_stop_sound(c, s->is.sound);
        s->is.sound = 0;
        s->vehicle = 0;
        if (!s->left) swd_close_station(c, station, energy);
        return;
    }
    if (++s->ticks <= 4) {
        SPEND(17);
        return;
    }
    uint32_t vehicle = s->vehicle;
    int32_t has = swd_fill_up(c, vehicle, energy, now & 1);
    if (!has) {
        SPEND(28);
        return;
    }
    if (VIEW(struct vehicle, vehicle)->throttle <= 0) draw_in(c, station, vehicle, straight);
    s->left = (int16_t)(s->left - (*VIEW(int16_t, FRAMES) & 1));
    if (s->ticks % 16 == 0) swd_flash(c, station_place(vehicle), energy ? 0x20000820u : 0x20200808u);
    float full = (float)has * 0.0029296875f, step = 0.03125f * full;
    float pitch = s->pitch + (step > 0.025f ? step : 0.025f), most = 0.5f + full;
    s->pitch = most > pitch ? pitch : most;
    swd_set_pitch(c, s->is.sound, s->pitch);
}
PORT(8c07a7c0) { swd_run_station(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07AA60: something touches it. Returns 1 if that was the part of it where one has to stand. */
uint32_t swd_touch_station(kr_ctx *c, uint32_t station, const struct contact *contact, uint32_t energy) {
    ENTER(0x8c07aa60u);
    FRAME(20);
    struct station *s = EDIT(struct station, station);
    const int16_t *bounds = kr_port_view(contact->bounds, 4);
    if (bounds[0] != 1 || bounds[1] != 1) return 0;
    uint32_t other = contact->other;
    if (!s->left || VIEW(struct object, other)->kind != A_VEHICLE || !VIEW(struct object, other)->strength) return 1;
    if (!swd_fill_up(c, other, energy, 0)) return 1;
    if (!s->vehicle) {
        s->ticks = 30;
        s->vehicle = other;
        swd_is_told_now(c, station);
        s->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, SOUNDS), energy ? 28 : 27, 0, station_place(station));
        s->pitch = 0.5f;
        swd_set_pitch(c, s->is.sound, 0.5f);
    }
    if (s->vehicle == other) s->touched = *VIEW(int32_t, FRAMES);
    return 1;
}
PORT(8c07aa60) { c->r[0] = swd_touch_station(c, c->r[4], VIEW(struct contact, c->r[5]), c->r[6]); }
