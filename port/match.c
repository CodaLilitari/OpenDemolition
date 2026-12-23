/* OpenDemolition's port: a match as a whole.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "vehicles.h"

/* 0x8C079060: what an arena does at the end of a match. Most do nothing. */
void swd_nothing(kr_ctx *c) { ENTER(0x8c079060u); }
PORT(8c079060) { swd_nothing(c); }

/* 0x8C079080: the method of an arena without one of its own: every four seconds the computer's vehicles get their orders. */
PORT(8c079080) {
    ENTER(0x8c079080u);
    FRAME(8);
    uint32_t object = c->r[4], message = c->r[5];
    if (message == BEGIN || message == TIME_IS_UP) {
        swd_direct(c);
        swd_set_timer(c, object, 240);
    } else if (message == DESTROYED) {
        swd_nothing(c);
    }
}

/* 0x8C078FA0 */
uint32_t swd_nearest_enemy(kr_ctx *c, const vector *place, int32_t number) {
    ENTER(0x8c078fa0u);
    FRAME(36);
    int32_t team = number < 0 ? *VIEW(int8_t, TEAMS + (uint32_t)~number) : -1;
    uint32_t result = 0;
    float best = 32767.0f;
    EACH_NODE(node, ALL, 44) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind != A_VEHICLE || !o->strength || !(o->flags & CAN_BE_SEEN)) continue;
        float distance = swd_distance(c, place, &o->place);
        if (o->number == number) continue;
        if (o->number <= 0 && team == *VIEW(uint8_t, TEAMS + (uint32_t)~(int32_t)o->number)) continue;
        if (!(best > distance)) continue;
        result = THING_AT(node);
        best = distance;
    }
    return result;
}
PORT(8c078fa0) { c->r[0] = swd_nearest_enemy(c, VIEW(vector, c->r[4]), (int32_t)c->r[5]); }
