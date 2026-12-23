/* OpenDemolition's port: windows with a text, over the menus: with nothing more, with answers, or with a list (windows.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_WINDOWS_H
#define SWD_WINDOWS_H

#include "kr/kr_port.h"

#define DRAWS_BEHIND 0x8C0E7BB4u                    /* uint32_t: a routine that draws what they stand in front of, or 0 */
void swd_draw_behind(kr_ctx *c);                    /* begins a picture with that */

/* The answers that there are, and more about a window: */
enum {
    NO_ANSWER, PRESS_A, OK_OR_CANCEL, YES_OR_NO, YES_NO_OR_CANCEL,
    KEEPS_NOTHING = 8,                              /* Without it what it covers was once kept. That does nothing any more. */
    BREAKS_LINES = 16                               /* its text gets lines: at least WIDTH wide, more if the answers are */
};
#define FOR_SECONDS(n) (64u | (n) << 10)            /* It closes after so long, and -2 is the answer then. */
#define WIDTH(n)       ((n) << 22)

/* These wait for the answer: its number, from 0 on. The last one is chosen at first. Without any they show the window, and
 * that is all. A font of 0 is the menus' own. x and y are its middle. */
int32_t swd_question(kr_ctx *c, uint32_t text, uint32_t how);
int32_t swd_question_at(kr_ctx *c, uint32_t text, uint32_t font, int32_t x, int32_t y, uint32_t how);
/* A list, from top to bottom: where so many texts are. One that is 0 leaves some space. The first is chosen at first. */
int32_t swd_choose(kr_ctx *c, uint32_t text, uint32_t font, int32_t x, int32_t y, uint32_t list, int32_t count, uint32_t how);
/* Something has happened to a memory unit, which closes a list: -2 */
#define UNITS_CHANGED 0x8C0E7B94u                   /* uint32_t */

#endif
