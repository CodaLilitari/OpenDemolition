/* OpenDemolition's port: weapons and helpers, as far as others need to know about them (weapons.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_WEAPONS_H
#define SWD_WEAPONS_H

#include "objects.h"

enum {
    THE_GUN,                                        /* what a vehicle always has */
    CONCUSSION, PROTON, TRACTOR, THERMAL,           /* missiles, torpedos, beam, detonators: what it can pick up */
    LAST_WEAPON                                     /* There is none with this number, and from here on they are helpers. */
};
uint32_t swd_make_weapon(kr_ctx *c, uint32_t which);
/* Where one hangs on a vehicle. Returns the object, and at the address `piece` the piece of it. */
uint32_t swd_place_for_weapon(kr_ctx *c, uint32_t vehicle, uint32_t which, uint32_t piece);

#endif
