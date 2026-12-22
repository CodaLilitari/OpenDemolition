/* OpenDemolition's port: what can be found in an arena (things.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_THINGS_H
#define SWD_THINGS_H

#include "objects.h"

struct found {
    struct object is;                               /* Its child turns, and carries what there is. */
    uint32_t unknown[3];
    uint8_t unknown_b4, jumps;                      /* how often it still jumps from the ground */
    uint8_t unknown_b6[2];
    vector flies;
};
_Static_assert(sizeof(struct found) == 196 && offsetof(struct found, flies) == 0xB8, "something to find");

/* One of the powers in `flags` (GIVES_POWER, match.h), where the example is: a hidden object that says what there can be.
 * Returns it, or 0 if there is no example. */
uint32_t swd_put_power(kr_ctx *c, uint32_t flags, uint32_t examples);
/* A weapon or a helper to pick up at a place, or 0 if the options say that there are none */
uint32_t swd_put_weapon(kr_ctx *c, uint32_t which, const vector *place);
void swd_put_helpers(kr_ctx *c);                    /* one of each kind that the arena has examples of */
void swd_send_crates(kr_ctx *c);                    /* along the arena's routes. Who shoots one gets a weapon. */

#endif
