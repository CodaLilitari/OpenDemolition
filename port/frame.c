/* OpenDemolition's port: from one frame to the next, and what the console does by itself meanwhile.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "frame.h"
#include "saves.h"

/* ---- the vertical blank ------------------------------------------------------------------------------------------------- */

#define FRAME_ENDED 0x8C0E4B04u                     /* uint32_t */
#define BLANKS_TOO  0x8C1B6460u                     /* uint32_t: all of them */
#define BLANK_AT    0x8C1B8768u                     /* uint32_t: when the last one was, */
#define BLANK_WAS   0x8C1B6AE8u                     /* and the one before */
#define SINCE       0x8C1B6238u                     /* int32_t: microseconds between them */

/* 0x8C04DA00: the library calls it at each. */
PORT(8c04da00) {
    ENTER(0x8c04da00u);
    FRAME(24);
    *EDIT(uint32_t, FRAME_ENDED) = 1;
    ++*EDIT(uint32_t, BLANKS);
    ++*EDIT(uint32_t, BLANKS_TOO);
    uint32_t *at = EDIT(uint32_t, BLANK_AT), *was = EDIT(uint32_t, BLANK_WAS);
    *was = *at;
    *at = swd_timer(c);
    *at = swd_timer(c);
    int32_t since = (int32_t)swd_timer_between(c, *was, *at);
    *EDIT(int32_t, SINCE) = since;
    if (since < 10000) --*EDIT(uint32_t, BLANKS);   /* That was none. */
    swd_read_controllers(c);
    swd_run_motors(c);
    swd_look_for_saves(c);
}

/* 0x8C04DC00: waits for the next one, and has the library ask the controllers for their next reading */
void swd_next_frame(kr_ctx *c) {
    ENTER(0x8c04dc00u);
    FRAME(4);
    *EDIT(uint32_t, FRAME_ENDED) = 0;
    while (!*VIEW(uint32_t, FRAME_ENDED)) IDLE(3);
    CALL(0x8C02B746u);
}
PORT(8c04dc00) { swd_next_frame(c); }

/* 0x8C04DCA0: has the library call a routine at each */
#define BLANK_HOOK 0x8C0E4CACu                      /* uint32_t: what the library gives for that */
void swd_call_at_blanks(kr_ctx *c, uint32_t routine) {
    ENTER(0x8c04dca0u);
    FRAME(12);
    uint32_t before = swd_block(c);
    c->r[4] = 0x900u;                               /* which interrupt */
    c->r[5] = routine;
    c->r[6] = 0x58u;                                /* how soon among others */
    c->r[7] = 0;
    CALL(0x8C02DEF8u);
    *EDIT(uint32_t, BLANK_HOOK) = c->r[0];
    swd_unblock(c, before);
}
PORT(8c04dca0) { swd_call_at_blanks(c, c->r[4]); }

/* ---- once a second -------------------------------------------------------------------------------------------------------- */

#define SECONDS       0x8C0E4B0Cu                   /* uint32_t */
#define FRAMES_NOW    0x8C0E4B14u                   /* uint32_t: since this second began, */
#define FRAMES_BEFORE 0x8C0E4B18u                   /* and in the one before */
#define TIMER_COUNTS  0xFF4143E0u                   /* 12,500,000 before zero */

/* 0x8C04DBA0: the timer calls it, and it sets the timer again. Nobody looks at what it counts. */
void swd_count_seconds(kr_ctx *c) {
    ENTER(0x8c04dba0u);
    FRAME(4);
    ++*EDIT(uint32_t, SECONDS);
    *EDIT(uint32_t, FRAMES_BEFORE) = *VIEW(uint32_t, FRAMES_NOW);
    *EDIT(uint32_t, FRAMES_NOW) = 0;
    c->r[4] = TIMER_COUNTS;
    CALL(0x8C02D326u);
    c->r[4] = 0x8C04DBA0u;
    c->r[5] = 0;
    CALL(0x8C02D236u);
    CALL(0x8C02D21Cu);
}
PORT(8c04dba0) { swd_count_seconds(c); }

/* ---- palettes ---------------------------------------------------------------------------------------------------------------- */

/* The graphics chip has 1,024 colours for all textures. They must not change while it draws. So the game puts off what it
 * wants to change, two such orders at most, until the chip says that the picture is done. */
#define ORDER_NOW    0x8C0E4C94u                    /* uint32_t: which of the two comes next */
#define ORDER_FIRST  0x8C0E4C98u                    /* int32_t[2]: from which colour on, or -1: there is none, */
#define ORDER_COUNT  0x8C0E4CA0u                    /* uint32_t[2]: how many, */
#define ORDER_FROM   0x8C0EC960u                    /* uint32_t[2]: and where they are */

static void load_colours(kr_ctx *c, uint32_t from, uint32_t first, uint32_t count) {
    c->r[4] = first;
    c->r[5] = count;
    c->r[6] = from - 4u * first;
    CALL(0x8C0C3A7Eu);
}

/* 0x8C04DAA0: Kamui calls it when a picture is done. */
PORT(8c04daa0) {
    ENTER(0x8c04daa0u);
    FRAME(12);
    uint32_t *now = EDIT(uint32_t, ORDER_NOW), offset = 4u * *now;
    int32_t *first = EDIT(int32_t, ORDER_FIRST + offset);
    c->r[0] = offset;                               /* It looks at this. */
    if (*first < 0) return;
    load_colours(c, *VIEW(uint32_t, ORDER_FROM + offset), (uint32_t)*first, *VIEW(uint32_t, ORDER_COUNT + offset));
    *EDIT(int32_t, ORDER_FIRST + 4u * *now) = -1;
    c->r[0] = *now ^= 1u;
}

uint32_t swd_picture_state(kr_ctx *c) {
    c->r[4] = *VIEW(uint32_t, PICTURE);
    CALL(0x8C0C3C4Cu);
    return c->r[0];
}

/* 0x8C04DB00 */
void swd_change_colours(kr_ctx *c, uint32_t from, uint32_t first, uint32_t count) {
    ENTER(0x8c04db00u);
    FRAME(16);
    uint32_t state = *VIEW(int32_t, PICTURE) < 0 ? IS_DRAWN_ALREADY : swd_picture_state(c);
    if (state == IS_DRAWN_ALREADY || state == IS_ON_SCREEN) {
        load_colours(c, from, first, count);
        return;
    }
    uint32_t which = *VIEW(uint32_t, ORDER_NOW);
    if (*VIEW(int32_t, ORDER_FIRST + 4u * which) >= 0) which ^= 1u;
    *EDIT(uint32_t, ORDER_FROM + 4u * which) = from;
    *EDIT(uint32_t, ORDER_FIRST + 4u * which) = first;
    *EDIT(uint32_t, ORDER_COUNT + 4u * which) = count;
}
PORT(8c04db00) { swd_change_colours(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BE2A0: waits for the picture, but no longer than three vertical blanks */
void swd_wait_for_picture(kr_ctx *c) {
    ENTER(0x8c0be2a0u);
    FRAME(24);
    uint32_t begun = *VIEW(uint32_t, BLANKS);
    if (*VIEW(int32_t, PICTURE) >= 0) {
        for (;;) {
            uint32_t state = swd_picture_state(c);
            if (state == IS_DRAWN_ALREADY || state == IS_ON_SCREEN) break;
            if (*VIEW(uint32_t, BLANKS) - begun > 2u) break;
            SPEND(10);
        }
    }
    *EDIT(int32_t, PICTURE) = -1;
}
PORT(8c0be2a0) { swd_wait_for_picture(c); }

/* 0x8C04DD00: sixteen greys from black to white, which most text is drawn with */
void swd_make_greys(kr_ctx *c) {
    ENTER(0x8c04dd00u);
    FRAME(8);
    uint32_t first, colours = swd_next_palette(c, 16, &first);
    for (uint32_t i = 0; i < 16; i++) {
        if (i) SPEND(12);
        *EDIT(uint32_t, colours + 4u * i) = 0x11111111u * i;
    }
    *EDIT(uint32_t, GREYS) = first;
}
PORT(8c04dd00) { swd_make_greys(c); }
