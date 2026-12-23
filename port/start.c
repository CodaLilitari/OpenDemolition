/* OpenDemolition's port: how the game starts on the console and how it leaves it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "frame.h"
#include "match.h"
#include "models.h"
#include "saves.h"
#include "screen.h"
#include "sound.h"
#include "start.h"

/* ---- leaving it ---------------------------------------------------------------------------------------------------------------- */

/* 0x8C0C0D60: ends the libraries, in the opposite order. */
static void end_libraries(kr_ctx *c) {
    ENTER(0x8c0c0d60u);
    FRAME(4);
    CALL(0x8C02987Au);                              /* the disc, */
    CALL(0x8C02CAA6u);                              /* the clock, */
    CALL(0x8C02B870u);                              /* the controllers, */
    CALL(0x8C0C142Cu);                              /* memory, */
    CALL(0x8C02E3A6u);                              /* interrupts */
    swd_block(c);
}
PORT(8c0c0d60) { end_libraries(c); }

static void go_to_console(kr_ctx *c) { CALL(0x8C02C268u); }     /* the menu of the console itself. It does not come back. */

/* 0x8C0C0B40 */
#define CANNOT_LEAVE 0x8C0EBBA0u                    /* uint32_t: nobody ever sets it. */
void swd_leave(kr_ctx *c) {
    ENTER(0x8c0c0b40u);
    FRAME(4);
    if (*VIEW(uint32_t, CANNOT_LEAVE)) return;
    swd_stop_motors(c);
    CALL(0x8C01272Au);                              /* movies and music */
    end_libraries(c);
    go_to_console(c);
}
PORT(8c0c0b40) { swd_leave(c); }

/* 0x8C0C0B80: the disc library calls it with every error. If somebody opens the lid, the game has to end. */
#define ON_DISC_ERROR 0x8C0C0B80u
enum { LID_IS_OPEN = -23, OTHER_DISC = -33 };
static int is_gone(int32_t error) { return error == LID_IS_OPEN || error == OTHER_DISC; }
PORT(8c0c0b80) {
    ENTER(0x8c0c0b80u);
    FRAME(4);
    c->r[0] = c->r[5];
    if (is_gone((int32_t)c->r[5])) swd_leave(c);
}

/* 0x8C04DC60 */
void swd_end_libraries(kr_ctx *c) {
    ENTER(0x8c04dc60u);
    FRAME(4);
    swd_end_saves(c);
    end_libraries(c);
}
PORT(8c04dc60) { swd_end_libraries(c); }

/* ---- the libraries ------------------------------------------------------------------------------------------------------------- */

#define PROGRAM_END   0x8C040840u                   /* uint32_t: the first byte that the program does not use */
#define FOR_STACK     0x4000u                       /* bytes at the end of the memory that nobody gets */
#define TELEVISION_KIND 0x8C0EBBA8u                 /* uint32_t: which kind of picture goes to the television */
enum { FOR_MONITOR = 49, FOR_60_HZ = 56, FOR_50_HZ = 58 };

/* 0x8C0C0BC0: the colours are Kamui's number for how many bits they have, and a picture stays for `blanks` at least. */
static void begin_libraries(kr_ctx *c, uint32_t kind, uint32_t colours, uint32_t blanks) {
    ENTER(0x8c0c0bc0u);
    FRAME(32);
    *EDIT(uint32_t, 0x8C02AFA8u) |= 0xA0000000u;    /* The disc library shall look at memory itself, past the cache. */
    *EDIT(uint32_t, TELEVISION_KIND) = kind;
    swd_block(c);
    CALL(0x8C02E36Cu);                              /* interrupts */
    CALL(0x8C02DEA8u);
    CALL(0x8C02DD78u);
    c->r[4] = 0x125;
    CALL(0xAC02D534u);                              /* the cache, called past it, */
    kr_write32(c, 0xFF00001Cu, kr_read32(c, 0xFF00001Cu) | 0x20u);                    /* and half of it is memory from now on */
    uint32_t after = *VIEW(uint32_t, PROGRAM_END), first = (after | 0x80000000u) & ~31u, last = (after & 0xE0000000u) | 0x0D000000u;
    c->r[4] = first + 32u;
    c->r[5] = last - 32u - first - FOR_STACK;
    CALL(0x8C0C13D0u);                              /* memory */
    c->r[4] = 0;
    CALL(0x8C0C3CDEu);                              /* Kamui */
    c->r[4] = kind;
    c->r[5] = colours;
    c->r[6] = 1;
    c->r[7] = 0;
    CALL(0x8C0C623Cu);
    swd_let_stay(c, blanks);
    CALL(0x8C02E396u);
    c->r[4] = 0;
    c->r[5] = 0x8C31B240u;                          /* memory for it */
    c->r[6] = 0x8C30DE80u;
    CALL(0x8C02B350u);                              /* the controllers */
    CALL(0x8C02CA7Cu);                              /* the clock */
    swd_unblock(c, 0);

    int tries = 8;                                  /* the disc: it may take a while until the drive is ready */
    for (;;) {
        c->r[4] = 8;                                /* so many files at a time */
        c->r[5] = (0x8C319EA0u & ~31u) + 32u;
        c->r[6] = 1024;
        c->r[7] = (0x8C327260u & ~31u) + 32u;
        CALL(0x8C02A116u);
        int32_t error = (int32_t)c->r[0];
        if (is_gone(error)) {
            end_libraries(c);
            go_to_console(c);
        } else if (!error) break;
        if (--tries <= 0) break;
        SPEND(23);
    }
    if (!tries) {
        end_libraries(c);
        go_to_console(c);
    }
    c->r[4] = ON_DISC_ERROR;
    c->r[5] = 0;
    CALL(0x8C02998Eu);
}
PORT(8c0c0bc0) { begin_libraries(c, c->r[4], c->r[5], c->r[6]); }

/* ---- and the game ------------------------------------------------------------------------------------------------------------- */

struct settings {                                   /* what Kamui is started with */
    uint32_t bytes, flags;
    uint32_t pictures, picture_count;               /* where: two pointers, to what it notes about each of two pictures */
    uint32_t unknown_10, texture_memory, texture_count, unknown_1c;
    uint32_t textures;                              /* memory in which it keeps the list of them */
    uint32_t strips, buffer_count;                  /* struct strips, and memory for the vertices, which is not looked at through the */
    uint32_t buffer, buffer_bytes;                  /* cache: first they are written here, and the graphics chip gets them from there */
    uint32_t pass_count;
    struct pass {                                   /* A picture is drawn in two passes, the second over the first. */
        uint32_t as_sent, unknown_04[2], unknown_0c;            /* 1 if what is seen through is not sorted */
        float share[5];                             /* of the buffer for each of its five lists, in percent */
        uint32_t unknown_24[5];
    } pass[8];
};
_Static_assert(sizeof(struct settings) == 504 && offsetof(struct settings, pass) == 0x38, "Kamui's settings");

#define FIRST_LIGHTS  0x8C0E4CE0u                   /* what they are to begin with: vector[4], argb[4], and an argb for the one */
#define FIRST_COLOURS 0x8C0E4D10u                   /* that is always there */
#define FIRST_ALWAYS  0x8C0E4D50u
#define LIGHT_FROM    0x8C1B8668u
#define LIGHT_COLOURS 0x8C1B8698u
#define LIGHT_ALWAYS  0x8C1B86D8u
#define LIGHT_TURNED  0x8C1B86E8u                   /* matrix: nobody uses it */
#define SETTINGS_FILE 0x8C0EBBA4u                   /* uint32_t: memory for the console's own settings */
#define DISC_IS       0x8C332310u                   /* uint32_t: what the library says of the disc; nobody looks at it */

static void begin_kamui(kr_ctx *c, uint32_t pointers) {
    struct settings *s = EDIT(struct settings, SETTINGS);
    s->bytes = sizeof *s;
    s->flags = 0x100031;
    uint32_t *picture = kr_port_edit(pointers, 8);
    picture[0] = 0x8C1B700Cu;
    picture[1] = 0x8C1B60F4u;
    s->pictures = pointers;
    s->picture_count = 2;
    s->texture_memory = 4 << 20;
    s->texture_count = 8192;
    s->unknown_1c = 0;
    s->textures = 0x8C1B8780u;
    s->buffer_bytes = 4096000;
    uint32_t buffer = swd_allocate(c, s->buffer_bytes);
    s->buffer = (buffer & 0x3FFFFFE0u) | 0xA0000000u;
    s->strips = STRIPS;
    s->buffer_count = 1;
    s->pass_count = 2;
    static const float shares[2][5] = {{0, 2, 48, 2, 48}, {2, 2, 90, 2, 4}};
    for (uint32_t i = 0; i < 2; i++) {
        s->pass[i].as_sent = i;
        s->pass[i].unknown_0c = 0;
        memcpy(s->pass[i].share, shares[i], sizeof shares[i]);
    }
    c->r[4] = SETTINGS;
    CALL(0x8C0C186Cu);
    kr_setf(c, 4, 0.0001f);
    CALL(0x8C0C61FCu);                              /* what is behind everything is this near */
}

/* 0x8C04E660: all of it, once */
void swd_start(kr_ctx *c) {
    ENTER(0x8c04e660u);
    FRAME(100);
    uint32_t room = IN_FRAME(0);
    CALL(0x8C012874u);                              /* movies and music */
    CALL(0x8C02C2C8u);
    uint32_t cable = c->r[0];                       /* 0: to a monitor, 2 and 3: to a television */
    if (!cable) begin_libraries(c, FOR_MONITOR, 3, 1);
    else if (cable == 2 || cable == 3) {
        CALL(0x8C02C1DCu);
        uint32_t system = c->r[0];                  /* NTSC, PAL, PAL-M, PAL-N */
        if (system <= 3) begin_libraries(c, system & 1u ? FOR_50_HZ : FOR_60_HZ, 3, 1);
    }

    swd_make_store(c);
    CALL(0x8C029962u);
    *EDIT(uint32_t, DISC_IS) = c->r[0];
    EDIT(struct window, WINDOW)->distance = 512.0f;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(39);
        *EDIT(vector, LIGHT_FROM + 12u * i) = *VIEW(vector, FIRST_LIGHTS + 12u * i);
        *EDIT(argb, LIGHT_COLOURS + 16u * i) = *VIEW(argb, FIRST_COLOURS + 16u * i);
    }
    *EDIT(argb, LIGHT_ALWAYS) = *VIEW(argb, FIRST_ALWAYS);
    swd_no_turn(c, EDIT(matrix, LIGHT_TURNED));
    swd_count_seconds(c);
    swd_seed(c, swd_timer(c));

    begin_kamui(c, room + 20u);
    swd_call_at_blanks(c, AT_EACH_BLANK);
    c->r[4] = AT_THE_END_OF_ONE;
    c->r[5] = 0;
    CALL(0x8C0C6358u);
    swd_start_sound(c);
    uint32_t memory = swd_allocate(c, 0x4000u);
    *EDIT(uint32_t, SETTINGS_FILE) = memory;
    c->r[4] = memory;
    CALL(0x8C02C2ECu);
    c->r[4] = room + 28u;
    CALL(0x8C02C33Eu);                              /* if the television has one speaker or two */
    int32_t music, effects;
    swd_get_sound(c, NULL, &music, &effects);
    swd_set_sound(c, !*VIEW(uint32_t, room + 28u), music, effects);
    int32_t split = *VIEW(int32_t, SCREEN_SPLIT);   /* This is worked out again before every match. */
    uint32_t views = MODE > 10 ? 3u : MODE == 6 ? (uint32_t)split + 1u : MODE > 5;
    *EDIT(uint32_t, VIEW_COUNT) = views;
    swd_set_views(c, views);
    swd_set_border(c, 0);
    ON_STACK(4) {
        swd_start_saves(c);
        c->r[4] = 0x8C04EA40u;
        c->r[5] = 0;
        CALL(0x8C0C6370u);                          /* if Kamui itself is wrong about something */
    }
}
PORT(8c04e660) { swd_start(c); }
PORT(8c04ea40) {
    ENTER(0x8c04ea40u);
    kr_trapa(c, 0, 0x8C04EA40u);
}
