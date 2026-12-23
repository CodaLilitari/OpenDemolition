/* OpenDemolition's port: Mos Eisley: the city's gates and its space hotel, a skyhopper that goes from one platform to the next, the
 * cantina, whose guests fire back, and two old engines. Who shoots them down has them fly up, and come down on somebody.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "curves.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"

#include <math.h>

/* 0x8C0965C0: the arena itself */
PORT(8c0965c0) {
    ENTER(0x8c0965c0u);
    FRAME(8);
    swd_usual_arena(c, c->r[4], c->r[5]);
    c->r[0] = 0;
}

/* ---- gates ------------------------------------------------------------------------------------------------------------------------- */

static const struct passes THROUGH_THE_CITY = {
    .method = 0x8c096640u, .flight = 180, .unseen = 181, .speed = 0.20954996f, .volume = 1.5f, .comes_out = 61
};
PORT(8c096640) { c->r[0] = (uint32_t)swd_pass(c, &THROUGH_THE_CITY, c->r[4], c->r[5]); }

/* 0x8C0968C0: who drives into one of the three comes out of another. */
enum { LAST_GATE = 83, GATES = 3 };
enum { STANDS, MOVES_NOW };                                     /* `what` */
static void move_gate(kr_ctx *c, uint32_t gate, uint32_t movement) {
    struct object *g = EDIT(struct object, gate);
    if (g->what != STANDS) swd_moves_no_more(c, gate);
    swd_begin_movement(c, gate, movement);
    swd_moves_now(c, gate);
    swd_play(c, SOUNDS_OF(gate), 0, 0, own_place_address(gate));
    g->what = MOVES_NOW;
}
static void go_in(kr_ctx *c, uint32_t gate, uint32_t vehicle) {
    int32_t number = VIEW(struct object, gate)->number + (swd_random(c) & 1) + 1;
    uint32_t passage = swd_make_empty(c, sizeof(struct passage)), holder = swd_holder(c, gate);
    if (number > LAST_GATE) number -= GATES;
    swd_sound_of_passage(c, vehicle);
    swd_take_in(c, passage, vehicle, THROUGH_THE_CITY.method);
    uint32_t exit = swd_numbered_in_tree(c, number), out = swd_way_out(c, exit, THE_WAY_OUT);
    if (out) {
        swd_comes_out_at(c, vehicle, exit, out);
        vector in = swd_way_in(c, gate, holder);
        swd_goes_into(c, passage, &in, number + 431);
        struct object *e = EDIT(struct object, exit);
        if (e->what == STANDS) {
            e->what = MOVES_NOW;
            swd_set_timer(c, exit, 245);
        }
    } else {
        kr_trapa(c, 0u, 0x8C096C22u);
    }
    swd_passes(c, passage);
    move_gate(c, gate, 0);
}
static int32_t gate(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument) {
    ENTER(0x8c0968c0u);
    FRAME(232);
    struct object *g = EDIT(struct object, gate);
    switch (message) {
    case BEGIN:
        swd_hide_marks(c, gate, 11);
        break;
    case TIME_IS_UP:                               /* Somebody comes out of it now. */
        move_gate(c, gate, 1);
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) {
            if (other->kind == A_SHOT) swd_hurt(c, t->part, (uint16_t)other->strength);
        } else if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) {
            go_in(c, gate, t->other);
        }
        break;
    }
    case REACHED:
        if (g->flags & MOVES) swd_moves_no_more(c, gate);
        swd_put_in_place(c, argument);
        g->what = STANDS;
        return -1;
    case HURT:
        swd_hurt(c, gate, argument);
        break;
    case WRECKED:
        if (g->flags & MOVES) swd_moves_no_more(c, gate);
        break;
    }
    return 0;
}
PORT(8c0968c0) { c->r[0] = (uint32_t)gate(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0971A0: the space hotel. Who drives into number 64 comes out of number 65. (0x8C0974E0 is the end of this routine.) */
static const struct passes THROUGH_THE_HOTEL = {
    .method = 0x8c096f40u, .flight = 120, .unseen = 120, .speed = 0.25611663f, .volume = 1.5f, .comes_out = 5, .then = 55,
    .looks_back = 1
};
PORT(8c096f40) { c->r[0] = (uint32_t)swd_pass(c, &THROUGH_THE_HOTEL, c->r[4], c->r[5]); }
enum { HOTEL_IN = 64, HOTEL_OUT };
PORT(8c0971a0) {
    ENTER(0x8c0971a0u);
    FRAME(224);
    uint32_t hotel = c->r[4], message = c->r[5], argument = c->r[6];
    if (message == BEGIN) {
        swd_hide_marks(c, hotel, 11);
    } else if (message == HURT) {
        swd_hurt(c, hotel, argument);
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (VIEW(struct object, hotel)->number != HOTEL_IN || !swd_is_zone(t->bounds)) {
            if (other->kind == A_SHOT) swd_hurt(c, t->part, (uint16_t)other->strength);
        } else if (other->kind != A_VEHICLE) {
            SPEND(40);
        } else if (other->flags & FROZEN) {
            SPEND(46);
        } else {
            uint32_t passage = swd_make_empty(c, sizeof(struct passage)), holder = swd_holder(c, hotel);
            swd_take_in(c, passage, t->other, THROUGH_THE_HOTEL.method);
            uint32_t exit = swd_numbered_in_tree(c, HOTEL_OUT), out = swd_way_out(c, exit, THE_WAY_OUT);
            if (out) {
                swd_sound_of_passage(c, t->other);
                swd_comes_out_at(c, t->other, exit, out);
                vector in = swd_way_in(c, hotel, holder);
                swd_goes_into(c, passage, &in, 515);
            }
            swd_passes(c, passage);
        }
    }
    c->r[0] = 0;
}

/* 0x8C096DA0: the station for shields */
PORT(8c096da0) {
    ENTER(0x8c096da0u);
    FRAME(20);
    static const struct station_costs costs = {0, 0, 0, 0};
    uint32_t station = c->r[4], message = c->r[5];
    if (message == BEGIN) swd_begin_station(c, station, 0);
    c->r[0] = (uint32_t)swd_usual_station(c, station, message, c->r[6], 0, 0, costs);
}

/* ---- the skyhopper --------------------------------------------------------------------------------------------------------------------- */

/* It flies from one platform to another, and stands there for 24 seconds. As long as it does, there is energy for vehicles. */
struct skyhopper {
    struct object is;                               /* `what`: below; as long as it stands, its place holds an angle */
    uint32_t unknown_a8;
    int32_t goal;                                   /* the number of its platform's example, */
    uint32_t unknown_b0;
    vector to;                                      /* and where that is */
    uint32_t unknown_c0[20];
    float angle;                                    /* how it shall stand there */
    uint32_t left, right;                           /* its wings: objects */
    int32_t ticks;                                  /* until it does something else */
    struct stepper way[4], rest[4];                 /* x, y, z and how it is turned, in two parts */
};
_Static_assert(sizeof(struct skyhopper) == 416 && offsetof(struct skyhopper, way) == 0x120, "a skyhopper");
enum { CROSSES, GOES, FLIES_ON, TURNS, LANDS, IS_THERE, TAKES_OFF = 7, HAS_NOT_BEGUN = 255 };
enum { FIRST_PLATFORM = 768, PLATFORMS = 3 };                   /* examples; those three farther on are above them */
enum { A_FLAME = 3, ANOTHER_FLAME, A_RAMP };                    /* numbers of its parts; 1 and 2 are the wings */
#define WINGS_OPEN 24576.0f

/* 0x8C0975A0: to another platform in two arcs, and 0x8C097800: straight ahead, while it turns */
static void plan_arcs(kr_ctx *c, struct skyhopper *s, const vector *to) {
    ENTER(0x8c0975a0u);
    FRAME(208);
    const vector at = *PLACE_IN(&s->is.at);
    vector d = {to->x - at.x, to->y - at.y, to->z - at.z}, ahead;
    swd_direction(c, &d, &ahead);
    point middle = {d.z * 0.25f + (d.x * 0.5f + at.x), d.x * 0.25f + (d.z * 0.5f + at.z)};
    float angle = (float)swd_angle(c, d.x, d.z);
    struct both way[4] = {{at.x, middle.x}, {at.y, at.y}, {at.z, middle.z}, {s->is.angles.y, angle}};
    struct both speed[4] = {{0.0f, ahead.x * 83.81999f}, {0.0f, 0.0f}, {0.0f, ahead.z * 83.81999f}, {0.0f, 0.0f}};
    swd_begin_steps(c, way, speed, 4, s->way, 0.0033333334f);
    struct both rest[4] = {{middle.x, to->x}, {at.y, to->y}, {middle.z, to->z},
                           {angle, (float)swd_angle(c, to->x - middle.x, to->z - middle.z)}};
    struct both slows[4] = {{ahead.x * 83.81999f, 0.0f}, {0.0f, 0.0f}, {ahead.z * 83.81999f, 0.0f}, {0.0f, 0.0f}};
    swd_begin_steps(c, rest, slows, 4, s->rest, 0.0033333334f);
    s->ticks = 300;
}
PORT(8c0975a0) { plan_arcs(c, EDIT(struct skyhopper, c->r[4]), VIEW(vector, c->r[5])); }
static void plan_line(kr_ctx *c, struct skyhopper *s, const vector *to, int32_t ticks, float angle) {
    ENTER(0x8c097800u);
    FRAME(128);
    const vector *at = PLACE_IN(&s->is.at);
    vector d = {to->x - at->x, to->y - at->y, to->z - at->z};
    float turned = s->is.angles.y, by = (float)(int16_t)whole((float)whole(angle) - turned);
    swd_direction(c, &d, &d);
    struct both way[4] = {{at->x, to->x}, {at->y, to->y}, {at->z, to->z}, {turned, by + turned}};
    static const struct both still[4];
    swd_begin_steps(c, way, still, 4, s->way, 1.0f / (float)ticks);
    s->ticks = ticks;
}
PORT(8c097800) { plan_line(c, EDIT(struct skyhopper, c->r[4]), VIEW(vector, c->r[5]), (int32_t)c->r[6], kr_f(c, 4)); }

static void follow(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s, struct stepper *way) {
    swd_step(c, 4, way);
    *swd_at(skyhopper) = (vector){way[0].at, way[1].at, way[2].at};
    s->is.angles.y = (float)whole(way[3].at);
    swd_turn_in_place(c, skyhopper);
}
static void burn(kr_ctx *c, uint32_t skyhopper, int on, unsigned each) {
    for (uint32_t part = VIEW(struct object, skyhopper)->child; part;) {
        struct object *p = EDIT(struct object, part);
        if (p->number == A_FLAME || p->number == ANOTHER_FLAME) {
            if (p->number == A_FLAME && on) {
                swd_begin_movement(c, part, 0);
                swd_moves_now(c, part);
            } else if (p->number == A_FLAME) {
                swd_moves_no_more(c, part);
            }
            if (on) p->flags &= ~(uint32_t)(UNSEEN | GONE);
            else p->flags |= UNSEEN | GONE;
        } else if (p->number == A_RAMP && VIEW(struct object, skyhopper)->what == LANDS) {
            p->flags &= ~(uint32_t)(UNSEEN | GONE);
        }
        part = p->sibling;
        if (part) SPEND(each);
    }
}
static void turn_wings(kr_ctx *c, struct skyhopper *s, float by) {
    float *left = &EDIT(struct object, s->left)->angles.z, *right = &EDIT(struct object, s->right)->angles.z;
    if (by > 0.0f) {
        if (*left > WINGS_OPEN) return;
        *left = *left + by > WINGS_OPEN ? WINGS_OPEN : *left + by;
        *right = -WINGS_OPEN > *right - by ? -WINGS_OPEN : *right - by;
    } else {
        if (0.0f > *left) return;
        *left = 0.0f > *left + by ? 0.0f : *left + by;
        *right = *right - by > 0.0f ? 0.0f : *right - by;
    }
    swd_turn_in_place(c, s->left);
    swd_turn_in_place(c, s->right);
}
static void sound_near_ground(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s, float pitch) {
    swd_set_pitch(c, s->is.sound, pitch);
    swd_set_volume(c, s->is.sound, (float)s->ticks * 0.0020833334f + 0.5f);
    follow(c, skyhopper, s, s->way);
}
/* The object that gives energy there has the same number. */
static void tell_station(kr_ctx *c, const struct skyhopper *s, uint32_t is_there) {
    uint32_t station = swd_numbered_in_tree(c, s->goal);
    if (station) swd_send(c, station, SPECIAL, is_there);
}
static void leave(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s) {         /* It is high enough, and has crossed over. */
    int32_t goal = s->goal + (swd_random(c) & 1) + 1;
    if (goal >= FIRST_PLATFORM + PLATFORMS) goal -= PLATFORMS;
    s->goal = goal;
    const struct object *e = VIEW(struct object, swd_numbered(c, EXAMPLES, goal, 0));
    s->to = *PLACE_IN(&e->at);
    s->angle = e->angles.y;
    vector *at = swd_at(skyhopper), d = {s->to.x - at->x, 0.0f, s->to.z - at->z};
    s->is.angles.y = (float)swd_angle(c, d.z * 0.5f + d.x, d.x * 0.5f + d.z);
    vector to = {s->to.x, at->y, s->to.z};
    plan_arcs(c, s, &to);
    s->is.what = GOES;
    swd_is_not_told(c, skyhopper);
    swd_set_timer(c, skyhopper, 60);
    swd_turn_in_place(c, skyhopper);
}
static void bob(uint32_t skyhopper, struct skyhopper *s) {
    int32_t *angle = EDIT(int32_t, own_place_address(skyhopper));
    *angle += 546;
    swd_at(skyhopper)->y = 0.078125f * kr_turn_sine((uint32_t)whole((float)*angle)) + s->to.y;
}
static void land(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s) {
    turn_wings(c, s, 136.0f);
    if (--s->ticks > 0) {
        sound_near_ground(c, skyhopper, s, (float)s->ticks * 0.0052083335f + 0.25f);
        return;
    }
    tell_station(c, s, 1);
    burn(c, skyhopper, 0, 41);
    s->is.what = IS_THERE;
    swd_set_timer(c, skyhopper, 1440);
    *EDIT(int32_t, own_place_address(skyhopper)) = 0;
    swd_stop_sound(c, s->is.sound);
    bob(skyhopper, s);
}
static void fly(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s) {
    switch (s->is.what) {
    case CROSSES:
        if (--s->ticks > 0) follow(c, skyhopper, s, s->way);
        else leave(c, skyhopper, s);
        break;
    case GOES:
        if (--s->ticks > 0) {
            follow(c, skyhopper, s, s->way);
            break;
        }
        s->ticks = 240;                            /* The other arc takes 300, but it begins to turn before that. */
        s->is.what = FLIES_ON;
        /* fall through */
    case FLIES_ON:
        if (--s->ticks > 0) {
            follow(c, skyhopper, s, s->rest);
        } else {
            struct both turn = {s->rest[3].at, s->angle};
            static const struct both still;
            swd_begin_steps(c, &turn, &still, 1, &s->rest[3], 0.016666668f);
            s->is.what = TURNS;
            s->ticks = 60;
        }
        break;
    case TURNS:
        if (--s->ticks > 0) {
            follow(c, skyhopper, s, s->rest);
            break;
        }
        s->ticks = 240;
        s->is.what = LANDS;
        plan_line(c, s, &s->to, 240, s->rest[3].at);
        burn(c, skyhopper, 1, 24);
        s->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(skyhopper), 3, FOLLOWS | IS_MOVED, place_address(skyhopper));
        /* fall through */
    case LANDS:
        land(c, skyhopper, s);
        break;
    case IS_THERE:
        bob(skyhopper, s);
        break;
    case TAKES_OFF:
        turn_wings(c, s, -121.0f);
        if (--s->ticks > 0) {
            sound_near_ground(c, skyhopper, s, 1.5f - (float)s->ticks * 0.0052083335f);
            break;
        }
        s->is.what = CROSSES;
        burn(c, skyhopper, 0, 19);
        swd_stop_sound(c, s->is.sound);
        plan_line(c, s, &s->to, 360, s->is.angles.y);
        break;
    }
}
static void take_off(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s) {
    s->is.what = TAKES_OFF;
    s->is.flags |= BOUNDS_HANG_ON;
    s->unknown_a8 = 1;
    burn(c, skyhopper, 1, 24);
    s->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(skyhopper), 3, FOLLOWS | IS_MOVED, place_address(skyhopper));
    int32_t above = s->goal + (swd_random(c) & 1) + 1 + PLATFORMS;
    if (above >= FIRST_PLATFORM + 2 * PLATFORMS) above -= PLATFORMS;
    const vector *there = PLACE_IN(&VIEW(struct object, swd_numbered(c, EXAMPLES, above, 0))->at), *at = swd_at(skyhopper);
    float angle = (float)swd_angle(c, there->x - at->x, there->z - at->z);
    vector up = {at->x, there->y, at->z};
    s->to = *there;
    plan_line(c, s, &up, 240, angle);
}
static void begin_skyhopper(kr_ctx *c, uint32_t skyhopper, struct skyhopper *s) {
    s->is.flags = (s->is.flags & ~(uint32_t)(MOVES | GONE)) | IS_TOLD | NOT_WITH_TREE;
    s->is.what = HAS_NOT_BEGUN;
    s->goal = FIRST_PLATFORM;
    s->to = *swd_at(skyhopper);
    s->to.y -= 7.5f;
    swd_set_timer(c, skyhopper, 0);
    for (uint32_t part = s->is.child; part;) {
        struct object *p = EDIT(struct object, part);
        if (p->number == 1) s->left = part;
        else if (p->number == 2) s->right = part;
        else if (p->number >= A_FLAME && p->number <= A_RAMP) {
            if (p->number != A_FLAME) p->kind = A_WEAPON;
            p->flags = (p->flags & MOVES) | UNSEEN | GONE;
        }
        part = p->sibling;
        if (part) SPEND(52);
    }
}
/* 0x8C097900 */
static int32_t skyhopper(kr_ctx *c, uint32_t skyhopper, uint32_t message, uint32_t argument) {
    ENTER(0x8c097900u);
    FRAME(112);
    if (message == HOW_LARGE) return sizeof(struct skyhopper);
    struct skyhopper *s = EDIT(struct skyhopper, skyhopper);
    if (message == TICK) {
        fly(c, skyhopper, s);
    } else if (message == BEGIN) {
        begin_skyhopper(c, skyhopper, s);
    } else if (message == TIME_IS_UP) {
        if (s->is.what == GOES) {
            swd_is_told_now(c, skyhopper);
        } else if (s->is.what == IS_THERE) {
            tell_station(c, s, 0);
            take_off(c, skyhopper, s);
        } else if (s->is.what == HAS_NOT_BEGUN) {
            take_off(c, skyhopper, s);
        } else if (s->is.what != CROSSES) {
            SPEND(37);
        }
    } else if (message == TOUCHES) {               /* what is under it when it lands */
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (other->kind != A_VEHICLE) SPEND(17);
        else if (VIEW(struct bounds, t->bounds)->how != 4) SPEND(23);
        else swd_hit_somewhere(c, t->other, other->number < 0 ? -3 : -2, 1);
    }
    return 0;
}
PORT(8c097900) { c->r[0] = (uint32_t)skyhopper(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0982C0: the control tower. Who drives up to it sends the skyhopper away. */
enum { THE_SKYHOPPER = 33 };                                    /* its number */
PORT(8c0982c0) {
    ENTER(0x8c0982c0u);
    FRAME(84);
    uint32_t tower = c->r[4], message = c->r[5], argument = c->r[6];
    if (message == HURT) {
        swd_hurt(c, tower, argument);
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) {
            if (other->kind == A_SHOT) swd_hurt(c, t->part, (uint16_t)other->strength);
        } else if (other->kind == A_VEHICLE) {
            uint32_t skyhopper = swd_numbered(c, ALL, THE_SKYHOPPER, 0);
            if (skyhopper && VIEW(struct object, skyhopper)->what == IS_THERE) {
                swd_play(c, SOUNDS_OF(tower), 4, 0, place_address(tower));
                swd_set_timer(c, skyhopper, 0);
            }
        }
    } else if (message == BEGIN) {
        for (uint32_t part = VIEW(struct object, tower)->child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number == 1) {
                p->kind = A_WEAPON;
                SPEND(24);
                break;
            }
            part = p->child;
            if (part) SPEND(8);
        }
    }
    c->r[0] = 0;
}

/* 0x8C0988A0: the station on a platform. The skyhopper tells it when it comes and goes. */
static void open_platform(kr_ctx *c, struct station *s, uint32_t is_there) {
    int open = is_there && *VIEW(uint32_t, OPTIONS) & OPTION_STATIONS;
    s->left = s->full = open ? 200 : 0;
    if (open) s->is.flags &= ~(uint32_t)GONE;
    else s->is.flags |= GONE;
    if (!s->is.others[0]) {
        SPEND(open ? 38 : 21);
        return;
    }
    uint32_t *flags = &EDIT(struct object, s->is.others[0])->flags;             /* where the computer's vehicles find it */
    if (open) *flags |= CAN_BE_SEEN;
    else *flags &= ~(uint32_t)CAN_BE_SEEN;
}
static int32_t platform(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c0988a0u);
    FRAME(36);
    static const struct station_costs costs = {.same = 38, .burst = 17, .used = 17, .other = 23};
    struct station *s = message == HOW_LARGE ? NULL : EDIT(struct station, station);
    if (message == BEGIN) {
        swd_begin_station(c, station, 1);
        for (uint32_t part = s->is.child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number) {
                p->kind = A_WEAPON;
                s->is.place = *VIEW(vector, swd_place_in_world(c, part));
            }
            part = p->sibling;
            if (part) SPEND(24);
        }
        s->is.others[0] = swd_example_of_station(c, station, 1);
        s->is.flags |= MOVES | GONE;
        swd_send(c, station, SPECIAL, 0);
        s->shown = 0;
        swd_begin_movement(c, station, 0);
        return 0;
    }
    if (message == SPECIAL) {
        open_platform(c, s, argument);
        return 0;
    }
    if (message == WRECKED && !argument) {
        swd_end_station(c, station);
        EDIT(struct object, s->is.others[0])->flags |= CAN_BE_SEEN;
        return 0;
    }
    return swd_usual_station(c, station, message, argument, 1, 0, costs);
}
PORT(8c0988a0) { c->r[0] = (uint32_t)platform(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the cantina ------------------------------------------------------------------------------------------------------------------------ */

/* Who hits it harder and harder is fired at out of one of its doors. How much it still takes until then is kept where its place would
 * be; others[0] is at whom it fires, and others[1] the door. */
enum { FIRES = 1, DOORS = 4, SHOTS = 4 };                       /* `what`; `phase`: how many shots are left */
#define PATIENCE 50.0f
/* 0x8C098400 */
static void get_angry(kr_ctx *c, uint32_t cantina) {
    ENTER(0x8c098400u);
    FRAME(116);
    struct object *o = EDIT(struct object, cantina);
    uint32_t target = swd_nearest_vehicle(c, PLACE_IN(&o->at), 31.25f, 36);
    o->others[0] = target;
    if (!target) return;
    o->others[1] = 0;
    for (uint32_t i = 0; i < DOORS; i++) {
        if (i) SPEND(56);
        uint32_t door = swd_mark_on(c, cantina, 0x8000u + i);
        if (!door) continue;
        matrix m;
        vector there;
        swd_piece_in_world(c, &m, cantina, door);
        swd_place_back(c, &m, &VIEW(struct object, target)->place, &there);
        if (!(there.z > 0.0f) || fabsf(there.x) > fabsf(there.z)) continue;
        o->what = FIRES;
        o->others[1] = door;
        swd_set_timer(c, cantina, 1);
        o->phase = SHOTS;
        break;
    }
}
PORT(8c098400) { get_angry(c, c->r[4]); }
static void fire_out(kr_ctx *c, uint32_t cantina, struct object *o) {
    uint32_t shot = swd_make(c, THE_KIT, 59, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, shot);
    matrix door;
    vector to;
    swd_piece_in_world(c, &door, cantina, o->others[1]);
    swd_copy_blocks(c, &door, &door, 4);
    swd_place_back(c, &door, &VIEW(struct object, o->others[0])->place, &to);
    if (fabsf(to.x) > fabsf(to.z)) to.x = to.x > 0.0f ? fabsf(to.z) : -fabsf(to.z);         /* no farther to the side */
    swd_turn(c, &door, &to, &to);
    swd_direction(c, &to, &to);
    swd_face(c, &s->is.at, &to);
    *swd_at(shot) = *PLACE_IN(&door);
    s->owner = cantina;
    s->is.number = o->number;
    s->is.kind = A_SHOT;
    s->is.what = 0;
    s->is.place = *PLACE_IN(&s->is.at);
    s->is.flags = STAYS | IS_TOLD | MOVES;
    s->is.strength = 20;
    s->is.method = GUN_SHOT;
    s->flies = (vector){s->is.at.m[8] * 0.5f, s->is.at.m[9] * 0.5f - 0.0078125f, s->is.at.m[10] * 0.5f};
    s->left = 90;
    swd_enter_lists(c, shot);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 40, 10, own_place_address(shot));
    swd_play(c, SOUNDS_OF(cantina), 2, 0, place_address(cantina));
    if (--o->phase) swd_set_timer(c, cantina, (uint32_t)(swd_random(c) * 5 / 32768 + 10));
    else o->what = 0;
}
static void hurt_cantina(kr_ctx *c, uint32_t cantina, struct object *o, int32_t by) {
    int32_t most = 5;
    if (o->what != FIRES) {
        float *patience = &o->place.x;
        *patience -= (float)by;
        if (!(*patience > 0.0f)) {
            get_angry(c, cantina);
            *patience = PATIENCE;
            most = 50;
        }
    }
    swd_hurt(c, cantina, (uint32_t)(by > most ? most : by));
}
/* 0x8C098540 */
static int32_t cantina(kr_ctx *c, uint32_t cantina, uint32_t message, uint32_t argument) {
    ENTER(0x8c098540u);
    FRAME(136);
    struct object *o = EDIT(struct object, cantina);
    switch (message) {
    case BEGIN:
        if (!(o->flags & MOVES) && swd_has_movement(c, cantina)) o->flags |= MOVES;
        o->sound = (uint8_t)swd_play(c, SOUNDS_OF(cantina), 1, GOES_ON | ONLY_WHILE_HEARD | ENDS_AT_32, place_address(cantina));
        o->place.x = PATIENCE;
        break;
    case TIME_IS_UP:
        if (o->what == FIRES) fire_out(c, cantina, o);
        else SPEND(12);
        break;
    case TOUCHES: {
        const struct object *other = VIEW(struct object, VIEW(struct contact, argument)->other);
        if (other->kind == A_SHOT) hurt_cantina(c, cantina, o, (uint16_t)other->strength);
        break;
    }
    case HURT:
        hurt_cantina(c, cantina, o, (int32_t)argument);
        break;
    case WRECKED:
        if (argument) {
            swd_stop_sound(c, o->sound);
            o->sound = 0;
        } else {
            SPEND(10);
        }
        break;
    default:
        ENTER(0x8c079180u);
    }
    return 0;
}
PORT(8c098540) { c->r[0] = (uint32_t)cantina(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the engines ------------------------------------------------------------------------------------------------------------------------ */

struct engine {
    struct object is;                               /* `what`: below */
    uint32_t target;                                /* the vehicle it comes down on */
    float thrust;
    vector speed;
    float turns_x, turns_y;                         /* angles a tick */
    uint32_t unknown;
};
_Static_assert(sizeof(struct engine) == 200 && offsetof(struct engine, turns_x) == 0xBC, "an engine");
enum { WAITS, GETS_LOOSE, FLIES_UP, COMES_DOWN, IS_WRECK = 5 };
#define FASTEST 0.6984999f

/* 0x8C098B40: any vehicle that has not burst. If there is none, what comes back is no object. */
static uint32_t any_vehicle(kr_ctx *c) {
    ENTER(0x8c098b40u);
    FRAME(16);
    int32_t count = 0;
    EACH_NODE(node, ALL, 15) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind == A_VEHICLE && o->strength) count++;
    }
    uint32_t found = (uint32_t)swd_random(c);
    int32_t which = (int32_t)found * count / 32768;
    EACH_NODE(node, ALL, 21) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        found = o->kind;
        if (o->kind != A_VEHICLE || !o->strength) continue;
        found = THING_AT(node);
        if (which-- == 0) break;
    }
    return found;
}
PORT(8c098b40) { c->r[0] = any_vehicle(c); }

static void go_on(uint32_t engine, struct engine *e) {
    e->is.place.x += e->speed.x;
    e->is.place.y += e->speed.y;
    e->is.place.z += e->speed.z;
    *swd_at(engine) = e->is.place;
}
static void get_loose(kr_ctx *c, uint32_t engine, struct engine *e) {
    e->thrust += (float)swd_random(c) * 2.3685027e-08f + 0.0017462497f;
    float pitch = 5.368648f * e->thrust;
    swd_set_pitch(c, e->is.sound, 0.25f > pitch ? 0.25f : pitch > 2.0f ? 2.0f : pitch);
    const float *ahead = &e->is.at.m[8];
    vector *v = &e->speed;
    v->x = (ahead[0] * e->thrust - v->x * 0.03125f) + v->x;
    v->y = v->y + (ahead[1] * e->thrust * 0.5f - v->y * 0.03125f);
    v->z = v->z + (ahead[2] * e->thrust - v->z * 0.03125f);
    *v = (vector){within(v->x, FASTEST), within(v->y, FASTEST), within(v->z, FASTEST)};
    go_on(engine, e);
    e->turns_y += (float)swd_random(c) * 0.00048828125f + 24.0f;
    e->turns_x += 2.0f;
    e->turns_y = within(e->turns_y, 4096.0f);
    e->is.angles.y = swd_turned(e->is.angles.y + (float)whole(e->turns_y));
    e->turns_x = within(e->turns_x, 128.0f);
    e->is.angles.x = swd_turned(e->is.angles.x + (float)whole(e->turns_x));
}
static void fly_up(kr_ctx *c, uint32_t engine, struct engine *e) {
    vector *v = &e->speed;
    v->x -= v->x * 0.03125f;
    v->y = within(e->is.at.m[9] * e->thrust + v->y, FASTEST);
    v->z -= v->z * 0.03125f;
    go_on(engine, e);
    if (-77.03125f > e->is.place.y) {
        e->target = any_vehicle(c);
        e->is.angles.x = -16384.0f;
        *v = (vector){0.0f, 0.5587999f, 0.0f};
        e->is.what = COMES_DOWN;
        return;
    }
    e->turns_y -= 0.0625f * e->turns_y;
    e->is.angles.y = swd_turned(e->is.angles.y + (float)whole(e->turns_y));
    e->turns_x = within(e->turns_x, 128.0f);
    float angle = e->is.angles.x + (float)whole(e->turns_x);
    e->is.angles.x = 16384.0f > angle ? angle : 16384.0f;
}
/* It gets faster that way as long as it would take more than four ticks to get there. */
static float faster_to(float speed, float away) {
    const float by = 0.006984999f;
    if (0.0f > away) {
        if (!(0.0f > speed)) return speed + (-by - 0.25f * speed);
        return 4.0f * speed > away ? speed - by : speed;
    }
    if (0.0f > speed) return speed + (by - 0.25f * speed);
    return away > 4.0f * speed ? speed + by : speed;
}
static void crash(kr_ctx *c) { swd_quake(c, -341.33334f, 17.066668f); }
static int32_t come_down(kr_ctx *c, uint32_t engine, struct engine *e) {
    const vector *target = &VIEW(struct object, e->target)->place;
    vector *at = swd_at(engine);
    vector away = {target->x - at->x, 0.0f, target->z - at->z};
    e->speed.x = faster_to(e->speed.x, away.x);
    e->speed.z = faster_to(e->speed.z, away.z);
    go_on(engine, e);
    float ground = swd_height_at(c, e->is.place.x, e->is.place.z);
    if (!(e->is.place.y > ground - e->is.radius)) return 0;
    crash(c);
    swd_lay_roads(c, at->x, at->z, 2.0f);
    swd_is_not_told(c, engine);
    at->y = ground;
    swd_burst(c, place_address(engine), 118, 100);
    swd_leave_wreck(c, engine);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 62, 0, 0);
    return -1;
}
static void start_engine(kr_ctx *c, uint32_t engine, struct engine *e) {
    uint32_t mark = swd_mark_on(c, engine, 0x8000u);
    uint32_t flame = mark ? swd_make(c, e->is.kit, 23, sizeof(struct object), WITH_MOVEMENT) : 0;
    if (flame) {
        struct object *f = EDIT(struct object, flame);
        swd_matrix_of(c, &f->at, mark);
        f->kind = A_WEAPON;
        swd_hang_on_piece(c, engine, mark, flame);
        swd_moves_now(c, flame);
        e->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(engine), 3, FOLLOWS | IS_MOVED, place_address(engine));
        swd_set_pitch(c, e->is.sound, 0.25f);
    }
    swd_is_told_now(c, engine);
    swd_set_timer(c, engine, 180);
    e->is.place = *swd_at(engine);
    e->is.what = GETS_LOOSE;
}
static int32_t engine_hits(kr_ctx *c, uint32_t engine, struct engine *e, const struct contact *t) {
    uint32_t other = t->other;
    const struct object *o = VIEW(struct object, other);
    if (o->kind == A_WEAPON || o->kind == A_SHOT) {
        SPEND(71);
        return 0;
    }
    if (o->kind == A_VEHICLE) {
        vector push = {0.0f, e->speed.y * 0.5f, 0.0f};
        uint32_t touch = IN_FRAME(92);
        swd_find_touch_of_other(c, engine, t, touch);
        vector place = VIEW(struct touch, touch)->place;
        place = (vector){place.x * 0.5f, place.y * 0.5f, place.z * 0.5f};
        swd_place(c, &o->at, &place, &place);
        swd_push_in_world(c, other, &push, &place);
        swd_hit_somewhere(c, other, -100, 0);
        if (o->number < 0) swd_flash(c, place_address(other), 0x20808080u);
    } else if (e->is.what < COMES_DOWN) {
        return 0;
    }
    crash(c);
    swd_is_not_told(c, engine);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 62, 0, 0);
    swd_leave_wreck(c, engine);
    return -1;
}
/* 0x8C098BE0 */
static int32_t engine(kr_ctx *c, uint32_t engine, uint32_t message, uint32_t argument) {
    ENTER(0x8c098be0u);
    FRAME(204);
    struct engine *e = EDIT(struct engine, engine);
    switch (message) {
    case TICK:
        if (e->is.what == GETS_LOOSE) get_loose(c, engine, e);
        else if (e->is.what == FLIES_UP) fly_up(c, engine, e);
        else if (e->is.what == COMES_DOWN) return come_down(c, engine, e);
        else break;
        swd_turn_in_place(c, engine);
        break;
    case TIME_IS_UP:
        if (e->is.what == WAITS) {
            start_engine(c, engine, e);
        } else if (e->is.what == GETS_LOOSE) {
            e->is.what = FLIES_UP;
        } else if (e->is.what == IS_WRECK) {
            swd_delete_anywhere(c, engine);
            return -1;
        }
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        if (t->part != engine) return swd_send(c, t->part, TOUCHES, argument);
        return engine_hits(c, engine, e, t);
    }
    case END:
        swd_stop_sound(c, e->is.sound);
        break;
    case WRECKED:
        if (argument) {
            swd_delete_anywhere(c, engine);
            return -1;
        }
        SPEND(17);
        break;
    }
    return 0;
}
PORT(8c098be0) { c->r[0] = (uint32_t)engine(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0995E0: what the two hang on. When it is shot away they start, one after the other. */
PORT(8c0995e0) {
    ENTER(0x8c0995e0u);
    FRAME(36);
    uint32_t junk = c->r[4], message = c->r[5], argument = c->r[6];
    if (message != WRECKED) {
        swd_usual_target(c, junk, message, argument);
    } else if (argument) {
        for (int32_t i = 0; i < 2; i++) {
            if (i) SPEND(64);
            uint32_t engine = swd_resize(c, swd_let_go(c, swd_part(c, junk, i + 1)), sizeof(struct engine));
            struct engine *e = EDIT(struct engine, engine);
            e->is.method = 0x8C098BE0u;
            e->is.kind = 4;
            e->is.flags &= ~(uint32_t)GONE;
            e->is.what = WAITS;
            swd_angles_of(c, &e->is.at, &e->is.angles);
            e->thrust = e->turns_x = e->turns_y = 0.0f;
            e->speed = (vector){0.0f, 0.0f, 0.0f};
            e->unknown = 0;
            swd_enter_lists(c, engine);
            swd_set_timer(c, engine, i ? 60 : 1);
        }
    }
    c->r[0] = 0;
}

/* 0x8C099760: a wall. When it is gone, the ground there becomes what another part of the map is. */
enum { WHERE_IT_IS = 1024, WHAT_IT_BECOMES };                   /* areas */
PORT(8c099760) {
    ENTER(0x8c099760u);
    FRAME(16);
    uint32_t wall = c->r[4], message = c->r[5], argument = c->r[6];
    if (message != WRECKED) {
        swd_usual_target(c, wall, message, argument);
    } else if (argument) {
        uint32_t from = swd_area_numbered(c, WHAT_IT_BECOMES), to = swd_area_numbered(c, WHERE_IT_IS);
        swd_copy_ground(c, AREA_AT(to), AREA_AT(from));
        if (to) swd_set_ways(c, VIEW(struct area, AREA_AT(to)), OPEN_WAY);
    }
    c->r[0] = 0;
}
