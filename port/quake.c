/* OpenDemolition's port: what shakes the players' cameras, all of them or one. It pushes them to one side and the other in
 * turns, 20 times a second, and less every time.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "vehicles.h"

struct quake {
    struct object is;                               /* `what`: 1 when it is over; others[0]: the vehicle, if only one is shaken */
    int32_t last;                                   /* so far they have been pushed, */
    float strength;                                 /* and so far they are now, */
    float less;                                     /* and by so much less each time to the same side */
    uint32_t cameras[4];                            /* those that have been */
};
_Static_assert(offsetof(struct quake, cameras) == 0xB4, "a quake");
#define PUSHED(camera) (*EDIT(float, (camera) + 0xC0u))

static void swing(struct quake *q) {
    q->strength = -q->strength;
    if (!(q->strength > 0.0f)) return;
    q->strength -= q->less;
    if (q->strength > 0.0f) {
        q->less -= 0.03125f * q->less;
    } else {
        q->strength = 0.0f;
        q->is.what = 1;
    }
}

/* From how far they have been pushed to how far they are now. A player can have got another camera since. */
static void push(uint32_t *camera, uint32_t vehicle, int32_t last, int32_t pushed) {
    uint32_t now = vehicle ? VIEW(struct vehicle, vehicle)->camera : 0;
    if (!now) return;
    if (*camera == now) {
        PUSHED(now) += (float)(pushed - last);
        return;
    }
    if (*camera) PUSHED(*camera) -= (float)last;
    PUSHED(now) += (float)pushed;
    *camera = now;
}
static void push_all(kr_ctx *c, uint32_t *cameras, int32_t last, int32_t pushed, unsigned each) {
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(each);
        push(&cameras[i], *VIEW(uint32_t, PLAYERS + 4u * i), last, pushed);
    }
}

static int32_t go_on(kr_ctx *c, uint32_t object) {
    struct quake *q = EDIT(struct quake, object);
    q->last = whole(q->strength);
    if (q->is.what) {
        swd_delete(c, object);
        return -1;
    }
    swd_set_timer(c, object, 3);
    return 0;
}

uint32_t swd_quake(kr_ctx *c, float strength, float less) {
    uint32_t object = swd_make_empty(c, sizeof(struct quake));
    struct quake *q = EDIT(struct quake, object);
    q->is.method = 0x8C07ABE0u;
    q->strength = strength;
    q->less = less;
    swd_set_timer(c, object, 0);
    return object;
}

/* 0x8C07ABE0: the method of one that shakes everybody */
PORT(8c07abe0) {
    ENTER(0x8c07abe0u);
    FRAME(40);
    uint32_t object = c->r[4];
    c->r[0] = 0;
    if (c->r[5] != TIME_IS_UP) return;
    struct quake *q = EDIT(struct quake, object);
    swing(q);
    push_all(c, q->cameras, q->last, whole(q->strength), 48);
    c->r[0] = (uint32_t)go_on(c, object);
}

/* 0x8C07AD20: the method of one that shakes one player. It begins with that player's vehicle. */
PORT(8c07ad20) {
    ENTER(0x8c07ad20u);
    FRAME(4);
    uint32_t object = c->r[4], message = c->r[5], argument = c->r[6];
    struct quake *q = message == HOW_LARGE ? NULL : EDIT(struct quake, object);
    c->r[0] = 0;
    switch (message) {
    case BEGIN:
        q->is.others[0] = argument;
        q->strength = -170.6666717529297f;
        q->less = 8.533333778381348f;
        swd_set_timer(c, object, 0);
        break;
    case TIME_IS_UP:
        swing(q);
        push(&q->cameras[0], q->is.others[0], q->last, whole(q->strength));
        c->r[0] = (uint32_t)go_on(c, object);
        break;
    case HOW_LARGE:
        c->r[0] = offsetof(struct quake, cameras) + 4u;
        break;
    }
}

/* 0x8C09C900: the method of one that shakes everybody more and more for four seconds, and then ever less */
struct growing_quake {
    struct object is;                               /* `what`: 1 when it gets less */
    int32_t times, last;
    float strength, change;
    uint32_t cameras[4];
};
_Static_assert(sizeof(struct growing_quake) == 200, "a quake that gets stronger");
uint32_t swd_growing_quake(kr_ctx *c, float strength, float more) {
    uint32_t object = swd_make_empty(c, sizeof(struct growing_quake));
    struct growing_quake *q = EDIT(struct growing_quake, object);
    q->is.method = 0x8C09C900u;
    q->strength = strength;
    q->change = more;
    swd_set_timer(c, object, 0);
    return object;
}
PORT(8c09c900) {
    ENTER(0x8c09c900u);
    FRAME(36);
    uint32_t object = c->r[4];
    if (c->r[5] != TIME_IS_UP) {
        c->r[0] = 0;
        return;
    }
    struct growing_quake *q = EDIT(struct growing_quake, object);
    int is_over = 0;
    q->strength = -q->strength;
    if (q->is.what == 0) {
        if (q->strength > 0.0f) {
            q->strength += q->change;
            q->change = q->change * 0.03125f + q->change;
        } else if (q->times++ > 23) {
            q->is.what = 1;
            q->strength = 356.17392f;
            q->change = 11.872464f;
        }
    } else if (q->is.what == 1) {
        if (q->strength > 0.0f) {
            q->strength -= q->change;
            if (q->strength > 0.0f) {
                q->change -= 0.015625f * q->change;
            } else {
                q->strength = 0.0f;
                is_over = 1;
            }
        }
    } else {
        c->r[0] = 0;
        return;
    }
    push_all(c, q->cameras, q->last, whole(q->strength), 44);
    if (is_over) {
        swd_delete(c, object);
    } else {
        q->last = whole(q->strength);
        swd_set_timer(c, object, 3);
    }
    c->r[0] = is_over ? 0xFFFFFFFFu : 0;
}
