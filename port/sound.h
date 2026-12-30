/* OpenDemolition's port: sounds (sound.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SOUND_H
#define SWD_SOUND_H

#include "kr/kr_port.h"

#define VIEW_MATRICES 0x8C20BE74u                   /* matrix[4]: from the world to what each player sees, and hears */
#define FOR_MUSIC 0x8C0E562Eu                       /* int16_t: how loud the music is, up to 16,384 */
#define SOUNDS 0x8C1E880Cu                          /* uint32_t: a kit's, those that all vehicles share */

/* What the library knows of a sound (console_sound.c) */
struct port {
    uint32_t rate;                                  /* samples a second */
    uint32_t format;                                /* as Katana's mixer has them */
    uint32_t volume, side;                          /* 0 to 127, both */
    uint32_t unused[4];
    uint32_t loops;                                 /* LOOPS, or 0 */
    uint32_t unused_too;
    uint32_t bytes;
    uint32_t voice;                                 /* of the chip, or NO_VOICE */
    uint32_t never_used;
    uint32_t at;                                    /* in the chip's memory */
    uint32_t is_open;
    uint32_t when_over;                             /* routine, or 0 */
};
_Static_assert(sizeof(struct port) == 64, "what the library knows of a sound");
enum { NO_VOICE = 1638, LOOPS = 255 };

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
void swd_only_for(uint32_t number, uint32_t player);                            /* One without a place is only for this player, 0 to 3. */
void swd_go_on_with_sounds(kr_ctx *c, uint32_t time);                           /* once a frame: so many ticks since the last one */
void swd_silence(kr_ctx *c);                        /* ends all of them */
void swd_jump(kr_ctx *c);                           /* The next frame leaves pitches as they are, since the camera jumps. */
void swd_start_sound(kr_ctx *c);                    /* the chip's driver, once */
/* What the options say: volumes are up to 16,384. */
void swd_set_sound(kr_ctx *c, int stereo, int32_t music, int32_t effects);
void swd_get_sound(kr_ctx *c, uint32_t *stereo, int32_t *music, int32_t *effects);      /* any of them can be NULL */

/* Sounds in the chip's own memory: from a file on the disc, or from main memory. Both return where they are, or 0. */
uint32_t swd_load_sounds(kr_ctx *c, uint32_t path);
uint32_t swd_copy_sounds(kr_ctx *c, uint32_t from, uint32_t bytes);
void swd_free_sounds(kr_ctx *c, uint32_t sounds);
int swd_find_sound_memory(kr_ctx *c, uint32_t where, uint32_t bytes);

/* A voice, or something else that is too long for that memory and is read from the disc while it plays (streams.c). There is
 * no music meanwhile. */
void swd_speak(kr_ctx *c, uint32_t path);
void swd_go_on_speaking(kr_ctx *c);                 /* once a frame */
int swd_has_spoken(kr_ctx *c);                      /* there is nothing left to say */
void swd_stop_speaking(kr_ctx *c);

#endif
