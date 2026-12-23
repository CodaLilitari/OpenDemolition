/* OpenDemolition's port: the Desert Skiff. Its special is a fireball that flies straight ahead.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#define IS_FIREBALL  0x8C0B1240u                    /* method */
#define NO_TURN      0x8C0E8BECu                    /* matrix */
#define KICKS        0x8C0DEEA4u                    /* vector: how the gun pushes the skiff */
#define LEAVES_SMOKE 0x8C0E540Cu                    /* uint8_t */
enum { A_FIREBALL = 1 };                            /* piece */
enum { SMOKE = 73, BURST = 87, BURNS = 129 };       /* effects */
enum { SOUND_FIRED = 46, SOUND_BURST = 62 };
enum { SAILS = 2, AIMS = 4 };                       /* its movements */
#define BURST_LIGHT 0x8104080u
enum { LEFT_RUDDER, RIGHT_RUDDER, GUNNER };         /* its parts */

/* ---- the fireball ---------------------------------------------------------------------------------------------------------------------- */

static int32_t fly(kr_ctx *c, uint32_t fireball) {
    struct shot *s = EDIT(struct shot, fireball);
    float *at = &s->is.at.m[12];
    uint32_t place = place_address(fireball);
    at[0] += s->flies.x;
    at[1] += s->flies.y;
    at[2] += s->flies.z;
    swd_turn_a_little(c, &s->is.at, 0.0f, 0.0f, 0.125f);
    if (!(s->left & 31)) swd_straighten(c, &s->is.at);
    if (*VIEW(uint8_t, LEAVES_SMOKE) && !(s->left & 3)) {
        uint32_t puff = swd_effect(c, place, SMOKE);
        EDIT(struct object, puff)->flags |= FACES_US_AS_IT_IS;
        EDIT(struct object, puff)->angles.z = (float)(s->left * 2048);
        swd_put_in_place(c, puff);
    }
    if (--s->left == 0) {
        swd_delete_anywhere(c, fireball);
        return -1;
    }
    if (swd_height_at(c, at[0], at[2]) > at[1]) return 0;
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BURST, A_LITTLE_OFF, place);
    swd_effect(c, place, BURST);
    swd_destroy(c, fireball, 1);
    return -1;
}

/* 0x8C0B1240 */
static int32_t fireball(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b1240u);
    FRAME(32);
    if (message == TICK) return fly(c, object);
    if (message != TOUCHES || !swd_shot_hits(c, object, VIEW(struct contact, argument), BURST, SOUND_BURST)) return 0;
    swd_flash(c, place_address(object), BURST_LIGHT);
    swd_burst(c, place_address(object), BURNS, 32);
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c0b1240) { c->r[0] = (uint32_t)fireball(c, c->r[4], c->r[5], c->r[6]); }

static int32_t fire(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t gun = v->gun, ball = swd_make(c, v->is.kit, A_FIREBALL, sizeof(struct shot), WITH_MOVEMENT);
    matrix *from = EDIT(matrix, swd_in_world(c, gun));
    struct shot *s = EDIT(struct shot, ball);
    s->owner = vehicle;
    s->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | FACES_US | IS_TOLD | FACES_US_AS_IT_IS;
    s->is.number = v->is.number;
    s->is.kind = A_SHOT;
    swd_copy_blocks(c, &s->is.at, VIEW(matrix, NO_TURN), 4);
    *swd_at(ball) = *PLACE_IN(from);
    s->is.strength = v->special_strength;
    s->is.full_strength = 50;
    s->is.method = IS_FIREBALL;
    swd_aim_straight(c, from, v->target);
    swd_enter_lists(c, ball);
    s->flies = (vector){from->m[8] * 0.5f, from->m[9] * 0.5f, from->m[10] * 0.5f};
    s->left = 240;
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_FIRED, 0, place_address(ball));
    swd_push(c, vehicle, VIEW(vector, KICKS), PLACE_IN(&VIEW(struct object, gun)->at));
    return 60;
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------------- */

/* Who sails it leans into a curve, and when the special is being charged somebody goes to the gun and turns to the target.
 * Returns how far that is to a side, 1 for an eighth of a turn. */
static float leaning(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct object *gunner = EDIT(struct object, ON_TWO(vehicle)->parts[GUNNER]);
    if (v->special_charge < 128) {
        if (gunner->what) {
            gunner->what = 0;
            swd_begin_movement_at(c, vehicle, SAILS, 0);
        }
        return v->steer * 6.0f;
    }
    if (v->special_charge <= 176 || !v->target) return 0.0f;
    vector to;
    uint32_t from = swd_in_world(c, v->gun);
    swd_place_back(c, VIEW(matrix, from), &VIEW(struct object, v->target)->place, &to);
    int32_t angle = swd_angle(c, to.x, to.z);
    float aside = (float)(angle < -0x2000 ? -0x2000 : angle > 0x2000 ? 0x2000 : angle) * (1.0f / 8192.0f);
    if (!gunner->what) {
        gunner->what = 1;
        swd_begin_movement_at(c, vehicle, AIMS, 0);
    }
    return aside;
}

static void tick(kr_ctx *c, uint32_t vehicle, uint32_t first) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct on_two *t = ON_TWO(vehicle);
    uint32_t wishes = swd_live(c, vehicle, first);
    EDIT(struct object, t->parts[RIGHT_RUDDER])->angles.z = EDIT(struct object, t->parts[LEFT_RUDDER])->angles.z = -v->steer * 65536.0f;
    swd_turn_in_place(c, t->parts[LEFT_RUDDER]);
    swd_turn_in_place(c, t->parts[RIGHT_RUDDER]);
    swd_drive_on_two(c, vehicle);
    t->step += (leaning(c, vehicle) - t->step) * 0.125f;
    if (!first) return;
    swd_move_on(c, vehicle, t->step + 1.0f + (t->step + 1.0f));
    swd_engine_sounds(c, vehicle, wishes);
}

/* 0x8C0B1400 */
static int32_t skiff(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b1400u);
    FRAME(144);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, BYTES_ON_TWO + 12u, WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
        swd_make_on_two(c, made, MAKE_OF(SKIFF));
        for (int i = 0; i < 3; i++) ON_TWO(made)->parts[i] = swd_part(c, made, i);
        return (int32_t)made;
    }
    case BEGIN:
        swd_moves_no_more(c, vehicle);
        swd_begin_movement_at(c, vehicle, SAILS, 0);
        swd_begin_vehicle(c, vehicle);
        EDIT(struct object, vehicle)->flags |= A_TARGET;
        swd_start_engine(c, vehicle);
        return 0;
    case TICK:
        tick(c, vehicle, argument);
        return 0;
    case SPECIAL:
        return fire(c, vehicle);
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 5.0f, 3);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b1400) { c->r[0] = (uint32_t)skiff(c, c->r[4], c->r[5], c->r[6]); }
