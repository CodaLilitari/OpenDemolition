/* OpenDemolition's port: how the game starts on the console and how it leaves it (start.c), and what it does in between (game.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_START_H
#define SWD_START_H

#include "swd_port.h"

void swd_start(kr_ctx *c);
void swd_run(kr_ctx *c);                            /* menus and matches, until the game is to end */
void swd_play_frame(kr_ctx *c);                     /* one frame of a match (play.c) */
void swd_leave(kr_ctx *c);                          /* for the menu of the console itself */
void swd_end_libraries(kr_ctx *c);                  /* when nobody shall start it again */

#endif
