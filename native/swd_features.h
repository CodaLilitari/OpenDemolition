/* What two players agree on before an online match.
 *
 * Both computers must run the same game, so anything of ours that changes how it plays has a
 * bit here. A player offers the bits its build has; as they connect, Katana works out what both
 * offered (kr_overlay_register_net_features), and only that is used in the match. v0.3.x offers
 * nothing, so against it the game plays as it did there. Never give a bit a second meaning.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_FEATURES_H
#define SWD_FEATURES_H

#include <stdlib.h>
#include <string.h>

enum {
    SWD_NEWEST_READING = 1,          /* swd_pad.c, from v0.4.0: SWD_FRESH_INPUT */
    SWD_FULL_RATE = 2,               /* port/faster.h, both from v0.7.0. The variables have the same names. */
    SWD_QUICK_LOADING = 4
};

/* 1 or 0 if an environment variable says so, -1 if it does not. */
static inline int swd_asked(const char *variable) {
    const char *set = getenv(variable);
    return set ? strcmp(set, "0") != 0 : -1;
}

#endif
