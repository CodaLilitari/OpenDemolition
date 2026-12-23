/* OpenDemolition's port: movies (movies.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MOVIES_H
#define SWD_MOVIES_H

#include "kr/kr_port.h"

/* Plays a file of the disc until it is over, or somebody presses A or Start. */
void swd_play_movie(kr_ctx *c, uint32_t path);
void swd_place_movie(kr_ctx *c, const int16_t *place);          /* The next one is only there: x, y, width, height. */

#define MOVIE_WITH_TEXT 0x8C0EB300u                 /* uint32_t: that one can press Start is written over it, */
#define MOVIE_RESOURCES 0x8C2FDDF4u                 /* uint32_t: with a font from the menus' file (shell.h) */
#define MOVIE_IS_LONG   0x8C0EB308u                 /* uint32_t: a little more is read ahead */

#endif
