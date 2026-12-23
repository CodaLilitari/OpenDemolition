/* OpenDemolition's port: what can be found in an arena: weapons and helpers, powers, and crates that travel along routes
 * and leave a weapon behind when they are shot.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "curves.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"
#include "vehicles.h"
#include "weapons.h"

#include <math.h>

enum { SOUND_WEAPON = 29, SOUND_POWER = 30, SOUND_HELPERS = 31 };
enum { A_WEAPON_HERE = 18, A_CRATE = 25, A_WEAPON_FALLS = 26 };                 /* pieces of the arena's kit */
#define FOUND_NOW     0x8C20C16Cu                   /* uint32_t: how many powers there are */
#define FROM_EXAMPLE  0x1000000u                    /* flag of a power that counts for that */
#define FLASH         0x8404040u
#define TURNS         546.0f                        /* a tick */

#define IS_WEAPON_HERE 0x8C08ABE0u                  /* methods */
#define IS_POWER       0x8C08AFC0u
#define IS_CRATE       0x8C08B6A0u

/* A tenth of a second of light for the first player, who has to know what he got */
static void has_taken(kr_ctx *c, uint32_t vehicle) {
    if (VIEW(struct object, vehicle)->number == -1) swd_flash(c, place_address(vehicle), FLASH);
}

/* ---- weapons and helpers -------------------------------------------------------------------------------------------------- */

static uint32_t held_by(uint32_t thing) { return VIEW(struct object, VIEW(struct object, thing)->child)->sibling; }

/* A vehicle takes it. Returns -2: it is gone. */
static int32_t is_taken(kr_ctx *c, uint32_t thing, uint32_t vehicle) {
    uint32_t held = held_by(thing), which = (uint32_t)(int32_t)(int8_t)VIEW(struct object, held)->what;
    uint32_t piece = IN_FRAME(8), on = swd_place_for_weapon(c, vehicle, which, piece);
    if (on) {
        static const uint16_t sounds[3] = {33, 31, 32};
        struct object *w = EDIT(struct object, held);
        swd_take_off(c, held);
        w->flags |= TOUCHES_SOMETHING;
        w->full_strength = w->strength;
        if (VIEW(struct object, thing)->strength) w->strength = VIEW(struct object, thing)->strength;
        swd_matrix_of(c, &w->at, *VIEW(uint32_t, piece));
        swd_hang_last(c, on, held);
        swd_pick_up(c, vehicle, held);
        swd_play(c, *VIEW(uint32_t, SOUNDS), which > LAST_WEAPON ? sounds[which - 6] : SOUND_WEAPON, 0, place_address(thing));
        has_taken(c, vehicle);
        if (VIEW(struct object, vehicle)->number < 0) swd_note(c, vehicle, which + 17u, 0);
    }
    swd_delete_anywhere(c, thing);
    return -2;
}

static int32_t turn(kr_ctx *c, uint32_t thing, uint32_t ticks) {
    struct found *f = EDIT(struct found, thing);
    uint32_t child = f->is.child;
    struct object *o = EDIT(struct object, child);
    o->angles.y += TURNS;
    if (ticks) {
        if (o->what) {                              /* Its time is up: it becomes narrow and vanishes. */
            float width = o->at.m[15] - (float)(int32_t)ticks * 0.03125f;
            o->at.m[15] = width;
            EDIT(struct object, o->sibling)->at.m[15] = width;
            if (!(width > 0.0f)) {
                if (held_by(thing)) swd_ask(c, *VIEW(uint32_t, ANNOUNCE), held_by(thing), TAKEN, 1);
                swd_delete_anywhere(c, thing);
                return -1;
            }
            swd_turn_in_place_sized(c, child);
            swd_turn_in_place_sized(c, o->sibling);
        } else {
            swd_turn_in_place(c, child);
        }
    }
    if (!f->jumps) return 0;
    vector *at = swd_at(thing);
    at->x += f->flies.x;
    at->y += f->flies.y;
    at->z += f->flies.z;
    f->flies.x -= f->flies.x * 0.03125f;
    f->flies.z -= f->flies.z * 0.03125f;
    f->flies.y += 0.00244140625f;
    float height = swd_height_at(c, at->x, at->z), liquid = *VIEW(float, LIQUID);
    if (liquid != 0.0f && *VIEW(float, LIQUID_END) > at->z) height = liquid > height ? height : liquid;
    if (!(at->y > height)) return 0;
    at->y = height;
    f->flies.y = -f->flies.y * 0.5f;
    f->is.flags &= ~(uint32_t)GONE;
    f->jumps--;
    return 0;
}

/* 0x8C08ABE0 */
static int32_t weapon_here(kr_ctx *c, uint32_t thing, uint32_t message, uint32_t argument) {
    ENTER(0x8c08abe0u);
    FRAME(36);
    struct object *t = EDIT(struct object, thing);
    switch (message) {
    case TICK:
        return turn(c, thing, argument);
    case BEGIN:
        if (argument) return 0;
        t->kind = A_WEAPON;
        t->flags = (t->flags | STAYS | NOT_WITH_TREE | IS_TOLD | MOVES) & ~(uint32_t)HAS_SHADOW;
        return 0;
    case TIME_IS_UP: {
        struct object *o = EDIT(struct object, t->child);
        o->what = 1;
        o->at.m[15] = 1.0f;
        t->flags |= GONE;
        return -1;
    }
    case TOUCHES: {
        uint32_t other = VIEW(struct contact, argument)->other;
        const struct object *o = VIEW(struct object, other);
        if (o->kind == A_SHOT) return 1;
        if (o->kind != A_VEHICLE) {
            SPEND(29);
            return 0;
        }
        if (!o->strength) {
            SPEND(32);
            return 0;
        }
        return is_taken(c, thing, other);
    }
    case TAKEN:
        return is_taken(c, thing, argument);
    case HOW_LARGE:
        return sizeof(struct found);
    }
    return 0;
}
PORT(8c08abe0) { c->r[0] = (uint32_t)weapon_here(c, c->r[4], c->r[5], c->r[6]); }

static void puts_in(kr_ctx *c, uint32_t thing, uint32_t held) {
    *swd_at(held) = *PLACE_IN(&VIEW(struct object, VIEW(struct object, thing)->child)->at);
    swd_hang_last(c, thing, held);
}

/* 0x8C08AF60: one of a row of examples (each has the next as its sibling), by a throw of dice */
static uint32_t one_of_examples(kr_ctx *c, uint32_t examples) {
    ENTER(0x8c08af60u);
    FRAME(16);
    int32_t count = 0;
    for (uint32_t e = examples; e; e = VIEW(struct object, e)->sibling) {
        if (count) SPEND(4);
        count++;
    }
    int32_t which = count * swd_random(c) / 32768;
    uint32_t example = examples;
    while (which--) {
        SPEND(6);
        example = VIEW(struct object, example)->sibling;
    }
    return example;
}
PORT(8c08af60) { c->r[0] = one_of_examples(c, c->r[4]); }

/* 0x8C08B320 and 0x8C08B3E0: a helper where an example is */
static uint32_t make_helper(kr_ctx *c, uint32_t example) {
    ENTER(0x8c08b320u);
    FRAME(8);
    if (!example || !(*VIEW(uint32_t, OPTIONS) & OPTION_DROIDS)) return 0;
    struct object *e = EDIT(struct object, example);
    e->method = IS_WEAPON_HERE;
    e->kit = *VIEW(uint32_t, KITS);
    e->piece = A_WEAPON_HERE;
    e->flags |= MOVES;
    uint32_t thing = swd_make_like(c, example);
    struct object *t = EDIT(struct object, thing);
    int8_t which = (int8_t)t->what;
    t->flags = t->flags | FROM_EXAMPLE | (uint32_t)GIVES_HELP << which;
    puts_in(c, thing, swd_make_weapon(c, (uint32_t)(which + 6)));
    return thing;
}
static void put_helper(kr_ctx *c, uint32_t examples) {
    ENTER(0x8c08b3e0u);
    FRAME(12);
    uint32_t thing = make_helper(c, one_of_examples(c, examples));
    if (!thing) return;
    EDIT(struct object, examples)->flags |= UNHURT;
    swd_enter(c, thing);
}
PORT(8c08b320) { c->r[0] = make_helper(c, c->r[4]); }
PORT(8c08b3e0) { put_helper(c, c->r[4]); }

/* 0x8C08B520: the examples of helpers have the numbers from 128 on. */
void swd_put_helpers(kr_ctx *c) {
    ENTER(0x8c08b520u);
    FRAME(20);
    for (int32_t number = 128; number < 136; number++) {
        if (number > 128) SPEND(8);
        put_helper(c, swd_numbered(c, EXAMPLES, number, 0));
    }
}
PORT(8c08b520) { swd_put_helpers(c); }

/* 0x8C08B440 and 0x8C08B4C0 */
static uint32_t make_weapon_here(kr_ctx *c, uint32_t which) {
    ENTER(0x8c08b440u);
    FRAME(12);
    if (!(*VIEW(uint32_t, OPTIONS) & OPTION_DROIDS)) return 0;
    uint32_t thing = swd_make_with_method(c, IS_WEAPON_HERE, *VIEW(uint32_t, KITS), A_WEAPON_HERE, WITH_MOVEMENT);
    puts_in(c, thing, swd_make_weapon(c, which));
    return thing;
}
uint32_t swd_put_weapon(kr_ctx *c, uint32_t which, const vector *place) {
    ENTER(0x8c08b4c0u);
    FRAME(12);
    uint32_t thing = make_weapon_here(c, which);
    if (!thing) return 0;
    EDIT(struct object, thing)->place = *place;
    swd_enter(c, thing);
    return thing;
}
PORT(8c08b440) { c->r[0] = make_weapon_here(c, c->r[4]); }
PORT(8c08b4c0) { c->r[0] = swd_put_weapon(c, c->r[4], VIEW(vector, c->r[5])); }

/* ---- powers ----------------------------------------------------------------------------------------------------------------------- */

enum { HAS_SENDING_BACK = 14, HAS_CLOAK = 15, HAS_TAKING = 16 };                /* pieces */
#define POWER_PIECES 0x8C0E9206u                    /* int16_t[3] */

/* 0x8C08AFC0 */
static int32_t gives_power(kr_ctx *c, uint32_t thing, uint32_t vehicle) {
    struct object *t = EDIT(struct object, thing);
    uint32_t power = t->piece == HAS_CLOAK ? CLOAKED : t->piece == HAS_TAKING ? TAKES_SHOTS : t->piece == HAS_SENDING_BACK ? SENDS_SHOTS_BACK : 0;
    if (!power) return -2;
    swd_give_power(c, vehicle, power);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_POWER, 0, place_address(thing));
    has_taken(c, vehicle);
    if (t->flags & FROM_EXAMPLE) --*EDIT(uint32_t, FOUND_NOW);
    swd_delete_anywhere(c, thing);
    uint32_t example = swd_numbered(c, EXAMPLES, t->number, 0);
    if (example) swd_set_timer(c, example, 600);    /* There can be another in ten seconds. */
    return -2;
}
static int32_t power(kr_ctx *c, uint32_t thing, uint32_t message, uint32_t argument) {
    ENTER(0x8c08afc0u);
    FRAME(12);
    struct object *t = EDIT(struct object, thing);
    switch (message) {
    case TICK:
        t->angles.y += TURNS;
        if (argument) swd_put_in_place(c, thing);
        return 0;
    case BEGIN:
        if (argument) return 0;
        t->kind = A_WEAPON;
        t->flags = (t->flags | STAYS | NOT_WITH_TREE | IS_TOLD | MOVES) & ~(uint32_t)HAS_SHADOW;
        return 0;
    case TIME_IS_UP:                                /* An example has the same method. */
        if (t->kind == 5) t->flags &= ~(uint32_t)UNHURT;
        else swd_delete_anywhere(c, thing);
        return -1;
    case TOUCHES: {
        uint32_t other = VIEW(struct contact, argument)->other;
        const struct object *o = VIEW(struct object, other);
        if (o->kind == A_SHOT) return 1;
        if (o->kind != A_VEHICLE) {
            SPEND(19);
            return 0;
        }
        if (!o->strength) {
            SPEND(22);
            return 0;
        }
        return gives_power(c, thing, other);
    }
    case TAKEN:
        return gives_power(c, thing, argument);
    }
    return 0;
}
PORT(8c08afc0) { c->r[0] = (uint32_t)power(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08B200: one of three by a throw of dice, again and again until it is one that is wanted */
static uint32_t which_power(kr_ctx *c, uint32_t flags) {
    ENTER(0x8c08b200u);
    FRAME(20);
    for (;;) {
        uint32_t which = (uint32_t)(3 * swd_random(c)) >> 15;
        if (flags & 0x1000000u << which) return which;
        SPEND(11);
    }
}
PORT(8c08b200) { c->r[0] = which_power(c, c->r[4]); }

/* 0x8C08B240 and 0x8C08B2C0 */
static uint32_t make_power(kr_ctx *c, uint32_t flags, uint32_t example) {
    ENTER(0x8c08b240u);
    FRAME(8);
    if (!example) return 0;
    struct object *e = EDIT(struct object, example);
    e->method = IS_POWER;
    e->kit = *VIEW(uint32_t, KITS);
    e->piece = *VIEW(uint16_t, POWER_PIECES + 2u * which_power(c, flags));
    e->flags |= MOVES;
    uint32_t thing = swd_make_like(c, example);
    EDIT(struct object, thing)->flags |= FROM_EXAMPLE;
    return thing;
}
uint32_t swd_put_power(kr_ctx *c, uint32_t flags, uint32_t examples) {
    ENTER(0x8c08b2c0u);
    FRAME(12);
    uint32_t thing = make_power(c, flags, one_of_examples(c, examples));
    if (!thing) return 0;
    EDIT(struct object, examples)->flags |= UNHURT;
    swd_enter(c, thing);
    return thing;
}
PORT(8c08b240) { c->r[0] = make_power(c, c->r[4], c->r[5]); }
PORT(8c08b2c0) { c->r[0] = swd_put_power(c, c->r[4], c->r[5]); }

/* ---- crates ------------------------------------------------------------------------------------------------------------------------- */

/* The routes for them have the numbers from 64 on, and so do the entries of these tables. */
enum { FIRST_ROUTE = 64, ROUTE_COUNT = 8 };
#define ON_ROUTE(route)  (0x8C21C278u + 12u * (uint32_t)(route))                /* struct list: the crates there, */
#define CURVE_OF(route)  (0x8C21C458u + 4u * (uint32_t)(route))                 /* uint32_t: one of its curves, */
#define COUNT_OF(route)  (0x8C21C438u + 4u * (uint32_t)(route))                 /* int32_t: how many it has, */
#define STEPS_OF(route)  (0x8C21C418u + 4u * (uint32_t)(route))                 /* and how many steps that are */
/* When a crate goes on to the next curve the game looks for how many there are one table further on, where it finds
 * nothing. So `which` is 0 from then on; it is not used again. */
#define NOT_COUNT_OF(route) (0x8C21C538u + 4u * (uint32_t)(route))
#define SO_MANY_CRATES   0x8C1E87FEu                /* int16_t */
#define NEXT_WEAPON      0x8C0ED2B0u                /* int32_t */

struct crate {
    struct object is;                               /* `what`: it has landed */
    uint8_t jumps, unknown_a9[3];
    float ground;                                   /* how high it is where the crate is */
    float falls;
    uint32_t unknown_b4;
    int16_t route, which;                           /* where it is: the number of the curve */
    struct journey goes;
};
_Static_assert(sizeof(struct crate) == 232 && offsetof(struct crate, goes) == 0xBC, "a crate");
static int on_something(const struct crate *k) { return VIEW(struct curve, k->goes.curve)->flags & 1; }
static float ground_below(kr_ctx *c, uint32_t object, const struct crate *k) {
    vector normal;
    return on_something(k) ? swd_height_under(c, object, &k->is.place, &normal, NULL) : swd_height_at(c, k->is.place.x, k->is.place.z);
}

static void travel(kr_ctx *c, uint32_t object, struct crate *k, uint32_t ticks) {
    int goes_on = swd_travel(c, &k->goes);
    if (goes_on == NEXT_CURVE && k->which++ >= *VIEW(int32_t, NOT_COUNT_OF(k->route))) k->which = 0;
    if (goes_on) k->is.flags = on_something(k) ? k->is.flags & ~(uint32_t)NOT_WITH_TREE : k->is.flags | NOT_WITH_TREE;
    k->is.place.x = k->goes.x.at;
    k->is.place.z = k->goes.z.at;
    if (k->is.what) {
        k->is.place.y = ground_below(c, object, k);
    } else {
        k->is.place.y += k->falls;
        k->falls += 0.00244140625f;
        k->ground = ground_below(c, object, k);
        if (k->is.place.y > k->ground) {
            k->is.place.y = k->ground;
            k->falls = -k->falls * 0.25f;
            if (k->jumps-- == 0) k->is.what = 1;
        }
    }
    k->is.angles.y += TURNS;
    if (ticks) swd_put_in_place(c, object);
}

/* 0x8C08B660 */
static void leave_route(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08b660u);
    FRAME(8);
    swd_remove(c, ON_ROUTE(VIEW(struct crate, object)->route), object);
}
PORT(8c08b660) { leave_route(c, c->r[4]); }

/* Without strength: what was in it flies up. Another crate takes its place in ten seconds. */
static void opens(kr_ctx *c, uint32_t object, const struct crate *k) {
    uint32_t thing = swd_make(c, *VIEW(uint32_t, KITS), A_WEAPON_FALLS, sizeof(struct found), WITH_MOVEMENT);
    struct found *f = EDIT(struct found, thing);
    f->is.method = IS_WEAPON_HERE;
    f->is.number = k->is.number;
    f->is.kind = A_WEAPON;
    f->is.place = *PLACE_IN(&k->is.at);
    f->is.flags = GIVES_WEAPON | CAN_BE_SEEN | MOVES;
    f->jumps = 2;
    f->flies = (vector){0.0f, -0.09313331544399261f, 0.0f};
    int32_t next = ++*EDIT(int32_t, NEXT_WEAPON);
    uint32_t held = swd_make_weapon(c, (uint32_t)(next % 4 + 1));
    struct object *w = EDIT(struct object, held);
    w->place = *PLACE_IN(&VIEW(struct object, f->is.child)->at);
    w->at.m[15] = 2.0f;
    swd_put_in_place_sized(c, held);
    swd_hang_last(c, thing, held);
    swd_enter(c, thing);
    swd_set_timer(c, thing, 480);
    swd_set_timer(c, object, 600);
    swd_remove(c, ALL, object);
    leave_route(c, object);
}

/* 0x8C08BAE0: whether no crate is near the beginning of a curve */
static int is_free(kr_ctx *c, int32_t route, int32_t which) {
    ENTER(0x8c08bae0u);
    FRAME(12);
    uint32_t curve = swd_curve_after(c, *VIEW(uint32_t, CURVE_OF(route)), which);
    const vector *begins = &VIEW(struct curve_end, VIEW(struct curve, curve)->from)->place;
    EACH_NODE(node, ON_ROUTE(route), 19) {
        const float *at = &VIEW(struct object, THING_AT(node))->at.m[12];
        if (3.125f > fabsf(at[0] - begins->x) + fabsf(at[2] - begins->z)) return 0;
    }
    return 1;
}
PORT(8c08bae0) { c->r[0] = (uint32_t)is_free(c, (int32_t)c->r[4], (int32_t)c->r[5]); }

/* 0x8C08BB60: a new one falls down where one of the route's curves begins. Its number is the first that nobody has of
 * every eighth from the route's on. */
static void send_crate(kr_ctx *c, int32_t route) {
    ENTER(0x8c08bb60u);
    FRAME(36);
    uint32_t object = swd_make(c, *VIEW(uint32_t, KITS), A_CRATE, sizeof(struct crate), WITH_MOVEMENT);
    struct crate *k = EDIT(struct crate, object);
    k->is.method = IS_CRATE;
    k->is.flags = A_TARGET | GIVES_WEAPON | CAN_BE_SEEN | MOVES;
    k->is.kind = A_WEAPON;
    int32_t number = route;
    while (swd_numbered(c, ALL, number, 0)) {
        number += 8;
        SPEND(8);
    }
    k->is.number = (int16_t)number;
    k->route = (int16_t)route;
    k->jumps = 3;
    int32_t count = *VIEW(int32_t, COUNT_OF(route));
    if (!count) kr_trapa(c, 0u, 0x8C08BBCAu);
    k->which = (int16_t)(swd_random(c) * count / 32768);
    for (int32_t tries = 20; !is_free(c, route, k->which) && tries-- != 0;) {
        if (k->which++ >= *VIEW(int32_t, NOT_COUNT_OF(k->route))) {
            k->which = 0;
            SPEND(26);
        } else {
            SPEND(24);
        }
    }
    k->goes.curve = swd_curve_after(c, *VIEW(uint32_t, CURVE_OF(route)), k->which);
    if (!on_something(k)) k->is.flags |= NOT_WITH_TREE;
    k->goes.so_far = 0;
    swd_next_stretch(c, k->goes.curve, &k->goes.x, &k->goes.so_far, &k->goes.left);
    k->is.place = VIEW(struct curve_end, VIEW(struct curve, k->goes.curve)->from)->place;
    k->ground = k->is.place.y;
    k->is.place.y -= 12.5f;
    swd_enter(c, object);
    swd_add(c, ON_ROUTE(route), object);
}
PORT(8c08bb60) { send_crate(c, (int32_t)c->r[4]); }

/* 0x8C08B6A0 */
static int32_t crate(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c08b6a0u);
    FRAME(40);
    struct crate *k = EDIT(struct crate, object);
    switch (message) {
    case TICK:
        travel(c, object, k, argument);
        return 0;
    case BEGIN:
        if (argument) return 0;
        k->is.kind = A_WEAPON;
        k->is.flags |= IS_TOLD | MOVES;
        return 0;
    case TIME_IS_UP:
        send_crate(c, k->route);
        swd_delete_with_shadow(c, object);
        return -1;
    case TOUCHES: {
        uint8_t kind = VIEW(struct object, VIEW(struct contact, argument)->other)->kind;
        if (kind == A_VEHICLE || kind == A_SHOT) swd_leave_wreck(c, object);
        return -1;
    }
    case HURT:
        swd_hurt(c, object, argument);
        return 0;
    case 9:                                         /* It becomes something else. */
        if (!argument) {
            SPEND(15);
            return 0;
        }
        opens(c, object, k);
        return -1;
    }
    return 0;
}
PORT(8c08b6a0) { c->r[0] = (uint32_t)crate(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08B560: looks for the routes */
static void find_routes(kr_ctx *c) {
    ENTER(0x8c08b560u);
    FRAME(32);
    for (int32_t route = FIRST_ROUTE; route < FIRST_ROUTE + ROUTE_COUNT; route++) {
        if (route > FIRST_ROUTE) SPEND(31);
        struct list *l = EDIT(struct list, ON_ROUTE(route));
        *l = (struct list){ON_ROUTE(route) + 4u, 0, ON_ROUTE(route)};
        uint32_t curve = swd_curve_of(c, route);
        *EDIT(uint32_t, CURVE_OF(route)) = curve;
        *EDIT(int32_t, COUNT_OF(route)) = swd_go_round(c, curve, EDIT(int32_t, STEPS_OF(route)));
    }
}
PORT(8c08b560) { find_routes(c); }

/* 0x8C08BD40: so many crates, the more on a route the longer it is */
void swd_send_crates(kr_ctx *c) {
    ENTER(0x8c08bd40u);
    FRAME(36);
    find_routes(c);
    int32_t all = 0, rest = 0;
    for (int32_t route = FIRST_ROUTE; route < FIRST_ROUTE + ROUTE_COUNT; route++) {
        if (route > FIRST_ROUTE) SPEND(7);
        all += *VIEW(int32_t, STEPS_OF(route));
    }
    for (int32_t route = FIRST_ROUTE; route < FIRST_ROUTE + ROUTE_COUNT; route++) {
        if (route > FIRST_ROUTE) SPEND(37);
        rest += *VIEW(int16_t, SO_MANY_CRATES) * *VIEW(int32_t, STEPS_OF(route));
        for (int first = 1; all && rest >= all; first = 0) {
            if (!first) SPEND(14);
            if (*VIEW(int32_t, STEPS_OF(route))) send_crate(c, route);
            rest -= all;
        }
    }
}
PORT(8c08bd40) { swd_send_crates(c); }
