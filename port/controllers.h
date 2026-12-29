/* OpenDemolition's port: the controllers, and what the players do with them (controllers.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_CONTROLLERS_H
#define SWD_CONTROLLERS_H

#include "kr/kr_port.h"

#include <stddef.h>

struct reading {                                    /* of one controller (console_pads.c) */
    uint32_t kind, can;
    uint32_t held, not_held, pressed, released;     /* The game uses none of the last three. */
    uint16_t right, left;                           /* the triggers, 0 to 255 */
    int16_t x, y;                                   /* the stick, -128 to 127; down is above 0, */
    int16_t other_x, other_y;                       /* and another one, which none of them has */
    uint32_t name, unused, held_before;
    uint32_t about;                                 /* The first bit of what is there says that it is a controller. */
};
_Static_assert(sizeof(struct reading) == 52, "a reading");
/* Six numbers for each of the four sockets: the controller, and what may be plugged into it */
static inline uint32_t swd_reading_of(uint32_t number) { return 0x8C37AC70u + (uint32_t)sizeof(struct reading) * number; }

struct pad {                                        /* what a player does */
    int16_t connected, moves_stay;                  /* and for how many frames `moves` still counts */
    uint32_t moves;                                 /* the last directions that were pressed, four bits for each */
    uint32_t held;                                  /* as the player has set the buttons; the upper half has what was just pressed */
    uint32_t buttons;                               /* and these as they are on the controller */
    int8_t x, y;                                    /* the stick, -128 to 127, up and right are above 0: as set, */
    uint8_t unknown[2];                             /* like the triggers, */
    int8_t stick_x, stick_y;                        /* and as it is */
    uint8_t left, right;
};
_Static_assert(sizeof(struct pad) == 24 && offsetof(struct pad, stick_y) == 0x15, "a pad");
#define PADS 0x8C1E9468u                            /* struct pad[4], one for each player */

/* On a controller. The stick counts as directions where there is no match. */
enum {
    BUTTON_B = 2, BUTTON_A = 4, BUTTON_START = 8, BUTTON_UP = 0x10, BUTTON_DOWN = 0x20, BUTTON_LEFT = 0x40, BUTTON_RIGHT = 0x80,
    BUTTON_Y = 0x200, BUTTON_X = 0x400, TRIGGER_LEFT = 0x4000, TRIGGER_RIGHT = 0x8000,
    ALL_BUTTONS = BUTTON_A | BUTTON_B | BUTTON_X | BUTTON_Y
};
#define PRESSED(button) ((uint32_t)(button) << 16)  /* just now */
#define ANY_PRESSED 0xFFFF0000u
#define PLAYERS_HOLD 0x8C1E8C50u                    /* uint32_t[4]: each player's buttons, with those just pressed in the upper half */
#define ANYONE_HOLDS 0x8C1E9504u                    /* uint32_t: all of them together */
#define FIRST_PORT   0x8C0E5564u                    /* uint32_t: which controller the first player has. The others have their own. */

/* How each player has set the controller (page_options.c): which of a pad's buttons each of the 16 is, and for x, y and the two
 * triggers which of its bytes from `x` on they fill, counted from 1, in four bits each. The start button is always itself, and
 * has the number that says whether the controller shall rumble. */
#define SET_BUTTONS   0x8C0E53ACu                   /* uint8_t[4][16] */
#define SET_AXES      0x8C0E53ECu                   /* uint16_t[4] */
enum { START_BIT = 3 };
#define CAN_DO        0x8C1E87D0u                   /* uint32_t[4]: what each controller has: 14 buttons and then */
enum { HAS_RIGHT_TRIGGER = 0x10000, HAS_LEFT_TRIGGER = 0x20000, HAS_X = 0x40000, HAS_Y = 0x80000 };

void swd_read_controllers(kr_ctx *c);               /* at a vertical blank */
void swd_take_next_reading(kr_ctx *c);              /* the same, by a way of its own */
void swd_take_reading(kr_ctx *c);                   /* the next one that the game has not seen */
uint32_t swd_fill_pads(kr_ctx *c);                  /* from that; returns what ANYONE_HOLDS is */
uint32_t swd_look_at_controllers(kr_ctx *c);        /* both, and goes on with the music in a match */
void swd_run_motors(kr_ctx *c);                     /* at a vertical blank */
void swd_stop_motors(kr_ctx *c);

struct motor {                                      /* of each player's controller */
    uint8_t runs, unknown;                          /* how strongly, 0 to 7 */
    uint8_t unit;                                   /* which of the things plugged into the controllers it is, or 0 */
    uint8_t wanted;                                 /* 0 if the player does not want it */
    uint8_t hit;                                    /* for so many frames as strongly as it can, */
    uint8_t level, stays, falls;                    /* and else like this, which stays for a while and then falls so quickly */
};
_Static_assert(sizeof(struct motor) == 8, "a motor");
enum { A_MOTOR = 2 };                               /* `unit` of the first controller's, which comes after its number; six on for the next */
static inline struct motor *swd_motor_of(uint32_t player) { return EDIT(struct motor, 0x8C1E94D0u + 8u * player); }

/* What a controller shall do with its motor: the first number for a hit, the other three for what goes on longer */
void swd_rumble(kr_ctx *c, int32_t player, uint32_t hit, uint32_t a, uint32_t b, uint32_t d);
void swd_rumble_once(kr_ctx *c, int32_t player, uint32_t hit);
void swd_rumble_softly(kr_ctx *c, int32_t player, uint32_t a, uint32_t b, uint32_t d);

#endif
