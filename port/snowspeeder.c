/* OpenDemolition's port: the Snowspeeder. Its special is a gun at its back that fires a hook on a cable. Whom the hook gets
 * hold of is pulled along for five seconds, and flung away in the end.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"

#include <math.h>

#define IS_CABLE_GUN 0x8C0B1A00u                    /* method */
#define NO_TURN      0x8C0E8BECu                    /* matrix */
enum { A_CABLE = 1, A_HOOK = 2, A_CATCH = 3, A_SHOT_LIGHT = 4 };                /* pieces and sounds of its kit */
enum { SOUND_FIRED = 1, SOUND_CATCHES = 2, SOUND_PULLS = 3 };
#define LONGEST 14.0f                               /* cells: the cable */

/* What is behind the vehicle: objects */
struct behind {
    uint32_t brakes[2];                             /* one of them comes out in a curve, */
    uint32_t flap;                                  /* and this when it slows down */
    uint32_t gun;
};
_Static_assert(sizeof(struct behind) == 352 - 336, "what is behind a Snowspeeder");

struct cable_gun {
    struct object is;                               /* others[0] is the vehicle, and its child the barrel, with the cable. */
    uint32_t hook, target;                          /* objects */
    uint32_t muzzle;                                /* the piece where the cable begins */
    vector where;                                   /* the hook gets hold of the target, seen from that */
    float length;
};
_Static_assert(sizeof(struct cable_gun) == 196, "a gun with a cable");
enum { AIMS, FLIES, HOLDS, TEARS, REELS_IN, TURNS_BACK };                       /* `what` it does */
#define HAS_CAUGHT TOUCHES_SOMETHING                /* flag of the gun: it has got hold of the last one */

/* ---- the gun -------------------------------------------------------------------------------------------------------------------- */

static uint32_t sounds_of(const struct cable_gun *g) { return VIEW(struct kit, g->is.kit)->sounds; }

/* A place in the world, as what the gun stands on sees it from there */
static vector seen_from_mount(kr_ctx *c, uint32_t gun, const vector *at) {
    vector to;
    uint32_t mount = swd_in_world(c, swd_parent(c, gun));
    swd_place_back(c, VIEW(matrix, mount), at, &to);
    const vector *stands = PLACE_IN(&VIEW(struct object, gun)->at);
    return (vector){to.x - stands->x, to.y - stands->y, to.z - stands->z};
}

/* It looks back, and turns no farther to a side than a third of a full turn. */
static int32_t turn_for(int32_t angle) {
    int16_t turn = (int16_t)(angle - 32768);
    return turn < -0x5555 ? -0x5555 : turn > 0x5555 ? 0x5555 : turn;
}

/* Turns it to where the hook belongs. `there` is that in the world. Returns how the barrel sees it. */
static vector turn_to_hook(kr_ctx *c, uint32_t gun, vector *there, int32_t *angle) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    const struct object *barrel = VIEW(struct object, g->is.child);
    swd_place(c, &VIEW(struct object, g->target)->at, &g->where, there);
    vector to = seen_from_mount(c, gun, there);
    *angle = swd_angle(c, to.x, to.z);
    g->is.angles.y = (float)(turn_for(*angle) + 0x8000);
    swd_turn_in_place(c, gun);
    swd_turn_back(c, &g->is.at, &to, &to);
    const vector *stands = PLACE_IN(&barrel->at);
    return (vector){to.x - stands->x, to.y - stands->y, to.z - stands->z};
}

/* The vehicle's target: 1,092 is six degrees a tick. */
static void aim(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    uint32_t target = VIEW(struct vehicle, g->is.others[0])->target;
    if (!target) return;
    vector to = seen_from_mount(c, gun, &VIEW(struct object, target)->place);
    int32_t turn = turn_for(swd_angle(c, to.x, to.z)), now = (int16_t)whole(g->is.angles.y + 32768.0f);
    g->is.angles.y += within(((float)turn - (float)now) * 0.125f, 1092.0f);
    swd_turn_in_place(c, gun);
}

static void rumble(kr_ctx *c, uint32_t vehicle) {
    int32_t number = VIEW(struct object, vehicle)->number;
    if (number < 0) swd_rumble(c, ~number, 4, 255, 4, 64);
}

static void catch(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    uint32_t light = swd_make(c, g->is.kit, A_CATCH, sizeof(struct object), WITH_MOVEMENT), vehicle = g->is.others[0];
    struct object *l = EDIT(struct object, light);
    l->flags |= FACES_US | FACES_US_AS_IT_IS;
    swd_copy_blocks(c, &l->at, VIEW(matrix, NO_TURN), 4);
    l->method = A_LIGHT;
    swd_hang_first(c, g->hook, light);
    swd_moves_now(c, light);
    uint32_t camera = VIEW(struct vehicle, vehicle)->camera;
    if (camera) {
        EDIT(struct camera, camera)->up = -1820.0f;
        EDIT(struct camera, camera)->away = 12.5f;
    }
    rumble(c, g->target);
    rumble(c, vehicle);
    swd_play(c, sounds_of(g), SOUND_CATCHES, 0, own_place_address(g->target));
    g->is.sound = (uint8_t)swd_play(c, sounds_of(g), SOUND_PULLS, FOLLOWS, place_address(vehicle));
    g->is.flags |= HAS_CAUGHT;
    swd_set_timer(c, gun, 300);
    g->is.what++;
}

/* The hook flies half a cell a tick. If it has not arrived when the movement of the cable has ended, it comes back. */
static void fly_out(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    float far = LONGEST, turn = 0.0f;
    if (g->target) {
        struct object *barrel = EDIT(struct object, g->is.child);
        vector there, unit;
        int32_t angle;
        vector to = turn_to_hook(c, gun, &there, &angle);
        turn = (float)angle;
        barrel->angles.x = (float)-swd_angle(c, to.y, to.z);
        swd_turn_in_place(c, g->is.child);
        far = swd_direction(c, &to, &unit);
    }
    if ((LONGEST > far ? far : LONGEST) > g->length) {
        float step = far - g->length;
        g->length += 0.5f > step ? step : 0.5f;
    } else if (g->target && LONGEST > far && turn == (float)(int16_t)whole(g->is.angles.y)) {
        catch(c, gun);
    } else if (g->is.flags & MOVES) {
        g->is.what = REELS_IN;
    } else {
        SPEND(9);
    }
}

/* Among all vehicles ahead of its own that whose angle is the lowest number: the one most to the left */
static uint32_t to_fling_at(kr_ctx *c, uint32_t vehicle, uint32_t target) {
    uint32_t best = 0;
    float least = 32768.0f;
    EACH_NODE(node, ALL, 50) {
        uint32_t other = THING_AT(node);
        if (other == vehicle || VIEW(struct object, other)->kind != A_VEHICLE || other == target) continue;
        vector to;
        swd_place_back(c, &VIEW(struct object, vehicle)->at, &VIEW(struct object, other)->place, &to);
        if (!(to.z > 0.0f)) continue;
        float angle = (float)swd_angle(c, to.x, to.z);
        if (!(least > angle)) continue;
        best = other;
        least = angle;
    }
    return best;
}

/* The cable tears. If the target is behind the vehicle it flies on: at another one, if there is one ahead. */
static void tear(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    uint32_t vehicle = g->is.others[0], target = g->target;
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    swd_stop_sound(c, g->is.sound);
    g->is.sound = 0;
    swd_hit_by(c, target, vehicle, (uint16_t)v->special_strength, 50, 3, &g->where);
    rumble(c, target);
    if (0.0f > g->is.at.m[10]) {
        const struct object *t = VIEW(struct object, target);
        const vector *from = PLACE_IN(&t->at);
        uint32_t other = to_fling_at(c, vehicle, target);
        vector to = {v->is.at.m[8], v->is.at.m[9] - 0.4000000059604645f, v->is.at.m[10]};
        if (other) {
            const vector *at = &VIEW(struct object, other)->place;
            to = (vector){at->x - from->x, at->y - from->y - 1.25f, at->z - from->z};
        }
        swd_direction(c, &to, &to);
        to = (vector){to.x * 0.5f, to.y * 0.5f, to.z * 0.5f};
        swd_turn_back(c, &t->at, &to, &to);
        swd_push(c, target, &to, &g->where);
        swd_play(c, sounds_of(g), SOUND_FIRED, 0, place_address(vehicle));
    }
    g->is.what = TEARS;
    swd_set_timer(c, gun, 6);
}

/* It pulls whoever is farther away than four cells. Returns 0 if the cable tears, because it is too long. */
static int hold(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    struct object *barrel = EDIT(struct object, g->is.child);
    vector there, unit;
    int32_t angle;
    vector to = turn_to_hook(c, gun, &there, &angle);
    float far = swd_direction(c, &to, &unit);
    swd_face(c, &barrel->at, &unit);
    if (!(LONGEST > far)) return g->is.what == TEARS;
    g->length = far;
    if (g->is.what == TEARS || !(far > 4.0f)) return 1;
    uint32_t from = swd_in_world(c, g->is.child);
    swd_turn(c, VIEW(matrix, from), &unit, &unit);
    vector push = {unit.x * (4.0f - far) * 0.0078125f, unit.y * (4.0f - far) * 0.0078125f, (4.0f - far) * unit.z * 0.0078125f};
    swd_push_in_world(c, g->target, &push, &there);
    return 1;
}

static void turn_back(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    float left = 32768.0f - g->is.angles.y;
    g->is.angles.y += left * 0.125f;
    if (8.0f > left) {
        uint32_t camera = VIEW(struct vehicle, g->is.others[0])->camera;
        if (g->is.flags & HAS_CAUGHT && camera) swd_camera_follows(c, camera);
        g->is.angles.y = 32768.0f;
        g->is.what = AIMS;
        swd_turn_in_place(c, gun);
        swd_is_not_told(c, gun);
    }
    swd_turn_in_place(c, gun);
}

static void tick(kr_ctx *c, uint32_t gun) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    switch (g->is.what) {
    case AIMS:
        aim(c, gun);
        return;
    case FLIES:
        fly_out(c, gun);
        break;
    case HOLDS:
    case TEARS:
        if (!hold(c, gun)) {
            tear(c, gun);
            return;
        }
        break;
    case REELS_IN:
        g->length -= 0.5f;
        if (!(g->length > 0.0f)) {
            uint32_t muzzle = g->muzzle, cable = g->is.child;
            swd_take_off(c, g->hook);
            swd_hang_first_on_piece(c, gun, muzzle, g->hook);
            swd_delete_part(c, cable);
            g->is.what = TURNS_BACK;
            return;
        }
        break;
    case TURNS_BACK:
        turn_back(c, gun);
        return;
    }
    if (!g->is.what || (int8_t)g->is.what > REELS_IN) {
        SPEND(14);
        return;
    }
    struct object *cable = EDIT(struct object, VIEW(struct object, g->is.child)->child);
    cable->at.m[10] = g->length * 0.5f;
    if (cable->model) *EDIT(float, MODEL_RADIUS(cable->model)) = g->length;
    swd_at(g->hook)->z = g->length;
}

/* `vehicle` has the target. Returns -1 if it cannot fire now. */
static int32_t fire(kr_ctx *c, uint32_t gun, uint32_t vehicle) {
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    if (g->is.what != AIMS) return -1;
    uint32_t cable = swd_make(c, g->is.kit, A_CABLE, sizeof(struct object), WITH_MOVEMENT);
    uint32_t light = swd_make(c, g->is.kit, A_SHOT_LIGHT, sizeof(struct object), WITH_MOVEMENT);
    swd_hang_first_on_piece(c, gun, g->muzzle, cable);
    swd_copy_blocks(c, &EDIT(struct object, g->hook)->at, VIEW(matrix, NO_TURN), 4);
    swd_take_off(c, g->hook);
    swd_hang_last(c, cable, g->hook);
    struct object *l = EDIT(struct object, light);
    l->flags |= FACES_US | FACES_US_AS_IT_IS;
    swd_copy_blocks(c, &l->at, &VIEW(struct object, cable)->at, 4);
    l->method = A_LIGHT;
    swd_hang_last(c, gun, light);
    swd_play(c, sounds_of(g), SOUND_FIRED, 0, swd_place_in_world(c, gun));
    g->length = 0.0f;
    g->is.what = FLIES;
    g->is.flags &= ~(uint32_t)HAS_CAUGHT;
    g->target = VIEW(struct vehicle, vehicle)->target;
    if (g->target) {                                /* In the middle of its back side. */
        const struct object *t = VIEW(struct object, g->target);
        if (t->bounds) {
            const struct box *box = &VIEW(struct bounds, t->bounds)->is.box;
            g->where = (vector){(box->low.x + box->high.x) * 0.5f, (box->low.y + box->high.y) * 0.5f, box->high.z};
        } else {
            g->where = *PLACE_IN(&t->at);
        }
    }
    g->is.flags &= ~(uint32_t)MOVES;
    return 0;
}

static uint32_t begin_gun(kr_ctx *c, uint32_t gun, uint32_t vehicle) {
    gun = swd_resize(c, gun, sizeof(struct cable_gun));
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    g->is.others[0] = vehicle;
    g->muzzle = swd_mark_on(c, gun, A_MUZZLE);
    g->hook = swd_make(c, g->is.kit, A_HOOK, sizeof(struct object), 0);
    swd_hang_first_on_piece(c, gun, g->muzzle, g->hook);
    return gun;
}

/* 0x8C0B1A00: `argument` is the vehicle, when it begins and when it fires. When it begins it returns where it is now. */
static int32_t cable_gun(kr_ctx *c, uint32_t gun, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b1a00u);
    FRAME(180);
    struct cable_gun *g = EDIT(struct cable_gun, gun);
    switch (message) {
    case BEGIN:
        return (int32_t)begin_gun(c, gun, argument);
    case TICK:
        tick(c, gun);
        return 0;
    case TIME_IS_UP:
        if (g->is.what == HOLDS) tear(c, gun);
        else if (g->is.what == TEARS) g->is.what = REELS_IN;
        return 0;
    case REACHED:
        g->is.flags |= MOVES;
        return -2;
    case FIRE:
        return fire(c, gun, argument);
    }
    return 0;
}
PORT(8c0b1a00) { c->r[0] = (uint32_t)cable_gun(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------- */

/* 0x8C0B26C0: how it drives */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b26c0u);
    FRAME(232);
    static const struct way_to_glide how = {.hover = 1.5625f, .from_middle = 1, .steep = -0.699999988079071f, .halfway = 1,
                                            .slows = 0.0625f, .lifts = 0.015625f, .nose = 1.0f / 512.0f, .softly = 1,
                                            .leans = 0.0078125f, .cycles = 269};
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct behind *b = VIEW(struct behind, BEHIND(vehicle));
    float *left = &EDIT(struct object, b->brakes[0])->angles.z, *right = &EDIT(struct object, b->brakes[1])->angles.z;
    if (0.0f > v->steer) {
        *left += (v->steer * 65536.0f - *left) * 0.125f;
        *right -= 0.125f * *right;
    } else {
        *left -= *left * 0.125f;
        *right -= (v->steer * 65536.0f + *right) * 0.125f;
    }
    swd_turn_in_place(c, b->brakes[0]);
    swd_turn_in_place(c, b->brakes[1]);
    float throttle = (float)v->throttle, *flap = &EDIT(struct object, b->flap)->angles.x;
    float by = ((0.0f > throttle ? throttle : 0.0f) * 128.0f + *flap) * 0.125f;
    if (by != 0.0f) {
        *flap -= by;
        swd_turn_in_place(c, b->flap);
    }
    swd_glide(c, vehicle, &how);
}
PORT(8c0b26c0) { drive(c, c->r[4]); }

static uint32_t make(kr_ctx *c, uint32_t kit) {
    uint32_t vehicle = swd_make(c, kit, 0, WITHOUT_FEET + sizeof(struct behind), WITH_MOVEMENT);
    swd_set_make(c, vehicle, MAKE_OF(SNOWSPEEDER));
    struct behind *b = EDIT(struct behind, BEHIND(vehicle));
    b->brakes[0] = swd_part(c, vehicle, 0);
    b->brakes[1] = swd_part(c, vehicle, 1);
    b->flap = swd_part(c, vehicle, 2);
    uint32_t gun = swd_part(c, vehicle, 3);
    EDIT(struct object, gun)->method = IS_CABLE_GUN;
    b->gun = (uint32_t)swd_send(c, gun, BEGIN, vehicle);
    return vehicle;
}

/* 0x8C0B2E00 */
static int32_t snowspeeder(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b2e00u);
    FRAME(32);
    switch (message) {
    case MAKE:
        return (int32_t)make(c, vehicle);
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        swd_start_engine(c, vehicle);
        return 0;
    case TICK: {
        const struct vehicle *v = VIEW(struct vehicle, vehicle);
        uint32_t wishes = swd_live(c, vehicle, argument), gun = VIEW(struct behind, BEHIND(vehicle))->gun;
        drive(c, vehicle);
        if (v->special_charge > 176 && !(VIEW(struct object, gun)->flags & IS_TOLD)) swd_is_told_now(c, gun);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(29);
        return 0;
    }
    case SPECIAL:
        return swd_send(c, VIEW(struct behind, BEHIND(vehicle))->gun, FIRE, vehicle);
    case WOULD_HIT: {                               /* what is behind it */
        vector to = swd_target_from(c, argument);
        to.z = -to.z;
        return swd_is_ahead(&to, 5.0f, 3);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b2e00) { c->r[0] = (uint32_t)snowspeeder(c, c->r[4], c->r[5], c->r[6]); }
