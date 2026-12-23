/* OpenDemolition's port: strength, and what takes it away.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "objects.h"

enum { A_VEHICLE = 2, A_SHOT = 8 };                 /* kinds of objects */

/* 0x8C0790E0: takes `by` from an object's strength. If it has less than that, it becomes something else or bursts, and
 * begins with all of its strength again. Returns whether that was so. */
uint32_t swd_hurt(kr_ctx *c, uint32_t object, uint32_t by) {
    ENTER(0x8c0790e0u);
    FRAME(8);
    struct object *o = EDIT(struct object, object);
    if (o->flags & UNHURT) return 0;
    uint32_t strength = (uint16_t)o->strength;
    if (strength >= by) {
        o->strength = (int16_t)(strength - by);
        return 0;
    }
    o->strength = o->full_strength;
    if (!swd_leave_wreck(c, object)) return 0;
    swd_ask(c, *VIEW(uint32_t, ANNOUNCE), object, DESTROYED, 0);
    return 1;
}
PORT(8c0790e0) { c->r[0] = swd_hurt(c, c->r[4], c->r[5]); }

/* 0x8C079140: what a shot does to a part of an object. The strength of a shot is how much it hurts. */
uint32_t swd_hurt_by_shot(kr_ctx *c, const struct contact *contact) {
    ENTER(0x8c079140u);
    FRAME(4);
    const struct object *other = VIEW(struct object, contact->other_part);
    return other->kind == A_SHOT && swd_hurt(c, contact->part, (uint16_t)other->strength);
}
PORT(8c079140) { c->r[0] = swd_hurt_by_shot(c, VIEW(struct contact, c->r[5])); }

/* 0x8C079180: the method of what only stands there and can be shot */
PORT(8c079180) {
    ENTER(0x8c079180u);
    FRAME(4);
    uint32_t object = c->r[4], message = c->r[5];
    if (message == TOUCHES) swd_hurt_by_shot(c, VIEW(struct contact, c->r[6]));
    else if (message == HURT) swd_hurt(c, object, c->r[6]);
    c->r[0] = 0;
}

/* 0x8C0791E0: the method of what nothing happens to */
PORT(8c0791e0) {
    ENTER(0x8c0791e0u);
    c->r[0] = 0;
}
