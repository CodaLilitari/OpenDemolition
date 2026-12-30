/* OpenDemolition's port: whether it has what is faster than on the console (faster.h). That is for a player, unless he wants
 * everything as it was (--classic, or the variable set to 0). The test runner has it if its variable is 1.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "faster.h"

#include "../native/swd_features.h"

#include "kr/kr_overlay.h"

static int has(unsigned feature, const char *variable) {
    if (kr_overlay_is_online()) return (kr_overlay_net_features() & feature) != 0;
    int asked = swd_asked(variable);
    return asked >= 0 ? asked : kr_overlay_is_player() && !kr_overlay_classic_mode();
}

int swd_has_full_rate(void) {
    static int is = -1;
    return is >= 0 ? is : (is = has(SWD_FULL_RATE, "SWD_FULL_RATE"));
}
int swd_has_quick_loading(void) {
    static int is = -1;
    return is >= 0 ? is : (is = has(SWD_QUICK_LOADING, "SWD_QUICK_LOADING"));
}
