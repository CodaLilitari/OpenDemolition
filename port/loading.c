/* OpenDemolition's port: an arena, as it comes from its file.
 *
 * The file is a FORM of chunks in an order in which each finds what it needs: the pictures to look at while it loads, the ground,
 * the map, a tree that divides it, the roads, the arena's own kit, and then its objects, each a FORM too. An object says which
 * piece of the kit it is, where it stands and what routine it answers with, by the name of the module that once held that. Some
 * of them are only examples: they stay out of sight, and say where vehicles begin and things are to be found.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "loading.h"
#include "arenas.h"
#include "camera.h"
#include "disc.h"
#include "faster.h"
#include "files.h"
#include "match.h"
#include "screen.h"
#include "terrain.h"
#include "text.h"
#include "things.h"

/* ---- modules ---------------------------------------------------------------------------------------------------------------------- */

#define MODULES 0x8C0EBBF8u                         /* uint32_t[3]: tables of names, each with a routine behind it */

/* 0x8C053CA0 */
static uint32_t find_module(kr_ctx *c, uint32_t table, uint32_t name) {
    ENTER(0x8c053ca0u);
    FRAME(20);
    for (uint32_t at = table; *VIEW(uint32_t, at);) {
        if (swd_same_text(c, *VIEW(uint32_t, at), name)) return *VIEW(uint32_t, at + 4u);
        at += 8u;
        if (*VIEW(uint32_t, at)) SPEND(13);
    }
    return 0;
}
PORT(8c053ca0) { c->r[0] = find_module(c, c->r[4], c->r[5]); }

/* 0x8C053D00 */
uint32_t swd_method_named(kr_ctx *c, uint32_t kind, uint32_t name) {
    ENTER(0x8c053d00u);
    FRAME(4);
    return find_module(c, *VIEW(uint32_t, MODULES + 4u * kind), name);
}
PORT(8c053d00) { c->r[0] = swd_method_named(c, c->r[4], c->r[5]); }

/* ---- the tree --------------------------------------------------------------------------------------------------------------------- */

static void append(uint32_t list, uint32_t node) {
    struct list *l = EDIT(struct list, list);
    struct node *n = EDIT(struct node, node);
    uint32_t last = l->last;
    l->last = node;
    EDIT(struct node, last)->next = node;
    n->previous = last;
    n->next = list + (uint32_t)offsetof(struct list, nothing);
}

/* 0x8C06B2C0: a part of it, with all that is below */
static uint32_t read_tree(kr_ctx *c, uint32_t at) {
    ENTER(0x8c06b2c0u);
    FRAME(16);
    uint32_t kind = swd_next_half(c, at), tree = swd_allocate(c, sizeof(struct tree));
    struct tree *t = EDIT(struct tree, tree);
    t->kind = kind;
    if (kind == LEAF) {
        uint32_t list = LEAF_LIST(tree);
        *EDIT(struct list, list) = (struct list){list + (uint32_t)offsetof(struct list, nothing), 0, list};
        return tree;
    }
    t->at = whole((float)(int32_t)swd_next_number(c, at) * (1.0f / 65536.0f));
    t->low = read_tree(c, at);
    t->high = read_tree(c, at);
    return tree;
}
PORT(8c06b2c0) { c->r[0] = read_tree(c, c->r[4]); }

/* 0x8C06B600: a BSP */
static void read_the_tree(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06b600u);
    FRAME(8);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t tree = read_tree(c, at);
    *EDIT(uint32_t, TREE) = tree;
}
PORT(8c06b600) { read_the_tree(c, c->r[4]); }

/* 0x8C06B360: puts a node into the leaf where its object stands */
static void enter_leaf(kr_ctx *c, uint32_t tree, uint32_t node) {
    ENTER(0x8c06b360u);
    FRAME(4);
    const struct tree *t = VIEW(struct tree, tree);
    if (t->kind == LEAF) {
        append(LEAF_LIST(tree), node);
    } else if (t->kind == DIVIDES_X || t->kind == DIVIDES_Z) {
        const vector *place = &VIEW(struct object, THING_AT(node))->place;
        enter_leaf(c, (t->kind == DIVIDES_X ? place->x : place->z) > (float)t->at ? t->high : t->low, node);
    }
}
PORT(8c06b360) { enter_leaf(c, c->r[4], c->r[5]); }

/* 0x8C06B400: a leaf by its number. Its digits say which way to go, 1 for the higher part, and before them stands one more 1. */
static uint32_t leaf_numbered(kr_ctx *c, uint32_t number) {
    ENTER(0x8c06b400u);
    uint32_t tree = *VIEW(uint32_t, TREE);
    if ((int32_t)number > 0) {
        while ((int32_t)(number += number) > 0) SPEND(3);
    }
    while (VIEW(struct tree, tree)->kind != LEAF) {
        number += number;
        SPEND(10);
        tree = (int32_t)number < 0 ? VIEW(struct tree, tree)->high : VIEW(struct tree, tree)->low;
    }
    return tree;
}
PORT(8c06b400) { c->r[0] = leaf_numbered(c, c->r[4]); }

/* ---- small parts ------------------------------------------------------------------------------------------------------------------ */

#define HEADER_VALUES 0x8C1E87FCu                   /* int16_t[8]: the first says how far one sees (objects.c) */

/* 0x8C06B440: a HEAD */
static void read_header(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06b440u);
    FRAME(44);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t tile_size = swd_next_half(c, at), roads = swd_next_half(c, at), crossings = swd_next_half(c, at);
    swd_next_half(c, at);                           /* how many kits, */
    swd_next_half(c, at);                           /* and how many objects */
    int32_t count = (bytes - 10) / 2;
    if (count > 8) count = 8;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(9);
        uint32_t value = swd_next_half(c, at);
        *EDIT(uint16_t, HEADER_VALUES + 2u * (uint32_t)i) = (uint16_t)value;
    }
    *EDIT(uint16_t, TILE_SIZE) = (uint16_t)tile_size;
    swd_begin_roads(c, roads, crossings);
}
PORT(8c06b440) { read_header(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06B4E0: an XOBF, which is a kit. The arena's own come behind those that all arenas have. */
#define FIRST_OWN_KIT 19u
static void read_own_kit(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c06b4e0u);
    FRAME(12);
    uint32_t i = FIRST_OWN_KIT;
    while (*VIEW(uint32_t, KITS + 4u * i)) {
        i++;
        if (*VIEW(uint32_t, KITS + 4u * i)) SPEND(5);
    }
    uint32_t kit = swd_read_kit(c, bytes);
    *EDIT(uint32_t, KITS + 4u * i) = kit;
}
PORT(8c06b4e0) { read_own_kit(c, c->r[4]); }

/* 0x8C06B520: a SUNA, where the light comes from: how high, how far round and, if there is more, how strong */
#define SUN 0x8C2143A0u                             /* vector */
static void read_sun(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06b520u);
    uint32_t up = swd_half_at(data) << 4, round = swd_half_at(data + 2u) << 4;
    float strength = bytes > 12 ? (float)swd_half_at(data + 12u) * (1.0f / 4096.0f) : 1.0f;
    vector *sun = EDIT(vector, SUN);
    sun->x = kr_turn_sine(round) * kr_turn_sine(up + 0x4000u) * strength;
    sun->y = -kr_turn_sine(up) * strength;
    sun->z = strength * (kr_turn_sine(up + 0x4000u) * kr_turn_sine(round + 0x4000u));
}
PORT(8c06b520) { read_sun(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06B5C0: an XENV, the picture that is seen in what shines */
static void read_shine(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06b5c0u);
    FRAME(8);
    swd_load_pictures(c, data, bytes, 0x8C1B702Cu, 0x8C1B70FCu, 0x8C1B60C0u);
}
PORT(8c06b5c0) { read_shine(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06B620: an AIMP, which says where one can go (ways.c) */
#define WAYS       0x8C214238u                      /* uint32_t: a copy of it, */
#define WAYS_BYTES 0x8C214240u                      /* and how large that is */
static void read_ways(kr_ctx *c, uint32_t data, uint32_t bytes) {
    ENTER(0x8c06b620u);
    FRAME(12);
    *EDIT(uint32_t, WAYS_BYTES) = bytes;
    uint32_t copy = swd_allocate(c, bytes);
    swd_copy(c, copy, data, bytes);
    *EDIT(uint32_t, WAYS) = copy;
}
PORT(8c06b620) { read_ways(c, c->r[4], c->r[5]); }

/* 0x8C06B660: a RECT, a part of the map with a number */
struct named_area {
    uint32_t next, previous;                        /* a node of NUMBERED */
    int16_t number, unknown;
    struct area is;
};
_Static_assert(offsetof(struct named_area, is) == 12, "an area");
static void read_area(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06b660u);
    FRAME(24);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t area = swd_allocate(c, sizeof(struct named_area));
    struct named_area *a = EDIT(struct named_area, area);
    a->is.x = (int16_t)swd_next_half(c, at);
    a->is.z = (int16_t)swd_next_half(c, at);
    a->is.wide = (int16_t)(swd_next_half(c, at) - (uint32_t)a->is.x + 1u);
    a->is.high = (int16_t)(swd_next_half(c, at) - (uint32_t)a->is.z + 1u);
    swd_next_half(c, at);
    a->number = (int16_t)swd_next_half(c, at);
    a->unknown = (int16_t)swd_next_half(c, at);
    append(NUMBERED, area);
}
PORT(8c06b660) { read_area(c, c->r[4]); }

/* ---- objects ---------------------------------------------------------------------------------------------------------------------- */

/* What an object of the file is. All others are what the game treats them as (vehicles.h), and are entered as always. */
enum { STANDS_STILL = 0, IS_FOURTH_KIND = 4, IS_EXAMPLE = 5, IS_LAMP = 6 };
#define NOT_IN_FILE 0x39801u                        /* flags that only the game itself sets */
#define NOT_FOR_TWO 2u                              /* and one that means something else there: no match for more than one has it */
#define LAMPS 0x8C20BD94u                           /* struct list: only while it loads */
struct lamp {
    struct object is;
    uint32_t unknown[3];
    int16_t unknown_too[3];
};
_Static_assert(offsetof(struct lamp, unknown_too) == 0xB4 && sizeof(struct lamp) == 188, "a lamp");

struct in_file { uint32_t what, kind; int16_t number; vector place, angles; };
static void take_from(struct object *o, const struct in_file *f) {
    o->kind = (uint8_t)f->kind;
    o->number = f->number;
    o->what = (uint8_t)f->what;
    o->place = f->place;
    o->angles = f->angles;
}
static void give_strength(struct object *o, uint32_t strength) { o->strength = o->full_strength = (int16_t)strength; }

/* It does not go into the lists of what moves about but, when all is there, into the tree. */
static uint32_t make_still(kr_ctx *c, const struct in_file *f, uint32_t method, uint32_t kit, uint32_t piece, uint32_t flags,
                           uint32_t strength) {
    uint32_t how = flags & MOVES_SMOOTHLY ? WITH_SMOOTH_MOVEMENT : WITH_MOVEMENT;
    uint32_t object = swd_make_with_method(c, method, kit, piece, how);
    if (method == A_USUAL_TARGET && !(flags & MOVES) && swd_has_movement(c, object)) flags |= MOVES;
    struct object *o = EDIT(struct object, object);
    o->flags |= flags & ~(uint32_t)MOVES_SMOOTHLY;
    take_from(o, f);
    give_strength(o, strength);
    o->phase = (uint8_t)swd_random(c);
    swd_put_in_place(c, object);
    swd_take_radius(c, object);
    swd_add_far_models(c, object);
    swd_note_bounds(c, object);
    if (swd_send(c, object, BEGIN, 0) < 0) return 0;
    if (o->flags & HAS_SHADOW && !o->shadow) swd_give_shadow(c, object);
    if (o->flags & MOVES) swd_add(c, MOVING, object);
    if (o->flags & IS_TOLD) swd_add(c, TOLD, object);
    swd_add(c, SECOND, object);
    return object;
}

static uint32_t make_other(kr_ctx *c, const struct in_file *f, uint32_t method, uint32_t kit, uint32_t piece, uint32_t flags,
                           uint32_t strength) {
    uint32_t how = flags & MOVES_SMOOTHLY ? WITH_SMOOTH_MOVEMENT : flags & MOVES ? WITH_MOVEMENT : 0;
    uint32_t object = swd_make_with_method(c, method, kit, piece, how);
    struct object *o = EDIT(struct object, object);
    o->flags |= flags & ~(uint32_t)MOVES_SMOOTHLY;
    take_from(o, f);
    give_strength(o, strength);
    for (uint32_t part = o->child; part;) {
        struct object *p = EDIT(struct object, part);
        give_strength(p, strength);
        part = p->sibling;
        if (part) SPEND(7);
    }
    o->phase = (uint8_t)swd_random(c);
    swd_add_far_models(c, object);
    return swd_enter(c, object) ? object : 0;
}

/* Examples are in the order of their numbers, and those with the same number hang together. */
static uint32_t make_example(kr_ctx *c, const struct in_file *f, uint32_t method, uint32_t kit, uint32_t piece, uint32_t flags,
                             uint32_t strength) {
    uint32_t bytes = swd_ask(c, method, 0, HOW_LARGE, 1);
    uint32_t object = swd_make_empty(c, bytes ? bytes : (uint32_t)sizeof(struct object));
    struct object *o = EDIT(struct object, object);
    o->method = method;
    o->kit = kit;
    o->piece = (uint16_t)piece;
    o->flags = (flags & 0x3FFFFu) | (flags & 0x7C0000u) << 6;
    take_from(o, f);
    give_strength(o, strength);
    o->phase = (uint8_t)swd_random(c);
    swd_put_in_place(c, object);
    if (swd_send(c, object, BEGIN, 1) < 0) return 0;

    uint32_t node = *VIEW(uint32_t, EXAMPLES);
    while (NEXT(node)) {
        SPEND(11);
        if (f->number <= VIEW(struct object, THING_AT(node))->number) break;
        node = NEXT(node);
    }
    if (NEXT(node) && VIEW(struct object, THING_AT(node))->number == f->number) {
        uint32_t last = THING_AT(node);
        for (uint32_t more; (more = VIEW(struct object, last)->sibling) != 0; last = more) SPEND(4);
        EDIT(struct object, last)->sibling = object;
        o->before = last;
        SPEND(309);
    } else {
        uint32_t new_one = swd_take_node(c, object), previous = VIEW(struct node, node)->previous;
        EDIT(struct node, previous)->next = new_one;
        EDIT(struct node, node)->previous = new_one;
        EDIT(struct node, new_one)->next = node;
        EDIT(struct node, new_one)->previous = previous;
        SPEND(327);
    }
    return object;
}

static uint32_t make_lamp(kr_ctx *c, const struct in_file *f, uint32_t flags) {
    uint32_t object = swd_make_empty(c, sizeof(struct lamp));
    struct object *o = EDIT(struct object, object);
    o->flags = flags;
    take_from(o, f);
    o->phase = (uint8_t)swd_random(c);
    swd_put_in_place(c, object);
    swd_add(c, LAMPS, object);
    return object;
}

/* 0x8C06B740: the object that a HEAD in an OBJ says. Returns 0 if there is none in this match, or if it does not want to be there. */
static uint32_t read_object_header(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06b740u);
    FRAME(156);
    uint32_t at = IN_FRAME(88), name = IN_FRAME(24);
    *EDIT(uint32_t, at) = data;
    struct in_file f;
    f.what = swd_next_byte(c, at);
    f.kind = swd_next_byte(c, at);
    f.number = (int16_t)swd_next_half(c, at);
    uint32_t flags = swd_next_number(c, at) & ~NOT_IN_FILE;
    f.place.x = (float)(int32_t)swd_next_number(c, at) * (1.0f / 65536.0f);
    f.place.y = (float)(int32_t)swd_next_number(c, at) * (1.0f / 65536.0f) - 16.0f;
    f.place.z = (float)(int32_t)swd_next_number(c, at) * (1.0f / 65536.0f);
    f.angles.x = (float)(swd_next_half(c, at) << 4);
    f.angles.y = (float)(swd_next_half(c, at) << 4);
    f.angles.z = (float)(swd_next_half(c, at) << 4);
    uint32_t which = (uint32_t)(int32_t)(int16_t)swd_next_half(c, at) + FIRST_OWN_KIT, piece = swd_next_half(c, at);
    uint32_t strength = swd_next_number(c, at), length = (uint32_t)bytes - 34u;
    swd_copy(c, name, *VIEW(uint32_t, at), length);
    *EDIT(uint8_t, name + length) = 0;
    uint32_t method = swd_method_named(c, OF_ARENAS, name);
    if (!method) method = A_USUAL_TARGET;

    if (flags & NOT_FOR_TWO && f.kind != IS_EXAMPLE) {
        if (MODE > A_DEMO) return 0;
        flags &= ~NOT_FOR_TWO;
    }
    uint32_t kit = *VIEW(uint32_t, KITS + 4u * which);
    if (kit && VIEW(struct kit, kit)->movements) {  /* Its movements began some time ago. */
        uint32_t movements = VIEW(struct kit, kit)->movements;
        int32_t before = (int32_t)((uint32_t)swd_random(c) * *VIEW(uint32_t, movements)) / 32768;
        *EDIT(int16_t, CLOCK) = (int16_t)-before;
    }
    switch (f.kind) {
    case STANDS_STILL: return make_still(c, &f, method, kit, piece, flags, strength);
    case A_VEHICLE:
    case A_WEAPON:
    case IS_FOURTH_KIND:
        return make_other(c, &f, method, kit, piece, f.kind == IS_FOURTH_KIND ? flags & 0xFFFFu : flags, strength);
    case IS_EXAMPLE: return make_example(c, &f, method, kit, piece, flags, strength);
    case IS_LAMP: return make_lamp(c, &f, flags);
    default: return 0;                              /* No arena has one. */
    }
}
PORT(8c06b740) { c->r[0] = read_object_header(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06BDC0: a STRN: how strong it is, and what it could be at most, if that is something else. Its parts are as strong if
 * they have no strength yet. */
static void read_strength(kr_ctx *c, uint32_t object, uint32_t data, int32_t bytes) {
    ENTER(0x8c06bdc0u);
    FRAME(24);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t strength = swd_next_number(c, at), full = bytes > 4 ? swd_next_number(c, at) : strength;
    struct object *o = EDIT(struct object, object);
    o->strength = (int16_t)strength;
    o->full_strength = (int16_t)full;
    for (uint32_t part = o->child; part;) {
        struct object *p = EDIT(struct object, part);
        if (!p->strength) p->strength = (int16_t)strength;
        part = p->sibling;
        if (part) SPEND(9);
    }
}
PORT(8c06bdc0) { read_strength(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C06BE40: a BSPI: in which leaf of the tree it is */
#define IN_THIS_LEAF 0x80000000u                    /* a node's `time` */
static void read_leaf(kr_ctx *c, uint32_t object, uint32_t data) {
    ENTER(0x8c06be40u);
    FRAME(12);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t node = swd_node_of(c, SECOND, object), number = swd_next_number(c, at);
    EDIT(struct node, node)->time = number | IN_THIS_LEAF;
}
PORT(8c06be40) { read_leaf(c, c->r[4], c->r[5]); }

/* 0x8C06BE80: a LGHT: what a lamp is like, which nobody asks for later */
static void read_lamp(kr_ctx *c, uint32_t object, uint32_t data) {
    ENTER(0x8c06be80u);
    FRAME(20);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    struct lamp *l = EDIT(struct lamp, object);
    for (int i = 0; i < 3; i++) l->unknown[i] = swd_next_number(c, at);
    for (int i = 0; i < 3; i++) l->unknown_too[i] = (int16_t)swd_next_half(c, at);
}
PORT(8c06be80) { read_lamp(c, c->r[4], c->r[5]); }

/* 0x8C06BF00: an OBJ of so many bytes */
static void read_object(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c06bf00u);
    FRAME(44);
    if (!bytes) return;
    uint32_t chunk = IN_FRAME(0), left = chunk + 8u, object = 0;
    *EDIT(uint32_t, left) = bytes;
    for (;;) {
        uint32_t data = swd_read_chunk(c, chunk, left);
        int32_t size = (int32_t)VIEW(struct chunk, chunk)->size;
        switch (LETTERS_OF(chunk)) {
        case FOUR('H', 'E', 'A', 'D'): object = read_object_header(c, data, size); break;
        case FOUR('S', 'T', 'R', 'N'):
            if (object) read_strength(c, object, data, size);
            break;
        case FOUR('B', 'S', 'P', 'I'):
            if (object) read_leaf(c, object, data);
            break;
        case FOUR('L', 'G', 'H', 'T'):
            if (object) read_lamp(c, object, data);
            break;
        }
        swd_free(c, data);
        if (!*VIEW(uint32_t, left)) break;
        SPEND(117);
    }
}
PORT(8c06bf00) { read_object(c, c->r[4]); }

/* ---- light on what never moves ---------------------------------------------------------------------------------------------------- */

#define MODEL_FLAGS(model) ((model) + 12u)          /* uint32_t */
enum { LIT_LIKE_THIS = 1, LIT_FOR_GOOD = 4 };       /* The second has light of its own. */
static void light_model(kr_ctx *c, uint32_t model, const matrix *at) {
    if (!model || !(*VIEW(uint32_t, MODEL_FLAGS(model)) & LIT_LIKE_THIS)) return;
    swd_light_for_good(c, model, at);
    uint32_t *flags = EDIT(uint32_t, MODEL_FLAGS(model));
    *flags = (*flags & ~(uint32_t)LIT_LIKE_THIS) | LIT_FOR_GOOD;
}

/* 0x8C06C2E0: an object, those beside it and all that hangs on them */
static void light_all(kr_ctx *c, uint32_t object, const matrix *parent) {
    ENTER(0x8c06c2e0u);
    FRAME(96);
    while (object) {
        const struct object *o = VIEW(struct object, object);
        matrix at;
        swd_combine(c, parent, &o->at, &at);
        light_model(c, o->model, &at);
        light_model(c, o->far_model, &at);
        if (o->child) light_all(c, o->child, &at);
        object = o->sibling;
        if (object) SPEND(45);
    }
}
PORT(8c06c2e0) { light_all(c, c->r[4], VIEW(matrix, c->r[5])); }

/* ---- a player's vehicle ----------------------------------------------------------------------------------------------------------- */

#define A_MARK_FOR_LOOKING_BACK 0x8100u

/* 0x8C06C460: its camera and how it aims, and how strong it is for how well its player has done so far */
static void begin_player(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c06c460u);
    FRAME(28);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    int32_t player = ~v->is.number;
    v->target = 0;
    swd_aim(c, vehicle, 0);
    swd_end_note(c, player);
    *EDIT(uint32_t, EARNED + 4u * (uint32_t)player) = 0;
    v->seen_from = SEEN_FROM_BEHIND;
    v->camera = swd_make_camera(c, vehicle, 512);
    *EDIT(uint32_t, VIEWS + 4u * (uint32_t)player) = v->camera;
    swd_is_told_now(c, v->camera);
    swd_camera_jumps(c, v->camera);
    uint32_t difficulty = VIEW(struct profile, swd_profile_of(player))->difficulty, strength = (uint16_t)v->is.strength;
    if (difficulty != 1) swd_set_strength(c, vehicle, difficulty ? strength * 3u / 4u : strength * 6u / 4u);

    v->turret = swd_make_empty(c, sizeof(struct object));
    uint32_t piece = IN_FRAME(0), on = swd_find_mark(c, vehicle, A_MARK_FOR_LOOKING_BACK, piece);
    if (on) {
        swd_hang_on_piece(c, on, *VIEW(uint32_t, piece), v->turret);
    } else {
        EDIT(struct object, v->turret)->place.y = -1.0f / 3.0f;
        swd_put_in_place(c, v->turret);
        swd_hang_last(c, vehicle, v->turret);
    }
    uint32_t options = *VIEW(uint32_t, OPTIONS);
    if (options & OPTION_HEAVY) v->mass = 5.0f;
    if (options & OPTION_NO_DRAG) v->drag = 0.0f;
    if (options & OPTION_NEVER_HURT) v->state |= NEVER_HURT;
}
PORT(8c06c460) { begin_player(c, c->r[4]); }

/* ---- what is seen while it loads -------------------------------------------------------------------------------------------------- */

/* 'Shell\Load.tbl': how far behind its beginning each part of it is */
struct loading_table { uint32_t unknown, small_font, large_font, progress, end; };
#define TABLE_NAME 0x8C0DCF34u
static void draw_part(int16_t x, int16_t y, int16_t width, int16_t height) {
    memcpy(kr_port_edit(DRAWN_PART, 8), (int16_t[]){x, y, width, height}, 8);
}

/* How far it is. Each time that is a picture, and an arena has two or three hundred chunks, so the bar takes longer than what it tells of.
 * With quick loading there is one for every twelve of them, and the last. */
enum { CHUNKS_FOR_PROGRESS = 12 };
static int is_time_for_progress(int32_t left, int32_t chunks) {
    return !left || chunks == (swd_has_quick_loading() ? CHUNKS_FOR_PROGRESS : 1);
}
/* What is left goes down by one part in 256 for each chunk, and never beyond what is true. */
static void show_progress(kr_ctx *c, uint32_t texture, int32_t all, int32_t left, int32_t chunks, int32_t *shown) {
    if (left) {
        int32_t next = *shown - all / 256 * chunks;
        *shown = next >= left ? next : left;
    } else {
        *shown = 0;
    }
    draw_part(0, 414, 640, 66);
    swd_open_picture(c);
    float done = (float)(all - *shown);
    struct picture bar = {.y = 414.0f, .width = 640.0f * done / (float)all, .height = 48.0f, .depth = 2.0f,
                          .size = {20.0f * done / (float)all, 1.0f}, .colour = 0xFFFFFFFFu};
    swd_show_picture(c, PICTURE_ON_TOP, texture, &bar);
    swd_close_picture(c);
}

#define TITLE_BOX 0x8C0E89D8u                       /* int16_t[4] */
#define SMALL_TEXT_COLOUR 17                        /* a byte before a text that sets it */

/* An XLSC: a picture with the arena's name and something to read. It is drawn twice, as the screen has two buffers that take turns. */
static void show_loading(kr_ctx *c, uint32_t table, uint32_t data, int32_t bytes, uint32_t title, uint32_t tip, uint32_t room) {
    const struct loading_table *t = VIEW(struct loading_table, table);
    uint32_t large = swd_make_font(c, table + t->large_font, 1);
    swd_double_font(c, large);
    uint32_t small = swd_make_font(c, table + t->small_font, 1);
    uint32_t palette = room + 0x4B4u, halves = room + 0x4B8u, text = room + 0x278u;
    ON_STACK(4) swd_load_pictures(c, data + 4u, bytes - 4, palette, palette, halves);
    draw_part(0, 0, 640, 480);
    for (int buffer = 0; buffer < 2; buffer++) {
        if (buffer) SPEND(127);
        swd_open_picture(c);
        struct picture p = {.width = 512.0f, .height = 224.0f, .depth = 1.0f, .size = {1.0f, 0.875f}, .colour = 0xFFFFFFFFu};
        swd_show_picture(c, PICTURE_ON_TOP, *VIEW(uint32_t, halves), &p);
        p.x = 512.0f;
        p.width = 128.0f;
        *EDIT(float, NEXT_ON_TOP) += 0.1f;
        swd_show_picture(c, PICTURE_ON_TOP, *VIEW(uint32_t, halves + 4u), &p);
        swd_draw_text_in_box(c, large, title, kr_port_view(TITLE_BOX, 8), 0x3342);
        *EDIT(float, NEXT_ON_TOP) += 2.0f;
        if (tip) {
            *EDIT(uint8_t, text) = SMALL_TEXT_COLOUR;
            struct font *f = EDIT(struct font, small);
            f->set_red = f->set_green = 96;
            f->set_blue = 128;
            int32_t lines = (int32_t)swd_break_lines(c, f, tip, text + 1u, 624);
            int32_t height = lines * VIEW(struct font_file, f->file)->line;
            swd_draw_text_at(c, small, text, 320, (186 - height) / 2 + 228);
        }
        swd_close_picture(c);
    }
    draw_part(0, 0, 2, 2);                          /* Nothing else may be drawn over it until there is the bar. */
    for (int i = 0; i < 2; i++) {
        swd_open_picture(c);
        swd_close_picture(c);
    }
    draw_part(0, 0, 640, 480);
    swd_free_font_only(c, small);
    swd_free_font_only(c, large);
    swd_free_last_texture(c);
    swd_free_last_texture(c);
}

/* ---- all of it -------------------------------------------------------------------------------------------------------------------- */

#define MODULE_ENDING 0x8C0DE534u                   /* ".dll" */
#define JUST_THE_PATH 0x8C0DE53Cu                   /* "%s" */
#define TIPS          0x8C0E8974u                   /* uint32_t[25]: texts */
#define TIP_COUNT     25
#define AN_ARENAS_OWN 0x8C079080u                   /* the method of one without a module */
#define FROM_ABOVE    0x8C0DE540u                   /* vector */
#define NOT_TURNED    0x8C0E8BECu                   /* matrix */


/* The arena itself is an object, too: with the method of the module that has the name of its file. */
static void make_the_arena(kr_ctx *c, uint32_t path, uint32_t name) {
    /* The original gives back an argument's room later. */
    ON_STACK(4) {
        swd_copy_text(c, name, path);
        memcpy(kr_port_edit(swd_find_last_byte(c, name, '.'), 5), kr_port_view(MODULE_ENDING, 5), 5);
        uint32_t folder = swd_find_last_byte(c, path, '\\');
        swd_copy_text(c, name, folder ? folder + 1u : path);
    }
    uint32_t end = swd_find_last_byte(c, name, '.');
    if (!end) end = name + swd_text_length(c, name);
    *EDIT(uint8_t, end) = 0;
    uint32_t method = swd_method_named(c, OF_ARENAS, name);
    if (!method) method = AN_ARENAS_OWN;
    *EDIT(uint32_t, ANNOUNCE) = method;
    uint32_t arena = swd_make_with_method(c, method, 0, 0, 0);
    *EDIT(uint32_t, ARENA) = arena;
}

/* A chunk that is no FORM, and not the picture or a text */
static void read_part(kr_ctx *c, uint32_t letters, uint32_t data, int32_t bytes) {
    switch (letters) {
    case FOUR('P', 'L', 'T', 'X'): {
        uint32_t *kit = &EDIT(struct object, *VIEW(uint32_t, ARENA))->kit;
        if (*kit) SPEND(22);
        else *kit = *VIEW(uint32_t, KITS + 4u * FIRST_OWN_KIT);
        break;
    }
    case FOUR('H', 'E', 'A', 'D'): read_header(c, data, bytes); break;
    case FOUR('X', 'B', 'M', 'P'): swd_read_ground(c, data, bytes); break;
    case FOUR('T', 'I', 'N', 'F'): swd_read_kinds(c, data); break;
    case FOUR('X', 'T', 'I', 'N'): swd_read_kinds_too(c, data); break;
    case FOUR('Z', 'O', 'N', 'E'): swd_read_block(c, data); break;
    case FOUR('Z', 'M', 'A', 'P'): swd_lay_out_blocks(c, data); break;
    case FOUR('A', 'I', 'M', 'P'): read_ways(c, data, (uint32_t)bytes); break;
    case FOUR('R', 'E', 'C', 'T'): read_area(c, data); break;
    case FOUR('X', 'R', 'T', 'P'): swd_read_road(c, data, bytes); break;
    case FOUR('J', 'U', 'N', 'C'): swd_read_crossing(c, data, bytes); break;
    case FOUR('R', 'S', 'E', 'G'): swd_read_curve(c, data, bytes); break;
    case FOUR('B', 'S', 'P', ' '): read_the_tree(c, data); break;
    case FOUR('S', 'U', 'N', 'A'): read_sun(c, data, bytes); break;
    case FOUR('C', 'O', 'L', 'S'): swd_read_colours(c, data); break;
    case FOUR('X', 'E', 'N', 'V'): read_shine(c, data, bytes); break;
    case FOUR('X', 'W', 'A', 'T'): swd_read_water(c, data, bytes); break;
    case FOUR('X', 'B', 'G', 'M'): swd_read_sky(c, data, bytes); break;
    }
}

static void light_arena(kr_ctx *c) {
    static const uint32_t colours[] = {SUNS_COLOUR, ABOVES_COLOUR, BEHINDS_COLOUR};
    const vector *sun = VIEW(vector, SUN);
    vector from[3] = {{sun->x * 1.5f, sun->y * 1.5f, sun->z * 1.5f}, *VIEW(vector, FROM_ABOVE), {-sun->x, sun->y, -sun->z}};
    for (uint32_t light = 0; light < 3; light++) swd_set_light(c, light, &from[light], colours[light]);
}

/* Until now all that stands still was in a list. Whoever has not said where it belongs is put where it stands. */
static void fill_tree(kr_ctx *c) {
    for (uint32_t node = *VIEW(uint32_t, SECOND); NEXT(node); node = NEXT(node)) SPEND(9);         /* The game counts them. */
    while (VIEW(struct list, SECOND)->last != SECOND) {
        uint32_t node = VIEW(struct list, SECOND)->first, next = NEXT(node);
        EDIT(struct node, next)->previous = SECOND;
        EDIT(struct list, SECOND)->first = next;
        light_all(c, THING_AT(node), VIEW(matrix, NOT_TURNED));
        uint32_t leaf = VIEW(struct node, node)->time;
        if (leaf) append(LEAF_LIST(leaf_numbered(c, leaf & ~IN_THIS_LEAF)), node);
        else enter_leaf(c, *VIEW(uint32_t, TREE), node);
        if (VIEW(struct list, SECOND)->last != SECOND) SPEND(32);
    }
}

enum { LAST_ROUND = 3 };

static void make_enemies(kr_ctx *c) {
    int mode = MODE;
    if (mode == TOURNAMENT || mode == TOURNAMENT_TOGETHER) {
        for (int32_t i = 0; i < 6; i++) {
            if (i) SPEND(56);
            *EDIT(int8_t, LEFT_TO_COME + (uint32_t)i) = 0;
            if (*VIEW(int8_t, VEHICLE_OF + 2u + (uint32_t)i) < 0) continue;
            uint32_t vehicle = swd_make_vehicle(c, i + 1);
            if (!vehicle) continue;
            struct vehicle *v = EDIT(struct vehicle, vehicle);
            if (*VIEW(int8_t, ROUND) == LAST_ROUND && i == (MODE == TOURNAMENT_TOGETHER ? 2 : 3)) {
                v->state |= CAMERA_FOLLOWS;         /* the one that has to be beaten in the end, which is twice as strong */
                swd_set_strength(c, vehicle, 2u * (uint16_t)v->is.strength);
            }
            v->is.what = STARTS;
            swd_enter(c, vehicle);
        }
    } else if (mode == HIGH_STAKES) {
        uint32_t example = swd_numbered(c, EXAMPLES, -2, 0);
        swd_enter(c, swd_make_vehicle_at(c, example, *VIEW(int8_t, VEHICLE_OF + 1u), 1));
    } else if (mode != HIGH_STAKES_OF_TWO) {
        *EDIT(uint8_t, MONEY_COUNTS) = 0;
    }
}

static void make_player(kr_ctx *c, uint32_t player) {
    if (*VIEW(uint32_t, PLAYERS + 4u * player)) return;
    uint32_t vehicle = swd_make_vehicle(c, (int32_t)~player);
    *EDIT(uint32_t, PLAYERS + 4u * player) = vehicle;
    if (!vehicle) return;
    if (!player && MODE == A_DEMO) EDIT(struct object, vehicle)->what = COLLECTS;           /* The computer plays. */
    swd_enter(c, vehicle);
}

static void make_teams(void) {
    static const uint8_t teams[8][4] = {
        [DUEL - 6] = {0, 1}, [HIGH_STAKES_OF_TWO - 6] = {0, 1}, [HUNT_OF_TWO - 6] = {0, 1},
        [EACH_FOR_HIMSELF - 6] = {0, 1, 2, 3}, [TEAMS_OF_TWO - 6] = {0, 0, 1, 1}, [ALL_AGAINST_ONE - 6] = {0, 1, 1, 1},
    };
    int mode = MODE;
    uint8_t *team = kr_port_edit(TEAMS, 4);
    team[0] = 0;
    if (mode < DUEL || mode > ALL_AGAINST_ONE) return;
    memcpy(team, teams[mode - DUEL], mode < EACH_FOR_HIMSELF ? 2 : 4);
}

/* 0x8C06C620 */
static void load_arena(kr_ctx *c, uint32_t path, uint32_t tip, uint32_t picture) {
    ENTER(0x8c06c620u);
    FRAME(1344);
    uint32_t room = IN_FRAME(0), name = room + 0x10u, text = room + 0x50u, chunk = room + 0x4A8u, left = chunk + 8u;
    uint32_t progress = room + 0x4A4u, table = swd_load(c, TABLE_NAME);
    *EDIT(uint8_t, HAS_WON) = 0;
    *EDIT(struct list, SECOND) = (struct list){SECOND + 4u, 0, SECOND};
    *EDIT(struct list, LAMPS) = (struct list){LAMPS + 4u, 0, LAMPS};
    swd_set_corner(c, 0, 0);
    const struct loading_table *t = VIEW(struct loading_table, table);
    ON_STACK(4) swd_load_pictures(c, table + t->progress, (int32_t)(t->end - t->progress), room + 0x4A0u, room + 0x4A0u, progress);
    *EDIT(uint32_t, FRAMES) = 0;
    make_the_arena(c, path, name);
    swd_print(c, name, JUST_THE_PATH, 1, &path);
    /* here too */
    ON_STACK(8) {
        swd_open(c, name);
        swd_read_chunk(c, chunk, left);
    }
    int32_t all = (int32_t)VIEW(struct chunk, chunk)->size, shown = all, is_shown = 0, chunks = 0;
    *EDIT(int32_t, left) = all;
    while (*VIEW(int32_t, left)) {
        uint32_t data = swd_read_chunk(c, chunk, left);
        if (is_shown && is_time_for_progress(*VIEW(int32_t, left), ++chunks)) {
            show_progress(c, *VIEW(uint32_t, progress), all, *VIEW(int32_t, left), chunks, &shown);
            chunks = 0;
        }
        uint32_t letters = LETTERS_OF(chunk), bytes = VIEW(struct chunk, chunk)->size;
        if (!data) {
            if (letters == FOUR('O', 'B', 'J', ' ')) read_object(c, bytes);
            else if (letters == FOUR('X', 'O', 'B', 'F')) read_own_kit(c, bytes);
        } else {
            ENTER(0x8c04dc40u);                     /* It does nothing any more. */
            if (letters == FOUR('T', 'I', 'T', 'L')) {
                swd_copy(c, name, data, bytes);
                *EDIT(uint8_t, name + bytes) = 0;
            } else if (letters == FOUR('T', 'E', 'X', 'T')) {
                swd_copy(c, text, data, bytes);
                *EDIT(uint8_t, text + bytes) = 0;
                if (tip) SPEND(19);
                else if (MODE == BATTLE || MODE == DUEL || MODE == TOGETHER)
                    tip = *VIEW(uint32_t, TIPS + 4u * (uint32_t)(swd_random(c) * TIP_COUNT >> 15));
                else tip = text;                    /* what the arena has to say of itself */
            } else if (letters == FOUR('X', 'L', 'S', 'C')) {
                if (*VIEW(uint8_t, data + 3u) == picture) {
                    is_shown = 1;
                    show_loading(c, table, data, (int32_t)bytes, name, tip, room);
                } else {
                    SPEND(34);
                }
            } else {
                read_part(c, letters, data, (int32_t)bytes);
            }
            swd_free(c, data);
        }
        if (*VIEW(int32_t, left)) SPEND(1288);
    }
    swd_close(c);
    swd_make_roads(c);
    draw_part(0, 0, 640, 480);
    *EDIT(int16_t, CLOCK) = 0;
    if (table) swd_free(c, table);
    light_arena(c);
    fill_tree(c);
    swd_delete_list(c, LAMPS);

    *EDIT(uint8_t, MONEY_COUNTS) = 1;
    *EDIT(int32_t, MONEY_BEFORE) = *VIEW(int32_t, MONEY);
    make_enemies(c);
    if (MODE == HUNT || MODE == HUNT_OF_TWO) {
        swd_look_over_ways(c);
    } else {
        swd_send_crates(c);
        swd_put_helpers(c);
    }
    make_player(c, 0);
    if (MODE > A_DEMO) make_player(c, 1);
    if (MODE > HUNT_OF_TWO) {
        make_player(c, 2);
        make_player(c, 3);
    }
    make_teams();
    uint32_t arena = *VIEW(uint32_t, ARENA);
    swd_ask(c, *VIEW(uint32_t, ANNOUNCE), arena, BEGIN, 0);
    arena = *VIEW(uint32_t, ARENA);
    if (VIEW(struct object, arena)->flags & IS_TOLD) swd_add(c, TOLD, arena);
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t vehicle = *VIEW(uint32_t, PLAYERS + 4u * i);
        if (vehicle) begin_player(c, vehicle);
    }
    *EDIT(int32_t, DESTROYED_COUNT) = 0;
}
PORT(8c06c620) { load_arena(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C079B40 */
void swd_load_arena(kr_ctx *c, uint32_t path, uint32_t tip, uint32_t picture) {
    ENTER(0x8c079b40u);
    FRAME(4);
    load_arena(c, path, tip, picture);
}
PORT(8c079b40) { swd_load_arena(c, c->r[4], c->r[5], c->r[6]); }
