/* OpenDemolition's port: what bumps into what, and what one can stand on.
 *
 * The bounds of an object are a row of boxes and hulls in its own axes. A hull is what lies behind all of
 * its planes. Two objects whose numbers are the same never touch: a shot and who fired it, for one.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"

#include <math.h>

struct box { vector low, high; };
struct plane { vector normal; uint32_t unused; float distance; };
struct bounds {                                     /* one of a row */
    uint16_t kind;                                  /* 0: there are no more */
    uint16_t how;                                   /* of a box; of a hull, how many planes it has */
    union { struct box box; struct plane planes[1]; } is;
};
enum { BOX = 1, HULL = 2 };                         /* kind */
enum { NOT_SOLID = 1, NOT_TOUCHED = 0x8000 };       /* how a box is */
_Static_assert(sizeof(struct box) == 24 && sizeof(struct plane) == 20, "bounds");
#define A_BOX 28u
static uint32_t a_hull(const struct bounds *b) { return 4u + 20u * b->how; }
static const struct plane *plane_of(uint32_t hull, uint32_t i) { return VIEW(struct plane, hull + 4u + 20u * i); }

static vector minus(const vector *a, const vector *b) { return (vector){a->x - b->x, a->y - b->y, a->z - b->z}; }

/* ---- two bounds --------------------------------------------------------------------------------------------- */

/* 0x8C075380: whether a box, seen along the axes of another, is not beside that. Asked both ways, this tells whether two
 * boxes touch, but for a few that only come close corner to corner. */
static int not_beside(kr_ctx *c, const struct box *a, const matrix *of_a, const struct box *b, const matrix *of_b) {
    ENTER(0x8c075380u);
    vector between = minus(PLACE_IN(of_b), PLACE_IN(of_a));
    vector middle = {(b->low.x + b->high.x) * 0.5f, (b->low.y + b->high.y) * 0.5f, (b->low.z + b->high.z) * 0.5f};
    vector half = {(b->high.x - b->low.x) * 0.5f, (b->high.y - b->low.y) * 0.5f, (b->high.z - b->low.z) * 0.5f};
    swd_turn_back(c, of_a, &between, &between);
    matrix seen;
    swd_turn_seen_from(c, of_a, of_b, &seen);
    swd_turn(c, &seen, &middle, &middle);
    middle.x += between.x;
    middle.y += between.y;
    middle.z += between.z;
    swd_box_turned(c, &seen, &half, &half);
    return !(middle.x - half.x > a->high.x) && !(a->low.x > middle.x + half.x) && !(middle.y - half.y > a->high.y) &&
           !(a->low.y > middle.y + half.y) && !(middle.z - half.z > a->high.z) && !(a->low.z > middle.z + half.z);
}
PORT(8c075380) {
    c->r[0] = (uint32_t)not_beside(c, VIEW(struct box, c->r[4]), VIEW(matrix, c->r[5]), VIEW(struct box, c->r[6]),
                                   VIEW(matrix, c->r[7]));
}

/* How far the middle of a box is before a plane of a hull; `normal` is what the plane faces in the world */
static float before(kr_ctx *c, const struct box *b, const matrix *of_box, const struct plane *p, const matrix *of_hull,
                    vector *normal) {
    swd_turn(c, of_hull, &p->normal, normal);
    const float *at = &of_box->m[12], *from = &of_hull->m[12];
    return normal->z * ((b->low.z + b->high.z) * 0.5f + at[2] - from[2]) +
           (normal->x * ((b->low.x + b->high.x) * 0.5f + at[0] - from[0]) +
            normal->y * ((b->low.y + b->high.y) * 0.5f + at[1] - from[1])) - p->distance;
}
/* And how far the box reaches from there */
static float reach(const struct box *b, const vector *along) {
    return (fabsf(along->x * (b->high.x - b->low.x)) + fabsf(along->y * (b->high.y - b->low.y)) +
            fabsf(along->z * (b->high.z - b->low.z))) * 0.5f;
}

/* 0x8C075520: whether some of a box is behind a plane, and 0x8C075660, how far before it all of the box is */
static int reaches_behind(kr_ctx *c, const struct box *b, const matrix *of_box, const struct plane *p, const matrix *of_hull) {
    ENTER(0x8c075520u);
    vector normal, along;
    float middle = before(c, b, of_box, p, of_hull, &normal);
    if (0.0f > middle) return 1;
    swd_turn_back(c, of_box, &normal, &along);
    return 0.0f > middle - reach(b, &along);
}
PORT(8c075520) {
    c->r[0] = (uint32_t)reaches_behind(c, VIEW(struct box, c->r[4]), VIEW(matrix, c->r[5]), VIEW(struct plane, c->r[6]),
                                       VIEW(matrix, c->r[7]));
}
static float away_from_plane(kr_ctx *c, const struct box *b, const matrix *of_box, const struct plane *p, const matrix *of_hull) {
    ENTER(0x8c075660u);
    vector normal;
    float middle = before(c, b, of_box, p, of_hull, &normal);
    swd_turn_back(c, of_box, &normal, &normal);
    return middle - reach(b, &normal);
}
PORT(8c075660) {
    kr_setf(c, 0, away_from_plane(c, VIEW(struct box, c->r[4]), VIEW(matrix, c->r[5]), VIEW(struct plane, c->r[6]),
                                  VIEW(matrix, c->r[7])));
}

/* 0x8C0757A0 and 0x8C075840: whether a place that `m` takes to the world is in a hull or in a box, or nearly */
static int in_hull(kr_ctx *c, const vector *place, const matrix *m, uint32_t hull, const matrix *of_hull) {
    ENTER(0x8c0757a0u);
    vector p;
    swd_place(c, m, place, &p);
    swd_place_back(c, of_hull, &p, &p);
    uint32_t count = VIEW(struct bounds, hull)->how;
    for (uint32_t i = 0; i < count; i++) {
        if (i) SPEND(21);
        const struct plane *q = plane_of(hull, i);
        if (q->normal.z * p.z + (q->normal.x * p.x + q->normal.y * p.y) > q->distance + 0.05f) return 0;
    }
    return 1;
}
static int in_box(kr_ctx *c, const vector *place, const matrix *m, const struct box *b, const matrix *of_box) {
    ENTER(0x8c075840u);
    vector p;
    swd_place(c, m, place, &p);
    swd_place_back(c, of_box, &p, &p);
    return p.x + 0.05f > b->low.x && b->high.x > p.x - 0.05f && p.y + 0.05f > b->low.y && b->high.y > p.y - 0.05f &&
           p.z + 0.05f > b->low.z && b->high.z > p.z - 0.05f;
}
PORT(8c0757a0) {
    c->r[0] = (uint32_t)in_hull(c, VIEW(vector, c->r[4]), VIEW(matrix, c->r[5]), c->r[6], VIEW(matrix, c->r[7]));
}
PORT(8c075840) {
    c->r[0] = (uint32_t)in_box(c, VIEW(vector, c->r[4]), VIEW(matrix, c->r[5]), VIEW(struct box, c->r[6]),
                               VIEW(matrix, c->r[7]));
}

/* ---- contacts ------------------------------------------------------------------------------------------------- */

#define CONTACT 0x8C20C0D0u                         /* struct contact: what both are told */

static int solid(uint32_t bounds) {
    const struct bounds *b = VIEW(struct bounds, bounds);
    return b->kind != BOX || b->how != NOT_SOLID;
}

/* 0x8C0758E0: tells both that they touch, but for one that meets something not solid. Returns 1 if the first does not
 * want to go on, 2 if the second does not. */
static uint32_t tell_both(kr_ctx *c, uint32_t bounds, uint32_t other_bounds, uint32_t part, uint32_t other_part) {
    ENTER(0x8c0758e0u);
    struct contact *t = EDIT(struct contact, CONTACT);
    t->bounds = bounds;
    t->other_bounds = other_bounds;
    t->part = part;
    t->other_part = other_part;
    int32_t answer = solid(other_bounds) ? swd_send(c, t->object, TOUCHES, CONTACT) : 0;
    uint32_t result = answer < 0 ? 1u : 0u;
    if ((answer != 0 && answer != -1) || !solid(bounds)) return result;
    uint32_t other = t->other;
    t->bounds = other_bounds;
    t->other_bounds = bounds;
    t->part = other_part;
    t->other_part = part;
    t->other = t->object;                           /* `object` stays what it was, though it is the other one's turn. */
    if (swd_send(c, other, TOUCHES, CONTACT) < 0) result |= 2u;
    t->object = t->other;
    t->other = other;
    return result;
}
PORT(8c0758e0) { c->r[0] = tell_both(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

static int all_reached(kr_ctx *c, uint32_t box, const matrix *of_box, uint32_t hull, const matrix *of_hull) {
    uint32_t count = VIEW(struct bounds, hull)->how;
    for (uint32_t i = 0; i < count; i++) {
        if (i) SPEND(14);
        if (!reaches_behind(c, &VIEW(struct bounds, box)->is.box, of_box, plane_of(hull, i), of_hull)) return 0;
    }
    return 1;
}

/* 0x8C0759C0: all bounds of one with all of the other. Two hulls never touch. */
static uint32_t touch(kr_ctx *c, uint32_t part, uint32_t other_part, const matrix *at, const matrix *other_at) {
    ENTER(0x8c0759c0u);
    uint32_t mine = VIEW(struct object, part)->bounds;
    if (!mine) return 0;
    if (!VIEW(struct bounds, mine)->kind) {
        SPEND(32);
        return 0;
    }
    for (;;) {
        const struct bounds *a = VIEW(struct bounds, mine);
        uint32_t theirs = VIEW(struct object, other_part)->bounds;
        if (!theirs) {
            SPEND(39);
            return 0;
        }
        if (a->kind == HULL || !(a->how & NOT_TOUCHED)) {
            while (VIEW(struct bounds, theirs)->kind) {
                const struct bounds *b = VIEW(struct bounds, theirs);
                int met = 0;
                if (b->kind == BOX && !(b->how & NOT_TOUCHED)) {
                    met = a->kind == HULL ? all_reached(c, theirs, other_at, mine, at)
                                          : not_beside(c, &a->is.box, at, &b->is.box, other_at) &&
                                            not_beside(c, &b->is.box, other_at, &a->is.box, at);
                } else if (b->kind == HULL && a->kind == BOX) {
                    met = all_reached(c, mine, at, theirs, other_at);
                }
                uint32_t result = met ? tell_both(c, mine, theirs, part, other_part) : 0;
                if (result) {
                    SPEND(a->kind == BOX && b->kind == BOX ? 115 : 236);
                    return result;
                }
                theirs += b->kind == BOX ? A_BOX : a_hull(b);
                if (VIEW(struct bounds, theirs)->kind) SPEND(a->kind == BOX ? 109 : 87);
            }
        }
        mine += a->kind == BOX ? A_BOX : a_hull(a);
        if (!VIEW(struct bounds, mine)->kind) return 0;
        SPEND(256);
    }
}
PORT(8c0759c0) { c->r[0] = touch(c, c->r[4], c->r[5], VIEW(matrix, c->r[6]), VIEW(matrix, c->r[7])); }

/* 0x8C075CC0 and 0x8C075D80: what hangs on the first with the second, and the other way round */
static uint32_t touch_hanging(kr_ctx *c, uint32_t object, uint32_t other, const matrix *m, int second) {
    uint32_t parent = second ? other : object;
    for (uint32_t child = VIEW(struct object, parent)->child; child;) {
        const struct object *k = VIEW(struct object, child);
        int touches = k->bounds && !(k->flags & GONE);
        if (touches || k->flags & BOUNDS_HANG_ON) {
            matrix at;
            swd_combine(c, m, &k->at, &at);
            uint32_t result = 0;
            if (touches) result = second ? touch(c, object, child, &VIEW(struct object, object)->at, &at)
                                         : touch(c, child, other, &at, &VIEW(struct object, other)->at);
            if (!result && k->flags & BOUNDS_HANG_ON) {
                ENTER(second ? 0x8c075d80u : 0x8c075cc0u);
                result = second ? touch_hanging(c, object, child, &at, 1) : touch_hanging(c, child, other, &at, 0);
            }
            if (result) return result;
        }
        child = k->sibling;
        if (child) SPEND(47);
    }
    return 0;
}
PORT(8c075cc0) {
    ENTER(0x8c075cc0u);
    c->r[0] = touch_hanging(c, c->r[4], c->r[5], VIEW(matrix, c->r[6]), 0);
}
PORT(8c075d80) {
    ENTER(0x8c075d80u);
    c->r[0] = touch_hanging(c, c->r[4], c->r[5], VIEW(matrix, c->r[6]), 1);
}

/* An object remembers the nearest two that it can stand on. */
static float away_from(kr_ctx *c, uint32_t object, const vector *place) {
    return swd_distance(c, PLACE_IN(&VIEW(struct object, object)->at), place);
}
static void remember(kr_ctx *c, uint32_t object, uint32_t under) {
    struct object *o = EDIT(struct object, object);
    const vector *place = PLACE_IN(&o->at);
    if (!o->stands_on[0]) {
        o->stands_on[0] = under;
    } else if (!o->stands_on[1]) {
        o->stands_on[1] = under;
    } else {
        float first = away_from(c, o->stands_on[0], place), second = away_from(c, o->stands_on[1], place);
        int farther = second > first ? 1 : 0;       /* It takes the place of this one if it is nearer. */
        float here = away_from(c, under, place);
        if (away_from(c, o->stands_on[farther], place) > here) o->stands_on[farther] = under;
    }
}

/* 0x8C075E40 */
static uint32_t test_pair(kr_ctx *c, uint32_t object, uint32_t other) {
    ENTER(0x8c075e40u);
    const struct object *a = VIEW(struct object, object), *b = VIEW(struct object, other);
    if (a->number == b->number) return 0;
    float radius = a->radius + b->radius;
    if (!(radius > fabsf(a->at.m[12] - b->at.m[12]) && radius > fabsf(a->at.m[13] - b->at.m[13]) &&
          radius > fabsf(a->at.m[14] - b->at.m[14])))
        return 0;
    if (b->flags & STAND_ON_IT) remember(c, object, other);
    struct contact *t = EDIT(struct contact, CONTACT);
    t->object = object;
    t->other = other;
    if (a->flags & BOUNDS_HANG_ON) {
        ENTER(0x8c075cc0u);
        uint32_t result = touch_hanging(c, object, other, &a->at, 0);
        if (result) return result;
    }
    if (b->flags & BOUNDS_HANG_ON) {
        ENTER(0x8c075d80u);
        uint32_t result = touch_hanging(c, object, other, &b->at, 1);
        if (result) return result;
    }
    return touch(c, object, other, &a->at, &b->at);
}
PORT(8c075e40) { c->r[0] = test_pair(c, c->r[4], c->r[5]); }

/* 0x8C075C60: notes which objects have something with bounds hanging on them */
static uint32_t note_bounds(kr_ctx *c, uint32_t object) {
    ENTER(0x8c075c60u);
    uint32_t hanging = 0;
    for (uint32_t child = VIEW(struct object, object)->child; child;) {
        hanging |= note_bounds(c, child);
        child = VIEW(struct object, child)->sibling;
        if (child) SPEND(6);
    }
    if (hanging) EDIT(struct object, object)->flags |= BOUNDS_HANG_ON;
    return hanging | (VIEW(struct object, object)->bounds != 0);
}
PORT(8c075c60) { c->r[0] = note_bounds(c, c->r[4]); }

/* 0x8C078260: an object with those in the tree, until it touches one */
static void test_with_tree(kr_ctx *c, uint32_t tree, uint32_t object) {
    ENTER(0x8c078260u);
    const struct object *o = VIEW(struct object, object);
    float to_z = o->at.m[14] + o->radius, from_z = o->at.m[14] - o->radius;
    float to_x = o->at.m[12] + o->radius, from_x = o->at.m[12] - o->radius;
    uint32_t left[64], count = 1;                   /* what is still to be looked at, the last one first */
    left[0] = tree;
    for (;;) {
        const struct tree *t = VIEW(struct tree, left[--count]);
        if (t->kind == LEAF) {
            EACH_NODE(node, left[count] + 4u, 17) {
                uint32_t other = THING_AT(node);
                if (!(VIEW(struct object, other)->flags & GONE) && test_pair(c, object, other)) return;
            }
        } else if (t->kind <= JOINS) {
            float at = (float)t->at;
            uint32_t low = t->low, high = t->high;
            if (t->kind == JOINS || at > (t->kind == DIVIDES_X ? from_x : from_z)) left[count++] = low;
            if (t->kind == JOINS || (t->kind == DIVIDES_X ? to_x : to_z) > at) left[count++] = high;
        }
        if (!count) return;
        SPEND(129);
    }
}
PORT(8c078260) { test_with_tree(c, c->r[4], c->r[5]); }

/* 0x8C078900: everything with everything */
PORT(8c078900) {
    ENTER(0x8c078900u);
    for (uint32_t node = *VIEW(uint32_t, ALL), next; (next = NEXT(node)) != 0; node = next) {
        uint32_t object = THING_AT(node);
        if (!object) return;
        struct object *o = EDIT(struct object, object);
        if (!(o->flags & GONE)) {
            o->stands_on[1] = 0;
            o->stands_on[0] = 0;
            for (uint32_t with = next, after; (after = NEXT(with)) != 0; with = after) {
                uint32_t other = THING_AT(with);
                if (!other) break;
                uint32_t flags = VIEW(struct object, other)->flags;
                if (!(flags & GONE) && THING_AT(node) == object && !(flags & o->flags & STAYS) &&
                        test_pair(c, object, other) & 1u)
                    break;
                if (NEXT(after)) SPEND(24);
            }
            uint32_t tree = *VIEW(uint32_t, TREE);
            if (THING_AT(node) == object && tree && !(o->flags & NOT_WITH_TREE)) test_with_tree(c, tree, object);
        }
        if (NEXT(next)) SPEND(58);
    }
}

/* ---- standing on things ------------------------------------------------------------------------------------------- */

/* 0x8C075FA0: how high the bounds of something are at a place, if they are above the ground and not above the place, or
 * 0; and where they face there */
static float height_on_bounds(kr_ctx *c, uint32_t bounds, const matrix *m, const vector *place, vector *normal, float ground) {
    ENTER(0x8c075fa0u);
    if (!bounds) return 0.0f;
    vector from = minus(place, PLACE_IN(m));
    if (!VIEW(struct bounds, bounds)->kind) return 0.0f;
    for (;;) {
        const struct bounds *b = VIEW(struct bounds, bounds);
        if (b->kind == BOX && b->how != NOT_SOLID) {
            const struct box *a = &b->is.box;
            vector p;
            swd_turn_back(c, m, &from, &p);
            if (a->high.x > p.x && p.x > a->low.x && a->high.z > p.z && p.z > a->low.z && a->high.y > p.y &&
                    0.15625f + a->low.y > p.y && (ground > m->m[13] + a->low.y || place->y > 1.0f + ground)) {
                if (normal) *normal = (vector){-m->m[4], -m->m[5], -m->m[6]};
                p.y = a->low.y;
                swd_turn(c, m, &p, &p);
                return m->m[13] + p.y;
            }
        } else if (b->kind == HULL) {
            float top = -32767.0f, bottom = 32767.0f;
            vector best = {0.0f, 0.0f, 0.0f};
            int outside = 0;
            for (uint32_t i = 0; i < b->how; i++) {
                if (i) SPEND(74);
                const struct plane *p = plane_of(bounds, i);
                vector n;
                swd_turn(c, m, &p->normal, &n);
                float along = p->distance - n.x * from.x - n.z * from.z;
                if (0.0f > n.y) {
                    if (along / n.y > top) {
                        best = n;
                        top = along / n.y;
                    }
                } else if (n.y > 0.0f) {
                    if ((outside = from.y > along / n.y) != 0) break;
                    if (bottom > along / n.y) bottom = along / n.y;
                } else if ((outside = 0.0f > along) != 0) {
                    break;
                }
            }
            if (!outside && bottom > top) {
                top += m->m[13];
                if (ground > top && top > place->y - 0.3125f && -0.5f > best.y) {
                    if (normal) *normal = best;
                    return top;
                }
            }
        }
        bounds += b->kind == BOX ? A_BOX : a_hull(b);
        if (!VIEW(struct bounds, bounds)->kind) return 0.0f;
        SPEND(284);
    }
}
PORT(8c075fa0) {
    float height = height_on_bounds(c, c->r[4], VIEW(matrix, c->r[5]), VIEW(vector, c->r[6]),
                                    c->r[7] ? EDIT(vector, c->r[7]) : NULL, kr_f(c, 4));
    kr_setf(c, 0, height);
}

/* 0x8C0762A0: likewise what hangs on it, unless that is tilted too much */
static float height_on_hanging(kr_ctx *c, uint32_t object, const matrix *m, const vector *place, vector *normal, float ground) {
    ENTER(0x8c0762a0u);
    const float *up = &VIEW(struct object, object)->at.m[4];
    for (uint32_t child = VIEW(struct object, object)->child; child;) {
        const struct object *k = VIEW(struct object, child);
        if (k->bounds || k->flags & BOUNDS_HANG_ON) {
            matrix at;
            swd_combine(c, m, &k->at, &at);
            float height = 0.0f;
            if (k->bounds && (at.m[5] > 0.0f || at.m[6] * up[2] + (at.m[4] * up[0] + at.m[5] * up[1]) > 0.5f))
                height = height_on_bounds(c, k->bounds, &at, place, normal, ground);
            if (height == 0.0f && k->flags & BOUNDS_HANG_ON) height = height_on_hanging(c, child, &at, place, normal, ground);
            if (height != 0.0f) return height;
        }
        child = k->sibling;
        if (child) SPEND(82);
    }
    return 0.0f;
}
PORT(8c0762a0) {
    float height = height_on_hanging(c, c->r[4], VIEW(matrix, c->r[5]), VIEW(vector, c->r[6]),
                                     c->r[7] ? EDIT(vector, c->r[7]) : NULL, kr_f(c, 4));
    kr_setf(c, 0, height);
}

/* 0x8C0763A0 */
float swd_height_on(kr_ctx *c, uint32_t object, const vector *place, vector *normal, float ground) {
    ENTER(0x8c0763a0u);
    const struct object *o = VIEW(struct object, object);
    float height = o->flags & BOUNDS_HANG_ON ? height_on_hanging(c, object, &o->at, place, normal, ground) : 0.0f;
    return height != 0.0f ? height : height_on_bounds(c, o->bounds, &o->at, place, normal, ground);
}
PORT(8c0763a0) {
    float height = swd_height_on(c, c->r[4], VIEW(vector, c->r[5]), c->r[6] ? EDIT(vector, c->r[6]) : NULL, kr_f(c, 4));
    kr_setf(c, 0, height);
}

/* ---- where two touch ---------------------------------------------------------------------------------------------- */

#define MATRIX_OF_OTHER 0x8C0ED26Cu                 /* matrix */

/* 0x8C076400: which side of our bounds the other's box is the least behind, and where they touch there. That is the corner
 * of the box that is the farthest behind this side or, if the corner is not in our bounds, where one of the three edges
 * from there goes through the side. Returns `result`, or 0 if there is no such place. */
static uint32_t find_touch(kr_ctx *c, uint32_t other, uint32_t result) {
    ENTER(0x8c076400u);
    struct touch *t = EDIT(struct touch, result);
    const matrix *of_box = &VIEW(struct object, other)->at;
    if (VIEW(struct object, other)->before) {
        swd_copy_blocks(c, EDIT(matrix, MATRIX_OF_OTHER), VIEW(matrix, swd_in_world(c, other)), 4);
        of_box = VIEW(matrix, MATRIX_OF_OTHER);
    }
    const matrix *of_sides = VIEW(matrix, swd_in_world(c, t->part));
    const struct bounds *theirs = VIEW(struct bounds, t->other_bounds), *mine = VIEW(struct bounds, t->bounds);
    if (theirs->kind != BOX || (mine->kind != BOX && mine->kind != HULL)) return result;
    const struct box *b = &theirs->is.box;
    int hull = mine->kind == HULL;

    struct plane side = {{0.0f, 0.0f, 0.0f}, 0, 0.0f};
    float nearest = -32768.0f;
    uint32_t count = hull ? mine->how : 6;
    for (uint32_t i = 0; i < count; i++) {
        if (i) SPEND(hull ? 20 : 69);
        struct plane p;
        if (hull) {
            p = mine->is.planes[i];
        } else {                                    /* a box has a side below and one above along each axis */
            const float *limits = &mine->is.box.low.x;
            p.normal.x = (i == 3 ? 1.0f : 0.0f) - (i == 0 ? 1.0f : 0.0f);
            p.normal.y = (i == 4 ? 1.0f : 0.0f) - (i == 1 ? 1.0f : 0.0f);
            p.normal.z = (i == 5 ? 1.0f : 0.0f) - (i == 2 ? 1.0f : 0.0f);
            p.distance = i > 2 ? limits[i] : -limits[i];
        }
        float away = away_from_plane(c, b, of_box, &p, of_sides);
        if (away > nearest) {
            nearest = away;
            side = p;
        }
    }
    swd_turn(c, of_sides, &side.normal, &t->normal);
    swd_turn_back(c, of_box, &t->normal, &t->normal_there);
    const vector *n = &t->normal_there;
    t->place.x = 0.0f > n->x ? b->high.x : b->low.x;
    t->place.y = 0.0f > n->y ? b->high.y : b->low.y;
    t->place.z = 0.0f > n->z ? b->high.z : b->low.z;
    t->away = nearest;
#define IS_IN() (hull ? in_hull(c, &t->place, of_box, t->bounds, of_sides) \
                      : in_box(c, &t->place, of_box, &mine->is.box, of_sides))
    if (IS_IN()) return result;

    vector from;
    swd_place_back(c, of_box, PLACE_IN(of_sides), &from);
    float x = (t->place.x - from.x) * n->x, y = (t->place.y - from.y) * n->y, z = (t->place.z - from.z) * n->z;
    if (fabsf(n->x) > 0.01f) {
        t->place.x = (side.distance - y - z) / n->x + from.x;
        if (t->place.x > b->low.x && b->high.x > t->place.x && IS_IN()) return result;
    } else if (!hull) {
        t->place.x = (b->high.x + b->low.x) * 0.5f;
        return result;
    }
    if (fabsf(n->y) > 0.01f) {
        t->place.y = from.y + (side.distance - x - z) / n->y;
        if (t->place.y > b->low.y && b->high.y > t->place.y && IS_IN()) {
            if (!hull) SPEND(28);
            return result;
        }
    } else if (!hull) {
        t->place.y = (b->high.y + b->low.y) * 0.5f;
        return result;
    }
    if (fabsf(n->z) > 0.01f) {
        t->place.z = from.z + (side.distance - x - y) / n->z;
        if (t->place.z > b->low.z && b->high.z > t->place.z && IS_IN()) return result;
    } else if (!hull) {
        t->place.z = (b->high.z + b->low.z) * 0.5f;
        return result;
    }
#undef IS_IN
    return 0;
}
PORT(8c076400) { c->r[0] = find_touch(c, c->r[4], c->r[5]); }

/* 0x8C076AE0: the same for an object that has just been told of a contact. `result` is an address: struct touch */
uint32_t swd_find_touch(kr_ctx *c, uint32_t object, const struct contact *contact, uint32_t result) {
    ENTER(0x8c076ae0u);
    struct touch *t = EDIT(struct touch, result);
    t->object = object;
    t->other_bounds = contact->other_bounds;
    t->bounds = contact->bounds;
    t->other_part = contact->other_part;
    t->part = contact->part;
    return find_touch(c, contact->other, result);
}
PORT(8c076ae0) { c->r[0] = swd_find_touch(c, c->r[4], VIEW(struct contact, c->r[5]), c->r[6]); }
