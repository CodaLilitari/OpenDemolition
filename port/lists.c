/* OpenDemolition's port: the lists that hold the things in an arena.
 *
 * Everything that is not a part of the arena itself is an object: vehicles, weapons, creatures, doors.
 * It is in a list of everything, or, if it stays where it is, in a tree that divides the map again and
 * again along x or z. It can be in more lists besides: of what is told about every tick, of what moves
 * by itself, of timers. All nodes come from one list of spare ones.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"

#define NOW         0x8C0E53FCu                     /* uint32_t: frames */

/* ---- lists ------------------------------------------------------------------------------------------------- */

static void unlink(struct node *n) {
    uint32_t next = n->next, previous = n->previous;
    EDIT(struct node, next)->previous = previous;
    EDIT(struct node, previous)->next = next;
}

void swd_give_back(uint32_t node) {
    struct node *n = EDIT(struct node, node);
    unlink(n);
    struct list *spare = EDIT(struct list, FREE_NODES);
    uint32_t last = spare->last;
    spare->last = node;
    EDIT(struct node, last)->next = node;
    n->previous = last;
    n->next = FREE_NODES + offsetof(struct list, nothing);
    n->thing = 0;
}

static uint32_t take_node(uint32_t thing) {
    struct list *spare = EDIT(struct list, FREE_NODES);
    uint32_t node = spare->first, next = NEXT(node);
    EDIT(struct node, next)->previous = FREE_NODES;
    spare->first = next;
    EDIT(struct node, node)->thing = thing;
    return node;
}

/* 0x8C079B60 and 0x8C079BA0: a spare node, and back again */
uint32_t swd_take_node(kr_ctx *c, uint32_t thing) {
    ENTER(0x8c079b60u);
    return take_node(thing);
}
PORT(8c079b60) { c->r[0] = swd_take_node(c, c->r[4]); }
PORT(8c079ba0) {
    ENTER(0x8c079ba0u);
    swd_give_back(c->r[4]);
}

/* 0x8C0777A0: at the end */
uint32_t swd_add(kr_ctx *c, uint32_t list, uint32_t thing) {
    ENTER(0x8c0777a0u);
    uint32_t node = take_node(thing);
    struct list *l = EDIT(struct list, list);
    uint32_t last = l->last;
    l->last = node;
    EDIT(struct node, last)->next = node;
    struct node *n = EDIT(struct node, node);
    n->previous = last;
    n->next = list + offsetof(struct list, nothing);
    return node;
}
PORT(8c0777a0) { c->r[0] = swd_add(c, c->r[4], c->r[5]); }

/* 0x8C0777C0 */
void swd_remove(kr_ctx *c, uint32_t list, uint32_t thing) {
    ENTER(0x8c0777c0u);
    EACH_NODE(node, list, 19) {
        if (THING_AT(node) != thing) continue;
        swd_give_back(node);
        return;
    }
}
PORT(8c0777c0) { swd_remove(c, c->r[4], c->r[5]); }

/* 0x8C077760: everything, but the things themselves stay */
void swd_empty(kr_ctx *c, uint32_t list) {
    ENTER(0x8c077760u);
    while (VIEW(struct list, list)->last != list) {
        swd_give_back(VIEW(struct list, list)->first);
        if (VIEW(struct list, list)->last != list) SPEND(14);
    }
}
PORT(8c077760) { swd_empty(c, c->r[4]); }

/* 0x8C077720 */
uint32_t swd_area_numbered(kr_ctx *c, int32_t number) {
    ENTER(0x8c077720u);
    EACH_NODE(node, NUMBERED, 9) if (*VIEW(int16_t, node + 10u) == number) return node;
    return 0;
}
PORT(8c077720) { c->r[0] = swd_area_numbered(c, (int32_t)c->r[4]); }

/* 0x8C077800, 0x8C077820 and 0x8C077880: the node of a thing, of one with a number other than a certain one, and of one
 * with a method */
uint32_t swd_node_of(kr_ctx *c, uint32_t list, uint32_t thing) {
    ENTER(0x8c077800u);
    EACH_NODE(node, list, 10) if (THING_AT(node) == thing) return node;
    return 0;
}
static uint32_t node_numbered(kr_ctx *c, uint32_t list, int32_t number, uint32_t other_than) {
    ENTER(0x8c077820u);
    EACH_NODE(node, list, 14) {
        uint32_t thing = THING_AT(node);
        if (thing != other_than && VIEW(struct object, thing)->number == number) return node;
    }
    return 0;
}
static uint32_t node_with_method(kr_ctx *c, uint32_t list, uint32_t method) {
    ENTER(0x8c077880u);
    EACH_NODE(node, list, 11) if (VIEW(struct object, THING_AT(node))->method == method) return node;
    return 0;
}
PORT(8c077800) { c->r[0] = swd_node_of(c, c->r[4], c->r[5]); }
PORT(8c077820) { c->r[0] = node_numbered(c, c->r[4], (int32_t)c->r[5], c->r[6]); }
uint32_t swd_node_numbered(kr_ctx *c, uint32_t list, int32_t number) {
    ENTER(0x8c077860u);
    FRAME(4);
    return node_numbered(c, list, number, 0);
}
PORT(8c077860) { c->r[0] = swd_node_numbered(c, c->r[4], (int32_t)c->r[5]); }
PORT(8c077880) { c->r[0] = node_with_method(c, c->r[4], c->r[5]); }

/* 0x8C0778C0, 0x8C0778E0 and 0x8C077900: the thing itself */
uint32_t swd_numbered(kr_ctx *c, uint32_t list, int32_t number, uint32_t other_than) {
    ENTER(0x8c0778e0u);
    FRAME(4);
    uint32_t node = node_numbered(c, list, number, other_than);
    return node ? THING_AT(node) : 0;
}
static uint32_t with_method(kr_ctx *c, uint32_t list, uint32_t method) {
    ENTER(0x8c077900u);
    FRAME(4);
    uint32_t node = node_with_method(c, list, method);
    return node ? THING_AT(node) : 0;
}
PORT(8c0778c0) { c->r[0] = swd_numbered(c, c->r[4], (int32_t)c->r[5], 0); }
PORT(8c0778e0) { c->r[0] = swd_numbered(c, c->r[4], (int32_t)c->r[5], c->r[6]); }
PORT(8c077900) { c->r[0] = with_method(c, c->r[4], c->r[5]); }

/* 0x8C077920: of a kind and with a number */
uint32_t swd_of_kind(kr_ctx *c, uint32_t list, uint32_t kind, int32_t number) {
    ENTER(0x8c077920u);
    EACH_NODE(node, list, 16) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number == number && o->kind == kind) return THING_AT(node);
    }
    return 0;
}
PORT(8c077920) { c->r[0] = swd_of_kind(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C070640: how many things are in a list */
uint32_t swd_length_of(kr_ctx *c, uint32_t list) {
    ENTER(0x8c070640u);
    uint32_t count = 0;
    for (uint32_t node = VIEW(struct list, list)->first; (node = NEXT(node)) != 0; count++) SPEND(4);
    return count;
}
PORT(8c070640) { c->r[0] = swd_length_of(c, c->r[4]); }

/* 0x8C077A00: how many things that can be picked up have one of these flags and are still there, and 0x8C077A40, which
 * one of them is number `which` */
#define OUT_OF_IT 0x8002u
static int counts(const struct object *o, uint32_t flags) {
    return o->number > 31 && (o->flags & flags) && !(o->flags & OUT_OF_IT);
}
uint32_t swd_count(kr_ctx *c, uint32_t list, uint32_t flags) {
    ENTER(0x8c077a00u);
    uint32_t count = 0;
    EACH_NODE(node, list, 16) count += (uint32_t)counts(VIEW(struct object, THING_AT(node)), flags);
    return count;
}
uint32_t swd_pick(kr_ctx *c, uint32_t list, uint32_t flags, uint32_t which) {
    ENTER(0x8c077a40u);
    EACH_NODE(node, list, 22) if (counts(VIEW(struct object, THING_AT(node)), flags) && !which--) return THING_AT(node);
    return 0;
}
PORT(8c077a00) { c->r[0] = swd_count(c, c->r[4], c->r[5]); }
PORT(8c077a40) { c->r[0] = swd_pick(c, c->r[4], c->r[5], c->r[6]); }

/* ---- messages ------------------------------------------------------------------------------------------------- */

uint32_t swd_ask(kr_ctx *c, uint32_t method, uint32_t object, uint32_t message, uint32_t argument) {
    c->r[4] = object;
    c->r[5] = message;
    c->r[6] = argument;
    CALL(method);
    return c->r[0];
}
int32_t swd_send(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    uint32_t method = VIEW(struct object, object)->method;
    if (!method) return 0;
    c->r[4] = object;
    c->r[5] = message;
    c->r[6] = argument;
    CALL(method);
    return (int32_t)c->r[0];
}

/* 0x8C078620: time has passed */
void swd_tell_time(kr_ctx *c, uint32_t time) {
    ENTER(0x8c078620u);
    FRAME(12);
    EACH_NODE(node, TOLD, 13) {
        uint32_t thing = THING_AT(node);
        if (!thing) return;
        swd_send(c, thing, TICK, time);
    }
}
PORT(8c078620) { swd_tell_time(c, c->r[4]); }

/* 0x8C078660: the timers that are up by now */
void swd_look_at_timers(kr_ctx *c, uint32_t now) {
    ENTER(0x8c078660u);
    FRAME(24);
    while (VIEW(struct list, TIMERS)->last != TIMERS) {
        uint32_t node = VIEW(struct list, TIMERS)->first, thing = THING_AT(node);
        if (VIEW(struct node, node)->time > now || !thing) return;
        EDIT(struct object, thing)->flags &= ~(uint32_t)HAS_TIMER;
        swd_give_back(node);
        swd_send(c, thing, TIME_IS_UP, 0);
        if (VIEW(struct list, TIMERS)->last != TIMERS) SPEND(30);
    }
}
PORT(8c078660) { swd_look_at_timers(c, c->r[4]); }

/* 0x8C0780A0: a new timer for an object, in so many frames */
void swd_set_timer(kr_ctx *c, uint32_t object, uint32_t ticks) {
    ENTER(0x8c0780a0u);
    FRAME(16);
    if (VIEW(struct object, object)->flags & HAS_TIMER) swd_remove(c, TIMERS, object);
    uint32_t node = take_node(object), time = ticks + *VIEW(uint32_t, NOW);
    EDIT(struct object, object)->flags |= HAS_TIMER;
    struct node *n = EDIT(struct node, node);
    n->time = time;
    uint32_t behind = VIEW(struct list, TIMERS)->first;
    for (uint32_t next; (next = NEXT(behind)) != 0; behind = next) {
        SPEND(7);
        if (time <= VIEW(struct node, behind)->time) break;
    }
    uint32_t before = VIEW(struct node, behind)->previous;
    EDIT(struct node, before)->next = node;
    EDIT(struct node, behind)->previous = node;
    n->next = behind;
    n->previous = before;
}
PORT(8c0780a0) { swd_set_timer(c, c->r[4], c->r[5]); }

/* 0x8C078060, 0x8C077FA0, 0x8C077FC0, 0x8C078000 and 0x8C078020: no timer any more, and into and out of the two lists */
static void leave(kr_ctx *c, uint32_t object, uint32_t flag, uint32_t list) {
    struct object *o = EDIT(struct object, object);
    if (!(o->flags & flag)) return;
    o->flags &= ~flag;
    swd_remove(c, list, object);
}
void swd_no_timer(kr_ctx *c, uint32_t object) {
    ENTER(0x8c078060u);
    FRAME(4);
    leave(c, object, HAS_TIMER, TIMERS);
}
PORT(8c078060) { swd_no_timer(c, c->r[4]); }
void swd_is_told_now(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077fa0u);
    FRAME(4);
    EDIT(struct object, object)->flags |= IS_TOLD;
    swd_add(c, TOLD, object);
}
PORT(8c077fa0) { swd_is_told_now(c, c->r[4]); }
void swd_is_not_told(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077fc0u);
    FRAME(4);
    leave(c, object, IS_TOLD, TOLD);
}
PORT(8c077fc0) { swd_is_not_told(c, c->r[4]); }
void swd_moves_now(kr_ctx *c, uint32_t object) {
    ENTER(0x8c078000u);
    FRAME(4);
    EDIT(struct object, object)->flags |= MOVES;
    swd_add(c, MOVING, object);
}
PORT(8c078000) { swd_moves_now(c, c->r[4]); }
void swd_moves_no_more(kr_ctx *c, uint32_t object) {
    ENTER(0x8c078020u);
    FRAME(4);
    leave(c, object, MOVES, MOVING);
}
PORT(8c078020) { swd_moves_no_more(c, c->r[4]); }

/* 0x8C077960: tells everything in a list something, until one gives an answer. The game forgets to say what the answer of
 * an empty list is, so it is what the last one was. */
int32_t swd_tell(kr_ctx *c, uint32_t list, uint32_t message, uint32_t argument) {
    ENTER(0x8c077960u);
    FRAME(16);
    EACH_NODE(node, list, 28) {
        c->r[0] = (uint32_t)swd_send(c, THING_AT(node), message, argument);
        if (c->r[0]) break;
    }
    return (int32_t)c->r[0];
}
PORT(8c077960) { swd_tell(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0779C0: calls a routine for every node, until it returns something */
static uint32_t call_for_each(kr_ctx *c, uint32_t list, uint32_t routine, uint32_t argument) {
    ENTER(0x8c0779c0u);
    FRAME(16);
    EACH_NODE(node, list, 8) {
        c->r[4] = node;
        c->r[5] = argument;
        CALL(routine);
        if (c->r[0]) return c->r[0];
    }
    return 0;
}
PORT(8c0779c0) { c->r[0] = call_for_each(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the tree ---------------------------------------------------------------------------------------------------- */

/* 0x8C0783C0, 0x8C078420 and 0x8C0784A0: the node of a thing, the thing with a number, and the one with a method */
static uint32_t tree_node_of(kr_ctx *c, uint32_t tree, uint32_t thing) {
    ENTER(0x8c0783c0u);
    FRAME(12);
    for (;; tree = VIEW(struct tree, tree)->high) {
        if (VIEW(struct tree, tree)->kind == LEAF) return swd_node_of(c, LEAF_LIST(tree), thing);
        uint32_t node = tree_node_of(c, VIEW(struct tree, tree)->low, thing);
        if (node) return node;
        SPEND(19);
    }
}
static uint32_t tree_numbered(kr_ctx *c, uint32_t tree, int32_t number, uint32_t other_than) {
    ENTER(0x8c078420u);
    FRAME(16);
    for (;; tree = VIEW(struct tree, tree)->high) {
        if (VIEW(struct tree, tree)->kind == LEAF) return swd_numbered(c, LEAF_LIST(tree), number, other_than);
        uint32_t thing = tree_numbered(c, VIEW(struct tree, tree)->low, number, other_than);
        if (thing) return thing;
        SPEND(34);
    }
}
static uint32_t tree_with_method(kr_ctx *c, uint32_t tree, uint32_t method) {
    ENTER(0x8c0784a0u);
    FRAME(12);
    for (;; tree = VIEW(struct tree, tree)->high) {
        if (VIEW(struct tree, tree)->kind == LEAF) return with_method(c, LEAF_LIST(tree), method);
        uint32_t thing = tree_with_method(c, VIEW(struct tree, tree)->low, method);
        if (thing) return thing;
        SPEND(19);
    }
}
PORT(8c0783c0) { c->r[0] = tree_node_of(c, c->r[4], c->r[5]); }
PORT(8c078420) { c->r[0] = tree_numbered(c, c->r[4], (int32_t)c->r[5], c->r[6]); }
PORT(8c0784a0) { c->r[0] = tree_with_method(c, c->r[4], c->r[5]); }

/* 0x8C078500 and 0x8C078580: tell() and call_for_each() for a tree */
static int32_t tell_tree(kr_ctx *c, uint32_t tree, uint32_t message, uint32_t argument) {
    ENTER(0x8c078500u);
    FRAME(24);
    const struct tree *t = VIEW(struct tree, tree);
    if (t->kind == LEAF) return swd_tell(c, LEAF_LIST(tree), message, argument);
    return tell_tree(c, t->low, message, argument) || tell_tree(c, VIEW(struct tree, tree)->high, message, argument);
}
static uint32_t call_for_each_in_tree(kr_ctx *c, uint32_t tree, uint32_t routine, uint32_t argument) {
    ENTER(0x8c078580u);
    FRAME(20);
    const struct tree *t = VIEW(struct tree, tree);
    if (t->kind == LEAF) return call_for_each(c, LEAF_LIST(tree), routine, argument);
    uint32_t result = call_for_each_in_tree(c, t->low, routine, argument);
    return result ? result : call_for_each_in_tree(c, VIEW(struct tree, tree)->high, routine, argument);
}
PORT(8c078500) { c->r[0] = (uint32_t)tell_tree(c, c->r[4], c->r[5], c->r[6]); }
PORT(8c078580) { c->r[0] = call_for_each_in_tree(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C078B80 and 0x8C078C00: a thing with a number in a range, some of which is in a box */
struct limits { int32_t from_x, to_x, from_z, to_z; };
static uint32_t in_box(kr_ctx *c, uint32_t list, int32_t from, int32_t to, const struct limits *b) {
    ENTER(0x8c078b80u);
    EACH_NODE(node, list, 45) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number < from || o->number > to) continue;
        float x = o->place.x, z = o->place.z, radius = o->radius;
        if (x + radius > (float)b->from_x && (float)b->to_x > x - radius && z + radius > (float)b->from_z &&
                (float)b->to_z > z - radius)
            return THING_AT(node);
    }
    return 0;
}
static uint32_t in_box_in_tree(kr_ctx *c, uint32_t tree, int32_t from, int32_t to, const struct limits *b) {
    ENTER(0x8c078c00u);
    FRAME(24);
    const struct tree *t = VIEW(struct tree, tree);
    uint32_t kind = t->kind, thing = 0;
    int32_t at = t->at;
    if (kind == LEAF) return in_box(c, LEAF_LIST(tree), from, to, b);
    int low = kind == JOINS || at > (kind == DIVIDES_X ? b->from_x : b->from_z);
    int high = kind == JOINS || at < (kind == DIVIDES_X ? b->to_x : b->to_z);
    if (low) thing = in_box_in_tree(c, t->low, from, to, b);
    if (!thing && high) thing = in_box_in_tree(c, VIEW(struct tree, tree)->high, from, to, b);
    return thing;
}
PORT(8c078b80) { c->r[0] = in_box(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], VIEW(struct limits, c->r[7])); }
PORT(8c078c00) {
    c->r[0] = in_box_in_tree(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], VIEW(struct limits, c->r[7]));
}

/* ---- in the list or in the tree ------------------------------------------------------------------------------------ */

/* 0x8C0789C0 */
uint32_t swd_node_anywhere(kr_ctx *c, uint32_t thing) {
    ENTER(0x8c0789c0u);
    FRAME(8);
    uint32_t node = swd_node_of(c, ALL, thing), tree = *VIEW(uint32_t, TREE);
    return node || !tree ? node : tree_node_of(c, tree, thing);
}
PORT(8c0789c0) { c->r[0] = swd_node_anywhere(c, c->r[4]); }

/* 0x8C078A20: only in the tree, and 0x8C078A80 */
uint32_t swd_numbered_in_tree(kr_ctx *c, int32_t number) {
    ENTER(0x8c078a20u);
    FRAME(4);
    return tree_numbered(c, *VIEW(uint32_t, TREE), number, 0);
}
PORT(8c078a20) { c->r[0] = swd_numbered_in_tree(c, (int32_t)c->r[4]); }
uint32_t swd_numbered_anywhere(kr_ctx *c, int32_t number) {
    ENTER(0x8c078a80u);
    FRAME(8);
    uint32_t thing = swd_numbered(c, ALL, number, 0);
    return thing ? thing : tree_numbered(c, *VIEW(uint32_t, TREE), number, 0);
}
PORT(8c078a80) { c->r[0] = swd_numbered_anywhere(c, (int32_t)c->r[4]); }

