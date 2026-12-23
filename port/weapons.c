/* OpenDemolition's port: weapons and helpers.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "weapons.h"

/* ---- making one, and where it hangs ------------------------------------------------------------------------------------- */

struct kind { int16_t piece, unknown; uint32_t method; };
#define KINDS 0x8C0DE970u                           /* struct kind[] */
enum { FOR_THE_GUN = 0x8010, FOR_WEAPONS = 0x8018, FOR_HELPERS = 0x8020 };      /* marks on a vehicle */

/* 0x8C08BE00: a vehicle can have a place of its own for each weapon. */
uint32_t swd_place_for_weapon(kr_ctx *c, uint32_t vehicle, uint32_t which, uint32_t piece) {
    ENTER(0x8c08be00u);
    FRAME(20);
    if (which == THE_GUN) return swd_find_mark(c, vehicle, FOR_THE_GUN, piece);
    if (which > LAST_WEAPON) return swd_find_mark(c, vehicle, FOR_HELPERS, piece);
    uint32_t object = swd_find_mark(c, vehicle, FOR_WEAPONS + which, piece);
    return object ? object : swd_find_mark(c, vehicle, FOR_WEAPONS, piece);
}
PORT(8c08be00) { c->r[0] = swd_place_for_weapon(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08BE80 */
uint32_t swd_make_weapon(kr_ctx *c, uint32_t which) {
    ENTER(0x8c08be80u);
    FRAME(12);
    const struct kind *k = VIEW(struct kind, KINDS + 8u * which);
    uint32_t weapon = swd_make_with_method(c, k->method, *VIEW(uint32_t, KITS), (uint16_t)k->piece, WITH_MOVEMENT);
    struct object *w = EDIT(struct object, weapon);
    w->number = 0;
    w->what = (uint8_t)which;
    w->flags |= GONE;
    w->place = (vector){0.0f, 0.0f, 0.0f};
    swd_put_in_place(c, weapon);
    swd_send(c, weapon, BEGIN, 0);
    return weapon;
}
PORT(8c08be80) { c->r[0] = swd_make_weapon(c, c->r[4]); }
