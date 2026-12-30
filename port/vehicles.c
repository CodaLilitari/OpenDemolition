/* OpenDemolition's port: what can happen to a vehicle.
 *
 * It has strength, a shield and energy. What hits it takes from the shield first. A part of some shots goes
 * through that. Without strength it is about to burst, in some modes only after a while in which the others can
 * give it a final blow. Its special and the weapon it has picked up are charged for as long as the button is
 * held, and each quarter of a charge costs energy.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"
#include "vehicles.h"

#include <math.h>

/* ---- its name, and what is written on the screen -------------------------------------------------------------------------- */

/* 0x8C080080: an address */
uint32_t swd_name_of(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080080u);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    int32_t player = ~v->is.number;
    if (v->is.number >= 0)
        return v->which == 1 ? swd_contestant(1)->driver : swd_contestant(v->which)->vehicle;
    uint32_t profile = swd_profile_of(player);
    return *VIEW(uint8_t, profile) ? profile : *VIEW(uint32_t, 0x8C0E9134u + 4u * (uint32_t)player);
}
PORT(8c080080) { c->r[0] = swd_name_of(c, c->r[4]); }

/* ---- the shield, seen --------------------------------------------------------------------------------------------------------- */

/* 0x8C080B00: the method of what shows where the shield was hit. It goes when it has played. */
#define SHIELD_METHOD 0x8C080B00u
PORT(8c080b00) {
    ENTER(0x8c080b00u);
    FRAME(8);
    uint32_t object = c->r[4];
    if (c->r[5] != REACHED) {
        c->r[0] = 0;
        return;
    }
    EDIT(struct vehicle, swd_parent(c, object))->state &= (int16_t)~SHIELD_SHOWS;
    swd_stop_sound(c, VIEW(struct object, object)->sound);
    swd_take_off(c, object);
    swd_delete(c, object);
    c->r[0] = (uint32_t)-1;
}

static uint32_t child_with_method(kr_ctx *c, uint32_t object, uint32_t method) {
    uint32_t child = VIEW(struct object, object)->child;
    while (child && VIEW(struct object, child)->method != method) {
        child = VIEW(struct object, child)->sibling;
        if (child) SPEND(6);
    }
    return child;
}

/* 0x8C080B60: around the whole vehicle, brightest at `place` */
static void show_shield(kr_ctx *c, uint32_t vehicle, const vector *place, uint32_t piece) {
    ENTER(0x8c080b60u);
    FRAME(72);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (!v->is.bounds) return;
    uint32_t shown;
    if (v->state & SHIELD_SHOWS) {
        shown = child_with_method(c, vehicle, SHIELD_METHOD);
        if (!shown) return;
        swd_begin_again(c, shown);
    } else {
        shown = swd_make(c, *VIEW(uint32_t, KITS), piece & 0xFFFFu, sizeof(struct object), WITH_MOVEMENT);
        EDIT(struct object, shown)->method = SHIELD_METHOD;
        v->state |= SHIELD_SHOWS;
        swd_hang_first(c, vehicle, shown);
        swd_moves_now(c, shown);
        EDIT(struct object, shown)->sound = (uint8_t)swd_keep_sound(c);
    }
    const vector *low = VIEW(vector, v->is.bounds + 4u), *high = VIEW(vector, v->is.bounds + 16u);
    vector half = {(high->x - low->x) * 0.5f, (high->y - low->y) * 0.5f, (high->z - low->z) * 0.5f};
    vector to = {(place->x - (low->x + high->x) * 0.5f) / half.x, (place->y - (low->y + high->y) * 0.5f) / half.y,
                 (place->z - (low->z + high->z) * 0.5f) / half.z};
    matrix *at = &EDIT(struct object, shown)->at;
    swd_unit_of(c, &to, &to);
    swd_face(c, at, &to);
    swd_stretch_world(c, at, &half);
    at->m[12] = (low->x + high->x) * 0.5f;
    at->m[13] = (low->y + high->y) * 0.5f;
    at->m[14] = (low->z + high->z) * 0.5f;
}
PORT(8c080b60) { show_shield(c, c->r[4], VIEW(vector, c->r[5]), c->r[6]); }

/* 0x8C080AC0: as something looks that is cloaked, or not any more */
static void cloak(kr_ctx *c, uint32_t object, int on) {
    ENTER(0x8c080ac0u);
    FRAME(4);
    swd_change_models(c, object, on ? 128 : 0, on ? 0 : 128, 0);
}
PORT(8c080ac0) { cloak(c, c->r[4], c->r[5] != 0); }

/* ---- what it has picked up ------------------------------------------------------------------------------------------------------- */

/* 0x8C0817E0 and 0x8C0819C0: throws its weapon away */
static void throw_away(kr_ctx *c, uint32_t vehicle, uint32_t weapon) {
    ENTER(0x8c0817e0u);
    FRAME(16);
    struct vehicle *w = EDIT(struct vehicle, swd_fly_off(c, weapon));
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    w->is.number = v->is.number;
    w->spin.x += v->speed.x;                        /* what comes behind an object is something else here: where it flies */
    w->spin.y += v->speed.y;
    w->spin.z += v->speed.z;
    if (v->power == CLOAKED) cloak(c, weapon, 0);
}
void swd_drop_weapon(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0819c0u);
    FRAME(8);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (!v->weapon) return;
    throw_away(c, vehicle, v->weapon);
    v->weapon = 0;
}
PORT(8c0817e0) { throw_away(c, c->r[4], c->r[5]); }
PORT(8c0819c0) { swd_drop_weapon(c, c->r[4]); }

/* 0x8C081860: and its helper, in a box that flies off */
void swd_drop_helper(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c081860u);
    FRAME(16);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t helper = v->helper;
    if (!helper) return;
    uint32_t box = swd_make_with_method(c, 0x8C08ABE0u, *VIEW(uint32_t, KITS), 18, WITH_MOVEMENT);
    struct vehicle *b = EDIT(struct vehicle, box);
    b->is.place = *VIEW(vector, swd_place_in_world(c, helper));
    swd_send(c, helper, DROPPED, vehicle);
    cloak(c, helper, 0);
    swd_hang_last(c, box, helper);
    memcpy(&EDIT(struct object, helper)->at.m[12], &VIEW(struct object, b->is.child)->at.m[12], sizeof(vector));
    b->is.number = 128;
    b->is.flags |= GONE;
    b->spin = (vector){v->speed.x, v->speed.y - 0.09313331544399261f, v->speed.z};
    if (0.03492499515414238f > fabsf(v->speed.x) && 0.03492499515414238f > fabsf(v->speed.z)) {
        b->spin.x = 0.0f > v->speed.x ? -0.09313331544399261f + v->speed.x : v->speed.x + 0.09313331544399261f;
        b->spin.y = -0.09313331544399261f;
        b->spin.z = 0.0f > b->spin.z ? b->spin.z + -0.09313331544399261f : 0.09313331544399261f + b->spin.z;
    }
    *EDIT(uint8_t, box + 0xB5u) = 2;
    swd_enter(c, box);
    v->helper = 0;
}
PORT(8c081860) { swd_drop_helper(c, c->r[4]); }

/* 0x8C081A00: takes something, if the match allows it */
void swd_pick_up(kr_ctx *c, uint32_t vehicle, uint32_t thing) {
    ENTER(0x8c081a00u);
    FRAME(12);
    if ((int32_t)swd_ask(c, *VIEW(uint32_t, ANNOUNCE), thing, TAKEN, 0) < 0) return;
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    EDIT(struct object, thing)->number = 0;
    if ((int8_t)VIEW(struct object, thing)->what > 5) {
        swd_drop_helper(c, vehicle);
        v->helper = thing;
    } else {
        swd_drop_weapon(c, vehicle);
        v->weapon = thing;
        v->energy = (int16_t)(512 > v->energy + 50 ? v->energy + 50 : 512);
    }
    swd_send(c, thing, TAKEN, vehicle);
    if (v->power == CLOAKED) cloak(c, thing, 1);
}
PORT(8c081a00) { swd_pick_up(c, c->r[4], c->r[5]); }

/* 0x8C081AC0 and 0x8C081B20: ends the power it has for a while, and begins another */
void swd_end_power(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c081ac0u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->power == CLOAKED) {
        cloak(c, vehicle, 0);
        v->is.flags |= CAN_BE_SEEN;
        if (v->helper && VIEW(struct object, v->helper)->what == 7) cloak(c, v->helper, 0);
    }
    v->power = 0;
}
PORT(8c081ac0) { swd_end_power(c, c->r[4]); }
void swd_give_power(kr_ctx *c, uint32_t vehicle, uint32_t power) {
    ENTER(0x8c081b20u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    swd_end_power(c, vehicle);
    v->power_left = 1800;
    v->power = (uint8_t)power;
    if (v->power == CLOAKED) {
        cloak(c, vehicle, 1);
        swd_hide_from_all(c, vehicle);
    }
    if (v->is.number < 0) swd_note(c, vehicle, power + 25u, 0);
}
PORT(8c081b20) { swd_give_power(c, c->r[4], c->r[5]); }

/* ---- strength ---------------------------------------------------------------------------------------------------------------------- */

/* 0x8C080E40: what looks different from half of its strength on, and what comes off then: an object, those beside it, and what
 * hangs on them */
static void show_damage(kr_ctx *c, uint32_t object, uint32_t kit) {
    ENTER(0x8c080e40u);
    FRAME(100);
    uint32_t from = IN_FRAME(0);
    while (object) {
        struct object *o = EDIT(struct object, object);
        if (o->kit == kit) {
            uint32_t other = swd_becomes(c, object), parts = 0;
            if (other) {
                const struct piece *p = piece_of(kit, other);
                swd_free_model(c, o->model);
                if (o->far_model && o->far_model != o->model) swd_free_model(c, o->far_model);
                o->model = (p->shape & SHAPE) == SHAPE ? 0 : swd_make_model(c, kit, p->shape & SHAPE);
                swd_add_far_model(c, object);
                uint32_t pieces = p->child;
                swd_piece_in_world(c, EDIT(matrix, from), object, VIEW(struct kit, kit)->pieces + 28u + 36u * other);
                parts = swd_scatter(c, kit, pieces, from, o->number);
            }
            if (o->child) show_damage(c, o->child, kit);
            if (parts) {
                swd_hang_last(c, object, parts);
                while (parts) {
                    swd_moves_now(c, parts);
                    parts = VIEW(struct object, parts)->sibling;
                    if (parts) SPEND(6);
                }
            }
        }
        object = o->sibling;
        if (object) SPEND(94);
    }
}
PORT(8c080e40) { show_damage(c, c->r[4], c->r[5]); }

/* 0x8C080160: nobody can aim at it any more */
void swd_hide_from_all(kr_ctx *c, uint32_t object) {
    ENTER(0x8c080160u);
    FRAME(28);
    EDIT(struct object, object)->flags &= ~CAN_BE_SEEN;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(15);
        uint32_t player = *VIEW(uint32_t, PLAYERS + 4u * i);
        if (!player || VIEW(struct vehicle, player)->target != object) continue;
        EDIT(struct vehicle, player)->target = 0;
        swd_aim(c, *VIEW(uint32_t, PLAYERS + 4u * i), 0);
    }
}
PORT(8c080160) { swd_hide_from_all(c, c->r[4]); }

/* 0x8C0802E0: takes a wreck away, unless it is the last player's */
void swd_take_away(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0802e0u);
    FRAME(16);
    int32_t number = VIEW(struct object, vehicle)->number;
    if (number < 0) {
        uint32_t others = 0;
        while (others < 4 && (!*VIEW(uint32_t, PLAYERS + 4u * others) || others == (uint32_t)~number)) {
            others++;
            if (others < 4) SPEND(12);
        }
        if (others == 4) return;
        uint32_t at = PLAYERS + 4u * (uint32_t)~number;
        swd_delete(c, VIEW(struct vehicle, *VIEW(uint32_t, at))->camera);
        *EDIT(uint32_t, at) = 0;
    }
    swd_delete_anywhere(c, vehicle);
}
PORT(8c0802e0) { swd_take_away(c, c->r[4]); }

/* 0x8C080360: the method of a vehicle that has burst */
#define WRECK_METHOD 0x8C080360u
PORT(8c080360) {
    ENTER(0x8c080360u);
    FRAME(16);
    uint32_t vehicle = c->r[4], message = c->r[5], argument = c->r[6];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int32_t answer = 0;
    if (message == TICK) {
        swd_fall(c, vehicle);
        float drag = swd_length(c, &v->speed) * v->drag;
        v->speed.x -= v->speed.x * drag;
        v->speed.y -= v->speed.y * drag;
        v->speed.z -= drag * v->speed.z;
        if ((v->is.number >= 0 || MODE > 10) && ++v->burst == 541) {    /* nine seconds */
            swd_effect(c, vehicle + 0x50u, 123);
            swd_take_away(c, vehicle);
            answer = -1;
        }
    } else if (message == TIME_IS_UP) {
        uint32_t bounds = v->is.bounds, other = swd_becomes(c, vehicle);
        if (other) other = swd_piece_for(c, v->is.kit, other, 15);
        if (other) swd_become(c, vehicle, v->is.kit, other, 0);                 /* It looks like it now. */
        v->is.flags &= ~(UNHURT | GONE);
        v->is.bounds = bounds;
        uint32_t fire = swd_smoke(c, *VIEW(uint32_t, KITS), 73, 0x8C0DE844u);
        EDIT(struct object, fire)->flags |= 0x2000000;
        swd_hang_first(c, vehicle, fire);
        swd_is_told_now(c, fire);
        swd_moves_now(c, fire);
        swd_set_timer(c, fire, 480);
    } else if (message == TOUCHES) {
        swd_bounce_off(c, vehicle, swd_find_touch(c, vehicle, argument));
    }
    c->r[0] = (uint32_t)answer;
}

/* 0x8C080540: bursts */
static void burst(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080540u);
    FRAME(92);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (swd_send(c, vehicle, DESTROYED, 0) == 0) {
        uint32_t kit = v->is.kit, other = swd_becomes(c, vehicle);
        if (other) other = swd_piece_for(c, kit, other, 15);
        if (other) {
            const struct piece *p = piece_of(kit, other);
            uint32_t pieces = p->child, from = IN_FRAME(0);
            swd_piece_in_world(c, EDIT(matrix, from), vehicle, VIEW(struct kit, kit)->pieces + 28u + 36u * other);
            swd_scatter(c, kit, pieces, from, v->is.number);
            swd_set_timer(c, vehicle, (uint16_t)p->number == 0xAAAA ? 0 : (uint16_t)p->number);
        } else {
            swd_set_timer(c, vehicle, 0);
        }
        v->is.method = WRECK_METHOD;
        v->is.flags |= UNHURT;
    }
    v->is.flags |= HAS_BURST;
    v->state &= (int16_t)~WILL_BURST;
    v->is.strength = 0;
    v->throttle = 0;
    v->burst = 0;
    swd_end_power(c, vehicle);
    swd_drop_weapon(c, vehicle);
    swd_drop_helper(c, vehicle);
    swd_stop_sound(c, v->is.sound);
    v->is.sound = 0;
    swd_forget_way(c, vehicle + offsetof(struct vehicle, way));
    v->target = 0;
    swd_hide_from_all(c, vehicle);
    if (v->is.number > 0 || MODE > 10 || MODE == 6) ++*EDIT(int32_t, DESTROYED_COUNT);
    if (v->is.number > 0) {
        v->is.number = 0;
    } else {
        EDIT(struct object, v->camera)->flags |= 0x2000000;
        if (MODE <= 10) *EDIT(uint32_t, NEARLY_OVER) = 1;
    }
}
PORT(8c080540) { burst(c, c->r[4]); }

/* 0x8C080720 and 0x8C080780: at once, or in ten seconds */
static void say_name(kr_ctx *c, uint32_t vehicle, uint32_t format) {
    uint32_t text = IN_FRAME(0);
    swd_print(c, text, format, 1, (uint32_t[]){swd_name_of(c, vehicle)});
    ON_STACK(8) swd_say(c, text);
}
static void destroy(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080720u);
    FRAME(72);
    say_name(c, vehicle, 0x8C0DE850u);
    burst(c, vehicle);
}
static void nearly_destroy(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080780u);
    FRAME(72);
    say_name(c, vehicle, 0x8C0DE860u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->state |= WILL_BURST;
    v->is.strength = 0;
    v->time_out = 600;
    v->hits = 0;
    swd_end_power(c, vehicle);
    swd_drop_weapon(c, vehicle);
    swd_drop_helper(c, vehicle);
}
PORT(8c080720) { destroy(c, c->r[4]); }
PORT(8c080780) { nearly_destroy(c, c->r[4]); }

/* 0x8C080820: such a vehicle rolls back and throws sparks. If nobody charges a shot at it, it does not take the whole time.
 * Returns 1 if it has burst now. */
static uint32_t wait_for_end(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080820u);
    FRAME(168);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->steer = 0.0f;
    v->throttle = -120;
    if (!(v->time_out & 7) && !(v->state & NOTICED)) {
        for (uint32_t i = 0; i < 4; i++) {
            if (i) SPEND(21);
            uint32_t player = *VIEW(uint32_t, PLAYERS + 4u * i);
            if (!player || player == vehicle) continue;
            const struct vehicle *p = VIEW(struct vehicle, player);
            if (p->special_charge > 192 || p->shot_charge > 192) v->state |= NOTICED;
        }
    }
    int alone = 0;
    if (v->time_out == 300 && !(v->state & NOTICED)) {
        alone = 1;
        for (uint32_t i = 0; i < 4 && alone; i++) {
            if (i) SPEND(16);
            uint32_t player = *VIEW(uint32_t, PLAYERS + 4u * i);
            if (!player || player == vehicle) continue;
            const struct vehicle *p = VIEW(struct vehicle, player);
            if (p->special_charge && p->shot_charge) alone = 0;
        }
    }
    if (alone || --v->time_out == -1) {
        destroy(c, vehicle);
        return 1;
    }
    if (swd_random(c) & 7) return 0;

    const float *bounds = kr_port_view(v->is.bounds + 4u, 24u);
    float side[6], *low = side, *high = side + 3, at[3];
    for (int i = 0; i < 6; i++) side[i] = bounds[i] * 0.75f;
    for (int i = 0; i < 3; i++) at[i] = (float)swd_random(c) * (high[i] - low[i]) * (1.0f / 32768.0f) + low[i];
    int32_t which = swd_random(c) * 6 >> 15;
    at[which % 3] = side[which];
    vector place = {at[0], at[1], at[2]}, ahead;
    swd_direction(c, &place, &ahead);
    uint32_t from = IN_FRAME(52);
    matrix *m = EDIT(matrix, from);
    swd_face(c, m, &ahead);
    memcpy(&m->m[12], &place, sizeof place);
    swd_combine(c, &v->is.at, m, m);
    int32_t many = (swd_random(c) * 6 >> 15) + 6;
    ON_STACK(4) swd_sparks(c, from, 0x8C0DE884u, 76, many, 1);
    return 0;
}
PORT(8c080820) { c->r[0] = wait_for_end(c, c->r[4]); }

/* 0x8C080D20, 0x8C080D80 and 0x8C080DC0: its engine stalls, runs again, and a player who tries to start it */
void swd_stall(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080d20u);
    FRAME(4);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->state & STALLED) return;
    v->state |= STALLED;
    v->time_out = 240;
    v->throttle = -120;
    swd_play(c, *VIEW(uint32_t, SOUNDS), 36, 0, place_address(vehicle));
}
PORT(8c080d20) { swd_stall(c, c->r[4]); }
static void runs_again(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080d80u);
    FRAME(4);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (!(v->state & STALLED)) return;
    v->state &= (int16_t)~STALLED;
    swd_play(c, *VIEW(uint32_t, SOUNDS), 35, 0, vehicle + 0x50u);
}
PORT(8c080d80) { runs_again(c, c->r[4]); }
static void try_to_start(kr_ctx *c, uint32_t vehicle, uint32_t wishes) {
    ENTER(0x8c080dc0u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->steer = 0.0f;
    if (!(wishes & 2u)) v->throttle = -120;
    else if (!(swd_random(c) & 15)) v->time_out = 1;
    if (--v->time_out == 0) runs_again(c, vehicle);
}
PORT(8c080dc0) { try_to_start(c, c->r[4], c->r[5]); }

/* 0x8C080F60: takes so much from its strength, a number below 0, and if it is `final` it may end that way. Returns 1 then. */
static uint32_t weaken(kr_ctx *c, uint32_t vehicle, int32_t by, uint32_t final) {
    ENTER(0x8c080f60u);
    FRAME(20);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int32_t before = (uint16_t)v->is.strength;
    if (by >= 0 || !before || v->state & NEVER_HURT) return 0;
    int32_t now = before + by, full = (uint16_t)v->is.full_strength;
    if (now <= 0) {
        if (final) {
            if (v->is.number >= 0 || MODE == 6 || MODE == 9 || MODE == 11) nearly_destroy(c, vehicle);
            else destroy(c, vehicle);
            return 1;
        }
        now = 1;
    }
    v->is.strength = (int16_t)now;
    if (now < full >> 2 && v->is.number < 0) swd_note(c, vehicle, NOTE_WEAK, 0);
    if (now >= full >> 1 || before < full >> 1) return 0;
    show_damage(c, vehicle, v->is.kit);
    if (v->power == CLOAKED) cloak(c, vehicle, 1);
    return 0;
}
PORT(8c080f60) { c->r[0] = weaken(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C081080: from its shield. Returns what is left of it for its strength. */
static int32_t take_from_shield(kr_ctx *c, uint32_t vehicle, int32_t by, const vector *place) {
    ENTER(0x8c081080u);
    FRAME(20);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->power == CLOAKED || v->state & NEVER_HURT) return by;
    int32_t now = v->shield + by;
    if (now < 0) {
        if (v->shield < 0) return by;
        swd_play(c, *VIEW(uint32_t, SOUNDS), 56, 0, vehicle + 0x50u);
        swd_note(c, vehicle, NOTE_SHIELD_GONE, 0);
        v->shield = -32;
        return now;
    }
    if (now <= 127 && v->is.number < 0) swd_note(c, vehicle, NOTE_SHIELD_LOW, 0);
    v->shield = (int16_t)now;
    show_shield(c, vehicle, place, 54);
    return 0;
}
PORT(8c081080) { c->r[0] = (uint32_t)take_from_shield(c, c->r[4], (int32_t)c->r[5], VIEW(vector, c->r[6])); }

/* 0x8C081160: from both; 0x8C0811A0: without a place; 0x8C0811C0: with one in the world */
void swd_hit(kr_ctx *c, uint32_t vehicle, int32_t by, const vector *place, uint32_t final) {
    ENTER(0x8c081160u);
    FRAME(16);
    int32_t left = take_from_shield(c, vehicle, by, place);
    if (left) weaken(c, vehicle, left, final);
}
PORT(8c081160) { swd_hit(c, c->r[4], (int32_t)c->r[5], VIEW(vector, c->r[6]), c->r[7]); }
void swd_hit_somewhere(kr_ctx *c, uint32_t vehicle, int32_t by, uint32_t final) {
    ENTER(0x8c0811a0u);
    FRAME(4);
    swd_hit(c, vehicle, by, VIEW(vector, NOWHERE), final);
}
PORT(8c0811a0) { swd_hit_somewhere(c, c->r[4], (int32_t)c->r[5], c->r[6]); }
void swd_hit_at(kr_ctx *c, uint32_t vehicle, int32_t by, const vector *place, uint32_t final) {
    ENTER(0x8c0811c0u);
    FRAME(32);
    vector there;
    swd_place_back(c, &VIEW(struct object, vehicle)->at, place, &there);
    swd_hit(c, vehicle, by, &there, final);
}
PORT(8c0811c0) { swd_hit_at(c, c->r[4], (int32_t)c->r[5], VIEW(vector, c->r[6]), c->r[7]); }

/* 0x8C081220: gives it energy or shield. In a match for money it has to pay for that. Returns how much it has then. */
int32_t swd_fill_up(kr_ctx *c, uint32_t vehicle, uint32_t energy, int32_t by) {
    ENTER(0x8c081220u);
    FRAME(32);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->state & WILL_BURST) return 0;
    if (v->is.number < 0) {
        if (FOR_MONEY) {
            uint32_t purse = MODE == 8 ? 0 : 4u * (uint32_t)~v->is.number;
            int32_t money = *VIEW(int32_t, MONEY + purse);
            if (by > money || (!by && !money)) {
                swd_note(c, vehicle, NOTE_NO_MONEY, 0);
                return 0;
            }
            int32_t change = *EDIT(int32_t, CHANGE + purse) -= by;
            if (change < 0) {                       /* The money itself only goes down by fives. */
                int32_t rest = change % 5 + 5;
                *EDIT(int32_t, MONEY + purse) += change - rest;
                *EDIT(int32_t, CHANGE + purse) = rest;
            }
        }
        swd_note(c, vehicle, energy ? NOTE_ENERGY : NOTE_SHIELD, 0);
    }
    int16_t *what = energy ? &v->energy : &v->shield;
    if (by + *what <= 511) return *what = (int16_t)(by + *what);
    if (v->is.number < 0) swd_note(c, vehicle, energy ? NOTE_ENERGY_FULL : NOTE_SHIELD_FULL, 0);
    *what = 512;
    return 0;
}
PORT(8c081220) { c->r[0] = (uint32_t)swd_fill_up(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* ---- who has hit whom ---------------------------------------------------------------------------------------------------------------- */

/* What only the one who drives it needs to hear */
static void beep(kr_ctx *c, uint32_t vehicle, uint32_t which) {
    uint32_t number = swd_play(c, *VIEW(uint32_t, SOUNDS), which, 0, 0);
    if (VIEW(struct object, vehicle)->number < 0) swd_only_for(number, (uint32_t)~(int32_t)VIEW(struct object, vehicle)->number);
}

static void earn(int32_t player, int32_t much) { *EDIT(int32_t, EARNED + (MODE == 8 ? 0 : 4u * (uint32_t)player)) += much; }

/* 0x8C081360: how much a hit counts. A special after others in a row counts more, and whoever hits one that will burst with
 * both kinds of weapons ends it. */
enum { BY_SPECIAL = 1, BY_WEAPON = 2 };             /* how */
static int32_t count_hit(kr_ctx *c, uint32_t vehicle, uint32_t from, int32_t by, uint32_t how) {
    ENTER(0x8c081360u);
    FRAME(112);
    struct vehicle *v = EDIT(struct vehicle, vehicle), *f = EDIT(struct vehicle, from);
    int32_t player = ~f->is.number;
    if (by <= 0) return 0;
    if (!v->is.strength) {
        if (!how) {
            SPEND(11);
            return 0;
        }
        if (!(v->state & WILL_BURST)) {
            SPEND(17);
            return 0;
        }
        v->hits |= how & BY_WEAPON ? 1 : 2;
        if (v->hits != 3) {
            SPEND(34);
            return 0;
        }
        burst(c, vehicle);
        swd_say(c, 0x8C0DE890u);                    /* a final blow */
        f->final_blows++;
        swd_flash(c, vehicle + 0x50u, 0x40000FFu);
        v->speed.y -= 0.11641664803028107f;
        v->spin.y = 0.5f;
        if (f->is.number >= 0) {
            SPEND(67);
            return 0;
        }
        if (!FOR_MONEY) {
            SPEND(72);
            return 0;
        }
        int32_t much = (VIEW(struct profile, swd_profile_of(player))->difficulty + 1) * 100;
        earn(player, much);
        swd_float_number(c, much, vehicle + 0x50u, 0x8C0DE8A0u);
        SPEND(117);
        return 0;
    }
    if (v->hits) v->hits--;
    if (f->is.number >= 0 || from == vehicle) return by;
    f->hits_count = 600;
    if (!how) {
        if (f->hits <= 7) f->hits++;
    } else if (f->hits) {
        int32_t more = f->hits * (VIEW(struct profile, swd_profile_of(player))->difficulty + 1) * 10;
        if (FOR_MONEY) {
            earn(player, more);
            const float *to = &VIEW(struct object, f->camera)->at.m[12], *at = &v->is.at.m[12];
            uint32_t flies = IN_FRAME(64);
            *EDIT(vector, flies) = (vector){(to[0] - at[0]) * 0.03125f, (to[1] - at[1]) * 0.03125f, (to[2] - at[2]) * 0.03125f};
            swd_float_number(c, more, vehicle + 0x50u, flies);
            beep(c, from, 24);
        }
        uint32_t text = IN_FRAME(0);
        swd_print(c, text, 0x8C0DE8ACu, 2, (uint32_t[]){swd_name_of(c, from), f->hits});
        ON_STACK(12) swd_say(c, text);
        f->hits = 0;
        f->force_hits++;
        by += more;
    }
    return by * (VIEW(struct profile, swd_profile_of(player))->damage + 1);
}
PORT(8c081360) { c->r[0] = (uint32_t)count_hit(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }

/* 0x8C081660: takes `by` from it. So many of a hundred of that go through the shield. Returns what that took from its
 * strength. */
int32_t swd_take(kr_ctx *c, uint32_t vehicle, int32_t by, int32_t through, const vector *place) {
    ENTER(0x8c081660u);
    FRAME(20);
    int32_t strength = (uint16_t)VIEW(struct vehicle, vehicle)->is.strength;
    int32_t straight = by * through / 100, rest = by - straight;
    if (straight >= strength) {
        rest += straight - strength + 1;
        straight = strength - 1;
    }
    straight -= take_from_shield(c, vehicle, -rest, place);
    if (straight) weaken(c, vehicle, -straight, 1);
    return straight;
}
PORT(8c081660) { c->r[0] = (uint32_t)swd_take(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], VIEW(vector, c->r[7])); }

/* 0x8C0816E0: someone hits it. In a match for money that is worth something. */
void swd_hit_by(kr_ctx *c, uint32_t vehicle, uint32_t from, int32_t by, int32_t through, uint32_t how, const vector *place) {
    ENTER(0x8c0816e0u);
    FRAME(28);
    if (from) by = count_hit(c, vehicle, from, by, how);
    int32_t took = swd_take(c, vehicle, by, through, place);
    if (!took || !from || from == vehicle || !FOR_MONEY || VIEW(struct object, from)->number >= 0) return;
    uint32_t purse = CHANGE + (MODE == 8 ? 0 : 4u * (uint32_t)~VIEW(struct object, from)->number);
    int32_t worth = swd_quotient(c, took * 1000, (uint16_t)VIEW(struct object, vehicle)->full_strength) + *VIEW(int32_t, purse);
    if (worth > 10) {
        *EDIT(int32_t, purse) = worth % 10;
        worth -= worth % 10;
        *EDIT(int32_t, purse - CHANGE + EARNED) += worth;
        swd_float_number(c, worth, vehicle + 0x50u, 0x8C0DE8A0u);
    } else {
        *EDIT(int32_t, purse) = worth;
    }
}
PORT(8c0816e0) {
    uint32_t how = *VIEW(uint32_t, c->r[15]), place = *VIEW(uint32_t, c->r[15] + 4u);
    swd_hit_by(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], how, VIEW(vector, place));
}

/* ---- charging and firing ------------------------------------------------------------------------------------------------------------ */

enum { MINES_TOO = 7 };                             /* what a helper is: with this one it charges faster */

/* Where a quarter of a charge begins it has to be paid for: which quarter that is, or -1 in between */
static int quarter_begins(uint32_t charge) {
    return charge == 0 ? 0 : charge == 63 ? 1 : charge == 127 ? 2 : charge == 191 ? 3 : -1;
}

/* What that costs. The table has what it costs up to there. */
static int32_t price(int32_t weapon, int quarter) {
    const int16_t *cost = strengths_of((uint32_t)weapon)->costs;
    return quarter ? cost[quarter] - cost[quarter - 1] : cost[0];
}

/* 0x8C081BA0: a charge a tick later, for one that the computer drives */
static uint32_t charge(kr_ctx *c, uint32_t vehicle, int32_t weapon, uint32_t now) {
    ENTER(0x8c081ba0u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int quarter = quarter_begins(now);
    if (quarter < 0) return now + (now <= 254);
    int32_t cost = price(weapon, quarter);
    if (cost > v->energy) return now;
    v->energy = (int16_t)(v->energy - cost);
    return now + 1;
}
PORT(8c081ba0) { c->r[0] = charge(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C081E60: and for a player, who hears it */
static uint32_t charge_for_player(kr_ctx *c, uint32_t vehicle, int32_t weapon, uint32_t now) {
    ENTER(0x8c081e60u);
    FRAME(24);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int quarter = quarter_begins(now);
    if (quarter < 0) {
        if (now <= 191 && now % 64 == 8) beep(c, vehicle, 38);
        return now + (now <= 254);
    }
    int32_t cost = price(weapon, quarter);
    if (cost > v->energy) return now;
    if (quarter == 3) beep(c, vehicle, 39);
    v->energy = (int16_t)(v->energy - cost);
    if (v->energy <= 127) swd_note(c, vehicle, NOTE_ENERGY_LOW, 0);
    return now + 1;
}
PORT(8c081e60) { c->r[0] = charge_for_player(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

static int charges_faster(const struct vehicle *v) { return v->helper && VIEW(struct object, v->helper)->what == MINES_TOO; }

/* The harder the match, the sooner the computer fires again. */
static int32_t patience(kr_ctx *c, int32_t rest) {
    int32_t more = 128 - 64 * *VIEW(uint8_t, DIFFICULTY);
    return rest + more + swd_random(c) * more / 32768;
}

/* 0x8C081C60: what the computer has decided to fire */
void swd_fire_as_wished(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c081c60u);
    FRAME(44);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct object *w = v->weapon ? EDIT(struct object, v->weapon) : NULL;
    if (w && w->number) {
        w->number--;
    } else if (w && v->shot) {
        int32_t kind = (int8_t)w->what;
        v->shot_charge = (uint8_t)charge(c, vehicle, kind, v->shot_charge);
        v->shot_charge = (uint8_t)charge(c, vehicle, kind, v->shot_charge);
        if (charges_faster(v)) v->shot_charge = (uint8_t)charge(c, vehicle, kind, v->shot_charge);
        if (v->shot_charge > v->shot * 64 - 64) {
            w->number = (int16_t)patience(c, swd_send(c, v->weapon, FIRE, vehicle));
            v->shot = 0;
            v->shot_charge = 0;
        }
    }
    if (v->special) {
        v->special_charge = (uint8_t)charge(c, vehicle, 0, v->special_charge);
        v->special_charge = (uint8_t)charge(c, vehicle, 0, v->special_charge);
        if (charges_faster(v)) v->special_charge = (uint8_t)charge(c, vehicle, 0, v->special_charge);
        if (v->special_charge > v->special * 64 - 64) {
            if (v->special_charge > 191) {
                swd_send(c, vehicle, SPECIAL, 0);
                v->special_waits = (int16_t)patience(c, v->special_rest);
            } else {
                swd_send(c, v->gun, FIRE, vehicle);
            }
            v->special = 0;
            v->special_charge = 0;
        }
    }
    if (v->special_waits) v->special_waits--;
}
PORT(8c081c60) { swd_fire_as_wished(c, c->r[4]); }

/* 0x8C083540: aims at something else: at the next one by its number, or if `after` is 0 at what is most ahead */
void swd_aim(kr_ctx *c, uint32_t vehicle, int32_t after) {
    ENTER(0x8c083540u);
    FRAME(136);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int32_t team = *VIEW(int8_t, TEAMS + (uint32_t)~(int32_t)v->is.number), number = 15;
    matrix back;
    uint32_t best = 0;
    float ahead = 0.0f, aside = 0.0f;
    swd_back(c, &v->is.at, &back);
    EACH_NODE(node, ALL, 97) {
        uint32_t other = THING_AT(node);
        if (other == vehicle) continue;
        const struct object *o = VIEW(struct object, other);
        if (o->kind == A_WEAPON || !(o->flags & CAN_BE_SEEN)) continue;
        if (o->number <= 0 && team == *VIEW(uint8_t, TEAMS + (uint32_t)~(int32_t)o->number)) continue;
        if (after) {
            if (o->number <= after || o->number >= number) continue;
            best = other;
            number = o->number;
            continue;
        }
        vector seen;
        swd_place(c, &back, &o->place, &seen);
        float to_side = fabsf(seen.x) > fabsf(seen.y) ? fabsf(seen.x) : fabsf(seen.y);
        float far = seen.z * 64.0f, wide = to_side * 64.0f;
        if (!(far > 0.0f)) continue;
        far += 3.0f;
        if (!(far > wide) || (best && !(far * aside > ahead * wide))) continue;
        best = other;
        ahead = far;
        aside = wide;
    }
    if (best == v->target || (!best && !after)) return;
    v->target = best;
    if (!best) {
        if (v->is.number < 0) swd_note(c, vehicle, NOTE_NO_TARGET, 0);
        return;
    }
    v->aim = 0;
    if (v->weapon) swd_send(c, v->weapon, NEW_TARGET, 0);
    beep(c, vehicle, 20);
    if (v->is.number < 0 && VIEW(struct object, best)->kind == A_VEHICLE)
        swd_note(c, vehicle, NOTE_TARGET, swd_name_of(c, best));
}
PORT(8c083540) { swd_aim(c, c->r[4], (int32_t)c->r[5]); }

/* What a player holds. KEEP goes on with a charge, CHARGE begins one too, FIRE fires at once. */
enum {
    KEEP_SPECIAL = 2, KEEP_SHOT = 4, CHARGE_SPECIAL = 8, CHARGE_SHOT = 16, LOOK_BACK = 64, FIRE_SPECIAL = 0x20000,
    FIRE_SHOT = 0x40000, FIRE_SHOT_TOO = 0x100000, NEXT_TARGET = 0x200000
};

static int towards(int32_t shown, int32_t is) {
    int32_t by = is - shown;
    return by < -8 ? -8 : by > 8 ? 8 : by;
}

/* The state of one of the two weapons */
struct trigger {
    int32_t weapon;                                 /* which it is */
    uint8_t *charge, *wished;
    uint32_t keep, charges, fire;                   /* of `held` */
};
static int fires(const struct vehicle *v, const struct trigger *t, uint32_t held) {
    if (!*t->charge) return 0;
    if (*t->wished) return *t->charge >= *t->wished * 64 - 48;
    return held & t->fire || (!(held & (t->keep | t->charges)) && v->buttons & t->keep);
}
static int goes_on(const struct trigger *t, uint32_t held) {
    return *t->wished || held & (t->fire | t->charges) || (held & t->keep && *t->charge);
}
static void charge_twice(kr_ctx *c, uint32_t vehicle, const struct trigger *t) {
    *t->charge = (uint8_t)charge_for_player(c, vehicle, t->weapon, *t->charge);
    if (*VIEW(uint32_t, FRAMES) & 1 ? *t->wished != 0 : charges_faster(VIEW(struct vehicle, vehicle)))
        *t->charge = (uint8_t)charge_for_player(c, vehicle, t->weapon, *t->charge);
}

/* A charge asked for by a row of directions */
static void take_moves(kr_ctx *c, uint32_t vehicle, struct vehicle *v, const struct pad *p) {
    uint32_t held = p->held;
    if ((int32_t)p->moves <= 16) return;
    if (!(held & FIRE_SPECIAL) && (!(held & FIRE_SHOT) || !v->weapon || VIEW(struct object, v->weapon)->number)) return;
    uint32_t much = (p->moves & 0xFFFFu) == 0x4213 ? 4 : (p->moves & 0xFFFu) == 0x421 ? 3 : (p->moves & 0xFFu) == 0x42 ? 2 : 0;
    if (!much) return;
    int32_t kind = held & FIRE_SPECIAL ? 0 : v->weapon ? (int8_t)VIEW(struct object, v->weapon)->what : -1;
    if (kind >= 0) {
        const int16_t *cost = kr_port_view(STRENGTHS + 26u * (uint32_t)kind, 10u);       /* `much` is one too far. */
        int can = v->energy > cost[0] && v->energy + v->shield > cost[much];
        if (can && kind) can = !VIEW(struct object, v->weapon)->number;
        if (can && !kind && much == 4) can = !v->special_waits && MODE != 4 && MODE != 10;
        if (can) {
            *(kind ? &v->shot : &v->special) = (uint8_t)much;
            return;
        }
    }
    beep(c, vehicle, 21);
}

/* 0x8C081FC0: a player's buttons, but for driving, and the bars on the screen */
static void take_buttons(kr_ctx *c, uint32_t vehicle, uint32_t pad) {
    ENTER(0x8c081fc0u);
    FRAME(40);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct pad *p = VIEW(struct pad, pad);
    uint32_t held = p->held, options = *VIEW(uint32_t, OPTIONS);
    if (!(v->is.flags & 0x2000000) && ((uint32_t)v->state & LOOKS_BACK) != (held & LOOK_BACK)) {
        struct view *w = EDIT(struct view, *VIEW(uint32_t, VIEWS + 4u * (uint32_t)~(int32_t)v->is.number));
        v->state ^= LOOKS_BACK;
        w->turned = held & LOOK_BACK ? 32768.0f : 0.0f;
        EDIT(struct object, v->turret)->angles.y = w->turned;
        w->behind = -w->behind;
        swd_turn_in_place(c, v->turret);
    }
    if (options & OPTION_AIMS) {
        if ((v->target && !(VIEW(struct object, v->target)->flags & CAN_BE_SEEN)) ||
                !((*VIEW(uint32_t, FRAMES) - v->is.phase) & 127u))
            swd_aim(c, vehicle, 0);
    } else if (held & NEXT_TARGET) {
        swd_aim(c, vehicle, v->target ? VIEW(struct object, v->target)->number : -100);
    }
    take_moves(c, vehicle, v, p);
    if (!(options & OPTION_HOLDS)) {                /* A charge stays when it has begun. */
        if (v->shot_charge > 64 && held & KEEP_SHOT) held = (held & ~(uint32_t)KEEP_SHOT) | CHARGE_SHOT;
        if (v->special_charge > 64 && held & KEEP_SPECIAL) held = (held & ~(uint32_t)KEEP_SPECIAL) | CHARGE_SPECIAL;
    }
    if (v->weapon) {
        struct object *w = EDIT(struct object, v->weapon);
        struct trigger t = {(int8_t)w->what, &v->shot_charge, &v->shot, KEEP_SHOT, CHARGE_SHOT, FIRE_SHOT};
        if (w->number) {
            w->number--;
            if (held & (FIRE_SHOT | FIRE_SHOT_TOO)) beep(c, vehicle, 21);
        } else if (fires(v, &t, held)) {
            int32_t rest = swd_send(c, v->weapon, FIRE, vehicle);
            w->number = options & OPTION_NO_REST ? 0 : (int16_t)rest;
            v->shot = 0;
            v->shot_charge = 0;
        } else if (goes_on(&t, held)) {
            charge_twice(c, vehicle, &t);
        }
    }
    if (v->gun) {
        struct trigger t = {0, &v->special_charge, &v->special, KEEP_SPECIAL, CHARGE_SPECIAL, FIRE_SPECIAL};
        if (fires(v, &t, held)) {
            if (v->special_charge > 191) {
                swd_send(c, vehicle, SPECIAL, 0);
                v->special_waits = v->special_rest;
            } else {
                swd_send(c, v->gun, FIRE, vehicle);
            }
            v->special = 0;
            v->special_charge = 0;
        } else if (goes_on(&t, held)) {
            if (v->special_charge <= 136 || (!v->special_waits && MODE != 4 && MODE != 10)) charge_twice(c, vehicle, &t);
        } else {                                    /* It falls back to the last whole quarter. */
            v->special_charge = v->special_charge & 192 ? v->special_charge & 192 : v->special_charge != 0;
        }
        if (v->special_waits) v->special_waits--;
    }
    v->shown_energy = (int16_t)(v->shown_energy + towards((uint16_t)v->shown_energy, v->energy > 0 ? v->energy : 0));
    v->shown_shield = (int16_t)(v->shown_shield +
                                towards((uint16_t)v->shown_shield, v->power != CLOAKED && v->shield > 0 ? v->shield : 0));
    v->buttons = (int16_t)held;
    if (v->aim <= 255) v->aim += 8;
    if (v->hits_count && --v->hits_count == 0 && v->hits) v->hits--;
}
PORT(8c081fc0) { take_buttons(c, c->r[4], c->r[5]); }

/* ---- what it touches ------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0826E0: what its power does to a shot: -2 if that flies back, -1 if it is swallowed, 0 if nothing */
static int32_t against_shot(kr_ctx *c, uint32_t vehicle, uint32_t shot) {
    ENTER(0x8c0826e0u);
    FRAME(28);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct shot *s = EDIT(struct shot, shot);
    if (v->power == SENDS_SHOTS_BACK) {
        s->flies = (vector){-s->flies.x, -s->flies.y, -s->flies.z};
        vector ahead;
        swd_direction(c, &s->flies, &ahead);
        swd_face(c, &s->is.at, &ahead);
        s->is.number = v->is.number;
        return -2;
    }
    if (v->power != TAKES_SHOTS) return 0;
    int32_t half = (uint16_t)s->is.strength >> 1, energy, shield;
    shield = v->shield = (int16_t)(v->shield + half);
    energy = v->energy = (int16_t)(v->energy + half);
    s->is.strength = 0;
    if (shield > 512) {                             /* What is too much for one goes to the other. */
        v->energy = (int16_t)(shield + energy - 512);
        v->shield = 512;
    }
    if (v->energy > 512) {
        shield = v->shield + v->energy - 512;
        v->shield = (int16_t)shield;
        v->energy = 512;
        if ((int16_t)shield > 512) {
            s->is.strength = (int16_t)(shield - 512);
            v->shield = 512;
        }
    }
    return -1;
}
PORT(8c0826e0) { c->r[0] = (uint32_t)against_shot(c, c->r[4], c->r[5]); }

static void hurt(kr_ctx *c, uint32_t part, int32_t by) { swd_send(c, part, HURT, (uint32_t)by); }

/* A shot */
static int32_t shot_hits(kr_ctx *c, uint32_t vehicle, uint32_t part, const struct contact *contact) {
    uint32_t shot = contact->other_part;
    if (VIEW(struct object, contact->part)->kind == A_WEAPON) return 0;
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct shot *s = VIEW(struct shot, shot);
    vector place;
    swd_place_back(c, &v->is.at, PLACE_IN(&VIEW(struct object, contact->other)->at), &place);
    if (s->is.method == 0x8C085040u) {
        int32_t answer = against_shot(c, vehicle, shot);
        if (answer) return answer;
    }
    if (VIEW(struct object, part)->kind != A_VEHICLE) {
        hurt(c, part, (uint16_t)s->is.strength);
        return 0;
    }
    uint32_t how = (s->is.flags & FROM_SPECIAL ? BY_SPECIAL : 0) | (s->is.flags & FROM_WEAPON ? BY_WEAPON : 0);
    swd_hit_by(c, part, s->is.flags & HAS_OWNER ? s->owner : 0, (uint16_t)s->is.strength, (uint16_t)s->is.full_strength, how,
               &place);
    if (v->shield < 0 || !(v->state & SHIELD_SHOWS)) return 0;
    uint32_t shown = child_with_method(c, vehicle, SHIELD_METHOD);
    if (!shown) return 0;
    uint8_t sound = VIEW(struct object, shown)->sound;
    if (sound && !swd_plays(c, sound)) swd_play_on(c, sound, *VIEW(uint32_t, SOUNDS), 57, 0, shot + 0x50u);
    return 0;
}

/* Something that flies about */
static void piece_hits(kr_ctx *c, uint32_t vehicle, uint32_t part, uint32_t other, const vector *place) {
    struct vehicle *o = EDIT(struct vehicle, other);
    float fast = o->is.flags & 0x1000000 ? (float)*VIEW(int32_t, other + 0xACu) * 0.00390625f * o->is.radius
                                         : o->is.radius * (0.00390625f * swd_length(c, &o->spin));
    int32_t by = whole(fast), most = (uint16_t)VIEW(struct object, vehicle)->strength >> 2;
    if (most < by) by = most;
    o->is.flags |= GONE;
    if (VIEW(struct object, part)->kind == A_VEHICLE) swd_hit(c, part, -by, place, 0);
    else hurt(c, part, -by);
}

static void shake(kr_ctx *c, uint32_t vehicle) {
    int32_t number = VIEW(struct object, vehicle)->number;
    if (number < 0) swd_rumble(c, ~number, 10, 192, 0, 64);
}

/* Another vehicle: both are pushed, and hurt if a player is one of them */
static void vehicle_hits(kr_ctx *c, uint32_t vehicle, uint32_t part, uint32_t other, struct touch *t) {
    struct vehicle *v = EDIT(struct vehicle, vehicle), *p = EDIT(struct vehicle, part), *o = EDIT(struct vehicle, other);
    vector between = {p->speed.x * p->mass - o->speed.x * o->mass, p->speed.y * p->mass - o->speed.y * o->mass,
                      p->speed.z * p->mass - o->speed.z * o->mass};
    int32_t fast = whole((between.z * t->normal.z + (between.x * t->normal.x + between.y * t->normal.y)) * 0.5f);
    float towards_it = (float)(fast < 0 ? fast : 0);
    float by = towards_it / v->mass, much = -(t->away * 0.015625f + by);
    vector push;
    swd_turn_back(c, &p->is.at, &t->normal, &push);
    push = (vector){push.x * much, push.y * much, push.z * much};
    swd_push(c, part, &push, &t->place);
    int player = v->is.number < 0 || o->is.number < 0;
    by *= 256.0f;
    if (player && -4.0f > by) {
        if (p->is.kind == A_VEHICLE) swd_hit(c, part, whole(by), &t->place, 1);
        else hurt(c, part, whole(-by));
        shake(c, vehicle);
    }
    swd_place(c, &p->is.at, &t->place, &t->place);
    swd_place_back(c, &o->is.at, &t->place, &t->place);
    by = towards_it / o->mass;
    much = t->away * 0.015625f + by;
    swd_turn_back(c, &o->is.at, &t->normal, &push);
    push = (vector){push.x * much, push.y * much, push.z * much};
    swd_push(c, other, &push, &t->place);
    if (v->is.number < 0 || o->is.number < 0) {
        if (-4.0f > by * 256.0f) {
            swd_hit(c, other, whole(by * 256.0f), &t->place, 1);
            shake(c, other);
        }
    }
    if (!(v->is.flags & UNHURT) && v->fast > 0.0069849989376962185f)
        swd_play(c, *VIEW(uint32_t, SOUNDS), 3.5f > v->mass + o->mass ? 3 : 2, 1, other + offsetof(struct object, place));
}

/* Something that stands there. Returns below 0 if that gave way. */
static int32_t thing_hits(kr_ctx *c, uint32_t vehicle, uint32_t part, uint32_t other, const struct touch *t) {
    struct vehicle *v = EDIT(struct vehicle, vehicle), *p = EDIT(struct vehicle, part);
    float fast = (p->speed.z * t->normal.z + (p->speed.x * t->normal.x + p->speed.y * t->normal.y)) * 0.25f;
    if (!(0.0f > fast)) return 0;
    int32_t answer = swd_send(c, other, HURT, (uint32_t)whole(-fast * (p->mass * 4.0f) * 128.0f));
    if (answer) return answer > 0 ? 0 : answer;
    vector push;
    float much = -(t->away * 0.0625f + 3.0f * fast);
    swd_turn_back(c, &v->is.at, &t->normal, &push);
    push = (vector){push.x * much, push.y * much, push.z * much};
    swd_push(c, part, &push, &t->place);
    if (!(v->is.flags & UNHURT)) {
        if (v->is.number < 0) swd_rumble_softly(c, ~v->is.number, 255, 0, 64);
        if (p->fast > 0.0069849989376962185f) {
            uint32_t kind = (uint32_t)(uint16_t)VIEW(struct object, other)->number >> 4;
            uint8_t sound = *VIEW(uint8_t, 0x8C0DE8C8u + (9 > kind ? kind : 9));
            if (sound != 255) swd_play(c, *VIEW(uint32_t, SOUNDS), sound, 1, other + 0x50u);
        }
    }
    v->is.flags |= TOUCHES_SOMETHING | UNHURT;
    return 0;
}

/* 0x8C0827E0: a contact of a vehicle, or of something that hangs on it */
int32_t swd_touch(kr_ctx *c, uint32_t vehicle, uint32_t part, uint32_t contact) {
    ENTER(0x8c0827e0u);
    FRAME(100);
    const struct contact *k = VIEW(struct contact, contact);
    uint8_t kind = VIEW(struct object, k->other_part)->kind;
    if (kind == A_WEAPON || kind == 9) return 0;
    if (kind == A_SHOT) return shot_hits(c, vehicle, part, k);
    if (!swd_find_touch(c, part, contact)) return 0;
    uint32_t other = k->other;
    struct touch *t = EDIT(struct touch, contact);  /* in the same place */
    kind = VIEW(struct object, other)->kind;
    if (kind == 7) {
        piece_hits(c, vehicle, part, other, &t->place);
        return 0;
    }
    if (kind != A_VEHICLE) return thing_hits(c, vehicle, part, other, t);
    vehicle_hits(c, vehicle, part, other, t);
    EDIT(struct object, vehicle)->flags |= TOUCHES_SOMETHING | UNHURT;
    return 1;
}
PORT(8c0827e0) { c->r[0] = (uint32_t)swd_touch(c, c->r[4], c->r[5], c->r[6]); }

/* ---- every tick --------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C082FC0: everything but the driving itself. Returns what its driver wants (driving.c). */
uint32_t swd_live(kr_ctx *c, uint32_t vehicle, uint32_t first) {
    ENTER(0x8c082fc0u);
    FRAME(24);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t wishes = 0, pad = 0;
    int by_player = v->is.number < 0 && MODE != 5;
    if (by_player) {
        pad = PADS + sizeof(struct pad) * (uint32_t)~(int32_t)v->is.number;
        int16_t ground = VIEW(struct ground, swd_ground_of_cell_at(c, v->is.at.m[12], v->is.at.m[14]))->what;
        if (ground == GROUND_EDGE) swd_back_from_edge(c, vehicle);
        else if (ground) swd_ask(c, *VIEW(uint32_t, ANNOUNCE), *VIEW(uint32_t, ARENA), ON_SPECIAL_GROUND, vehicle);
        wishes = swd_take_wishes(c, vehicle, pad);
    }
    int16_t state = v->state;
    if (state & WILL_BURST) {
        if (wait_for_end(c, vehicle)) return 0;
    } else if (state & STALLED) {
        if (by_player) try_to_start(c, vehicle, wishes);
        else if (--v->time_out == 0) v->state = (int16_t)(state & ~STALLED);
    } else if (!by_player) {
        swd_decide(c, vehicle);
    } else if (v->is.strength) {
        take_buttons(c, vehicle, pad);
    }
    if (first) {
        uint32_t flags = v->is.flags & ~(TOUCHES_SOMETHING | UNHURT);
        v->is.flags = v->is.flags & TOUCHES_SOMETHING ? flags | UNHURT : flags;
    }
    if (v->weapon && VIEW(struct object, v->weapon)->number) EDIT(struct object, v->weapon)->number--;
    if (v->power && --v->power_left == 0) swd_end_power(c, vehicle);
    uint32_t frames = *VIEW(uint32_t, FRAMES);
    if (!(frames & 15)) {
        if (v->energy <= 511) v->energy++;
        if (frames & 32 && v->shield <= 511) v->shield++;
    }
    swd_follow(c, vehicle);
    return wishes;
}
PORT(8c082fc0) { c->r[0] = swd_live(c, c->r[4], c->r[5]); }

/* 0x8C080120: when it is taken away */
void swd_end_vehicle(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c080120u);
    FRAME(8);
    swd_forget_way(c, vehicle + offsetof(struct vehicle, way));
    swd_stop_sound(c, VIEW(struct object, vehicle)->sound);
}
PORT(8c080120) { swd_end_vehicle(c, c->r[4]); }

/* 0x8C0832E0: the method of a vehicle that has none of its own */
PORT(8c0832e0) {
    ENTER(0x8c0832e0u);
    FRAME(12);
    uint32_t vehicle = c->r[4], argument = c->r[6], result = 0;
    switch (c->r[5]) {
    case MAKE: {
        uint32_t how = VIEW(struct kit, vehicle)->movements ? WITH_MOVEMENT : 0;
        result = swd_set_make(c, swd_make(c, vehicle, 0, offsetof(struct vehicle, feet), how), MAKES);
        break;
    }
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        EDIT(struct object, vehicle)->sound = 0;
        break;
    case TICK:
        swd_live(c, vehicle, argument);
        swd_drive_simply(c, vehicle);
        break;
    case TOUCHES: {
        uint32_t part = VIEW(struct contact, argument)->part;
        result = part != vehicle && swd_send(c, part, TOUCHES, argument) != 0;
        if (!result) result = (uint32_t)swd_touch(c, vehicle, vehicle, argument);
        break;
    }
    case END:
        if (VIEW(struct object, vehicle)->kind != 5) swd_end_vehicle(c, vehicle);
        break;
    }
    c->r[0] = result;
}
