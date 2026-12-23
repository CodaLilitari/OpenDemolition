/* OpenDemolition's port: from one frame to the next (frame.c), and pictures as a whole (screen.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_FRAME_H
#define SWD_FRAME_H

#include "graphics.h"

#define BLANKS 0x8C1B60C4u                          /* uint32_t: counts the vertical blanks, 60 a second */

/* The last picture that the graphics chip was told to draw */
#define PICTURE 0x8C0E4B24u                         /* int32_t: Kamui's number for it, or below 0 */
enum { IS_DRAWN_ALREADY = 103, IS_ON_SCREEN = 105 };                            /* what Kamui says of one */
uint32_t swd_picture_state(kr_ctx *c);
void swd_wait_for_picture(kr_ctx *c);               /* until it is drawn */

/* Colours for the graphics chip: at once, or as soon as it no longer draws */
void swd_change_colours(kr_ctx *c, uint32_t from, uint32_t first, uint32_t count);
#define GREYS 0x8C1B8660u                           /* uint32_t: the first of sixteen from black to white */
void swd_make_greys(kr_ctx *c);

/* What the libraries call by themselves, which is told to them when the game starts */
#define AT_EACH_BLANK        0x8C04DA00u
#define AT_THE_END_OF_ONE    0x8C04DAA0u            /* a picture */
void swd_call_at_blanks(kr_ctx *c, uint32_t routine);
void swd_count_seconds(kr_ctx *c);                  /* by itself, once it has been called */

#endif
