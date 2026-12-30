/* OpenDemolition's port: whose view the window has in a match online. own_view.h has the idea, play.c draws it, and sound.c has
 * what is heard.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "own_view.h"
#include "graphics.h"
#include "vehicles.h"

#include "kr/kr_overlay.h"

#include <stdlib.h>

static int shows_all, is_own;

static void other_view(void) { shows_all = !shows_all; }
__attribute__((constructor)) static void offer(void) { kr_overlay_register_view_key(other_view); }

/* Which player sits here alone. In a match that is not online none of them does, but for tests, with SWD_OWN_VIEW=1 to 4. */
static int32_t who_is_here(void) {
    static int32_t for_tests = -2;
    if (kr_overlay_is_online()) return (int32_t)kr_overlay_net_port();
    if (for_tests == -2) {
        const char *set = getenv("SWD_OWN_VIEW");
        for_tests = set && *set >= '1' && *set <= '4' ? *set - '1' : -1;
    }
    return for_tests;
}

int32_t swd_player_here(void) {
    int32_t player = shows_all ? -1 : who_is_here();
    return player >= 0 && *VIEW(uint32_t, VIEW_COUNT) && *VIEW(uint32_t, PLAYERS + 4u * (uint32_t)player) ? player : -1;
}

int swd_is_own_view(void) { return is_own; }
void swd_begin_own_view(int is) { is_own = is; }
