/* OpenDemolition's port: vehicles, as far as more than one file needs to know about them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_VEHICLES_H
#define SWD_VEHICLES_H

#include "controllers.h"
#include "objects.h"
#include "ways.h"

/* A vehicle is an object with more behind it. So is most of what it uses. */
enum { SEEN_FROM_BEHIND = 1, SEEN_FROM_TURRET };    /* how a player sees it */
struct vehicle {
    struct object is;
    vector speed;                                   /* cells a tick, in the world */
    float fast;                                     /* the length of that */
    vector spin;                                    /* how it turns around its own axes, */
    float ahead;                                    /* and how fast it goes where it faces */
    vector light;                                   /* how easily it is turned around each axis */
    float mass;
    float steer;                                    /* from here on what its driver wants */
    int16_t throttle;                               /* -top to top */
    int16_t time_out;                               /* ticks until it bursts, or until it goes on after a stall */
    int16_t buttons;                                /* the last time */
    int16_t hits_count;                             /* ticks until it loses one of its hits */
    uint8_t hits;                                   /* in a row, up to 8. Without strength: who has given it the final blow */
    uint8_t force_hits, final_blows;                /* how many it has made */
    uint8_t special, shot;                          /* how strong the special and the other weapon shall fire: 1 to 4, or 0, */
    uint8_t special_charge, shot_charge;            /* and how far they are charged: 64 for each */
    uint8_t follow;                                 /* how closely the camera follows it */
    uint8_t top;
    uint8_t unknown_ed[3];
    float turns;                                    /* how much it turns for its steering */
    int16_t special_strength;
    int16_t special_rest, special_waits;            /* how long after a special it cannot have another, and how long still */
    int16_t aim;                                    /* 0 to 256: how long it has aimed at its target */
    int16_t burst;                                  /* ticks since it did */
    int16_t unknown_fe;
    float hover;                                    /* how high its middle is above the ground */
    float drag;
    uint8_t which;                                  /* struct make */
    uint8_t seen_from;                              /* SEEN_FROM_BEHIND, SEEN_FROM_TURRET, or 0: from behind, and without a display */
    uint8_t power;                                  /* what it has picked up for a while (below) */
    uint8_t on_its_back;                            /* ticks */
    float pitch, volume;                            /* of its engine */
    struct way way;                                 /* where the computer goes with it (drivers.c) */
    uint32_t target;                                /* what it aims at, */
    uint32_t goal;                                  /* and where it goes: a vehicle or something to pick up */
    int16_t goal_number;
    int16_t state;
    int16_t energy, shield;                         /* up to 512 */
    int16_t shown_energy, shown_shield;             /* what the bars show, which follows them */
    int16_t power_left;                             /* ticks */
    int16_t unknown_13a;
    uint32_t camera;                                /* objects, all of these: what is seen from, */
    uint32_t turret;                                /* what turns when one looks back, */
    uint32_t gun;                                   /* its own weapon, */
    uint32_t weapon;                                /* one it has picked up, */
    uint32_t helper;                                /* and one that flies along */
    struct foot {                                   /* where it pushes itself off the ground: four, or two of a walker */
        vector at;                                  /* seen from the vehicle */
        float gap;                                  /* how far above the ground it was the last time */
        float reach;                                /* It pushes when it is nearer than that, */
        int16_t spring, damping;                    /* so much for how near it is, and for how fast it gets there. */
    } feet[4];
};
_Static_assert(offsetof(struct vehicle, steer) == 0xD8 && offsetof(struct vehicle, top) == 0xEC &&
               offsetof(struct vehicle, hover) == 0x100 && offsetof(struct vehicle, target) == 0x124 &&
               offsetof(struct vehicle, camera) == 0x13C && offsetof(struct vehicle, feet) == 0x150, "a vehicle");
#define WALKER_LEAN(vehicle) ((vehicle) + 0x184u)   /* float, behind the two feet of a walker: how it leans in a curve */

enum { A_VEHICLE = 2, A_WEAPON = 3, A_SHOT = 8, A_DROID = 10 };                 /* kinds of objects */
enum {                                              /* flags of vehicles */
    ON_ITS_WAY = 0x2000000,                         /* from one place to another, by itself */
    FROZEN = 0x4000000, CAMERA_STAYS = 0x8000000, ON_SOMETHING = 0x10000000, ON_GROUND = 0x20000000
};
enum {                                              /* state */
    SHIELD_SHOWS = 1, CAMERA_FOLLOWS = 2, NEVER_HURT = 4, WILL_BURST = 8, STALLED = 16, LOOKS_BACK = 64, NOTICED = 128
};
enum { CLOAKED = 1, TAKES_SHOTS = 2, SENDS_SHOTS_BACK = 3 };                    /* power */
#define STEERING_BY_STICK 0x8C21B910u               /* float[256]: what each place of the stick asks for, from the left */
enum { FREES_ITSELF, FINDS_A_WAY, HUNTS, COLLECTS, STARTS };                    /* `is.what`: what the computer does with it */

struct make {                                       /* what vehicle there is */
    uint8_t gun, top, follow, unknown;
    int16_t strength, unknown_6;
    float turns;
    int32_t drag;
    vector light;
    float mass;
    int16_t special_strength, special_rest;
    int16_t handicap;                               /* of 100, in a match for money */
    uint8_t rated[3];                               /* what the menus say of it, from 0 to 10 */
    uint8_t unknown_29[3];
};
_Static_assert(sizeof(struct make) == 44 && offsetof(struct make, rated) == 38, "a make");
#define MAKES 0x8C0E8C74u
#define MAKE_OF(which) (MAKES + 44u * (which))
enum {                                              /* the vehicles there are */
    LANDSPEEDER, BOBA_FETT, AT_ST, SNOWSPEEDER, SWOOP, AAT, SKIFF, PODRACER, STAP, RANCOR, CLOUD_CAR, SPEEDER_BIKE,
    SITH_SPEEDER
};

#define GRAVITY 0x8C0E5410u                         /* float */

enum { HAS_OWNER = 0x20000000 };                    /* flag of a shot (shots.h), or of something else that belongs to somebody */
enum { AIMED = 0x8000000 };                         /* flag of a weapon: its last shot had a target straight ahead */

/* What pushes it (forces.c). A place or a push is seen from the vehicle, or, where it says so, in the world. */
void swd_push(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *place);
void swd_push_in_world(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *place);
void swd_push_and_go(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *turn);       /* and moves it for a tick */
void swd_bounce_off(kr_ctx *c, uint32_t vehicle, uint32_t touch);                                /* struct touch, or 0 */
void swd_motion(kr_ctx *c, uint32_t vehicle, matrix *result);           /* takes a point of it to how that moves */
void swd_drift(kr_ctx *c, uint32_t object);                             /* goes on for a tick: anything with a speed and a spin like these */
static inline void swd_add_drag(const struct vehicle *v, vector *push) {
    float drag = v->fast * v->drag;
    push->x -= v->speed.x * drag;
    push->y -= v->speed.y * drag;
    push->z -= v->speed.z * drag;
}

/* Making one, and how it drives (driving.c) */
#define A_USUAL_VEHICLE 0x8C0832E0u                                    /* the method of one without a module */
uint32_t swd_make_vehicle(kr_ctx *c, int32_t number);                   /* one of those that were chosen: where its example is */
uint32_t swd_make_vehicle_at(kr_ctx *c, uint32_t example, int32_t which, int32_t number);
void swd_set_strength(kr_ctx *c, uint32_t object, uint32_t strength);   /* and what it can have at most */
void swd_begin_vehicle(kr_ctx *c, uint32_t vehicle);
void swd_fall(kr_ctx *c, uint32_t vehicle);
void swd_follow(kr_ctx *c, uint32_t vehicle);                           /* its camera, and how fast it is */
void swd_back_from_edge(kr_ctx *c, uint32_t vehicle);
uint32_t swd_take_wishes(kr_ctx *c, uint32_t vehicle, uint32_t pad);
uint32_t swd_set_make(kr_ctx *c, uint32_t vehicle, uint32_t make);
void swd_drive_simply(kr_ctx *c, uint32_t vehicle);
/* On four feet and on two. One that lies on its back tumbles, and helps itself up. */
void swd_drive_on_four(kr_ctx *c, uint32_t vehicle);
void swd_drive_on_two(kr_ctx *c, uint32_t vehicle);
void swd_tumble(kr_ctx *c, uint32_t vehicle);
uint32_t swd_make_on_four(kr_ctx *c, uint32_t vehicle, uint32_t make, int16_t spring, int16_t damping);
uint32_t swd_make_on_two(kr_ctx *c, uint32_t vehicle, uint32_t make);           /* Both return the vehicle. */
void swd_engine_sounds(kr_ctx *c, uint32_t vehicle, uint32_t wishes);

/* The nearest to a place, but for one with this number and those in its team (match.c) */
uint32_t swd_nearest_enemy(kr_ctx *c, const vector *place, int32_t number);

/* What can happen to it (vehicles.c) */
#define NOWHERE 0x8C0E8C2Cu                         /* vector: 0, 0, 0 */
int32_t swd_fill_up(kr_ctx *c, uint32_t vehicle, uint32_t energy, int32_t by);  /* its shield or energy: how much it has then */
void swd_pick_up(kr_ctx *c, uint32_t vehicle, uint32_t thing);          /* a weapon or a helper */
void swd_give_power(kr_ctx *c, uint32_t vehicle, uint32_t power);
void swd_end_power(kr_ctx *c, uint32_t vehicle);
uint32_t swd_name_of(kr_ctx *c, uint32_t vehicle);
void swd_aim(kr_ctx *c, uint32_t vehicle, int32_t after);
void swd_hide_from_all(kr_ctx *c, uint32_t object);
/* `by` is below 0. A place is seen from the vehicle; the second has it in the world. */
void swd_hit(kr_ctx *c, uint32_t vehicle, int32_t by, const vector *place, uint32_t final);
void swd_hit_at(kr_ctx *c, uint32_t vehicle, int32_t by, const vector *place, uint32_t final);
void swd_hit_somewhere(kr_ctx *c, uint32_t vehicle, int32_t by, uint32_t final);
int32_t swd_take(kr_ctx *c, uint32_t vehicle, int32_t by, int32_t through, const vector *place);
void swd_hit_by(kr_ctx *c, uint32_t vehicle, uint32_t from, int32_t by, int32_t through, uint32_t how, const vector *place);
void swd_fire_as_wished(kr_ctx *c, uint32_t vehicle);
int32_t swd_touch(kr_ctx *c, uint32_t vehicle, uint32_t part, uint32_t contact);
uint32_t swd_live(kr_ctx *c, uint32_t vehicle, uint32_t first);
void swd_end_vehicle(kr_ctx *c, uint32_t vehicle);
void swd_take_away(kr_ctx *c, uint32_t vehicle);    /* a wreck, unless it is the last player's */
void swd_drop_weapon(kr_ctx *c, uint32_t vehicle);
void swd_drop_helper(kr_ctx *c, uint32_t vehicle);
void swd_stall(kr_ctx *c, uint32_t vehicle);        /* for four seconds, or until a player gets it started again */
uint32_t swd_freeze(kr_ctx *c, uint32_t vehicle, uint32_t strength);    /* in a block, which it returns, or 0 (frozen.c) */

/* What the computer does with it (drivers.c) */
void swd_decide(kr_ctx *c, uint32_t vehicle);
void swd_direct(kr_ctx *c);                                             /* all of them */
#define FLYING_DROID  0x8C07C020u                   /* methods (droids.c) */
#define WALKING_DROID 0x8C07C4E0u
uint32_t swd_nearest_good_for(kr_ctx *c, uint32_t list, uint32_t flags, const vector *place);

#endif
