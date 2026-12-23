/* OpenDemolition's port: ways over the map (ways.c), for what goes along them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_WAYS_H
#define SWD_WAYS_H

#include "maths.h"

/* Where something is on its way */
struct way {
    int16_t state;                                  /* below 0: at its end, or there never was one */
    int16_t at;                                     /* which point is next, */
    uint32_t points;                                /* of these (0 if it has none), */
    float x, z;                                     /* and where that is */
};
_Static_assert(sizeof(struct way) == 16, "a way");

struct area { int16_t x, z, wide, high; };          /* a part of the map */
void swd_set_ways(kr_ctx *c, const struct area *a, uint32_t value);             /* how hard all of it is to cross */
void swd_look_over_ways(kr_ctx *c);                 /* looks at every place and does nothing with it, before a hunt */
uint32_t swd_way_at(kr_ctx *c, float x, float z);                               /* how hard a place is to cross; 0: closed */
uint32_t swd_find_way(kr_ctx *c, const vector *from, const vector *to, uint32_t limit, uint32_t how);

/* `way` is an address: struct way. `limit` and `how` are the search's. */
void swd_new_way(kr_ctx *c, uint32_t way, const vector *from, const vector *to, uint32_t limit, uint32_t how);
void swd_forget_way(kr_ctx *c, uint32_t way);
/* Goes on to the next point as soon as the object is `near` this one. Return the angle to the point: as the object
 * sees it, or in the world. */
int32_t swd_follow_way(kr_ctx *c, uint32_t object, uint32_t way, float near);
int32_t swd_follow_way_in_world(kr_ctx *c, uint32_t object, uint32_t way, float near);

#endif
