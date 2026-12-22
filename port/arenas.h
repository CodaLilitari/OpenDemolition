/* OpenDemolition's port: what the things of more than one arena have in common (arenas.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_ARENAS_H
#define SWD_ARENAS_H

#include "curves.h"
#include "stations.h"
#include "vehicles.h"

#include <math.h>

#define THE_KIT (*VIEW(uint32_t, KITS))             /* the first of an arena, which all have: effects, shots, crates */
#define ITS_KIT (*VIEW(uint32_t, KITS + 76u))       /* and the one that is this arena's own */
#define SOUNDS_OF(thing) (VIEW(struct kit, VIEW(struct object, thing)->kit)->sounds)            /* its own kit's */

/* The angles of something that turns stay whole numbers, and go round. */
static inline float swd_turned(float angle) { return (float)(int16_t)whole(angle); }
static inline float swd_turned_within(float angle, int32_t least, int32_t most) {
    int32_t a = (int16_t)whole(angle);
    return (float)(a < least ? least : a > most ? most : a);
}
/* It stands upright and turns around itself. */
static inline void swd_spin(struct object *o, float by) {
    uint32_t turn = (uint32_t)whole(o->angles.y);
    float sine = kr_turn_sine(turn), cosine = kr_turn_sine(turn + 0x4000u);
    o->angles.y = swd_turned(o->angles.y + by);
    o->at.m[0] = cosine;
    o->at.m[2] = -sine;
    o->at.m[10] = cosine;
    o->at.m[8] = sine;
}
/* How fast something turns that shall turn by `want`: a little faster to that side, or twice as much slower if it turns to the
 * other */
static inline float swd_steered(float turn, float want, float a_little, float most) {
    float by = want - turn;
    float change = signbit(by) == signbit(turn) ? a_little : a_little + a_little;
    return within(turn + (by > 0.0f ? change : -change), most);
}

/* Goes on as its movement, or that of the part that has got there, says now, and stays there: what an object answers to REACHED.
 * It is not moved any more after that. */
int32_t swd_stays_there(kr_ctx *c, uint32_t part);

/* The first part with a number, looked for by an arena's own code: going on to the next costs `each`. Or 0 */
static inline uint32_t swd_part_by(kr_ctx *c, uint32_t object, int16_t number, unsigned each) {
    uint32_t part = VIEW(struct object, object)->child;
    while (part && VIEW(struct object, part)->number != number) {
        part = VIEW(struct object, part)->sibling;
        if (part) SPEND(each);
    }
    return part;
}

/* ---- from one place of the arena to another --------------------------------------------------------------------------------- */

/* While a vehicle is on its way, an object of its own moves it: into something, out of sight, and out of something else while
 * the camera flies there. */
struct passage {
    struct object is;                               /* `at`: how the vehicle shall stand; `what`: how far it is; others[0]: the
                                                     * vehicle, others[1]: an example, where the camera flies to, or 0 */
};
struct passes {                                     /* how it goes */
    uint32_t method;
    int32_t flight, unseen;                         /* ticks: of the camera's flight, and until one sees the vehicle again */
    float speed;                                    /* with which it comes out, cells a tick */
    float volume;                                   /* of the noise it makes then */
    int32_t comes_out;                              /* ticks until one can steer it again, */
    int32_t then;                                   /* and from then until the camera follows it: 0 for at once */
    uint8_t looks_back;                             /* the camera does, on its way, */
    uint8_t stops_turning;                          /* and the vehicle, as soon as one can steer it */
};
int32_t swd_pass(kr_ctx *c, const struct passes *p, uint32_t passage, uint32_t message);

/* How one begins. An empty object becomes one, and nobody steers the vehicle from now on. Its place becomes a mark on the object
 * it shall come out of. And it goes to `in`, where it vanishes, while the camera is told of an example (or 0, or a vehicle
 * without a camera). The last has the way itself begin 64 ticks from now. */
void swd_take_in(kr_ctx *c, uint32_t passage, uint32_t vehicle, uint32_t method);
void swd_sound_of_passage(kr_ctx *c, uint32_t vehicle);
uint32_t swd_way_out(kr_ctx *c, uint32_t exit, uint32_t mark);                  /* the mark's piece, or 0 */
void swd_comes_out_at(kr_ctx *c, uint32_t vehicle, uint32_t exit, uint32_t piece);
void swd_stands_at(uint32_t vehicle, uint32_t exit, uint32_t piece, const matrix *m);            /* the same, if `m` is there already */
void swd_goes_into(kr_ctx *c, uint32_t passage, const vector *in, int32_t example);
void swd_passes(kr_ctx *c, uint32_t passage);
void swd_camera_shall_fly(kr_ctx *c, uint32_t passage, int32_t example);        /* a part of swd_goes_into, */
void swd_camera_is_back(kr_ctx *c, uint32_t camera);                            /* and what comes at the end */
void swd_is_free_again(kr_ctx *c, uint32_t vehicle);
void swd_turn_towards(kr_ctx *c, struct object *vehicle, const matrix *to);     /* a little more in each tick */
void swd_stands_along(kr_ctx *c, matrix *m, const vector *to);                  /* the axes of what faces that way */
#define THE_WAY_OUT 0x8000u                         /* marks */
#define THE_WAY_IN  0x8001u
/* Where a gate's mark for the way in is. What the gate hangs on may have it. */
uint32_t swd_holder(kr_ctx *c, uint32_t gate);
vector swd_way_in(kr_ctx *c, uint32_t gate, uint32_t holder);

/* Two gates, `first` and the number behind that: who drives into one comes out of the other. The example for the camera has
 * the number `example`, or one more. `only_itself`: not if only something that hangs on a vehicle gets there. */
void swd_two_gates(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument, const struct passes *p, int32_t first,
                   int32_t example, int only_itself);

/* Some boxes are not there to stop anybody: the object's own code does something if a vehicle is in one. */
static inline int swd_is_zone(uint32_t bounds) {
    const struct bounds *b = VIEW(struct bounds, bounds);
    return b->kind == BOX && b->how == 1;
}

/* ---- stations ----------------------------------------------------------------------------------------------------------------------- */

/* What nearly all of them do. Lamps show how much there is left: movement 0 of the station's parts is an empty one, and
 * movement 15 a full one. The ways out of the game's code have not the same length everywhere. */
struct station_costs {
    uint8_t same, burst, used, other;               /* cycles: the lamps stay as they are; it is a wreck already; a vehicle uses it; */
};                                                  /* something else touches it that is no shot */
int32_t swd_usual_station(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument, uint32_t energy, uint32_t straight,
                          struct station_costs costs);
void swd_show_left(kr_ctx *c, struct station *s, uint32_t lamps, unsigned same);        /* `lamps`: the object that has them */
void swd_end_station(kr_ctx *c, uint32_t station);
/* It has the signs of both kinds: those with the number `other` are hidden. `with_place`: it is where its last part with
 * another number is. Going through its parts costs `each`. */
void swd_hide_signs(kr_ctx *c, uint32_t station, int16_t other, int with_place, unsigned each);
void swd_look_full(kr_ctx *c, uint32_t station);

/* ---- what vehicles drive into ------------------------------------------------------------------------------------------------------- */

/* A place that pushes on whoever is in it: struct list with the vehicles. A node's `time` has flags for each. */
enum { STILL_THERE = 1, FROM_BEHIND = 2 };
uint32_t swd_first_time_in(kr_ctx *c, uint32_t list, const matrix *place, uint32_t vehicle);     /* its node, or 0 if it is not new */
void swd_push_along(kr_ctx *c, const matrix *place, uint32_t vehicle, uint32_t node, float by);  /* and turns it that way */
/* Every half second: who has not touched it since the last time is forgotten. */
void swd_forget_who_left(kr_ctx *c, uint32_t object, uint32_t list);

/* Three weapons can lie about in some arenas, one of each kind, as long as nobody takes it. `lies_there`: int8_t[3] */
enum { FIRST_DROPPED = 6, DROPPED_KINDS = 3 };
void swd_weapon_is_taken(uint32_t weapon, uint32_t is_there_again, uint32_t lies_there);
int swd_all_lie_there(uint32_t lies_there);
/* That one, or the next that does not. Going on costs `each`. */
uint32_t swd_next_to_drop(kr_ctx *c, uint32_t which, uint32_t lies_there, unsigned each);

/* Who has taken a certain thing cannot be hurt for a while, and glows. */
void swd_is_untouchable(kr_ctx *c, uint32_t vehicle);
void swd_is_touchable_again(kr_ctx *c, uint32_t vehicle);

/* ---- animals ------------------------------------------------------------------------------------------------------------------------- */

/* What goes along a route, flees from shots, and attacks who gets too near */
struct animal {
    struct object is;                               /* `what`: below */
    int16_t next, unknown;                          /* ticks */
    float rest, speed, faster;                      /* of a step; steps in a tick, and by how much more in the next */
    float time;                                     /* of its movement */
    struct journey goes;
    uint32_t unknown_too[8];
};
_Static_assert(sizeof(struct animal) == 264 && offsetof(struct animal, goes) == 0xBC, "an animal");
enum { ROAMS, FLEES, CALMS_DOWN, CHARGES, RECOVERS };
void swd_begin_animal(kr_ctx *c, uint32_t animal, int32_t route, unsigned each);
void swd_animal_hurries(struct animal *a);          /* how fast it is in this tick while it roams or flees, */
void swd_animal_slows(struct animal *a);            /* and while it calms down or recovers */
/* The steps of this tick, at this height or, without one, on the ground */
void swd_animal_goes(kr_ctx *c, uint32_t animal, struct animal *a, const float *height, unsigned each);

/* ---- guns ---------------------------------------------------------------------------------------------------------------------------- */

/* What a gun that stands somewhere fires. `m` is where its barrel is in the world, and `mark` the muzzle on that. */
struct gun_fires {
    uint16_t light, shot;                           /* pieces of the first kit */
    int16_t strength;
    int16_t flags_of_light;                         /* or below 0: as it is made */
    float down;                                     /* by so much the shot sinks in a tick */
};
void swd_fire_from(kr_ctx *c, const struct gun_fires *g, uint32_t gun, uint32_t barrel, uint32_t mark, const matrix *m);
/* The first part with number 1 gets a method of its own, and begins eight ticks from now. */
void swd_begin_gun(kr_ctx *c, uint32_t object, uint32_t method);

/* ---- and more ------------------------------------------------------------------------------------------------------------------------- */

#define OPEN_WAY 0x8F80u                            /* how hard a place is to cross that one can go through now (ways.h) */

/* The nearest vehicle that has not burst and can be seen, or 0. How far it is on the map is x and z together. */
uint32_t swd_nearest_vehicle(kr_ctx *c, const vector *from, float least, unsigned each);

/* The arena itself: every four seconds it has the computer decide what its vehicles do. */
void swd_usual_arena(kr_ctx *c, uint32_t arena, uint32_t message);
/* A wall. Where it stood one can go when it is shot away, if that part of the map has the wall's number. */
int32_t swd_usual_wall(kr_ctx *c, uint32_t wall, uint32_t message, uint32_t argument);
/* What can be shot, and nothing else happens to it. Returns 0. */
#define A_USUAL_TARGET 0x8C079180u                  /* the same as a method (damage.c) */
int32_t swd_usual_target(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument);

/* What goes on as it does, by `place` in each tick, until it is told of something: then it is deleted. */
int32_t swd_flies_on(kr_ctx *c, uint32_t object, uint32_t message, uint32_t ends_with);

/* Parts of an object that have a number are for its own code to find. Shots go through them. */
void swd_hide_marks(kr_ctx *c, uint32_t object, unsigned each);

#endif
