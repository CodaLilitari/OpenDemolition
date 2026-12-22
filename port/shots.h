/* OpenDemolition's port: shots (shots.c), for the weapons that fire them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SHOTS_H
#define SWD_SHOTS_H

#include "vehicles.h"

/* A shot, or anything else that flies out of a weapon */
struct shot {
    struct object is;                               /* its strength is what it takes from a shield, full_strength what goes through */
    uint32_t owner;                                 /* who fired it, if it has HAS_OWNER */
    uint32_t target;                                /* what it steers to, if it does, or the beam it is a part of */
    vector flies;                                   /* so far in a tick */
    int16_t left;                                   /* ticks */
};
_Static_assert(offsetof(struct shot, flies) == 0xB0, "a shot");
#define FROM_SPECIAL 0x40000000u                    /* flags of one: how it counts when it hits. What has neither */
#define FROM_WEAPON  0x80000000u                    /* counts as one of a row. */
#define GUN_SHOT 0x8C085040u                        /* the method of what guns fire */
#define A_MUZZLE 0x8000u                            /* mark on a weapon */

/* How strong a weapon is, for each of the four steps it can be charged to */
struct strengths {
    int16_t costs[4];                               /* energy: one step, two, ... */
    int16_t takes[4];                               /* from a shield, */
    int16_t goes_in[4];                             /* and what goes through that */
    int16_t rest;                                   /* ticks until the next shot */
};
_Static_assert(sizeof(struct strengths) == 26, "strengths");
#define STRENGTHS 0x8C0E914Cu
static inline const struct strengths *strengths_of(uint32_t weapon) { return VIEW(struct strengths, STRENGTHS + 26u * weapon); }
static inline uint32_t swd_charge(uint32_t vehicle) { return VIEW(struct vehicle, vehicle)->shot_charge >> 6; }

/* Makes one that leaves a weapon. `piece` is of the weapon's kit, or below 0: nothing that can be seen. `light` hangs on
 * the weapon from now on, if there is one. */
uint32_t swd_make_shot(kr_ctx *c, uint32_t owner, uint32_t weapon, int32_t piece, uint32_t bytes, uint32_t light);
/* Turns it towards a target in front of it: if it is not straight ahead, only up or down. `far`: to the side as well.
 * Returns whether the target was straight ahead. */
int swd_aim_shot(kr_ctx *c, uint32_t shot, uint32_t target, int far);
void swd_fire_gun(kr_ctx *c, uint32_t vehicle, uint32_t barrel, uint32_t target, uint32_t strong);
/* It hits something: `contact` is what it was told, or NULL. Returns 0 if that does not count. */
int swd_shot_hits(kr_ctx *c, uint32_t shot, const struct contact *contact, uint32_t effect, int32_t sound);
int32_t swd_shot_ends(kr_ctx *c, uint32_t shot, const struct contact *contact, uint32_t effect, int32_t sound);  /* the same: -1, or 0 */

#endif
