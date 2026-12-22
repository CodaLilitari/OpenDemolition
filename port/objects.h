/* OpenDemolition's port: the things in an arena: their lists (lists.c), what they are made of and how they hang
 * together (objects.c), and how they move by themselves (movement.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_OBJECTS_H
#define SWD_OBJECTS_H

#include "maths.h"

#include <stddef.h>

/* ---- lists (lists.c) --------------------------------------------------------------------------------------- */

/* A list's words are also two nodes that never go: `first` and `nothing` begin the one before the first, `nothing` and
 * `last` the one behind the last. So every node has two neighbours, and the one whose `next` is 0 is the end. */
struct list { uint32_t first, nothing, last; };
struct node { uint32_t next, previous, thing, time; };
#define NEXT(node) (*VIEW(uint32_t, node))
#define THING_AT(place) (VIEW(struct node, place)->thing)
/* Goes through a list as the game does: which node comes next is looked up before anything is done with this one. */
#define EACH_NODE(node, list, cycles) \
    for (uint32_t node = *VIEW(uint32_t, list), node##_next; (node##_next = NEXT(node)) != 0; \
         node = node##_next, NEXT(node) ? SPEND(cycles) : (void)0)

#define ALL         0x8C20C160u                     /* struct list: everything that is not in the tree, */
#define TOLD        0x8C20C20Cu                     /* what is told about every tick, */
#define MOVING      0x8C214448u                     /* what moves by itself, */
#define SECOND      0x8C21438Cu                     /* what is drawn after everything else, */
#define TIMERS      0x8C20C124u                     /* and what has a timer, the next one first */
#define TREE        0x8C20C1D0u                     /* uint32_t: struct tree, if there is one */
#define EXAMPLES    0x8C20C170u                     /* struct list: what players and others begin as, */
#define NUMBERED    0x8C20C1D4u                     /* nodes with a number of their own, */
#define FREE_NODES  0x8C20C228u                     /* and nodes for these lists: */
#define FIRST_NODE  0x8C20C238u                     /* struct node, */
#define NODES       2047u                           /* so many */

/* The tree divides the map again and again. */
struct tree {
    uint32_t kind;                                  /* LEAF: a list follows */
    int32_t at;                                     /* DIVIDES_X, DIVIDES_Z: where */
    uint32_t low, high;                             /* the two parts */
};
enum { LEAF, DIVIDES_X, DIVIDES_Z, JOINS };
#define LEAF_LIST(tree) ((tree) + 4u)

uint32_t swd_add(kr_ctx *c, uint32_t list, uint32_t thing);                     /* at the end; returns its node */
void swd_remove(kr_ctx *c, uint32_t list, uint32_t thing);
void swd_give_back(uint32_t node);                                              /* a node that is not needed any more */
uint32_t swd_node_anywhere(kr_ctx *c, uint32_t thing);                          /* in the list of everything or the tree */

/* ---- objects (objects.c) ------------------------------------------------------------------------------------- */

struct object {
    uint32_t method;                                /* answers messages: (object, message, argument) */
    uint32_t flags;
    uint8_t kind, unknown_9, unknown_a, unknown_b;
    int16_t number;                                 /* players have numbers from 32 on */
    uint16_t piece;                                 /* which one of its kit it was made from */
    uint32_t sibling, child;
    uint32_t before;                                /* the sibling before it, or its parent if it is the first child */
    int16_t strength, full_strength;
    matrix at;                                      /* where its axes point and where it is, seen from its parent */
    uint32_t model;
    vector angles;                                  /* what `at` is made from: whole numbers in floats */
    int16_t since, unknown_72;                      /* when its movement began */
    vector place;
    float radius;                                   /* with everything that hangs on it */
    uint32_t kit;                                   /* struct kit */
    uint32_t bounds;                                /* what others bump into */
    uint32_t movement;                              /* the one that is played */
    uint32_t far_model;                             /* another model, */
    float far_from;                                 /* and from which distance on */
    uint32_t shadow;
    uint32_t stands_on[2];                          /* two objects, if it does not stand on the ground */
    uint32_t unknown_a4;
};
_Static_assert(offsetof(struct object, at) == 0x20 && offsetof(struct object, model) == 0x60 &&
               offsetof(struct object, place) == 0x74 && offsetof(struct object, shadow) == 0x98 &&
               sizeof(struct object) == 0xA8, "an object");
#define PLACE_IN(matrix) ((const vector *)(const void *)&(matrix)->m[12])

enum {                                              /* flags of an object */
    HAS_TIMER = 1, UNSEEN = 2, MOVES = 4, HAS_SHADOW = 8, FACES_US = 0x10, GONE = 0x20, STAND_ON_IT = 0x40, IS_TOLD = 0x80,
    NOT_WITH_TREE = 0x100, MOVES_SMOOTHLY = 0x200, FACES_US_AS_IT_IS = 0x400, BOUNDS_HANG_ON = 0x800, FAR_FACES_US = 0x1000,
    LIT_BY_GROUND = 0x2000, UNHURT = 0x8000, STAYS = 0x40000
};
enum {                                              /* messages to an object */
    TICK = 0, BEGIN = 1, TIME_IS_UP = 2, TOUCHES = 3, END = 4, REACHED = 5,
    HOW_LARGE = 6, MAKE = 7,                        /* to a method, before there is an object */
    HURT = 8, DESTROYED = 17
};
int32_t swd_send(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument);     /* 0 if it has no method */
uint32_t swd_ask(kr_ctx *c, uint32_t method, uint32_t object, uint32_t message, uint32_t argument);

#define ARENA    0x8C21439Cu                        /* uint32_t: an object that has only the arena's own method */
#define ANNOUNCE 0x8C20C14Cu                        /* uint32_t: a method that is told of what matters to a match */
#define IN_SKY   0x8C20C120u                        /* uint32_t: an object that is as far away as anything can be */
#define PLAYERS  0x8C20C150u                        /* uint32_t[4]: their vehicles */
#define KITS     0x8C2143C0u                        /* uint32_t[KIT_COUNT]: struct kit, those of the arena */
#define KIT_COUNT 32u

/* A kit is what an XOBF in the arena's file becomes (docs/containers.md): models, how they hang together, their
 * movements and sounds. Its pieces are numbered from 28 bytes behind their address on. */
struct kit { uint32_t unknown, pieces, movements, textures, unknown_too, sounds, shapes; };
struct piece {
    uint16_t shape;                                 /* 11 bits: which shape, or a mark from 1792 on; 4 bits: what it is for */
    int16_t bounds;                                 /* which bounds, or below 0 */
    vector place, angles;
    int16_t number;
    uint16_t next, child, movement;                 /* NONE if there is none */
};
#define NONE       0xFFFFu
#define SHAPE      0x7FFu                           /* of `shape` */
#define LAST_SHAPE 1791u
enum { IS_SHADOW = 10, IS_FAR_MODEL = 12 };         /* what a piece is for */
_Static_assert(sizeof(struct piece) == 36, "a piece");
static inline const struct piece *piece_of(uint32_t kit, uint32_t number) {
    return VIEW(struct piece, VIEW(struct kit, kit)->pieces + 28u + 36u * number);
}

uint32_t swd_next_number(kr_ctx *c, uint32_t at);                               /* files.c: takes four bytes of a chunk */
uint32_t swd_make(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes, uint32_t how);        /* 0 if it is nothing */
uint32_t swd_make_with_method(kr_ctx *c, uint32_t method, uint32_t kit, uint32_t piece, uint32_t how);
uint32_t swd_make_like(kr_ctx *c, uint32_t example);
enum {                                              /* how */
    WITH_NEXT = 1, ALONE = 2, WITH_MOVEMENT = 8, WITHOUT_OPTIONS = 0x20, IN_PLACE = 0x40, WITH_SMOOTH_MOVEMENT = 0x80
};
void swd_end(kr_ctx *c, uint32_t object);                                       /* tells it, and takes it out of its lists */
void swd_delete(kr_ctx *c, uint32_t object);                                    /* with what hangs on it */
void swd_delete_with_shadow(kr_ctx *c, uint32_t object);
uint32_t swd_parent(kr_ctx *c, uint32_t object);
uint32_t swd_topmost(kr_ctx *c, uint32_t object);
void swd_put_in_place(kr_ctx *c, uint32_t object);                              /* makes `at` from its place and angles */
uint32_t swd_in_world(kr_ctx *c, uint32_t object);                              /* where its matrix for that is, for now */
void swd_turn_in_place(kr_ctx *c, uint32_t object);                             /* only its axes */

/* ---- movements (movement.c) ------------------------------------------------------------------------------------ */

/* A movement is a row of records in a kit: a time, which of the following there is, and those. An object goes from one
 * to the next, or, if it moves smoothly, has a player that keeps the two it is between. */
struct key {
    int16_t time;                                   /* when it is reached, counted from the object's `since` */
    uint16_t has;
    vector place, angles;
    uint32_t unused;
    vector size;
    uint32_t unused_too;
    uint32_t points;                                /* of its model */
};
struct player { uint32_t next; struct key from, to; };                          /* `next`: the next record */
_Static_assert(sizeof(struct player) == 108 && offsetof(struct player, to) == 0x38, "a player of movements");
uint32_t swd_make_player(kr_ctx *c, uint32_t movement);

/* ---- what one bumps into (collision.c) ---------------------------------------------------------------------------- */

/* What an object is told of a contact. The two parts are what the bounds belong to, which can hang on the objects. */
struct contact { uint32_t object, other, bounds, other_bounds, part, other_part; };

/* Where that is, seen from the object that was told */
struct touch {
    uint32_t unknown;
    uint32_t object, other_bounds, bounds, other_part, part;
    vector place;                                   /* in the axes of the other one */
    float away;                                     /* how far the other one is from being inside; below 0 it is */
    vector normal;                                  /* of our side, in the world, */
    float unknown_too;
    vector normal_there;                            /* and in the axes of the other one */
};
_Static_assert(offsetof(struct touch, place) == 0x18 && offsetof(struct touch, normal_there) == 0x38, "a touch");
uint32_t swd_find_touch(kr_ctx *c, uint32_t object, const struct contact *contact, uint32_t result);     /* 0 if nowhere */

/* How high an object is at a place, or 0 if that is not above the ground, and, if `normal` is given, where it faces */
float swd_height_on(kr_ctx *c, uint32_t object, const vector *place, vector *normal, float ground);

/* ---- a view (scene.c) ---------------------------------------------------------------------------------------------- */

void swd_draw_all(kr_ctx *c, uint32_t list);
void swd_draw_tree(kr_ctx *c, uint32_t tree, const float *x, const float *z);   /* what of it is between two x and two z */

#endif
