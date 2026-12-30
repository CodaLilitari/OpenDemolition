/* OpenDemolition's port: a match in a window that is wider than the console's picture (wide.c).
 *
 * The game draws 640 by 480 pixels and leaves out whatever is not seen there. For a wider window it draws each picture of a match
 * once more, with more at the left and at the right (play.c, kr_picture.h). The game itself never finds out. Its own picture is
 * the console's, and afterwards all of its memory is as if there had only been that one. So online each player can have a window
 * of his own shape, and whatever compares the port with the original does not have to know of this.
 *
 * What is here is for the routines that draw both. Places on the screen stay as they are: the console's picture begins at 0 and
 * ends at 640, and what is beside it is below 0 or above that.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_WIDE_H
#define SWD_WIDE_H

#include "graphics.h"

int swd_window_is_wider(void);
/* How many pixels wider the picture is that is drawn now, at each side. 0 in the game's own. */
int32_t swd_margin(void);

/* Makes the views wider, each at the edges of the picture that it touches, for what is drawn from here on */
void swd_widen_views(kr_ctx *c);
/* Goes on in another view: VIEW_WIDTH to the right for one at the right, VIEW_HEIGHT down for one below */
void swd_go_to_view(kr_ctx *c, int32_t x, int32_t y);

/* What lies over a view stays as far from its edge as it is: what is in the left half from the left one, and the rest from the
 * right one. From the corner of the view, where something is that the game has at `x`. On a very wide screen it stays where it is
 * on one of 16:9, or it would be too far away to look at. */
int32_t swd_at_its_edge(int32_t x);
int32_t swd_from_the_right(int32_t x);              /* for something so far from the right one, */
int32_t swd_at_the_left(int32_t x);                 /* and for the left edge of the whole picture, not counted from a view */

/* The middle of the picture, for the new corners of what is cut off where it comes too near to the eye. The game takes the middle of
 * the screen for that. With several views these corners are out of place then, and in its own picture they stay so. */
spot swd_middle_at_cut(void);

#endif
