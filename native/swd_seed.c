/* OpenDemolition: the game's random numbers, and a way to start them from a known seed
 * (US V1.001).
 *
 * The game seeds its C library's generator once, at start-up, with a count read from the
 * console's timer: 0x8C04E7EA calls the seeding function at 0x8C0CD4BC, which stores R4
 * at 0x8C0EBD20. Everything it then draws (which of four voice lines a selection plays,
 * for one) follows from how many cycles start-up took. A build that starts up in a
 * different time therefore plays a different game, and two machines never play the
 * same one.
 *
 * native/seed-us-v1.001.csv puts this at the seeding function. Without SWD_SEED it does
 * what the library did. With SWD_SEED set to a hexadecimal number the game starts from
 * that seed instead, which is what lets a run be compared with the baseline's, and what
 * a recorded or networked game will need. Either way it prints the seed.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE 0x8C0EBD20u            /* the generator's one word of state */

void swd_seed(kr_ctx *c) {
    uint32_t asked = c->r[4], seed = asked;
    const char *fixed = getenv("SWD_SEED");
    if (fixed && *fixed) {
        /* On Windows an overflowing strtoul also returns 0xffffffff, a valid seed.
         * Check the digits first, allowing the optional hexadecimal prefix. */
        if (fixed[0] == '0' && (fixed[1] == 'x' || fixed[1] == 'X')) fixed += 2;
        size_t digits = strspn(fixed, "0123456789abcdefABCDEF");
        if (!digits || digits > 8 || fixed[digits]) {
            fprintf(stderr, "swd: SWD_SEED must be up to eight hexadecimal digits\n");
            exit(2);
        }
        seed = (uint32_t)strtoul(fixed, NULL, 16);
    }
    kr_write32(c, STATE, seed);
    fprintf(stderr, "swd: random seed %08x (the game asked for %08x)\n", seed, asked);
}
