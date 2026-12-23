/* OpenDemolition's port: files on the disc (disc.c), and the music on it (music.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_DISC_H
#define SWD_DISC_H

#include "swd_port.h"

/* The game waits for the disc all the time, and calls a routine over and over while it does: one that draws a picture of the
 * loading, say. Without one it waits for the next frame. */
#define MEANWHILE 0x8C0EB2D8u                       /* uint32_t: that routine, or 0 */
void swd_set_meanwhile(kr_ctx *c, uint32_t routine);                            /* if there is none yet, or 0 */
void swd_meanwhile(kr_ctx *c);
void swd_next_frame(kr_ctx *c);                     /* frame.c: until the next vertical blank */

/* What the disc library says of something that it does by itself. The library has one for the drive as well. */
enum { NOT_BUSY = 0, IS_DONE = 1, IS_READING = 2, IS_BUSY = 4 };
int32_t swd_disc_state(kr_ctx *c, uint32_t file);
uint32_t swd_find_file(kr_ctx *c, uint32_t name, uint32_t folder);              /* 0 for the one that one has gone to */
void swd_file_bytes(kr_ctx *c, uint32_t file, uint32_t to);
int32_t swd_begin_to_read(kr_ctx *c, uint32_t file, uint32_t sectors, uint32_t to);     /* below 0 if it cannot */
void swd_close_file(kr_ctx *c, uint32_t file);
uint32_t swd_drive(kr_ctx *c);                      /* the one for the drive itself */

/* A path as a folder and a name in it, both in capitals, and what the library knows of that folder, or 0 */
void swd_take_apart(kr_ctx *c, uint32_t path, uint32_t folder, uint32_t name);
uint32_t swd_folder_of(kr_ctx *c, uint32_t folder);
void swd_go_to_folder(kr_ctx *c, uint32_t folder);  /* where the library looks for names from then on; the name of it, or "" */

uint32_t swd_load(kr_ctx *c, uint32_t path);        /* a whole file, into memory of its own; 0 if there is none */
uint32_t swd_load_sized(kr_ctx *c, uint32_t path, uint32_t size);               /* and its size, where `size` points */
void swd_open(kr_ctx *c, uint32_t path);            /* one file at a time, to be read piece by piece */
void swd_read(kr_ctx *c, uint32_t to, uint32_t bytes);
void swd_close(kr_ctx *c);

void swd_play_song(kr_ctx *c, uint32_t song, int32_t what_next);
void swd_repeat_song(kr_ctx *c, uint32_t song);     /* over and over */
void swd_stop_music(kr_ctx *c);                     /* The drive can only do one or the other. */
void swd_begin_to_stop_music(kr_ctx *c);            /* The same without waiting for the end of it, */
int swd_has_music_stopped(kr_ctx *c);               /* and whether it has come */
void swd_go_on_with_music(kr_ctx *c);               /* once a frame: another song, when one is over */

#endif
