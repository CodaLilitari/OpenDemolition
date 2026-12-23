/* OpenDemolition's port: the music on the disc, which the drive plays like an audio CD.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "disc.h"

#define MUSIC      0x8C0EBBDCu                      /* uint32_t: */
enum { SILENT, PLAYING, HELD };
#define TRACK      0x8C0EBBE0u                      /* int32_t: which one of the disc. The first with music is the fourth. */
#define FIRST      4
#define WHAT_NEXT  0x8C0EBBE4u                      /* int32_t: when it is over: */
enum { THE_SAME, THE_NEXT, ANY };
#define HOW_MANY   0x8C0EBBE8u                      /* uint8_t */
#define SONG       0x8C0EBBE9u                      /* uint8_t: which one of these */
#define LEAVE_IT   0x8C0EBBF4u                      /* int32_t: so many ticks until the drive is asked again */

static uint32_t what_drive_does(kr_ctx *c) {
    CALL(0x8C0299BCu);
    return c->r[0];
}
enum { STANDS_STILL = 1, IS_PAUSED = 2 };

/* Has the drive stop, and waits until it has */
static void stop(kr_ctx *c) { CALL(0x8C0299D4u); }
static void wait_for_it(kr_ctx *c, uint32_t drive, unsigned cycles) {
    while (swd_disc_state(c, drive) == IS_BUSY) SPEND(cycles);
}
static void reset(kr_ctx *c) { CALL(0x8C029A1Cu); }

static void play(kr_ctx *c, int32_t track) {
    c->r[4] = (uint32_t)track;                      /* from here */
    c->r[5] = (uint32_t)track;                      /* to there, */
    c->r[6] = 0;                                    /* once */
    CALL(0x8C0299ECu);
}

/* 0x8C0C0FE0 */
void swd_play_song(kr_ctx *c, uint32_t song, int32_t what_next) {
    ENTER(0x8c0c0fe0u);
    FRAME(24);
    uint32_t drive = swd_drive(c);
    swd_stop_music(c);
    swd_next_frame(c);
    stop(c);
    swd_next_frame(c);
    wait_for_it(c, drive, 5);
    *EDIT(uint8_t, SONG) = (uint8_t)song;
    *EDIT(int32_t, TRACK) = (int32_t)song + FIRST;
    *EDIT(int32_t, WHAT_NEXT) = what_next;
    play(c, (int32_t)song + FIRST);
    *EDIT(uint32_t, MUSIC) = PLAYING;
}
PORT(8c0c0fe0) { swd_play_song(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0C1080 */
void swd_repeat_song(kr_ctx *c, uint32_t song) {
    ENTER(0x8c0c1080u);
    FRAME(4);
    swd_play_song(c, song, THE_SAME);
}
PORT(8c0c1080) { swd_repeat_song(c, c->r[4]); }

/* 0x8C0C0F00 and 0x8C0C0F60 */
PORT(8c0c0f00) {
    ENTER(0x8c0c0f00u);
    FRAME(20);
    uint32_t drive = swd_drive(c);
    swd_next_frame(c);
    stop(c);
    swd_next_frame(c);
    wait_for_it(c, drive, 4);
    CALL(0x8C029A34u);
    swd_next_frame(c);
    *EDIT(uint32_t, MUSIC) = HELD;
}
PORT(8c0c0f60) {
    ENTER(0x8c0c0f60u);
    FRAME(24);
    if (*VIEW(uint32_t, MUSIC) != HELD) return;
    uint32_t drive = swd_drive(c);
    swd_next_frame(c);
    stop(c);
    swd_next_frame(c);
    wait_for_it(c, drive, 4);
    c->r[4] = 0;
    CALL(0x8C029A56u);
    swd_next_frame(c);
    *EDIT(uint32_t, MUSIC) = PLAYING;
}

/* 0x8C0C1120: once a frame. If the song is over, another one begins. */
void swd_go_on_with_music(kr_ctx *c) {
    ENTER(0x8c0c1120u);
    FRAME(28);
    int32_t *leave_it = EDIT(int32_t, LEAVE_IT), *track = EDIT(int32_t, TRACK);
    if (*leave_it) {
        --*leave_it;
        return;
    }
    if (*VIEW(uint32_t, MUSIC) != PLAYING) return;
    uint32_t does = what_drive_does(c);
    if (does != STANDS_STILL && does != IS_PAUSED) return;
    uint32_t drive = swd_drive(c);
    int32_t what_next = *VIEW(int32_t, WHAT_NEXT), songs = *VIEW(uint8_t, HOW_MANY);
    if (what_next == THE_NEXT) ++*track;
    else if (what_next == ANY) *track = swd_random(c) * songs / 32768;
    if (*track >= songs + FIRST) *track -= songs;
    stop(c);
    swd_next_frame(c);
    wait_for_it(c, drive, 4);
    play(c, *track);
    *EDIT(uint8_t, SONG) = (uint8_t)(*track - FIRST);
    *leave_it = 120;
}
PORT(8c0c1120) { swd_go_on_with_music(c); }

/* Something goes on until the drive has done what it was told */
static void meanwhile_until(kr_ctx *c, uint32_t drive, int32_t state, int is_it) {
    while ((swd_disc_state(c, drive) == state) != is_it) {
        uint32_t routine = *VIEW(uint32_t, MEANWHILE);
        if (routine) {
            CALL(routine);
            SPEND(11);
        } else {
            SPEND(7);
        }
    }
}

/* 0x8C0C1240: before a file is read */
void swd_stop_music(kr_ctx *c) {
    ENTER(0x8c0c1240u);
    FRAME(28);
    uint32_t drive = swd_drive(c);
    swd_meanwhile(c);
    stop(c);
    swd_meanwhile(c);
    meanwhile_until(c, drive, IS_BUSY, 0);
    reset(c);
    swd_meanwhile(c);
    stop(c);
    swd_meanwhile(c);
    meanwhile_until(c, drive, IS_DONE, 1);
    *EDIT(uint32_t, MUSIC) = SILENT;
}
PORT(8c0c1240) { swd_stop_music(c); }

/* 0x8C0C1320 and 0x8C0C1380: the same without waiting for the end of it, and whether it has come */
void swd_begin_to_stop_music(kr_ctx *c) {
    ENTER(0x8c0c1320u);
    FRAME(16);
    uint32_t drive = swd_drive(c);
    stop(c);
    wait_for_it(c, drive, 4);
    reset(c);
    *EDIT(uint32_t, MUSIC) = SILENT;
}
PORT(8c0c1320) { swd_begin_to_stop_music(c); }
static int32_t what_it_does(kr_ctx *c) {
    ENTER(0x8c0c1380u);
    FRAME(4);
    return swd_disc_state(c, swd_drive(c));
}
int swd_has_music_stopped(kr_ctx *c) { return what_it_does(c) == IS_DONE; }
PORT(8c0c1380) { c->r[0] = (uint32_t)what_it_does(c); }
