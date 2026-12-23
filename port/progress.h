/* OpenDemolition's port: the players' progress on a memory unit, as the menus ask for it (progress.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_PROGRESS_H
#define SWD_PROGRESS_H

#include "kr/kr_port.h"

#define IS_KEPT 0x8C0E5405u                         /* int8_t: 1 if the progress is kept on SAVE_UNIT (saves.h) */
#define HAS_TO_BE_KEPT 0x8C205D70u                  /* uint32_t: 1 if the options or a profile have changed since then */
enum { BLOCKS_NEEDED = 6 };

/* The library has to know the units before anything else is done with them, and needs a lot of memory for that. */
void swd_begin_units(kr_ctx *c);
void swd_end_units(kr_ctx *c);
/* Asks for a unit, if none has been chosen, and takes the progress from it. Returns 1 if there was some, 0 if not and -2 if it
 * cannot be read. */
int32_t swd_load_progress(kr_ctx *c);
int32_t swd_save_progress(kr_ctx *c, uint32_t unit);                            /* Returns -2 if there is no room for it. */
void swd_delete_progress(kr_ctx *c);
void swd_keep_progress(kr_ctx *c);                  /* saves it once more, and has another unit put in if that one is full */
#define AUTOSAVING 0x8C0DB788u                      /* a text */
void swd_notice(kr_ctx *c, uint32_t text);             /* in a window that asks nothing */
/* A text with the name of a unit's place in it: which controller, and which of its two sockets. */
void swd_print_with_unit(kr_ctx *c, uint32_t to, uint32_t format, int32_t unit);

#endif
