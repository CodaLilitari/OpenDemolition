/* OpenDemolition's port: what stands in for the console and the libraries that came with it (console*.c).
 *
 * The game was linked with those, and it calls some 170 of their routines. The files whose names begin with `console` do what those were
 * for, on a PC and with Katana's help: read the disc image, look at the controllers, mix sounds, draw. They are at the routines'
 * addresses, so the game's own files do not have to know which of them are there already.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_CONSOLE_H
#define SWD_CONSOLE_H

#include "swd_port.h"

/* Has a routine called at each vertical blank, before those with a higher number. Returns what is needed to end that again. */
enum { EACH_BLANK = 0x900 };
enum { FIRST_OF_ALL = 0x38, FILES_COME = 0x50, THE_GAME_COMES = 0x58, LAST_OF_ALL = 0x60 };
uint32_t swd_on_event(kr_ctx *c, uint32_t event, uint32_t routine, uint32_t order, uint32_t argument);
void swd_on_event_no_more(kr_ctx *c, uint32_t which);

/* console_picture.c: what it does at each blank, and when a picture is drawn; and how long the rows of a texture are that is no power of two wide */
void swd_blank_for_pictures(void);
uint32_t swd_count_blanks(void);                    /* since the start */
void swd_picture_is_drawn(kr_ctx *c);
void swd_texture_rows(uint32_t width);
/* The picture that is drawn aside now is another one than the game's, and it is of the whole screen (own_view.h). Its palettes are those
 * that there are, but for so many colours. */
void swd_picture_differs(uint32_t first, uint32_t count, uint32_t colours);

/* console_sound.c */
void swd_look_for_ended_sounds(kr_ctx *c);
/* The loudspeakers have a sound so loud, and from there, whatever the game says of it: both 0 to 127, as in struct port. That holds until
 * it says something again, and it does not see any of this. */
void swd_heard_here(uint32_t port, uint32_t volume, uint32_t side);
void swd_pitched_here(uint32_t port, uint32_t rate);            /* and with this pitch, in samples a second */

/* console_pads.c, console_units.c */
void swd_start_controllers(kr_ctx *c);
void swd_ask_controllers(kr_ctx *c);                /* for what each is doing */
void swd_end_controllers(kr_ctx *c);
void swd_serve_units(kr_ctx *c);                    /* once a frame: memory units */

#endif
