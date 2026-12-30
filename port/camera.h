/* OpenDemolition's port: the cameras that follow vehicles (camera.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_CAMERA_H
#define SWD_CAMERA_H

#include "objects.h"

/* Where one goes by itself, along points with a time. Between two of them it takes a cubic curve. */
struct flight_point { vector place; float time; };  /* ticks since it began; 0 ends the row */
struct flight_turn { int16_t y, x; };               /* where it looks at each point, as turns of an object */
struct cubic3 { vector three, two, one, none; };    /* what is multiplied with the cube of the part of the way, ... */
struct flight {
    uint32_t points, turns;                         /* It owns these two, and `turns` can be 0. */
    struct cubic3 place, turn;
    uint16_t which, time;                           /* the point it goes to next is number which + 1 */
};
_Static_assert(sizeof(struct flight) == 0x6C && offsetof(struct flight, turn) == 0x38, "a flight");

struct camera {
    struct object is;                               /* strength: 1 if others may look through it */
    uint32_t vehicle;
    vector flies;                                   /* only with FLIES_BY */
    float up;                                       /* where it stands, seen from the vehicle: turns, */
    float aside;
    float down;                                     /* and how much lower it looks than at the vehicle */
    float unknown_c4;
    float away;                                     /* how far, */
    float reach;                                    /* and how far it may be behind. Below 0 it is always where it shall be. */
    struct flight flight;
};
_Static_assert(sizeof(struct camera) == 316 && offsetof(struct camera, flight) == 0xD0, "a camera");
enum {                                              /* flags of a camera */
    OVER_GROUND = 0x1000000, GOES_ROUND = 0x2000000, FLIES_BY = 0x4000000, IS_BEHIND = 0x8000000,
    IN_FLIGHT = 0x10000000, TURNS_WITH_IT = 0x20000000, LOOKS_AWAY = 0x40000000
};

enum { HAS_CAMERA = 19 };                           /* message to a vehicle: it can say how that shall stand */

uint32_t swd_make_camera(kr_ctx *c, uint32_t vehicle, int32_t strength);
void swd_look_at(kr_ctx *c, uint32_t object, float x, float y, float z);        /* turns an object to a place */
void swd_camera_follows(kr_ctx *c, uint32_t camera);                            /* as it does in general, */
void swd_set_view(kr_ctx *c, uint32_t camera);                                  /* or only how high, by how many views there are */
void swd_camera_jumps(kr_ctx *c, uint32_t camera);                              /* to where it shall be */
void swd_camera_for_one(kr_ctx *c, uint32_t camera);                            /* where it would be if there was one view (own_view.h) */
/* Goes along points and looks where the directions say, a vector for each point with one more word, or, without any, at the
 * vehicle. */
void swd_begin_flight(kr_ctx *c, uint32_t camera, uint32_t points, uint32_t directions);
/* Goes to where an object is, over a point that lies higher than both, and looks at the vehicle in the end. If `ahead` is not
 * 0 it looks there on the way too, else back to where it began. */
void swd_fly_to(kr_ctx *c, uint32_t camera, uint32_t object, int32_t ticks, uint32_t ahead);

#endif
