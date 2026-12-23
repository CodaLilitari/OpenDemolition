/* OpenDemolition's port: the AT-ST. Its special is the gun in its head: six shells, one after the other, that bounce from
 * the ground, lie there in the end and burst.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#define IS_SHELL 0x8C0AFD60u                        /* methods */
#define IS_HEAD  0x8C0B0060u
#define NO_TURN  0x8C0E8BECu                        /* matrix */
enum { A_SHELL = 1 };                               /* piece and sounds of its kit */
enum { SOUND_FIRED = 2, SOUND_BOUNCES = 3 };
enum { SOUND_BURST = 60 };                          /* and of all */
enum { SHELL_HITS = 93, GUN_FLASH = 94, BURST = 109, IS_GONE = 123 };           /* effects */
enum { FALLS = 6 };                                 /* one more movement */
#define BURST_LIGHT 0x800C080u
#define FAST 0.37253326177597046f                   /* cells a tick */

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }

/* ---- a shell --------------------------------------------------------------------------------------------------------------------------- */

static int32_t fly(kr_ctx *c, uint32_t shell) {
    struct shot *s = EDIT(struct shot, shell);
    float *at = &s->is.at.m[12];
    vector *flies = &s->flies;
    at[0] += flies->x;
    at[1] += flies->y;
    at[2] += flies->z;
    flies->y += 0.00244140625f;
    swd_turn_a_little(c, &s->is.at, 0.125f, 0.0f, 0.0f);
    if (!(++s->is.phase & 31)) swd_straighten(c, &s->is.at);
    float ground = swd_height_at(c, at[0], at[2]);
    if (!(at[1] > ground)) {
        SPEND(71);
        return 0;
    }
    swd_play(c, sounds_of(&s->is), SOUND_BOUNCES, A_LITTLE_OFF, place_address(shell));
    at[1] = ground;
    if (--s->left == -1) {                          /* It has bounced often enough. */
        swd_is_not_told(c, shell);
        s->is.kind = A_WEAPON;
        swd_set_timer(c, shell, (uint32_t)(swd_random(c) * 60 / 32768 + 90));
        return 0;
    }
    vector normal;
    swd_slope_at(c, &normal, at[0], at[2]);
    swd_unit_of(c, &normal, &normal);
    float into = normal.z * flies->z + (normal.x * flies->x + normal.y * flies->y);
    into += into;
    flies->x = (flies->x - normal.x * into) * 0.5f;
    flies->y = (flies->y - normal.y * into) * 0.5f;
    flies->z = (flies->z - normal.z * into) * 0.5f;
    return 0;
}

/* One that lies there bursts under whoever touches it. */
static int32_t hit(kr_ctx *c, uint32_t shell, uint32_t contact) {
    const struct object *s = VIEW(struct object, shell);
    if (s->kind == A_WEAPON) {
        swd_burst(c, place_address(shell), BURST, (uint16_t)s->strength);
        swd_delete_anywhere(c, shell);
        return -2;
    }
    uint32_t other = VIEW(struct contact, contact)->other;
    uint8_t kind = VIEW(struct object, other)->kind;
    if (kind == A_WEAPON) return 0;
    if (kind == A_VEHICLE) {
        vector *speed = &EDIT(struct vehicle, other)->speed;
        speed->x *= 0.5f;
        speed->z *= 0.5f;
        speed->y -= 0.04656665772199631f;
    }
    if (!swd_shot_hits(c, shell, VIEW(struct contact, contact), SHELL_HITS, SOUND_BURST)) return 0;
    swd_flash(c, place_address(shell), BURST_LIGHT);
    swd_delete_anywhere(c, shell);
    return -1;
}

/* 0x8C0AFD60 */
static int32_t shell(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0afd60u);
    FRAME(56);
    if (message == TICK) return fly(c, object);
    if (message == TOUCHES) return hit(c, object, argument);
    if (message != TIME_IS_UP) return 0;
    uint32_t at = place_address(object);
    swd_burst(c, at, BURST, (uint16_t)VIEW(struct object, object)->strength);
    swd_flash(c, at, BURST_LIGHT);
    swd_set_pitch(c, swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BURST, 0, at), 0.8409000039100647f);
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c0afd60) { c->r[0] = (uint32_t)shell(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the head -------------------------------------------------------------------------------------------------------------------------- */

/* An object: others[0] is the vehicle and others[1] the gun, whose others[0] is the piece where the shells come out. Its
 * `phase` counts how many it still fires. */
static void fire(kr_ctx *c, uint32_t head) {
    struct object *h = EDIT(struct object, head);
    uint32_t vehicle = h->others[0], gun = h->others[1];
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t shell = swd_make(c, v->is.kit, A_SHELL, sizeof(struct shot), WITH_MOVEMENT);
    uint32_t light = swd_make(c, *VIEW(uint32_t, KITS), GUN_FLASH, sizeof(struct object), WITH_MOVEMENT);
    uint32_t muzzle = VIEW(struct object, gun)->others[0];
    struct object *l = EDIT(struct object, light);
    l->method = A_LIGHT;
    l->flags = FACES_US | FACES_US_AS_IT_IS;
    swd_copy_blocks(c, &l->at, VIEW(matrix, NO_TURN), 4);
    *swd_at(light) = VIEW(struct piece, muzzle)->place;
    swd_hang_first(c, gun, light);
    swd_moves_now(c, light);
    struct shot *s = EDIT(struct shot, shell);
    swd_piece_in_world(c, &s->is.at, gun, muzzle);
    s->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | IS_TOLD | MOVES;
    s->is.number = v->is.number;
    s->is.kind = A_SHOT;
    s->is.strength = v->special_strength;
    s->is.full_strength = 50;
    s->is.method = IS_SHELL;
    s->owner = vehicle;
    swd_enter_lists(c, shell);
    const float *ahead = &s->is.at.m[8];
    s->flies = (vector){ahead[0] * FAST, ahead[1] * FAST, ahead[2] * FAST};
    s->left = 4;
    swd_play(c, sounds_of(&s->is), SOUND_FIRED, KEPT, place_address(shell));
    vector push = {-ahead[0] * 0.0078125f, -ahead[1] * 0.0078125f, -ahead[2] * 0.0078125f};
    swd_push_in_world(c, vehicle, &push, PLACE_IN(&s->is.at));
    if (--h->phase) swd_set_timer(c, head, 10);
}

/* The head turns to a side and up, and only the gun turns down. While they go back, being turned the other way counts as
 * being there. */
static void turn(kr_ctx *c, uint32_t head) {
    struct object *h = EDIT(struct object, head), *gun = EDIT(struct object, h->others[1]);
    const struct vehicle *v = VIEW(struct vehicle, h->others[0]);
    int aims = v->special_charge > 176 || h->flags & HAS_TIMER;
    if (!aims || !v->target) {
        h->angles.y -= h->angles.y * 0.125f;
        h->angles.x -= h->angles.x * 0.125f;
        gun->angles.x -= gun->angles.x * 0.125f;
        if (!aims && 8.0f > h->angles.y && 8.0f > h->angles.x && 8.0f > gun->angles.x) {
            gun->angles.x = h->angles.x = h->angles.y = 0.0f;
            swd_is_not_told(c, head);
            h->flags &= ~(uint32_t)MOVES;
        }
        swd_put_in_place(c, head);
        swd_put_in_place(c, h->others[1]);
        return;
    }
    matrix from;
    vector to;
    swd_piece_in_world(c, &from, h->others[1], gun->others[0]);
    swd_place_back(c, &from, &VIEW(struct object, v->target)->place, &to);
    float far = swd_root(c, to.x * to.x + to.z * to.z);     /* A shell falls on its way. */
    int32_t up = -(int32_t)(int16_t)swd_angle(c, to.y * FAST / far - 0.0032767627853900194f * far, FAST);
    float upwards = within(0.125f * (float)(up < -0x2000 ? -0x2000 : up > 0x2000 ? 0x2000 : up), 1092.0f);
    int32_t aside = swd_angle(c, to.x, to.z) / 8;
    h->angles.y = within(h->angles.y + (float)(aside < -1092 ? -1092 : aside > 1092 ? 1092 : aside), 8192.0f);
    float x = h->angles.x + upwards;
    h->angles.x = -8192.0f > x ? -8192.0f : x > 0.0f ? 0.0f : x;
    h->what = 1;
    swd_put_in_place(c, head);
    if (0.0f > h->angles.x) {
        gun->angles.x -= 0.125f * gun->angles.x;
    } else {
        x = gun->angles.x + upwards;
        gun->angles.x = 0.0f > x ? 0.0f : x > 8192.0f ? 8192.0f : x;
    }
    swd_put_in_place(c, h->others[1]);
}

/* 0x8C0B0060 */
static void head(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c0b0060u);
    FRAME(112);
    if (message == TICK) {
        turn(c, object);
    } else if (message == SPECIAL) {
        EDIT(struct object, object)->phase = 6;
        fire(c, object);
    } else if (message == TIME_IS_UP) {
        fire(c, object);
    }
}
PORT(8c0b0060) {
    head(c, c->r[4], c->r[5]);
    c->r[0] = 0;
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0B04E0: how it goes. (A dead one does not come here, though the original has something for it to do.) */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b04e0u);
    FRAME(184);
    static const struct way_to_walk how = {.levels = 0.0625f, .starts = 0.010416666977107525f, .slows = 0.25f,
                                           .turning = 65.95671844482422f, .walking = 10.070281982421875f,
                                           .over_foot = 0.15625f, .engine = 1.0f / 32768.0f, .bounces = 1.25f};
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->is.at.m[12] += v->speed.x;
    v->is.at.m[13] += v->speed.y;
    v->is.at.m[14] += v->speed.z;
    swd_walk(c, vehicle, &how);
}
PORT(8c0b04e0) { drive(c, c->r[4]); }

/* 0x8C0B0C00: how it falls when it is dead */
static void fall(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b0c00u);
    FRAME(44);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float *at = &v->is.at.m[12];
    swd_lean(c, vehicle);
    at[0] += v->speed.x;
    at[1] += v->speed.y;
    at[2] += v->speed.z;
    v->speed.x -= v->speed.x * 0.03125f;
    v->speed.z -= v->speed.z * 0.03125f;
    float height = swd_height_under(c, vehicle, PLACE_IN(&v->is.at), NULL, NULL) - v->hover;
    if (at[1] > height) {
        at[1] = height;
        v->speed.y = 0.0f;
    } else {
        v->speed.y += *VIEW(float, GRAVITY);
    }
}
PORT(8c0b0c00) { fall(c, c->r[4]); }

static uint32_t make(kr_ctx *c, uint32_t kit) {
    uint32_t vehicle = swd_make(c, kit, 0, WITHOUT_FEET + sizeof(struct legs), WITH_SMOOTH_MOVEMENT);
    swd_set_make(c, vehicle, MAKE_OF(AT_ST));
    struct legs *l = LEGS(vehicle);
    l->feet[0] = swd_part(c, vehicle, 0);
    l->feet[1] = swd_part(c, vehicle, 1);
    l->part = swd_part(c, vehicle, 2);
    struct object *h = EDIT(struct object, l->part);
    h->method = IS_HEAD;
    h->others[0] = vehicle;
    h->others[1] = swd_part(c, l->part, 3);
    EDIT(struct object, h->others[1])->others[0] = swd_mark_on(c, h->others[1], A_MUZZLE);
    EDIT(struct object, vehicle)->flags &= ~(uint32_t)MOVES;
    return vehicle;
}

/* Its wreck is there for nine seconds. Returns whether it is gone. */
static int lie(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    fall(c, vehicle);
    if (v->is.number < 0 && MODE <= 10) {
        SPEND(21);
        return 0;
    }
    if (++v->burst != 541) {
        SPEND(30);
        return 0;
    }
    swd_effect(c, place_address(vehicle), IS_GONE);
    swd_take_away(c, vehicle);
    return 1;
}

static void burst(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    swd_moves_no_more(c, vehicle);
    uint32_t becomes = swd_becomes(c, vehicle), kit = v->is.kit, piece = becomes ? swd_piece_for(c, kit, becomes, 15) : 0;
    if (!piece) return;
    swd_burst_into(c, vehicle, kit, piece & 0xFFFFu);
    v->burst = 0;
    SPEND(76);
}

/* 0x8C0B0D40 */
static int32_t at_st(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b0d40u);
    FRAME(32);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct legs *l = LEGS(vehicle);
    switch (message) {
    case MAKE:
        return (int32_t)make(c, vehicle);
    case BEGIN:
        v->is.angles.z = v->is.angles.x = 0.0f;
        swd_begin_vehicle(c, vehicle);
        v->is.sound = 0;
        return 0;
    case TICK:
        if (l->what == FIRES) return lie(c, vehicle) ? -1 : 0;      /* It is dead: its special is nothing its legs do. */
        drive(c, vehicle);
        if (v->special_charge > 176 && !(VIEW(struct object, l->part)->flags & IS_TOLD)) {
            swd_is_told_now(c, l->part);
            EDIT(struct object, l->part)->flags |= MOVES;
        }
        swd_live(c, vehicle, argument);
        return 0;
    case SPECIAL:
        swd_send(c, l->part, SPECIAL, 0);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 5.0f, 2);
    }
    case REACHED:                                   /* A step has ended. */
        if (l->what == TURNS) {
            if (4.0f > l->step) {
                SPEND(22);
                return 0;
            }
            swd_change_steps(c, vehicle, WALKING, 8, WALKS);
            return -2;
        }
        if (l->what == WALKS) {
            if (!(0.5f > l->step)) return 0;
            swd_change_steps(c, vehicle, TURNING, 16, TURNS);
            SPEND(35);
            return -2;
        }
        if (l->what != FIRES) return 0;
        burst(c, vehicle);
        return -2;
    case DESTROYED:
        swd_go_over_to(c, vehicle, FALLS, 16);
        swd_moves_now(c, vehicle);
        l->what = FIRES;
        return 1;
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b0d40) { c->r[0] = (uint32_t)at_st(c, c->r[4], c->r[5], c->r[6]); }
