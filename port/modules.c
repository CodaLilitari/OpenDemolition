/* OpenDemolition's port: what the vehicles' own modules have in common. In the game each of them is a file of its own with
 * nothing of another's in it, so what is here has no address: it is in every one of them again.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "modules.h"
#include "sound.h"

#include <stdlib.h>

int32_t swd_tell_part(kr_ctx *c, uint32_t vehicle, uint32_t contact) {
    uint32_t part = VIEW(struct contact, contact)->part;
    return part == vehicle ? 0 : swd_send(c, part, TOUCHES, contact);
}
int32_t swd_usual_answer(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    if (message == TOUCHES) return swd_tell_part(c, vehicle, argument) ? 1 : swd_touch(c, vehicle, vehicle, argument);
    if (message == END && VIEW(struct object, vehicle)->kind != 5) swd_end_vehicle(c, vehicle);
    return 0;
}

void swd_start_engine(kr_ctx *c, uint32_t vehicle) {
    uint32_t sounds = VIEW(struct kit, VIEW(struct object, vehicle)->kit)->sounds;
    EDIT(struct object, vehicle)->sound = (uint8_t)swd_play(c, sounds, 0, FOLLOWS | RISES_AND_FALLS, place_address(vehicle));
}

void swd_set_springs(uint32_t vehicle, int16_t spring, int16_t damping) {
    for (int i = 0; i < 2; i++) {
        struct foot *f = &EDIT(struct vehicle, vehicle)->feet[i];
        f->spring = spring;
        f->damping = damping;
    }
}

void swd_somewhere_on(kr_ctx *c, uint32_t object, vector *at) {
    const float *box = &VIEW(struct bounds, VIEW(struct object, object)->bounds)->is.box.low.x;
    float side[6], *to = &at->x;
    for (int i = 0; i < 6; i++) side[i] = box[i] * 0.75f;
    for (int i = 0; i < 3; i++) to[i] = (float)swd_random(c) * (side[3 + i] - side[i]) * 0.000030517578125f + side[i];
    int32_t which = swd_random(c) * 6 / 32768;
    to[which % 3] = side[which];
}

vector swd_target_from(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    vector to;
    swd_place_back(c, &v->is.at, PLACE_IN(&VIEW(struct object, v->target)->at), &to);
    return to;
}
int swd_is_ahead(const vector *to, float far, int32_t times) {
    return far > to->z && to->z > (float)(abs(whole(to->x)) * times);
}

void swd_aim_straight(kr_ctx *c, matrix *at, uint32_t target) {
    if (!target) return;
    vector to, ahead;
    matrix turn;
    swd_place_back(c, at, PLACE_IN(&VIEW(struct object, target)->at), &to);
    if (!(to.z > 0.0f) || !(to.z > fabsf(to.x)) || !(to.z > fabsf(to.y))) return;
    swd_direction(c, &to, &ahead);
    swd_face(c, &turn, &ahead);
    swd_turn_own(c, at, &turn);
}
