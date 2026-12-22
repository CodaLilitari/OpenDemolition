/* OpenDemolition's port: what the things in an arena are made of, and how they hang together.
 *
 * An object can hang on another, as a turret does on a tank. It then has its place as that one sees it.
 * Most are made from a kit: a piece says which shape an object has, where it is, and which pieces hang
 * on it. Some pieces are nothing to look at but mark a place, such as where a weapon's shots come from.
 * What an object does is up to its method, a routine that answers messages.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"
#include "terrain.h"

#define CLOCK       0x8C203A60u                     /* int16_t: what movements go by */

/* ---- pieces ------------------------------------------------------------------------------------------------- */

/* 0x8C072BA0: which of the pieces that hang on one is for something, or 0 */
static uint32_t piece_for(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t what) {
    ENTER(0x8c072ba0u);
    uint32_t number = piece_of(kit, piece)->child;
    while (number != NONE) {
        const struct piece *p = piece_of(kit, number);
        if (p->shape >> 12 == what) return number;
        number = p->next;
        if (number != NONE) SPEND(18);
    }
    return 0;
}
PORT(8c072ba0) { c->r[0] = piece_for(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C073460 and 0x8C073540: the first piece from one on with a shape, or with a number. Returns where it is, or 0. */
static uint32_t piece_like(kr_ctx *c, uint32_t pieces, uint32_t from, uint32_t shape) {
    ENTER(0x8c073460u);
    for (uint32_t number = from; number != NONE;) {
        uint32_t at = pieces + 28u + 36u * number;
        const struct piece *p = VIEW(struct piece, at);
        if (p->shape == shape) return at;
        number = p->next;
        if (number != NONE) SPEND(16);
    }
    return 0;
}
PORT(8c073460) { c->r[0] = piece_like(c, c->r[4], c->r[5] & 0xFFFFu, c->r[6] & 0xFFFFu); }
PORT(8c073540) {
    ENTER(0x8c073540u);
    uint32_t pieces = c->r[4], wanted = c->r[6] & 0xFFFFu, at = 0;
    for (uint32_t number = c->r[5] & 0xFFFFu; number != NONE;) {
        at = pieces + 28u + 36u * number;
        const struct piece *p = VIEW(struct piece, at);
        if ((uint16_t)p->number == wanted) break;
        at = 0;
        number = p->next;
        if (number != NONE) SPEND(15);
    }
    c->r[0] = at;
}

/* 0x8C0734A0 and 0x8C0734E0: likewise, of what hangs on a piece */
PORT(8c0734a0) {
    ENTER(0x8c0734a0u);
    uint32_t kit = c->r[4], pieces = VIEW(struct kit, kit)->pieces;
    c->r[0] = piece_like(c, pieces, piece_of(kit, c->r[5] & 0xFFFFu)->child, c->r[6] & 0xFFFFu);
}
PORT(8c0734e0) {
    ENTER(0x8c0734e0u);
    c->r[0] = piece_like(c, VIEW(struct kit, c->r[4])->pieces, VIEW(struct piece, c->r[5])->child, c->r[6] & 0xFFFFu);
}

/* 0x8C073500: of what hangs on the piece an object was made from: a mark on it */
static uint32_t mark_on(kr_ctx *c, uint32_t object, uint32_t mark) {
    ENTER(0x8c073500u);
    const struct object *o = VIEW(struct object, object);
    if (!o->kit) return 0;
    return piece_like(c, VIEW(struct kit, o->kit)->pieces, piece_of(o->kit, o->piece)->child, mark);
}
PORT(8c073500) { c->r[0] = mark_on(c, c->r[4], c->r[5] & 0xFFFFu); }

/* 0x8C073840: which picture an object has, where it has one */
PORT(8c073840) {
    ENTER(0x8c073840u);
    const struct object *o = VIEW(struct object, c->r[4]);
    uint32_t kit = o->kit, piece = piece_for(c, kit, o->piece, 11);
    c->r[0] = piece ? VIEW(struct kit, kit)->textures + ((uint32_t)(uint16_t)piece_of(kit, piece)->number << 5) : 0;
}

/* 0x8C073A80: a piece's movement */
static uint32_t movement_of(uint32_t kit, uint32_t piece) {
    uint32_t number = piece_of(kit, piece)->movement, movements = VIEW(struct kit, kit)->movements;
    return number == NONE ? 0 : movements + *VIEW(uint32_t, movements + 4u * number + 4u);
}
PORT(8c073a80) {
    ENTER(0x8c073a80u);
    c->r[0] = movement_of(c->r[4], c->r[5] & 0xFFFFu);
}

/* 0x8C073A20: a model of a piece */
PORT(8c073a20) {
    ENTER(0x8c073a20u);
    c->r[0] = swd_make_model(c, c->r[4], piece_of(c->r[4], c->r[5] & 0xFFFFu)->shape & SHAPE);
}

/* 0x8C073640: where a piece is, seen from what it hangs on */
static void matrix_of(kr_ctx *c, matrix *m, uint32_t piece) {
    ENTER(0x8c073640u);
    const struct piece *p = VIEW(struct piece, piece);
    swd_turn_by_angles(c, &p->angles, m);
    m->m[12] = p->place.x;
    m->m[13] = p->place.y;
    m->m[14] = p->place.z;
}
PORT(8c073640) {
    uint32_t m = c->r[4];
    matrix_of(c, EDIT(matrix, m), c->r[5]);
    c->r[0] = m;
}

/* ---- making ----------------------------------------------------------------------------------------------------- */

static uint32_t bounds_of(uint32_t kit, const struct piece *p) {
    uint32_t all = *VIEW(uint32_t, VIEW(struct kit, kit)->pieces + 12u);
    return p->bounds < 0 ? 0 : *VIEW(uint32_t, all + 4u * (uint32_t)p->bounds);
}

/* 0x8C073BE0: an object without anything */
static uint32_t make_empty(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c073be0u);
    return swd_allocate_cleared(c, bytes);
}
PORT(8c073be0) { c->r[0] = make_empty(c, c->r[4]); }

/* 0x8C072B00: one from a piece, alone */
static uint32_t make_alone(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes) {
    ENTER(0x8c072b00u);
    uint32_t object = swd_allocate_cleared(c, bytes);
    struct object *o = EDIT(struct object, object);
    const struct piece *p = VIEW(struct piece, piece);
    o->flags = p->shape & 0x800 ? FACES_US : 0;
    o->angles = p->angles;
    o->place = p->place;
    o->kit = kit;
    if ((p->shape & SHAPE) <= LAST_SHAPE) o->model = swd_make_model(c, kit, p->shape & SHAPE);
    if (p->bounds >= 0) o->bounds = bounds_of(kit, p);
    return object;
}
PORT(8c072b00) { c->r[0] = make_alone(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C073060 */
uint32_t swd_make(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes, uint32_t how) {
    ENTER(0x8c073060u);
    const struct piece *p = piece_of(kit, piece);
    if (p->shape & 0x8000 || (p->number > 255 && (how & WITHOUT_OPTIONS))) {
        /* It is not an object, but the next one may be. */
        return how & WITH_NEXT && p->next != NONE ? swd_make(c, kit, p->next, 168, how) : 0;
    }
    uint32_t object = make_alone(c, kit, VIEW(struct kit, kit)->pieces + 28u + 36u * piece, bytes);
    struct object *o = EDIT(struct object, object);
    o->piece = (uint16_t)piece;
    o->number = p->number;
    if (how & WITH_SMOOTH_MOVEMENT) {
        uint32_t movement = movement_of(kit, piece);
        if (movement) {
            o->movement = swd_make_player(c, movement);
            o->flags |= MOVES_SMOOTHLY;
            o->since = (int16_t)(*VIEW(int16_t, CLOCK) - *VIEW(int16_t, movement));
        }
    } else {
        o->movement = how & WITH_MOVEMENT ? movement_of(kit, piece) : 0;
        o->since = (int16_t)(*VIEW(int16_t, CLOCK) - (o->movement ? *VIEW(int16_t, o->movement) : 0));
    }
    if (how & IN_PLACE) swd_put_in_place(c, object);
    if (how & WITH_NEXT && p->next != NONE) {
        uint32_t next = swd_make(c, kit, p->next, 168, how | IN_PLACE);
        o->sibling = next;
        if (next) EDIT(struct object, next)->before = object;
    }
    if (!(how & ALONE) && p->child != NONE) {
        uint32_t child = swd_make(c, kit, p->child, 168, how | IN_PLACE | WITHOUT_OPTIONS | WITH_NEXT);
        o->child = child;
        if (child) EDIT(struct object, child)->before = object;
    }
    return object;
}
PORT(8c073060) { c->r[0] = swd_make(c, c->r[4], c->r[5] & 0xFFFFu, c->r[6], c->r[7]); }

/* 0x8C078D80: one that a method answers for. The method may make it itself, or say how large it has to be. */
uint32_t swd_make_with_method(kr_ctx *c, uint32_t method, uint32_t kit, uint32_t piece, uint32_t how) {
    ENTER(0x8c078d80u);
    uint32_t bytes = 0, object;
    if (method) {
        object = swd_ask(c, method, kit, MAKE, piece);
        if (object) {
            if (!VIEW(struct object, object)->method) EDIT(struct object, object)->method = method;
            return object;
        }
        bytes = swd_ask(c, method, 0, HOW_LARGE, 0);
    }
    if (!bytes) bytes = sizeof(struct object);
    if (kit && piece != NONE) {
        object = swd_make(c, kit, piece, bytes, how);
        if (!object) return 0;
    } else {
        object = make_empty(c, bytes);
        EDIT(struct object, object)->kit = kit;
    }
    EDIT(struct object, object)->method = method;
    return object;
}
PORT(8c078d80) { c->r[0] = swd_make_with_method(c, c->r[4], c->r[5], c->r[6] & 0xFFFFu, c->r[7]); }

/* 0x8C0732A0: makes something else of an object */
PORT(8c0732a0) {
    ENTER(0x8c0732a0u);
    uint32_t object = c->r[4], kit = c->r[5], piece = c->r[6] & 0xFFFFu, how = c->r[7];
    const struct piece *p = piece_of(kit, piece);
    struct object *o = EDIT(struct object, object);
    o->model = (p->shape & SHAPE) > LAST_SHAPE ? 0 : swd_make_model(c, kit, p->shape & SHAPE);
    o->bounds = bounds_of(kit, p);
    o->kit = kit;
    o->piece = (uint16_t)piece;
    o->movement = how & WITH_MOVEMENT ? movement_of(kit, piece) : 0;
    o->since = *VIEW(int16_t, CLOCK);
    o->child = 0;
    if (how & ALONE || p->child == NONE) return;
    uint32_t child = swd_make(c, kit, p->child, 168, how | WITHOUT_OPTIONS | WITH_NEXT);
    o->child = child;
    if (!child) return;
    swd_put_in_place(c, child);
    EDIT(struct object, child)->before = object;
}

/* 0x8C0738A0: changes the flags of all models of an object, of those beside it and of what hangs on them, and what they
 * glow in; 0x8C073920 has other ways to say which */
static void set_models(kr_ctx *c, uint32_t object, uint32_t set, uint32_t keep, uint16_t glow) {
    ENTER(0x8c0738a0u);
    while (object) {
        const struct object *o = VIEW(struct object, object);
        const uint32_t models[2] = {o->model, o->far_model == o->model ? 0 : o->far_model};
        for (int i = 0; i < 2; i++) {
            if (!models[i]) continue;
            *EDIT(uint32_t, models[i] + 12u) = (*VIEW(uint32_t, models[i] + 12u) & keep) ^ set;
            *EDIT(uint16_t, models[i] + 0x36u) = glow;
        }
        set_models(c, o->child, set, keep, glow);
        object = o->sibling;
        if (object) SPEND(35);
    }
}
PORT(8c0738a0) { set_models(c, c->r[4], c->r[5], c->r[6], (uint16_t)c->r[7]); }
PORT(8c073920) {
    ENTER(0x8c073920u);
    set_models(c, c->r[4], c->r[5], ~(c->r[6] ^ c->r[5]), (uint16_t)((c->r[7] & 0xFFFFu) / 12u));
}

#define DETAIL      0x8C0E8C44u                     /* uint8_t */
#define FAR_FACTOR  0x8C1E87FCu                     /* int16_t */
/* 0x8C073680: gives an object the model that it has from far away, if its kit has one for it */
static void add_far_model(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073680u);
    struct object *o = EDIT(struct object, object);
    uint32_t kit = o->kit, number = kit ? piece_for(c, kit, o->piece, IS_FAR_MODEL) : 0;
    if (!number) {
        o->far_model = 0;
        o->far_from = 0.0f;
        return;
    }
    const struct piece *p = piece_of(kit, number);
    if (p->shape & 0x800) o->flags |= FAR_FACES_US;
    uint32_t shape = p->shape & SHAPE, model = 0;
    if (shape <= LAST_SHAPE)
        model = shape == (piece_of(kit, o->piece)->shape & SHAPE) ? o->model : swd_make_model(c, kit, shape);
    o->far_model = model;
    float detail = (float)*VIEW(uint8_t, DETAIL), factor = (float)*VIEW(int16_t, FAR_FACTOR);
    o->far_from = (p->number ? (float)(uint16_t)p->number : o->radius * factor) * detail * 0.0078125f;
    if (o->far_model && o->far_from == 0.0f) o->far_from = factor * (detail * 1.5f) * 0.0078125f;
}
PORT(8c073680) { add_far_model(c, c->r[4]); }

/* 0x8C073800: and all that hangs on it */
static void add_far_models(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073800u);
    add_far_model(c, object);
    for (uint32_t child = VIEW(struct object, object)->child; child;) {
        add_far_models(c, child);
        child = VIEW(struct object, child)->sibling;
        if (child) SPEND(5);
    }
}
PORT(8c073800) { add_far_models(c, c->r[4]); }

/* 0x8C078E40: one like another, which can be a mere note of where one belongs */
uint32_t swd_make_like(kr_ctx *c, uint32_t example) {
    ENTER(0x8c078e40u);
    const struct object *e = VIEW(struct object, example);
    uint32_t object = swd_make_with_method(c, e->method, e->kit, e->piece, e->flags & MOVES ? WITH_MOVEMENT : 0);
    struct object *o = EDIT(struct object, object);
    o->flags |= e->flags;
    o->number = e->number;
    o->unknown_9 = e->unknown_9;
    o->unknown_b = e->unknown_b;
    o->place = e->place;
    o->angles = e->angles;
    if (e->strength && e->full_strength) {
        o->strength = e->strength;
        o->full_strength = e->full_strength;
        for (uint32_t child = o->child; child;) {
            EDIT(struct object, child)->strength = e->strength;
            child = VIEW(struct object, child)->sibling;
            if (child) SPEND(6);
        }
    }
    add_far_models(c, object);
    return object;
}
PORT(8c078e40) { c->r[0] = swd_make_like(c, c->r[4]); }

/* ---- hanging together --------------------------------------------------------------------------------------------- */

/* 0x8C073C80 and 0x8C073CC0: hangs an object on another, behind what hangs there already or before it */
static void hang_last(kr_ctx *c, uint32_t parent, uint32_t object) {
    ENTER(0x8c073c80u);
    uint32_t last = VIEW(struct object, parent)->child;
    if (last) {
        for (uint32_t next; (next = VIEW(struct object, last)->sibling) != 0; last = next) SPEND(4);
        EDIT(struct object, last)->sibling = object;
        EDIT(struct object, object)->before = last;
    } else {
        EDIT(struct object, parent)->child = object;
        EDIT(struct object, object)->before = parent;
    }
}
static void hang_first(kr_ctx *c, uint32_t parent, uint32_t object) {
    ENTER(0x8c073cc0u);
    uint32_t first = VIEW(struct object, parent)->child;
    EDIT(struct object, parent)->child = object;
    EDIT(struct object, object)->sibling = first;
    EDIT(struct object, object)->before = parent;
    if (first) EDIT(struct object, first)->before = object;
}
PORT(8c073c80) { hang_last(c, c->r[4], c->r[5]); }
PORT(8c073cc0) { hang_first(c, c->r[4], c->r[5]); }

/* 0x8C073CE0: takes it off */
static void take_off(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073ce0u);
    struct object *o = EDIT(struct object, object);
    if (!o->before) return;
    struct object *before = EDIT(struct object, o->before);
    *(before->child == object ? &before->child : &before->sibling) = o->sibling;
    if (o->sibling) EDIT(struct object, o->sibling)->before = o->before;
    o->sibling = 0;
    o->before = 0;
}
PORT(8c073ce0) {
    uint32_t object = c->r[4];
    take_off(c, object);
    c->r[0] = object;
}

/* 0x8C073D60 */
uint32_t swd_parent(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073d60u);
    uint32_t before = VIEW(struct object, object)->before;
    while (before && VIEW(struct object, before)->child != object) {
        object = before;
        before = VIEW(struct object, object)->before;
        if (before) SPEND(7);
    }
    return before;
}
PORT(8c073d60) { c->r[0] = swd_parent(c, c->r[4]); }

/* 0x8C073D80: what it hangs on in the end */
uint32_t swd_topmost(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073d80u);
    if (!VIEW(struct object, object)->before) return object;
    for (;;) {
        object = swd_parent(c, object);
        if (!VIEW(struct object, object)->before) return object;
        SPEND(5);
    }
}
PORT(8c073d80) { c->r[0] = swd_topmost(c, c->r[4]); }

/* 0x8C073C00: gives an object more memory, and tells those around it */
PORT(8c073c00) {
    ENTER(0x8c073c00u);
    uint32_t old = c->r[4], bytes = c->r[5];
    c->r[4] = old;
    c->r[5] = bytes;
    CALL(0x8C0BDCE0u);
    uint32_t object = c->r[0];
    const struct object *o = VIEW(struct object, object);
    if (o->before) {
        struct object *before = EDIT(struct object, o->before);
        *(before->child == old ? &before->child : &before->sibling) = object;
    }
    if (o->child) EDIT(struct object, o->child)->before = object;
    if (o->sibling) EDIT(struct object, o->sibling)->before = object;
}

/* 0x8C073DC0: the object with a number among an object, those beside it and what hangs on them; 0x8C073E20: only what
 * hangs on it */
static uint32_t find_from(kr_ctx *c, uint32_t object, int32_t number) {
    ENTER(0x8c073dc0u);
    const struct object *o = VIEW(struct object, object);
    if (o->number == number) return object;
    uint32_t found = o->sibling ? find_from(c, o->sibling, number) : 0;
    return found || !o->child ? found : find_from(c, o->child, number);
}
PORT(8c073dc0) { c->r[0] = find_from(c, c->r[4], (int32_t)c->r[5]); }
PORT(8c073e20) {
    ENTER(0x8c073e20u);
    uint32_t child = VIEW(struct object, c->r[4])->child;
    c->r[0] = child ? find_from(c, child, (int32_t)c->r[5]) : 0;
}

/* 0x8C073E40: the first object among them with a mark, and the mark */
static uint32_t find_mark(kr_ctx *c, uint32_t object, uint32_t mark, uint32_t result) {
    ENTER(0x8c073e40u);
    uint32_t at = mark_on(c, object, mark);
    *EDIT(uint32_t, result) = at;
    if (at) return object;
    const struct object *o = VIEW(struct object, object);
    uint32_t found = o->sibling ? find_mark(c, o->sibling, mark, result) : 0;
    return found || !o->child ? found : find_mark(c, o->child, mark, result);
}
PORT(8c073e40) { c->r[0] = find_mark(c, c->r[4], c->r[5] & 0xFFFFu, c->r[6]); }

/* ---- where things are ------------------------------------------------------------------------------------------------ */

static void round_angles(vector *angles) {          /* to twenty bits */
    float *angle = &angles->x;
    for (int i = 0; i < 3; i++) angle[i] = (float)((int32_t)((uint32_t)whole(angle[i]) << 12) >> 12);
}

/* 0x8C074000: only turns it */
void swd_turn_in_place(kr_ctx *c, uint32_t object) {
    ENTER(0x8c074000u);
    struct object *o = EDIT(struct object, object);
    round_angles(&o->angles);
    swd_turn_by_angles(c, &o->angles, &o->at);
    o->at.m[15] = 0.0f;
}
PORT(8c074000) { swd_turn_in_place(c, c->r[4]); }

/* 0x8C074060 */
void swd_put_in_place(kr_ctx *c, uint32_t object) {
    ENTER(0x8c074060u);
    struct object *o = EDIT(struct object, object);
    o->at.m[12] = o->place.x;
    o->at.m[13] = o->place.y;
    o->at.m[14] = o->place.z;
    round_angles(&o->angles);
    swd_turn_by_angles(c, &o->angles, &o->at);
    o->at.m[15] = 0.0f;
}
PORT(8c074060) { swd_put_in_place(c, c->r[4]); }

/* 0x8C0740E0 and 0x8C074140: the same for one with a size of its own, which is where its matrix has nothing else */
PORT(8c0740e0) {
    ENTER(0x8c0740e0u);
    struct object *o = EDIT(struct object, c->r[4]);
    float size = o->at.m[15];
    vector by = {size, size, size};
    swd_put_in_place(c, c->r[4]);
    swd_stretched(c, &o->at, &by, &o->at);
    o->at.m[15] = size;
}
PORT(8c074140) {
    ENTER(0x8c074140u);
    struct object *o = EDIT(struct object, c->r[4]);
    float size = (float)(uint16_t)whole(o->at.m[15]);
    vector by = {size, size, size};
    swd_turn_in_place(c, c->r[4]);
    swd_stretched(c, &o->at, &by, &o->at);
    o->at.m[15] = size;
}

/* 0x8C073960 and 0x8C0739C0: puts it where a piece is, and hangs it on something, last or first */
static void place_like(kr_ctx *c, uint32_t object, uint32_t piece) {
    struct object *o = EDIT(struct object, object);
    const struct piece *p = VIEW(struct piece, piece);
    o->angles = p->angles;
    o->place = p->place;
    swd_put_in_place(c, object);
}
PORT(8c073960) {
    ENTER(0x8c073960u);
    uint32_t parent = c->r[4], object = c->r[6];
    place_like(c, object, c->r[5]);
    hang_last(c, parent, object);
}
PORT(8c0739c0) {
    ENTER(0x8c0739c0u);
    uint32_t parent = c->r[4], object = c->r[6];
    place_like(c, object, c->r[5]);
    hang_first(c, parent, object);
}

/* 0x8C073EC0 and 0x8C073F20: its matrix and its place in the world. What hangs on something shares one store for them. */
#define MATRIX_IN_WORLD 0x8C0ED220u
#define PLACE_IN_WORLD  0x8C0ED260u
uint32_t swd_in_world(kr_ctx *c, uint32_t object) {
    ENTER(0x8c073ec0u);
    uint32_t result = object + offsetof(struct object, at);
    while ((object = swd_parent(c, object)) != 0) {
        swd_combine(c, &VIEW(struct object, object)->at, VIEW(matrix, result), EDIT(matrix, MATRIX_IN_WORLD));
        result = MATRIX_IN_WORLD;
        SPEND(12);
    }
    return result;
}
PORT(8c073ec0) { c->r[0] = swd_in_world(c, c->r[4]); }
PORT(8c073f20) {
    ENTER(0x8c073f20u);
    uint32_t object = c->r[4], result = object + offsetof(struct object, at) + 48u;
    while ((object = swd_parent(c, object)) != 0) {
        swd_place(c, &VIEW(struct object, object)->at, VIEW(vector, result), EDIT(vector, PLACE_IN_WORLD));
        result = PLACE_IN_WORLD;
        SPEND(12);
    }
    c->r[0] = result;
}

/* 0x8C073F80 and 0x8C073FC0: the same for a piece that hangs on it */
PORT(8c073f80) {
    ENTER(0x8c073f80u);
    uint32_t result = c->r[4], piece = c->r[6], object = swd_in_world(c, c->r[5]);
    matrix m;
    memset(&m, 0, sizeof m);
    matrix_of(c, &m, piece);
    swd_combine(c, VIEW(matrix, object), &m, EDIT(matrix, result));
    c->r[0] = result;
}
PORT(8c073fc0) {
    ENTER(0x8c073fc0u);
    uint32_t result = c->r[4], piece = c->r[6], object = swd_in_world(c, c->r[5]);
    swd_place(c, VIEW(matrix, object), &VIEW(struct piece, piece)->place, EDIT(vector, result));
    c->r[0] = result;
}

/* 0x8C0741A0: how high whatever an object stands on is at a place, where that faces if `normal` is given, and which kind
 * of ground it is (`ground`: an address), or none */
static float height_under(kr_ctx *c, uint32_t object, const vector *place, vector *normal, uint32_t ground) {
    ENTER(0x8c0741a0u);
    uint32_t kind = swd_ground_of_cell_at(c, place->x, place->z);
    float height = *VIEW(int16_t, kind + 30u) & 4 ? NO_GROUND : swd_height_at(c, place->x, place->z);
    int found = 0;
    for (int i = 0; i < 2; i++) {
        uint32_t under = VIEW(struct object, object)->stands_on[i];
        if (!under && i == 0) break;
        float there = under ? swd_height_on(c, under, place, normal, height) : 0.0f;
        if (there == 0.0f) continue;
        height = there;
        found = 1;
    }
    if (!found && normal) {
        swd_slope_at(c, normal, place->x, place->z);
        swd_unit_of(c, normal, normal);
    }
    if (ground) *EDIT(uint32_t, ground) = found ? 0 : kind;
    return height;
}
PORT(8c0741a0) {
    float height = height_under(c, c->r[4], VIEW(vector, c->r[5]), c->r[6] ? EDIT(vector, c->r[6]) : NULL, c->r[7]);
    kr_setf(c, 0, height);
}

/* 0x8C0742C0 and 0x8C074320: a matrix that stands there, or on the ground */
PORT(8c0742c0) {
    ENTER(0x8c0742c0u);
    const vector *place = VIEW(vector, c->r[5]);
    matrix *m = EDIT(matrix, c->r[6]);
    vector normal;
    float height = height_under(c, c->r[4], place, &normal, 0);
    m->m[12] = place->x;
    m->m[13] = height;
    m->m[14] = place->z;
    swd_stand(c, m, &normal);
}
PORT(8c074320) {
    ENTER(0x8c074320u);
    matrix *m = EDIT(matrix, c->r[4]);
    float x = kr_f(c, 4), z = kr_f(c, 5);
    vector normal;
    swd_slope_at(c, &normal, x, z);
    swd_unit_of(c, &normal, &normal);
    m->m[12] = x;
    m->m[13] = swd_height_at(c, x, z);
    m->m[14] = z;
    swd_stand(c, m, &normal);
}

/* 0x8C074420: looks from where an object is */
PORT(8c074420) {
    ENTER(0x8c074420u);
    uint32_t how = c->r[5];
    c->r[4] = swd_in_world(c, c->r[4]);
    c->r[5] = how;
    CALL(0x8C075100u);
}

/* 0x8C0743A0: how large it is with everything that hangs on it */
static float take_radius(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0743a0u);
    struct object *o = EDIT(struct object, object);
    float radius = o->model ? *VIEW(float, o->model + 48u) : 0.0f;
    for (uint32_t child = o->child; child;) {
        float reach = take_radius(c, child);
        reach = swd_length(c, PLACE_IN(&VIEW(struct object, child)->at)) + reach;
        if (!(radius > reach)) radius = reach;
        child = VIEW(struct object, child)->sibling;
        if (child) SPEND(14);
    }
    o->radius = radius;
    return radius;
}
PORT(8c0743a0) { kr_setf(c, 0, take_radius(c, c->r[4])); }

/* ---- the beginning and the end ----------------------------------------------------------------------------------------- */

/* 0x8C077AA0: into the lists it belongs in. Returns its node. */
static uint32_t enter(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077aa0u);
    take_radius(c, object);
    if (VIEW(struct object, object)->flags & MOVES) swd_add(c, MOVING, object);
    if (VIEW(struct object, object)->flags & IS_TOLD) swd_add(c, TOLD, object);
    return swd_add(c, ALL, object);
}
PORT(8c077aa0) { c->r[0] = enter(c, c->r[4]); }

/* 0x8C077B00: the same for a new one, unless it says no. Returns its node, or 0. */
PORT(8c077b00) {
    ENTER(0x8c077b00u);
    uint32_t object = c->r[4];
    swd_put_in_place(c, object);
    if (swd_send(c, object, BEGIN, 0) < 0) {
        c->r[0] = 0;
        return;
    }
    if (VIEW(struct object, object)->flags & HAS_SHADOW) {
        if (!VIEW(struct object, object)->shadow) {
            c->r[4] = object;
            CALL(0x8C08D520u);                      /* a shadow of its own, */
            if (!c->r[0]) {
                c->r[4] = object;
                CALL(0x8C08D4A0u);                  /* or the usual one */
            }
        }
        c->r[4] = object;
        CALL(0x8C08D0A0u);
    }
    c->r[0] = enter(c, object);
}

/* 0x8C077C00 */
void swd_end(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077c00u);
    swd_send(c, object, END, 0);
    if (VIEW(struct object, object)->flags & IS_TOLD) swd_remove(c, TOLD, object);
    if (VIEW(struct object, object)->flags & MOVES) swd_remove(c, MOVING, object);
    if (VIEW(struct object, object)->flags & HAS_TIMER) swd_remove(c, TIMERS, object);
}
PORT(8c077c00) {
    uint32_t object = c->r[4];
    swd_end(c, object);
    c->r[0] = object;
}
PORT(8c077c60) {
    ENTER(0x8c077c60u);
    uint32_t object = c->r[4];
    swd_remove(c, ALL, object);
    swd_end(c, object);
}

static void free_models(kr_ctx *c, uint32_t object) {
    const struct object *o = VIEW(struct object, object);
    if (o->far_model && o->far_model != o->model) swd_free_model(c, o->far_model);
}

/* 0x8C077CA0: and what is beside it */
void swd_delete(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077ca0u);
    while (object) {
        swd_end(c, object);
        free_models(c, object);
        const struct object *o = VIEW(struct object, object);
        if (o->flags & MOVES_SMOOTHLY) swd_free(c, o->movement);
        swd_free_model(c, o->model);
        swd_delete(c, o->child);
        uint32_t next = o->sibling;
        swd_free(c, object);
        object = next;
        if (object) SPEND(32);
    }
}
PORT(8c077ca0) { swd_delete(c, c->r[4]); }

/* 0x8C0733E0: only gives back their memory */
static void free_objects(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0733e0u);
    while (object) {
        free_models(c, object);
        const struct object *o = VIEW(struct object, object);
        swd_free_model(c, o->model);
        free_objects(c, o->child);
        uint32_t next = o->sibling;
        swd_free(c, object);
        object = next;
        if (object) SPEND(22);
    }
}
PORT(8c0733e0) { free_objects(c, c->r[4]); }

/* 0x8C073000: leaves only the object itself */
PORT(8c073000) {
    ENTER(0x8c073000u);
    uint32_t object = c->r[4];
    struct object *o = EDIT(struct object, object);
    if (o->far_model) {
        if (o->far_model != o->model) swd_free_model(c, o->far_model);
        o->far_model = 0;
        o->far_from = 0.0f;
    }
    swd_free_model(c, o->model);
    o->model = 0;
    swd_delete(c, o->child);
    o->child = 0;
}

/* 0x8C077D40 */
void swd_delete_with_shadow(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077d40u);
    if (VIEW(struct object, object)->shadow) {
        c->r[4] = VIEW(struct object, object)->shadow;
        CALL(0x8C08D060u);
    }
    swd_delete(c, object);
}
PORT(8c077d40) { swd_delete_with_shadow(c, c->r[4]); }

/* 0x8C077D80: or what only begins like an object */
static void delete_any(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077d80u);
    if (VIEW(struct object, object)->kind != 255) {
        swd_delete_with_shadow(c, object);
        return;
    }
    swd_end(c, object);
    swd_free(c, object);
}
PORT(8c077d80) { delete_any(c, c->r[4]); }

/* 0x8C077DC0: the one at a node, and 0x8C077E00: wherever it is */
static void delete_at(kr_ctx *c, uint32_t node) {
    ENTER(0x8c077dc0u);
    if (!node) return;
    uint32_t object = THING_AT(node);
    swd_give_back(node);
    swd_delete_with_shadow(c, object);
}
static void delete_anywhere(kr_ctx *c, uint32_t object) {
    ENTER(0x8c077e00u);
    delete_at(c, swd_node_anywhere(c, object));
}
PORT(8c077dc0) { delete_at(c, c->r[4]); }
PORT(8c077e00) { delete_anywhere(c, c->r[4]); }

/* 0x8C077E20: and announces it */
PORT(8c077e20) {
    ENTER(0x8c077e20u);
    uint32_t object = c->r[4];
    c->r[6] = c->r[5];
    c->r[5] = 17;
    CALL(*VIEW(uint32_t, ANNOUNCE));
    delete_anywhere(c, object);
}

/* 0x8C077E60: one that hangs on another */
PORT(8c077e60) {
    ENTER(0x8c077e60u);
    uint32_t object = c->r[4];
    take_off(c, object);
    swd_delete(c, object);
}

/* 0x8C073D20: takes it off and leaves it where it is */
PORT(8c073d20) {
    ENTER(0x8c073d20u);
    uint32_t object = c->r[4];
    swd_end(c, object);
    uint32_t in_world = swd_in_world(c, object);
    swd_copy_blocks(c, &EDIT(struct object, object)->at, VIEW(matrix, in_world), 4);
    take_off(c, object);
    c->r[0] = object;
}

/* 0x8C077E80: all of a list, and 0x8C077EE0: of one that they leave by themselves when they end */
static void delete_list(kr_ctx *c, uint32_t list) {
    ENTER(0x8c077e80u);
    while (VIEW(struct list, list)->last != list) {
        uint32_t node = VIEW(struct list, list)->first, object = THING_AT(node);
        swd_give_back(node);
        swd_delete_with_shadow(c, object);
        if (VIEW(struct list, list)->last != list) SPEND(16);
    }
}
static void delete_listed(kr_ctx *c, uint32_t list) {
    ENTER(0x8c077ee0u);
    while (VIEW(struct list, list)->last != list) {
        uint32_t node = VIEW(struct list, list)->first, object = THING_AT(node);
        if (object) delete_any(c, object);
        else swd_give_back(node);
        if (VIEW(struct list, list)->last != list) SPEND(32);
    }
}
PORT(8c077e80) { delete_list(c, c->r[4]); }
PORT(8c077ee0) { delete_listed(c, c->r[4]); }

/* 0x8C078120: a tree with all in it */
static void delete_tree(kr_ctx *c, uint32_t tree) {
    ENTER(0x8c078120u);
    if (!tree) return;
    if (VIEW(struct tree, tree)->kind == LEAF) {
        delete_list(c, LEAF_LIST(tree));
    } else {
        delete_tree(c, VIEW(struct tree, tree)->low);
        delete_tree(c, VIEW(struct tree, tree)->high);
    }
    swd_free(c, tree);
}
PORT(8c078120) { delete_tree(c, c->r[4]); }

/* ---- all of it ------------------------------------------------------------------------------------------------------ */

#define CHOSEN      0x8C214440u                     /* six bytes that a menu sets, */
#define CHOSEN_NOW  0x8C20C130u                     /* and what this arena has of them */

/* 0x8C079880: before an arena is loaded. All that has been left in the lists is forgotten. */
static void begin_list(uint32_t list) {
    *EDIT(struct list, list) = (struct list){list + offsetof(struct list, nothing), 0, list};
}
PORT(8c079880) {
    ENTER(0x8c079880u);
    begin_list(FREE_NODES);
    for (uint32_t i = 0; i < NODES; i++) {
        if (i) SPEND(9);
        uint32_t node = FIRST_NODE + i * sizeof(struct node), first = NEXT(FREE_NODES);
        *EDIT(uint32_t, FREE_NODES) = node;
        EDIT(struct node, first)->previous = node;
        EDIT(struct node, node)->next = first;
        EDIT(struct node, node)->previous = FREE_NODES;
    }
    memcpy(kr_port_edit(CHOSEN_NOW, 6), kr_port_view(CHOSEN, 6), 6);
    *EDIT(uint32_t, IN_SKY) = 0;
    static const uint32_t lists[] = {EXAMPLES, ALL, SECOND, MOVING, TOLD, TIMERS, NUMBERED, 0x8C20C1A0u, 0x8C20C140u};
    for (unsigned i = 0; i < sizeof lists / sizeof *lists; i++) begin_list(lists[i]);
    swd_fill(c, KITS, 0, 4u * KIT_COUNT);
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(4);
        *EDIT(uint32_t, PLAYERS + 4u * i) = 0;
    }
    static const uint32_t words[] = {ARENA, 0x8C214238u, 0x8C20C208u, 0x8C20C13Cu, 0x8C20C234u, 0x8C20C16Cu, 0x8C21423Cu};
    for (unsigned i = 0; i < sizeof words / sizeof *words; i++) *EDIT(uint32_t, words[i]) = 0;
    *EDIT(uint8_t, 0x8C214398u) = *VIEW(uint8_t, 0x8C21425Eu + 36u * *VIEW(uint8_t, 0x8C20C138u));
}

/* 0x8C079A40: and when it is left */
PORT(8c079a40) {
    ENTER(0x8c079a40u);
    free_objects(c, *VIEW(uint32_t, IN_SKY));
    uint32_t arena = *VIEW(uint32_t, ARENA);
    if (arena) {
        swd_end(c, arena);
        swd_free(c, arena);
    }
    uint32_t memory = *VIEW(uint32_t, 0x8C214238u);
    if (memory) swd_free(c, memory);
    delete_list(c, EXAMPLES);
    delete_list(c, ALL);
    delete_list(c, SECOND);
    delete_tree(c, *VIEW(uint32_t, TREE));
    *EDIT(uint32_t, TREE) = 0;
    delete_listed(c, TIMERS);
    delete_listed(c, TOLD);
    delete_list(c, MOVING);
    while (VIEW(struct list, NUMBERED)->last != NUMBERED) {
        uint32_t node = VIEW(struct list, NUMBERED)->first, next = NEXT(node);
        EDIT(struct node, next)->previous = NUMBERED;
        EDIT(struct list, NUMBERED)->first = next;
        swd_free(c, node);
        if (VIEW(struct list, NUMBERED)->last != NUMBERED) SPEND(8);
    }
    for (uint32_t i = KIT_COUNT; i--;) {
        uint32_t at = KITS + 4u * i;
        if (*VIEW(uint32_t, at)) {
            c->r[4] = *VIEW(uint32_t, at);
            CALL(0x8C05DD60u);                      /* frees a kit */
            *EDIT(uint32_t, at) = 0;
        }
        if (i) SPEND(9);
    }
}
