/* OpenDemolition's port: sounds (sound.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SOUND_H
#define SWD_SOUND_H

#include "kr/kr_port.h"

#define SOUNDS 0x8C1E880Cu                          /* uint32_t: a kit's, those that all vehicles share */

/* How a sound is played. A byte in bits 16 to 23 says how long it waits before. */
enum {
    A_LITTLE_OFF = 1,                               /* each time another pitch, an eighth lower to an eighth higher */
    FOLLOWS = 2,                                    /* `place` is where its place is kept. Otherwise it is copied. */
    IS_MOVED = 4,                                   /* with swd_set_sound_place */
    RISES_AND_FALLS = 8,                            /* as it comes and goes: Doppler */
    ENDS_AT_32 = 16,                                /* nothing is heard of it farther away than that */
    KEPT = 32,                                      /* somebody has its number and may still use it */
    ONLY_WHILE_HEARD = 64,                          /* takes none of the driver's voices when it is too quiet */
    GOES_ON = 128                                   /* and begins again when there is one for it */
};

/* Plays number `which` of them, at a place or, if that is 0, everywhere. Returns the sound's number, or 0. */
uint32_t swd_play(kr_ctx *c, uint32_t sounds, uint32_t which, uint32_t how, uint32_t place);
uint32_t swd_keep_sound(kr_ctx *c);                 /* a number for later */
void swd_play_on(kr_ctx *c, uint32_t number, uint32_t sounds, uint32_t which, uint32_t how, uint32_t place);
int swd_plays(kr_ctx *c, uint32_t number);
void swd_stop_sound(kr_ctx *c, uint32_t number);    /* and gives the number back */
void swd_set_pitch(kr_ctx *c, uint32_t number, float pitch);
void swd_set_volume(kr_ctx *c, uint32_t number, float volume);
void swd_set_sound_place(kr_ctx *c, uint32_t number, uint32_t place);

#endif
