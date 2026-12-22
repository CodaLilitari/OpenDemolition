/* OpenDemolition's port: stations (stations.c), the places in an arena that fill up a vehicle's shield or its energy. What
 * they look like is the arenas' own.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_STATIONS_H
#define SWD_STATIONS_H

#include "vehicles.h"

struct station {
    struct object is;
    uint32_t vehicle;                               /* the one that is on it */
    float pitch;                                    /* of its sound */
    int32_t ticks;                                  /* so long already, from 30 on */
    int32_t touched;                                /* and when it was there the last time */
    int16_t unknown;
    int16_t shown;                                  /* how full it looks (some do) */
    int16_t left, full;                             /* what it can still give, and what it could in the beginning */
};
_Static_assert(offsetof(struct station, left) == 0xBC, "a station");

/* `energy`: it gives that, else shield. */
uint32_t swd_begin_station(kr_ctx *c, uint32_t station, uint32_t energy);       /* makes one of an object. Returns whether it is one. */
void swd_run_station(kr_ctx *c, uint32_t station, uint32_t energy, uint32_t straight);          /* `straight`: turns a vehicle, too */
uint32_t swd_touch_station(kr_ctx *c, uint32_t station, const struct contact *contact, uint32_t energy);
void swd_close_station(kr_ctx *c, uint32_t station, uint32_t energy);
uint32_t swd_example_of_station(kr_ctx *c, uint32_t station, uint32_t energy);  /* where the computer's vehicles find it */

#endif
