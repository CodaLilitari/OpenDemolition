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
#define EXAMPLES    0x8C20C170u                     /* struct list: where vehicles begin (1 to 31) and things are to be found, */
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
uint32_t swd_take_node(kr_ctx *c, uint32_t thing);                              /* one that is in no list yet */
void swd_remove(kr_ctx *c, uint32_t list, uint32_t thing);
void swd_empty(kr_ctx *c, uint32_t list);                                       /* The things themselves stay. */
void swd_give_back(uint32_t node);                                              /* a node that is not needed any more */
uint32_t swd_node_anywhere(kr_ctx *c, uint32_t thing);                          /* in the list of everything or the tree */
uint32_t swd_node_of(kr_ctx *c, uint32_t list, uint32_t thing);                 /* All of these return 0 if there is none. */
uint32_t swd_numbered(kr_ctx *c, uint32_t list, int32_t number, uint32_t other_than);            /* the thing itself, */
uint32_t swd_node_numbered(kr_ctx *c, uint32_t list, int32_t number);                            /* or its node */
uint32_t swd_of_kind(kr_ctx *c, uint32_t list, uint32_t kind, int32_t number);
uint32_t swd_length_of(kr_ctx *c, uint32_t list);                               /* how many are in it */
uint32_t swd_count(kr_ctx *c, uint32_t list, uint32_t flags);                   /* of what can be picked up, with one of these */
uint32_t swd_pick(kr_ctx *c, uint32_t list, uint32_t flags, uint32_t which);
uint32_t swd_numbered_in_tree(kr_ctx *c, int32_t number);
uint32_t swd_numbered_anywhere(kr_ctx *c, int32_t number);                      /* first in the list of everything */
uint32_t swd_area_numbered(kr_ctx *c, int32_t number);                          /* a part of the map that an arena has named: */
#define AREA_AT(node) ((node) + 12u)                /* struct area (ways.h) */

/* ---- objects (objects.c) ------------------------------------------------------------------------------------- */

struct object {
    uint32_t method;                                /* answers messages: (object, message, argument) */
    uint32_t flags;
    uint8_t kind;                                   /* what the game treats it as (vehicles.h) */
    uint8_t what;                                   /* which of its kind, or what it is about to do */
    uint8_t sound;                                  /* a voice that it has for itself (sound.h) */
    uint8_t phase;                                  /* so that not all of them do something at the same tick */
    int16_t number;                                 /* players: -1 to -4; others: from 1 on; what can be picked up: from 32 on */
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
    uint32_t others[2];                             /* What it stands on, if that is not the ground. Some kinds have other uses
                                                     * for these: a weapon's barrels, whom something holds, two nodes. */
    uint32_t picture;                               /* where it has a picture of its own */
};
_Static_assert(offsetof(struct object, at) == 0x20 && offsetof(struct object, model) == 0x60 &&
               offsetof(struct object, place) == 0x74 && offsetof(struct object, shadow) == 0x98 &&
               sizeof(struct object) == 0xA8, "an object");
#define PLACE_IN(matrix) ((const vector *)(const void *)&(matrix)->m[12])
#define MODEL_RADIUS(model) ((model) + 0x30u)       /* float: how far it reaches, for whether it can be seen, */
#define SHAPE_RADIUS(model) (*VIEW(uint32_t, model) + 0x38u)    /* and what that is as long as nobody changes it */
static inline vector *swd_at(uint32_t object) { return (vector *)(void *)&EDIT(struct object, object)->at.m[12]; }  /* its place, */
static inline uint32_t place_address(uint32_t object) { return object + 0x50u; }        /* and where that is: this one */
static inline uint32_t own_place_address(uint32_t object) { return object + 0x74u; }    /* or the other */

enum {                                              /* flags of an object */
    HAS_TIMER = 1, UNSEEN = 2, MOVES = 4, HAS_SHADOW = 8, FACES_US = 0x10, GONE = 0x20, STAND_ON_IT = 0x40, IS_TOLD = 0x80,
    NOT_WITH_TREE = 0x100, MOVES_SMOOTHLY = 0x200, FACES_US_AS_IT_IS = 0x400, BOUNDS_HANG_ON = 0x800, FAR_FACES_US = 0x1000,
    LIT_BY_GROUND = 0x2000, CAN_BE_SEEN = 0x4000, UNHURT = 0x8000, STAYS = 0x40000, TOUCHES_SOMETHING = 0x1000000,
    HAS_BURST = 0x40000000
};
enum {                                              /* messages to an object */
    TICK = 0, BEGIN = 1, TIME_IS_UP = 2, TOUCHES = 3, END = 4, REACHED = 5,
    HOW_LARGE = 6, MAKE = 7,                        /* to a method, before there is an object */
    HURT = 8, WRECKED = 9,                          /* with 0: it bursts; with 1: it has become what is left of it */
    SPECIAL = 10, TAKEN = 11, DROPPED = 12, NEW_TARGET = 13, FIRE = 14, WOULD_HIT = 15, DESTROYED = 17,
    IS_DRAWN = 16,                                  /* only to an arena: it draws what is no object */
    ON_SPECIAL_GROUND = 10                          /* to an arena: a vehicle is where the ground is not as elsewhere */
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

uint32_t swd_unpack_kit(kr_ctx *c, uint32_t content, uint32_t movements);       /* kits.c: from a file's BIN */
void swd_free_kit(kr_ctx *c, uint32_t kit);
uint32_t swd_make(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes, uint32_t how);        /* 0 if it is nothing */
uint32_t swd_make_with_method(kr_ctx *c, uint32_t method, uint32_t kit, uint32_t piece, uint32_t how);
uint32_t swd_make_like(kr_ctx *c, uint32_t example);
uint32_t swd_make_empty(kr_ctx *c, uint32_t bytes);
uint32_t swd_make_alone(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes);                /* `piece`: where that is */
uint32_t swd_resize(kr_ctx *c, uint32_t object, uint32_t bytes);                /* Returns where it is now. */
void swd_strip(kr_ctx *c, uint32_t object);                                     /* no models any more and nothing that hangs on it */
/* A frame of the match, tick by tick. All of it is told how much time has passed, then the timers that are up by now, */
void swd_tell_time(kr_ctx *c, uint32_t time);
int32_t swd_tell(kr_ctx *c, uint32_t list, uint32_t message, uint32_t argument);        /* everything in it, until one answers */
void swd_look_at_timers(kr_ctx *c, uint32_t now);
void swd_let_all_meet(kr_ctx *c);                   /* and what touches something */
void swd_look_from_object(kr_ctx *c, uint32_t object, int32_t away);            /* swd_look_from where it is */
void swd_draw_scene(kr_ctx *c);                     /* all that one sees from there */

void swd_begin_objects(kr_ctx *c);                  /* before an arena is loaded, */
void swd_end_objects(kr_ctx *c);                    /* and when it is left */
void swd_load_kits(kr_ctx *c, uint32_t path, uint32_t result, uint32_t wanted); /* of a file: a bit for each, the first one lowest */
void swd_free_objects(kr_ctx *c, uint32_t object);                              /* it, those beside it and what hangs on them */
void swd_delete_list(kr_ctx *c, uint32_t list);                                 /* all that is in it */
enum {                                              /* how */
    WITH_NEXT = 1, ALONE = 2, WITH_MOVEMENT = 8, WITHOUT_OPTIONS = 0x20, IN_PLACE = 0x40, WITH_SMOOTH_MOVEMENT = 0x80
};
void swd_end(kr_ctx *c, uint32_t object);                                       /* tells it, and takes it out of its lists */
void swd_delete(kr_ctx *c, uint32_t object);                                    /* with what hangs on it */
void swd_delete_with_shadow(kr_ctx *c, uint32_t object);
void swd_delete_anywhere(kr_ctx *c, uint32_t object);                           /* and takes it out of its list */
void swd_delete_at(kr_ctx *c, uint32_t node);                                   /* the one at a node */
void swd_destroy(kr_ctx *c, uint32_t object, uint32_t how);                     /* the same, and announces it */
void swd_delete_part(kr_ctx *c, uint32_t object);                               /* one that hangs on another */
void swd_enter_second(kr_ctx *c, uint32_t object);                              /* begins one that is drawn after everything else, */
void swd_delete_second(kr_ctx *c, uint32_t object);                             /* and ends it */
uint32_t swd_enter(kr_ctx *c, uint32_t object);                                 /* begins it. Returns its node, or 0. */
uint32_t swd_enter_lists(kr_ctx *c, uint32_t object);                           /* without telling it */
void swd_is_told_now(kr_ctx *c, uint32_t object);                               /* about every tick */
void swd_is_not_told(kr_ctx *c, uint32_t object);                               /* any more */
void swd_moves_now(kr_ctx *c, uint32_t object);                                 /* by itself */
void swd_moves_no_more(kr_ctx *c, uint32_t object);
void swd_begin_again(kr_ctx *c, uint32_t object);                               /* its movement */
void swd_begin_movement(kr_ctx *c, uint32_t object, uint32_t which);            /* another one, and of all that hangs on it */
void swd_begin_own_movement(kr_ctx *c, uint32_t object, uint32_t which);        /* only its own */
void swd_begin_movement_at(kr_ctx *c, uint32_t object, uint32_t which, uint32_t time);          /* as if it had begun then */
void swd_go_over_to(kr_ctx *c, uint32_t object, uint32_t which, uint32_t ticks);                /* and takes so long to get into it */
int32_t swd_move_smoothly(kr_ctx *c, uint32_t object, float now);                       /* on, if it moves smoothly */
void swd_tell_when_there(kr_ctx *c, uint32_t object);                           /* REACHED, as soon as it is where it goes to now */
void swd_go_over_to_at(kr_ctx *c, uint32_t object, uint32_t which, uint32_t time, uint32_t ticks);      /* for swd_move_on */
void swd_moves_smoothly(kr_ctx *c, uint32_t object);                            /* from now on, with what hangs on it */
void swd_move_all(kr_ctx *c, uint32_t frame);       /* all that moves by the time of the match */
void swd_move_on(kr_ctx *c, uint32_t object, float now);                        /* by a time of its own */
void swd_place_between(kr_ctx *c, uint32_t object, float now);                  /* only it, and where that is */
int swd_has_movement(kr_ctx *c, uint32_t object);                               /* or anything beside it or on it */
void swd_set_timer(kr_ctx *c, uint32_t object, uint32_t ticks);
void swd_no_timer(kr_ctx *c, uint32_t object);
void swd_hang_first(kr_ctx *c, uint32_t parent, uint32_t object);
void swd_hang_last(kr_ctx *c, uint32_t parent, uint32_t object);
void swd_hang_on_piece(kr_ctx *c, uint32_t parent, uint32_t piece, uint32_t object);            /* last, and where a piece is */
void swd_hang_first_on_piece(kr_ctx *c, uint32_t parent, uint32_t piece, uint32_t object);
void swd_take_off(kr_ctx *c, uint32_t object);
uint32_t swd_mark_on(kr_ctx *c, uint32_t object, uint32_t mark);                /* a piece that hangs on it: where that is, or 0 */
uint32_t swd_find_mark(kr_ctx *c, uint32_t object, uint32_t mark, uint32_t result);      /* also on what hangs on it: the object */
uint32_t swd_piece_for(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t what); /* a number, or 0 */
uint32_t swd_piece_numbered(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t shape);           /* below `piece`: where it is */
uint32_t swd_piece_like(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t shape);                /* the same, `piece`: where that is */
uint32_t swd_movement_of(kr_ctx *c, uint32_t kit, uint32_t piece);              /* or 0 */
/* Which textures a movement shows one after the other at part `part` of a model, at most `room`: uint16_t[] */
void swd_textures_of_movement(kr_ctx *c, uint32_t movement, uint32_t part, uint32_t result, int32_t room);
uint32_t swd_model_of(kr_ctx *c, uint32_t kit, uint32_t piece);                 /* a new one */
uint32_t swd_picture_of(kr_ctx *c, uint32_t object);
void swd_change_models(kr_ctx *c, uint32_t object, uint32_t set, uint32_t clear, uint32_t glow);        /* flags of all of its models */
void swd_add_far_model(kr_ctx *c, uint32_t object);
void swd_add_far_models(kr_ctx *c, uint32_t object);                            /* and to all that hangs on it */
uint32_t swd_part(kr_ctx *c, uint32_t object, int32_t number);                  /* what hangs on it, or 0 */
uint32_t swd_parent(kr_ctx *c, uint32_t object);
uint32_t swd_topmost(kr_ctx *c, uint32_t object);
uint32_t swd_let_go(kr_ctx *c, uint32_t object);                                /* takes it off and leaves it where it is */
float swd_take_radius(kr_ctx *c, uint32_t object);                              /* how large it is with all that hangs on it */
void swd_stand_on_ground(kr_ctx *c, matrix *m, float x, float z);               /* a matrix, */
void swd_stand_under(kr_ctx *c, uint32_t object, const vector *place, matrix *m);       /* or on what is below an object */
void swd_put_in_place(kr_ctx *c, uint32_t object);                              /* makes `at` from its place and angles */
uint32_t swd_in_world(kr_ctx *c, uint32_t object);                              /* where its matrix for that is, for now */
uint32_t swd_place_in_world(kr_ctx *c, uint32_t object);                        /* likewise */
void swd_matrix_of(kr_ctx *c, matrix *result, uint32_t piece);                 /* a piece's, seen from what it hangs on */
void swd_piece_in_world(kr_ctx *c, matrix *result, uint32_t object, uint32_t piece);            /* one that hangs on it, */
void swd_piece_place(kr_ctx *c, vector *result, uint32_t object, uint32_t piece);               /* or only its place */
void swd_turn_in_place(kr_ctx *c, uint32_t object);                             /* only its axes */
void swd_put_in_place_sized(kr_ctx *c, uint32_t object);                        /* the same for one with a size of its own, which */
void swd_turn_in_place_sized(kr_ctx *c, uint32_t object);                       /* is in at.m[15] */

/* Takes strength from it. Returns whether it had less than that, and has become something else or burst (damage.c). */
uint32_t swd_hurt(kr_ctx *c, uint32_t object, uint32_t by);

/* ---- movements (movement.c) ------------------------------------------------------------------------------------ */

#define CLOCK 0x8C203A60u                           /* int16_t: what movements go by */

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

/* What a shot does to a part of an object. The strength of a shot is how much it hurts. */
struct contact;
uint32_t swd_hurt_by_shot(kr_ctx *c, const struct contact *contact);

/* ---- what one bumps into (collision.c) ---------------------------------------------------------------------------- */

/* The bounds of an object are a row of boxes and hulls in its own axes. A hull is what lies behind all of its planes. */
struct box { vector low, high; };
struct plane { vector normal; uint32_t unused; float distance; };
struct bounds {                                     /* one of a row */
    uint16_t kind;                                  /* 0: there are no more */
    uint16_t how;                                   /* of a box; of a hull, how many planes it has */
    union { struct box box; struct plane planes[1]; } is;
};
enum { BOX = 1, HULL = 2 };                         /* kind */
_Static_assert(sizeof(struct box) == 24 && sizeof(struct plane) == 20, "bounds");
/* Notes which objects have something with bounds hanging on them. Returns whether there is anything one can bump into. */
uint32_t swd_note_bounds(kr_ctx *c, uint32_t object);

/* How high it is below an object at a place: the ground, or something it stands on. `normal` and `ground` can be NULL:
 * where that faces, and which kind of ground it is, or 0. */
float swd_height_under(kr_ctx *c, uint32_t object, const vector *place, vector *normal, uint32_t *ground);

/* What an object is told of a contact. The two parts are what the bounds belong to, which can hang on the objects. */
struct contact { uint32_t object, other, bounds, other_bounds, part, other_part; };

/* Where that is: the corner of a box of one and the side of the other's bounds. This begins like a contact, and the game
 * writes it over the contact if that is what it has: then it is the told object's corner. */
struct touch {
    uint32_t unknown;
    uint32_t object, box, bounds, box_part, part;
    vector place;                                   /* of the corner, in the axes of the object it belongs to */
    float away;                                     /* how far that is from being inside; below 0 it is */
    vector normal;                                  /* of the side, in the world, */
    float unknown_too;
    vector normal_there;                            /* and in the axes of the one with the corner */
};
_Static_assert(offsetof(struct touch, place) == 0x18 && offsetof(struct touch, normal_there) == 0x38, "a touch");
uint32_t swd_find_touch(kr_ctx *c, uint32_t object, uint32_t touch);            /* whose corner. Returns `touch`, or 0. */
uint32_t swd_find_touch_of_other(kr_ctx *c, uint32_t object, const struct contact *contact, uint32_t result);

/* How high an object is at a place, or 0 if that is not above the ground, and, if `normal` is given, where it faces */
float swd_height_on(kr_ctx *c, uint32_t object, const vector *place, vector *normal, float ground);

/* ---- shadows (scene.c) ----------------------------------------------------------------------------------------------- */

int swd_give_own_shadow(kr_ctx *c, uint32_t object);                            /* if its kit has one for it: returns whether */
void swd_give_shadow(kr_ctx *c, uint32_t object);                               /* the usual one, as large as its bounds, */
void swd_give_flat_shadow(kr_ctx *c, uint32_t object);                          /* or one that does not turn */
void swd_place_shadow(kr_ctx *c, uint32_t object);
void swd_free_shadow(kr_ctx *c, uint32_t shadow);

/* ---- a view (scene.c) ---------------------------------------------------------------------------------------------- */

void swd_draw_all(kr_ctx *c, uint32_t list);
void swd_draw_tree(kr_ctx *c, uint32_t tree, const float *x, const float *z);   /* what of it is between two x and two z */

#endif
