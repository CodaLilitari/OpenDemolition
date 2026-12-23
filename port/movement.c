/* OpenDemolition's port: how things move by themselves.
 *
 * The records of a movement say at which time an object is where, turned how, how large, or which
 * picture a part of its model shows. The last one leads back to an earlier one, and then the object, or
 * the first of those it hangs on that has a method, is told so. Some objects jump from one record to
 * the next, others go smoothly.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"

#define VIEW_WIDTH  0x8C20C038u                     /* uint32_t */

enum {                                              /* what a record has, in this order */
    ANGLES = 1, PLACE = 2, ZOOM = 4, STEP = 8, PICTURES = 16, SIZE = 32, POINTS = 64,
    AGAIN = 0x4000                                  /* it was reached by going back */
};
#define OWN_POINTS 16u                              /* flag of a model */

static int16_t passed(const struct object *o, float now) { return (int16_t)(whole(now) - o->since); }

/* The end of a movement: tells the object or the first above it that has a method. Below 0, that is all. */
static int32_t tell_end(kr_ctx *c, uint32_t object, unsigned cycles) {
    uint32_t who = object;
    while (!VIEW(struct object, who)->method && VIEW(struct object, who)->before) {
        if (who != object) SPEND(cycles);
        uint32_t parent = swd_parent(c, who);
        if (!parent) break;
        who = parent;
    }
    return swd_send(c, who, REACHED, object);
}

/* Which picture some parts of a model have now: pairs, the last of which has its top bit set */
static uint32_t take_pictures(kr_ctx *c, uint32_t model, uint32_t at, unsigned cycles) {
    for (;; at += 4u) {
        uint16_t which = *VIEW(uint16_t, at);
        *EDIT(uint32_t, model + 0x38u + 4u * (which & 0x7FFFu)) = *VIEW(uint16_t, at + 2u);
        if (which & 0x8000) return at + 4u;
        SPEND(cycles);
    }
}

static uint32_t take_points(uint32_t model, uint32_t at, uint32_t *points) {
    uint32_t flags = *VIEW(uint32_t, model + 12u);
    if (!(flags & OWN_POINTS)) *EDIT(uint32_t, model + 12u) = flags | OWN_POINTS;
    *points = at + 4u;
    return at + *VIEW(uint32_t, at) * 12u + 4u;
}

/* 0x8C077240: from record to record */
static int32_t jump(kr_ctx *c, uint32_t object, uint16_t now) {
    ENTER(0x8c077240u);
    FRAME(56);
    struct object *o = EDIT(struct object, object);
    uint32_t at = o->movement, size = 0;
    if (!at || (int16_t)(now - o->since) < *VIEW(int16_t, at)) return 0;
    int moved = 0;
    for (;;) {
        int16_t time = *VIEW(int16_t, at), has = *VIEW(int16_t, at + 2u);
        if (has <= 0) {                             /* It goes on so many halves of a word further back. */
            o->since = (int16_t)(o->since + time);
            o->movement = at + (uint32_t)(has * 2);
            int32_t answer = tell_end(c, object, 13);
            if (answer < 0) return answer;
            at = o->movement;
        } else {
            at += 4u;
            if (has & ANGLES) {
                o->angles = *VIEW(vector, at);
                at += 12u;
            }
            if (has & PLACE) {
                o->place = *VIEW(vector, at);
                at += 12u;
            }
            if (has & ZOOM) {
                o->strength = (int16_t)whole((float)(int32_t)(*VIEW(uint16_t, at) * *VIEW(uint32_t, VIEW_WIDTH)));
                at += 4u;
            }
            if (has & STEP) {
                const vector *by = VIEW(vector, at);
                o->place.x += by->x;
                o->place.y += by->y;
                o->place.z += by->z;
                at += 16u;
            }
            if (has & PICTURES) at = take_pictures(c, o->model, at, 14);
            if (has & SIZE) {
                size = at;
                at += 12u;
            }
            if (has & POINTS) at = take_points(o->model, at, EDIT(uint32_t, o->model + 20u));
            moved |= (has & (ANGLES | PLACE | STEP | SIZE)) != 0;
        }
        if ((int16_t)(now - o->since) < *VIEW(int16_t, at)) break;
        SPEND(203);
    }
    o->movement = at;
    if (!moved) return 0;
    swd_put_in_place(c, object);
    if (size) {
        swd_stretched(c, &o->at, VIEW(vector, size), &o->at);
        o->at.m[15] = VIEW(vector, size)->x;
    }
    return 0;
}
PORT(8c077240) { c->r[0] = (uint32_t)jump(c, c->r[4], (uint16_t)c->r[5]); }

/* The next record becomes the one to go to. Returns what the object says to the end of a movement. */
static int32_t next_key(kr_ctx *c, uint32_t object, struct player *p, uint32_t *next) {
    struct object *o = EDIT(struct object, object);
    uint16_t had = p->to.has;
    uint32_t at = *next;
    int16_t has = *VIEW(int16_t, at + 2u);
    p->from = p->to;
    if (had & 0xC000u) {
        int32_t answer = tell_end(c, object, 12);
        if (answer < 0) return answer;
    }
    if (has <= 0) {
        int16_t time = *VIEW(int16_t, at);
        p->from.time = (int16_t)(p->from.time - time);
        o->since = (int16_t)(o->since + time);
        at += (uint32_t)(has * 2);
        p->next = at;
        has = (int16_t)(*VIEW(int16_t, at + 2u) | AGAIN);
    }
    p->to.time = *VIEW(int16_t, at);
    p->to.has = (uint16_t)has;
    at += 4u;
    if (has & ANGLES) {
        p->to.angles = *VIEW(vector, at);
        at += 12u;
    } else if (had & ANGLES) {
        o->angles = p->from.angles;
    }
    if (has & PLACE) {
        p->to.place = *VIEW(vector, at);
        at += 12u;
    } else if (has & STEP) {
        const vector *by = VIEW(vector, at);
        p->to.place.x += by->x;
        p->to.place.y += by->y;
        p->to.place.z += by->z;
        at += 16u;
    } else if (had & (PLACE | STEP)) {
        o->place = p->from.place;
    }
    if (has & PICTURES) at = take_pictures(c, o->model, at, 15);
    if (has & SIZE) {
        p->to.size = *VIEW(vector, at);
        at += 12u;
    }
    if (has & POINTS) at = take_points(o->model, at, &p->to.points);
    *next = at;
    return 0;
}

/* How much of the way from one record to the next is behind it */
static float part_of_way(const struct object *o, const struct player *p, float now) {
    return ((float)(int16_t)(whole(now) - p->from.time - o->since) + now - (float)whole(now)) /
           (float)(int16_t)(p->to.time - p->from.time);
}
/* Its place, its angles and the points of its model there */
static void between(kr_ctx *c, struct object *o, const struct player *p, float part, unsigned cycles) {
    uint16_t has = p->to.has;
    if (has & (PLACE | STEP)) swd_between(c, &p->from.place, &p->to.place, &o->place, part);
    if (has & ANGLES) swd_between_angles(c, &p->from.angles, &p->to.angles, &o->angles, part);
    if (!(has & POINTS)) return;
    uint32_t model = o->model, points = *VIEW(uint32_t, model + 20u);
    for (int32_t i = 0; i < *VIEW(int32_t, *VIEW(uint32_t, model) + 12u); i++) {
        if (i) SPEND(cycles);
        uint32_t behind = 16u * (uint32_t)i;
        swd_between(c, VIEW(vector, p->from.points + behind), VIEW(vector, p->to.points + behind),
                    EDIT(vector, points + behind), part);
    }
}
static void take_size(kr_ctx *c, struct object *o, const struct player *p, float part) {
    vector size;
    swd_between(c, &p->from.size, &p->to.size, &size, part);
    swd_stretched(c, &o->at, &size, &o->at);
    o->at.m[15] = size.x;
}

/* 0x8C076C80: puts something that moves smoothly where it is at some time between the two records it is at */
void swd_place_between(kr_ctx *c, uint32_t object, float now) {
    ENTER(0x8c076c80u);
    FRAME(60);
    struct object *o = EDIT(struct object, object);
    const struct player *p = VIEW(struct player, o->movement);
    uint16_t has = p->to.has;
    float part = p->to.time == p->from.time ? 0.0f : part_of_way(o, p, now);
    between(c, o, p, part, 16);
    swd_put_in_place(c, object);
    if (has & SIZE) take_size(c, o, p, part);
}
PORT(8c076c80) { swd_place_between(c, c->r[4], kr_f(c, 4)); }

/* 0x8C076DC0: smoothly */
int32_t swd_move_smoothly(kr_ctx *c, uint32_t object, float now) {
    ENTER(0x8c076dc0u);
    FRAME(152);
    struct object *o = EDIT(struct object, object);
    struct player *p = EDIT(struct player, o->movement);
    uint32_t next = p->next;
    if (!next) return 0;
    if (passed(o, now) >= p->to.time) {
        for (;;) {
            int32_t answer = next_key(c, object, p, &next);
            if (answer < 0) return answer;
            if (passed(o, now) < p->to.time) break;
            SPEND(309);
        }
    }
    p->next = next;
    float part = part_of_way(o, p, now);
    between(c, o, p, part, 17);
    uint16_t has = p->to.has;
    if (has & (ANGLES | SIZE)) swd_turn_in_place(c, object);
    if (has & (PLACE | STEP)) memcpy(&o->at.m[12], &o->place, sizeof o->place);
    if (has & SIZE) take_size(c, o, p, part);
    return 0;
}
PORT(8c076dc0) { c->r[0] = (uint32_t)swd_move_smoothly(c, c->r[4], kr_f(c, 4)); }

static int32_t move_one(kr_ctx *c, uint32_t object, float now) {
    return VIEW(struct object, object)->flags & MOVES_SMOOTHLY ? swd_move_smoothly(c, object, now) : jump(c, object, (uint16_t)whole(now));
}

/* 0x8C077480: an object, those beside it and what hangs on them, but for those that are in the list of what moves */
static int32_t move_all(kr_ctx *c, uint32_t object, float now) {
    ENTER(0x8c077480u);
    FRAME(32);
    for (;;) {
        const struct object *o = VIEW(struct object, object);
        uint32_t next = o->sibling;
        if (!(o->flags & MOVES)) {
            int32_t answer = move_one(c, object, now);
            uint32_t child = VIEW(struct object, object)->child;
            if (answer >= 0) answer = child ? move_all(c, child, now) : 0;
            if (answer < -1) return answer;
        }
        if (!next) return 0;
        object = next;
        SPEND(36);
    }
}
PORT(8c077480) { c->r[0] = (uint32_t)move_all(c, c->r[4], kr_f(c, 4)); }

/* 0x8C077520: one from that list, with what hangs on it */
void swd_move_on(kr_ctx *c, uint32_t object, float now) {
    ENTER(0x8c077520u);
    FRAME(12);
    if (move_one(c, object, now) < 0) return;
    uint32_t child = VIEW(struct object, object)->child;
    if (child) move_all(c, child, now);
}
PORT(8c077520) { swd_move_on(c, c->r[4], kr_f(c, 4)); }

/* 0x8C0785E0: all of it */
void swd_move_all(kr_ctx *c, uint32_t frame) {
    ENTER(0x8c0785e0u);
    FRAME(16);
    float now = (float)(frame & 0xFFFFu);
    EACH_NODE(node, MOVING, 11) if (THING_AT(node)) swd_move_on(c, THING_AT(node), now);
}
PORT(8c0785e0) { swd_move_all(c, c->r[4]); }

/* ---- another movement -------------------------------------------------------------------------------------------- */

/* 0x8C072C00: number `which` from the first of an object's piece on, from a time on */
static void begin(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t which, uint32_t time) {
    ENTER(0x8c072c00u);
    struct object *o = EDIT(struct object, object);
    uint32_t first = piece_of(kit, o->piece)->movement, movements = VIEW(struct kit, kit)->movements;
    uint32_t movement = first == NONE ? 0 : movements + *VIEW(uint32_t, movements + ((first + which) & 0xFFFFu) * 4u + 4u);
    int16_t begins = movement ? *VIEW(int16_t, movement) : 0;
    if (o->flags & MOVES_SMOOTHLY) {
        struct player *p = EDIT(struct player, o->movement);
        p->next = movement;
        p->to.time = begins;
        p->to.has = 0;
    } else {
        o->movement = movement;
    }
    o->since = (int16_t)(time - (uint32_t)begins);
}
PORT(8c072c00) { begin(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C072C80: an object, those beside it and what hangs on them, as far as they are from the same kit */
static void begin_all(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t which, uint32_t time) {
    ENTER(0x8c072c80u);
    FRAME(28);
    while (object) {
        const struct object *o = VIEW(struct object, object);
        if (!(o->flags & MOVES)) {
            if (o->kit == kit) begin(c, object, kit, which, time);
            if (o->child) begin_all(c, o->child, kit, which, time);
        }
        object = o->sibling;
        if (object) SPEND(24);
    }
}
PORT(8c072c80) { begin_all(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

static uint32_t now(void) { return (uint32_t)(int32_t)*VIEW(int16_t, CLOCK); }

/* 0x8C072D00 and 0x8C072D20: one alone; 0x8C072D40 and 0x8C072DA0: with what hangs on it */
void swd_begin_again(kr_ctx *c, uint32_t object) {
    ENTER(0x8c072d00u);
    FRAME(4);
    begin(c, object, VIEW(struct object, object)->kit, 0, now());
}
PORT(8c072d00) { swd_begin_again(c, c->r[4]); }
void swd_begin_own_movement(kr_ctx *c, uint32_t object, uint32_t which) {
    ENTER(0x8c072d20u);
    FRAME(4);
    begin(c, object, VIEW(struct object, object)->kit, which, now());
}
PORT(8c072d20) { swd_begin_own_movement(c, c->r[4], c->r[5]); }
void swd_begin_movement(kr_ctx *c, uint32_t object, uint32_t which) {
    ENTER(0x8c072d40u);
    FRAME(20);
    begin(c, object, VIEW(struct object, object)->kit, which, now());
    begin_all(c, VIEW(struct object, object)->child, VIEW(struct object, object)->kit, which, now());
}
PORT(8c072d40) { swd_begin_movement(c, c->r[4], c->r[5]); }
void swd_begin_movement_at(kr_ctx *c, uint32_t object, uint32_t which, uint32_t time) {
    ENTER(0x8c072da0u);
    FRAME(20);
    begin(c, object, VIEW(struct object, object)->kit, which, time);
    begin_all(c, VIEW(struct object, object)->child, VIEW(struct object, object)->kit, which, time);
}
PORT(8c072da0) { swd_begin_movement_at(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C072DE0: what moves smoothly takes so long to get there from where it is */
static void begin_from_here(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t delay) {
    ENTER(0x8c072de0u);
    FRAME(20);
    while (object) {
        const struct object *o = VIEW(struct object, object);
        if (o->kit == kit && o->flags & MOVES_SMOOTHLY) {
            struct key *to = &EDIT(struct player, o->movement)->to;
            to->time = (int16_t)-(int32_t)delay;
            to->has = 0;
            to->angles = o->angles;
            memcpy(&to->unused, &o->since, 4);
            to->place = o->place;
        }
        if (o->child) begin_from_here(c, o->child, kit, delay);
        object = o->sibling;
        if (object) SPEND(48);
    }
}
PORT(8c072de0) { begin_from_here(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C072E80 */
void swd_go_over_to_at(kr_ctx *c, uint32_t object, uint32_t which, uint32_t time, uint32_t delay) {
    ENTER(0x8c072e80u);
    FRAME(12);
    swd_begin_movement_at(c, object, which, time + delay);
    begin_from_here(c, object, VIEW(struct object, object)->kit, delay);
}
void swd_go_over_to(kr_ctx *c, uint32_t object, uint32_t which, uint32_t ticks) { swd_go_over_to_at(c, object, which, now(), ticks); }
PORT(8c072e80) { swd_go_over_to_at(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C072EC0: tells the object as soon as it gets to where it goes now */
void swd_tell_when_there(kr_ctx *c, uint32_t object) {
    ENTER(0x8c072ec0u);
    const struct object *o = VIEW(struct object, object);
    if (o->flags & MOVES_SMOOTHLY) EDIT(struct player, o->movement)->to.has |= AGAIN;
}
PORT(8c072ec0) { swd_tell_when_there(c, c->r[4]); }

uint32_t swd_make_player(kr_ctx *c, uint32_t movement) {
    uint32_t player = swd_allocate(c, sizeof(struct player));
    struct player *p = EDIT(struct player, player);
    p->next = movement;
    p->to.time = *VIEW(int16_t, movement);
    p->to.has = 0;
    return player;
}

/* 0x8C072F40: from now on smoothly; 0x8C072FA0: an object, those beside it and what hangs on them; 0x8C072FE0: one with
 * what hangs on it */
static void smooth(kr_ctx *c, uint32_t object) {
    ENTER(0x8c072f40u);
    FRAME(24);
    struct object *o = EDIT(struct object, object);
    if (!o->movement || o->flags & MOVES_SMOOTHLY) return;
    o->movement = swd_make_player(c, o->movement);
    o->flags |= MOVES_SMOOTHLY;
}
static void smooth_all(kr_ctx *c, uint32_t object) {
    ENTER(0x8c072fa0u);
    FRAME(16);
    while (object) {
        smooth(c, object);
        smooth_all(c, VIEW(struct object, object)->child);
        object = VIEW(struct object, object)->sibling;
        if (object) SPEND(7);
    }
}
PORT(8c072f40) { smooth(c, c->r[4]); }
PORT(8c072fa0) { smooth_all(c, c->r[4]); }
void swd_moves_smoothly(kr_ctx *c, uint32_t object) {
    ENTER(0x8c072fe0u);
    FRAME(8);
    smooth(c, object);
    smooth_all(c, VIEW(struct object, object)->child);
}
PORT(8c072fe0) { swd_moves_smoothly(c, c->r[4]); }

/* 0x8C076C20: which pictures a movement shows one after the other at part `part` of a model, at most `room` */
void swd_textures_of_movement(kr_ctx *c, uint32_t at, uint32_t part, uint32_t result, int32_t room) {
    ENTER(0x8c076c20u);
    int32_t count = 0;
    while (room > count && *VIEW(int16_t, at + 2u) > 0) {
        for (at += 4u;; at += 4u) {
            uint16_t which = *VIEW(uint16_t, at);
            if ((which & 0x7FFFu) == part) *EDIT(uint16_t, result + 2u * (uint32_t)count++) = *VIEW(uint16_t, at + 2u);
            if (which & 0x8000u) break;
            SPEND(17);
        }
        at += 4u;
        if (room > count) SPEND(24);
    }
}
PORT(8c076c20) { swd_textures_of_movement(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* 0x8C06B700: whether an object has a movement, or one beside it, or anything that hangs on them */
int swd_has_movement(kr_ctx *c, uint32_t object) {
    ENTER(0x8c06b700u);
    FRAME(12);
    for (;;) {
        const struct object *o = VIEW(struct object, object);
        if (o->movement || (o->child && swd_has_movement(c, o->child))) return 1;
        object = o->sibling;
        if (!object) return 0;
        SPEND(17);
    }
}
PORT(8c06b700) { c->r[0] = (uint32_t)swd_has_movement(c, c->r[4]); }
