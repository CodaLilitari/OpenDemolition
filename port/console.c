/* OpenDemolition's port: the console's own system, in place of the library that came with it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"

uint32_t swd_on_event(kr_ctx *c, uint32_t event, uint32_t routine, uint32_t order, uint32_t argument) {
    c->r[4] = event;
    c->r[5] = routine;
    c->r[6] = order;
    c->r[7] = argument;
    CALL(0x8C02DEF8u);
    return c->r[0];
}
void swd_on_event_no_more(kr_ctx *c, uint32_t which) {
    c->r[4] = which;
    CALL(0x8C02E200u);
}
