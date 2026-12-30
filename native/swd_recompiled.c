/* OpenDemolition, recompiled: the game's own routines that our menu calls (swd_online.c).
 *
 * In the port they are C (port/). A player with the game's own program has none of them in it: it translates that program from the
 * player's disc as it starts (katana-recomp/docs/translate.md), and they are found there.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr_translate.h"

void port_8c069020(kr_ctx *c);
void port_8c0576a0(kr_ctx *c);
void port_8c05e4c0(kr_ctx *c);

void port_8c069020(kr_ctx *c) { kr_translated(c, 0x8C069020u); }        /* the main menu */
void port_8c0576a0(kr_ctx *c) { kr_translated(c, 0x8C0576A0u); }        /* text in a rectangle */
void port_8c05e4c0(kr_ctx *c) { kr_translated(c, 0x8C05E4C0u); }        /* a menu's sound */
