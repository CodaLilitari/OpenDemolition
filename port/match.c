/* OpenDemolition's port: a match as a whole.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "vehicles.h"

/* 0x8C054420, 0x8C054460 and 0x8C054480. There is none in a demo. */
#define RUMBLES 0x8C1E94D4u                         /* uint8_t[4], and four bytes of something else, for each player */
static uint8_t *rumble_of(int32_t player) { return kr_port_edit(RUMBLES + 8u * (uint32_t)player, 4); }
void swd_rumble(kr_ctx *c, int32_t player, uint32_t hit, uint32_t a, uint32_t b, uint32_t d) {
    ENTER(0x8c054420u);
    if (MODE == 5) return;
    uint8_t *r = rumble_of(player);
    r[0] = (uint8_t)hit;
    r[1] = (uint8_t)a;
    r[2] = (uint8_t)b;
    r[3] = (uint8_t)d;
}
void swd_rumble_once(kr_ctx *c, int32_t player, uint32_t hit) {
    ENTER(0x8c054460u);
    if (MODE != 5) rumble_of(player)[0] = (uint8_t)hit;
}
void swd_rumble_softly(kr_ctx *c, int32_t player, uint32_t a, uint32_t b, uint32_t d) {
    ENTER(0x8c054480u);
    if (MODE == 5) return;
    uint8_t *r = rumble_of(player);
    r[1] = (uint8_t)a;
    r[2] = (uint8_t)b;
    r[3] = (uint8_t)d;
}
PORT(8c054420) { swd_rumble(c, (int32_t)c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15])); }
PORT(8c054460) { swd_rumble_once(c, (int32_t)c->r[4], c->r[5]); }
PORT(8c054480) { swd_rumble_softly(c, (int32_t)c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C079060: what an arena does at the end of a match. Most do nothing. */
void swd_nothing(kr_ctx *c) { ENTER(0x8c079060u); }
PORT(8c079060) { swd_nothing(c); }

/* 0x8C079080: the method of an arena without one of its own: every four seconds the computer's vehicles get their orders. */
PORT(8c079080) {
    ENTER(0x8c079080u);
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
