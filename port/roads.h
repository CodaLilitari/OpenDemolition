/* OpenDemolition's port: roads: bands of points on the ground (roads.c), which are made from curves (crossings.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_ROADS_H
#define SWD_ROADS_H

#include "maths.h"

#include <stddef.h>

struct road_point { vector place; float shade; };   /* from the road's middle, and one of the ground's 32 shades */
struct road {
    uint32_t next, previous;
    uint32_t kind;                                  /* struct road_kind */
    vector middle;
    float radius;
    int32_t last;                                   /* the number of its last pair */
    struct road_point pairs[][2];
};
_Static_assert(offsetof(struct road, pairs) == 32 && sizeof(struct road_point) == 16, "a road");
#define ROADS      0x8C21C5E4u                      /* struct list: of all of them */

struct road_kind {
    uint32_t texture;                               /* struct texture, or 0: such a road cannot be seen */
    uint32_t palette, colours, unknown;
    float width, length;                            /* of one stretch of its texture */
    uint16_t unknown_too, unused;
    float area, across;                             /* that is, from corner to corner */
};
_Static_assert(sizeof(struct road_kind) == 36, "a kind of road");
#define ROAD_KINDS 0x8C21C5E0u                      /* uint32_t: struct road_kind[], */
#define KIND_COUNT 0x8C21C5F0u                      /* int32_t: so many */

#endif
