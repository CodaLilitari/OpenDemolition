/* OpenDemolition's port: the droids that one can hunt.
 *
 * There are two kinds, one that floats and one that walks. Both roam from one place where things are to be found to
 * another, and run away as soon as a player comes near. Whoever rams or shoots one has caught it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "shots.h"

enum { WAITS, ROAMS, FLEES };                       /* what it does. It waits until it is on open ground. */
#define ANYWHERE 0x7F000000u                        /* flags of all places where things are to be found */
#define TOO_NEAR 12.5f                              /* the square of how near a player may come */
#define A_WAY_TAKES 4340u

struct trip { vector goal; float speed; struct way way; };                      /* where it goes */
struct floating {
    struct object is;
    uint32_t head;                                  /* object */
    int32_t looks;                                  /* where to: an angle */
    struct trip trip;
};
struct walking {
    struct object is;
    uint32_t legs;                                  /* the part whose movement is that of the steps */
    struct trip trip;
};
_Static_assert(sizeof(struct floating) == 208 && sizeof(struct walking) == 204, "droids");
#define FOOT_IS_UP TOUCHES_SOMETHING                /* flag of one that walks */

/* 0x8C07BF40: the one that lies most straight away from somebody */
static uint32_t away_from(kr_ctx *c, uint32_t list, uint32_t flags, const vector *place, const vector *other) {
    ENTER(0x8c07bf40u);
    FRAME(80);
    uint32_t result = 0;
    vector away = {place->x - other->x, place->y - other->y, place->z - other->z}, to;
    float most = 0.0f;
    EACH_NODE(node, list, 46) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number < 32 || !(o->flags & flags) || o->flags & (UNSEEN | UNHURT)) continue;
        swd_direction_to(c, &to, place, &o->place);
        float along = to.z * away.z + (to.x * away.x + to.y * away.y);
        if (!(along > most) && result) continue;
        result = THING_AT(node);
        most = along;
    }
    return result;
}
PORT(8c07bf40) { c->r[0] = away_from(c, c->r[4], c->r[5], VIEW(vector, c->r[6]), VIEW(vector, c->r[7])); }

/* ---- both ------------------------------------------------------------------------------------------------------------------ */

static const vector *place_of(uint32_t object) { return PLACE_IN(&VIEW(struct object, object)->at); }
static uint32_t sounds_of(uint32_t droid) { return VIEW(struct kit, VIEW(struct object, droid)->kit)->sounds; }

/* Chooses where to go, twice in four seconds or when it has got there. `floats`: this kind is fast when it flees. */
static void choose(kr_ctx *c, uint32_t droid, uint32_t trip, uint32_t ticks, int floats) {
    struct object *d = EDIT(struct object, droid);
    struct trip *t = EDIT(struct trip, trip);
    if (t->way.state < 0) {
        int32_t chance = swd_random(c);
        uint32_t which = (uint32_t)(chance * (int32_t)swd_count(c, EXAMPLES, ANYWHERE) / 32768);
        t->goal = VIEW(struct object, swd_pick(c, EXAMPLES, ANYWHERE, which))->place;
    }
    if (ticks % 128u && t->way.state >= 0) return;
    uint32_t player = *VIEW(uint32_t, PLAYERS), second = *VIEW(uint32_t, PLAYERS + 4u);
    float distance = swd_distance(c, place_of(player), place_of(droid));
    if (second) {
        float other = swd_distance(c, place_of(second), place_of(droid));
        if (distance > other) {
            player = second;
            distance = other;
        }
    }
    uint32_t place = place_address(droid);
    if (TOO_NEAR > distance) {
        d->what = FLEES;
        if (floats) t->speed = 0.23283329606056213f;
        swd_play(c, sounds_of(droid), floats ? 4 : 3, 0, place);
        t->goal = VIEW(struct object, away_from(c, EXAMPLES, ANYWHERE, place_of(droid), place_of(player)))->place;
    } else {
        d->what = ROAMS;
        if (floats) t->speed = (float)*VIEW(uint8_t, DIFFICULTY) * 0.023283328860998154f + 0.09313331544399261f;
    }
    swd_new_way(c, trip + (uint32_t)offsetof(struct trip, way), place_of(droid), &t->goal, A_WAY_TAKES, 0);
}

/* Moves it for a tick */
static void go(kr_ctx *c, uint32_t droid, uint32_t trip, int floats) {
    struct object *d = EDIT(struct object, droid);
    struct trip *t = EDIT(struct trip, trip);
    uint32_t ticks = *VIEW(uint32_t, FRAMES) - d->phase;
    if (d->what == WAITS) {
        if (swd_way_at(c, d->at.m[12], d->at.m[14])) d->what = ROAMS;
    } else if (d->what <= FLEES) {
        choose(c, droid, trip, ticks, floats);
        float angle = (float)swd_follow_way_in_world(c, droid, trip + (uint32_t)offsetof(struct trip, way), t->speed * 32.0f + 1.0f);
        d->angles.y += within(angle - d->angles.y, 1024.0f);
        swd_turn_in_place(c, droid);
    } else {
        SPEND(floats ? 16 : 15);
    }
    d->at.m[12] = d->place.x = d->at.m[8] * t->speed + d->place.x;
    d->at.m[14] = d->place.z = d->at.m[10] * t->speed + d->place.z;
    d->place.y = swd_height_under(c, droid, &d->place, NULL, NULL);
    d->at.m[13] = floats ? d->place.y - 1.5625f : d->place.y;
}

/* The vehicle that has caught it, by itself or with a shot, or 0. What it costs to find nobody: `nobodys` for a shot, or
 * `other` for something else. */
static uint32_t caught_by(kr_ctx *c, uint32_t contact, uint32_t nobodys, uint32_t other_things) {
    uint32_t other = VIEW(struct contact, contact)->other;
    const struct shot *o = VIEW(struct shot, other);
    if (o->is.kind == A_VEHICLE) return other;
    if (o->is.kind != A_SHOT) {
        SPEND(other_things);
        return 0;
    }
    if (o->is.flags & HAS_OWNER) return o->owner;
    if (o->is.number < 0 && o->is.number >= -4) return *VIEW(uint32_t, PLAYERS + 4u * (uint32_t)~(int32_t)o->is.number);
    SPEND(nobodys);
    return 0;
}

static void begin(kr_ctx *c, uint32_t droid, uint32_t flags) {
    struct object *d = EDIT(struct object, droid);
    d->flags |= flags;
    d->kind = A_DROID;
    d->phase = (uint8_t)swd_random(c);
    d->angles.z = 0.0f;
    d->angles.x = 0.0f;
}
static void end(kr_ctx *c, uint32_t droid, uint32_t trip) {
    swd_stop_sound(c, VIEW(struct object, droid)->sound);
    swd_forget_way(c, trip + (uint32_t)offsetof(struct trip, way));
}

/* ---- 0x8C07C020: the one that floats ----------------------------------------------------------------------------------- */

static int32_t floating(kr_ctx *c, uint32_t droid, uint32_t message, uint32_t argument) {
    ENTER(0x8c07c020u);
    FRAME(48);
    struct floating *f = EDIT(struct floating, droid);
    uint32_t trip = droid + (uint32_t)offsetof(struct floating, trip);
    switch (message) {
    case TICK: {
        go(c, droid, trip, 1);
        if (swd_random(c) % 64 == 0) f->looks = (int16_t)swd_random(c);
        struct object *head = EDIT(struct object, f->head);
        head->angles.y += within((float)f->looks - head->angles.y, 2048.0f);
        if (argument) swd_turn_in_place(c, f->head);
        return 0;
    }
    case BEGIN:
        begin(c, droid, CAN_BE_SEEN | IS_TOLD | MOVES);
        f->is.sound = (uint8_t)swd_play(c, sounds_of(droid), 0, 26, place_address(droid));
        f->trip.way.state = -1;
        f->trip.speed = 0.11641664803028107f;
        f->head = swd_part(c, droid, 1);
        return 0;
    case TOUCHES: {
        uint32_t by = caught_by(c, argument, 34, 43);
        if (!by) return 0;
        swd_flash(c, place_address(droid), 0x4808080u);
        EDIT(struct vehicle, by)->final_blows++;
        swd_leave_wreck(c, droid);
        swd_hide_from_all(c, droid);
        swd_delete_anywhere(c, droid);
        return -2;
    }
    case END:
        end(c, droid, trip);
        return 0;
    case HOW_LARGE:
        return sizeof(struct floating);
    }
    return 0;
}
PORT(8c07c020) { c->r[0] = (uint32_t)floating(c, c->r[4], c->r[5], c->r[6]); }

/* ---- 0x8C07C4E0: the one that walks ------------------------------------------------------------------------------------------ */

static int32_t walking(kr_ctx *c, uint32_t droid, uint32_t message, uint32_t argument) {
    ENTER(0x8c07c4e0u);
    FRAME(44);
    struct walking *w = EDIT(struct walking, droid);
    uint32_t trip = droid + (uint32_t)offsetof(struct walking, trip), place = place_address(droid);
    switch (message) {
    case TICK: {
        go(c, droid, trip, 0);
        if (!w->legs) return 0;
        uint16_t since = (uint16_t)(*VIEW(int16_t, FRAMES) - VIEW(struct object, w->legs)->since);
        int is_up = (w->is.flags & FOOT_IS_UP) != 0;                            /* one foot comes down, then the other */
        if (since > 31 ? !is_up : since <= 11 || is_up) {
            if (since <= 31) SPEND(since <= 11 ? 7 : 11);
            return 0;
        }
        swd_play(c, sounds_of(droid), 1, 0, place);
        w->is.flags ^= FOOT_IS_UP;
        return 0;
    }
    case BEGIN:
        swd_give_flat_shadow(c, droid);
        begin(c, droid, CAN_BE_SEEN | NOT_WITH_TREE | IS_TOLD | HAS_SHADOW | MOVES);
        w->is.since = (int16_t)(*VIEW(int16_t, CLOCK) - swd_random(c) * 40 / 32768);
        w->trip.way.state = -1;
        w->trip.speed = 0.06648438423871994f;
        return 0;
    case TOUCHES: {
        uint32_t by = caught_by(c, argument, 37, 48);
        if (!by) return 0;
        EDIT(struct vehicle, by)->final_blows++;
        swd_hide_from_all(c, droid);
        if (*VIEW(uint32_t, OPTIONS) & OPTION_GUNGANS_BURST) {
            swd_flash(c, place_address(droid), 0x2FFFFFFu);
            swd_play(c, sounds_of(droid), 2, 0x3C0000u, place);
            swd_delete_anywhere(c, droid);
        } else {
            swd_flash(c, place_address(droid), 0x4FFFFFFu);
            swd_leave_wreck(c, droid);
        }
        return -2;
    }
    case REACHED:
        if (w->legs) SPEND(115);
        else w->legs = argument;
        return 0;
    case 9:
        if (!argument) return 0;
        swd_play(c, sounds_of(droid), 2, 0x3C0000u, place);
        swd_delete_anywhere(c, droid);
        return 0;
    case END:
        end(c, droid, trip);
        return 0;
    case HOW_LARGE:
        return sizeof(struct walking);
    }
    return 0;
}
PORT(8c07c4e0) { c->r[0] = (uint32_t)walking(c, c->r[4], c->r[5], c->r[6]); }
