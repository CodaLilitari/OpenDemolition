/* OpenDemolition's port: a match, as far as more than one file needs to know about it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MATCH_H
#define SWD_MATCH_H

#include "kr/kr_port.h"

#include <stddef.h>

#define MODE (*VIEW(int8_t, 0x8C0E5407u))           /* which kind of match it is */
#define FOR_MONEY (*VIEW(uint8_t, 0x8C0E540Du) != 0)
#define FRAMES     0x8C0E53FCu                      /* uint32_t: since it began */
#define OPTIONS    0x8C0E5414u                      /* uint32_t, */
enum {                                              /* of which these are known */
    OPTION_AIMS = 1, OPTION_NOTES = 2, OPTION_STATIONS = 4, OPTION_THINGS = 0x10, OPTION_HOLDS = 0x20, OPTION_NEVER_HURT = 0x800,
    OPTION_NO_REST = 0x10000
};
#define DIFFICULTY 0x8C214398u                      /* uint8_t */

/* Players have the numbers -1 to -4 as objects, and 0 to 3 in tables. */
#define TEAMS      0x8C20C1CCu                      /* int8_t[4] */
#define VIEWS      0x8C20C1E0u                      /* uint32_t[4]: struct view */
#define PROFILES   0x8C214248u                      /* struct profile, one for each vehicle and one for each player's own name */
#define VEHICLE_OF 0x8C20C200u                      /* int8_t[]: which a player has, and from [2] on the others; below 0: none */
#define PROFILE_OF 0x8C20C138u                      /* uint8_t[4]: which one a player has */
struct profile {
    char name[22];                                  /* empty if it has none */
    uint8_t rank;                                   /* how well it has done: hits in a row are worth more, */
    uint8_t force;                                  /* and all it hits with counts so many times more */
    uint16_t won, lost;
    uint16_t unknown[4];
};
_Static_assert(sizeof(struct profile) == 36 && offsetof(struct profile, won) == 24, "a profile");
static inline uint32_t swd_profile_of(int32_t player) {
    return PROFILES + 36u * *VIEW(uint8_t, PROFILE_OF + (uint32_t)player);
}
struct view {                                       /* how a player sees the arena */
    uint32_t unknown[47];
    float turned;                                   /* 32,768 while it looks back */
    uint32_t unknown_too[3];
    float behind;                                   /* how far behind the vehicle */
};

#define MONEY      0x8C214368u                      /* int32_t[4]: a multiple of five, */
#define CHANGE     0x8C2143B0u                      /* the rest that has not been taken from it yet, */
#define EARNED     0x8C20C218u                      /* and what a player has earned in this match */

#define NEARLY_OVER 0x8C1E87F8u                     /* uint32_t: 1 */

/* What a thing that can be picked up, or a place where things are to be found, is good for: flags of it */
enum {
    GIVES_STRENGTH = 0x2000000, GIVES_POWER = 0x7000000, GIVES_HELP = 0x8000000, GIVES_WEAPON = 0x40000000,
    FILLS_SHIELD = 0x8000000, FILLS_ENERGY = 0x10000000, /* these two are places */
    GOOD_FOR_ANYTHING = 0x78000000
};
#define A_TARGET 0x80000000u                        /* one can fire at it */

/* Vehicles that can be chosen */
struct version { uint32_t module, other_name, name, unknown; };
#define VERSIONS   0x8C0E541Cu

/* What is written on the screen (display.c): notes in the middle, lines at the top, numbers that fly off */
enum {
    NOTE_SHIELD, NOTE_ENERGY, NOTE_SHIELD_LOW, NOTE_ENERGY_LOW, NOTE_WEAK, NOTE_SHIELD_GONE, NOTE_ENERGY_FULL = 7,
    NOTE_SHIELD_FULL, NOTE_NO_MONEY = 10, NOTE_NO_TARGET, NOTE_TARGET
};
void swd_note(kr_ctx *c, uint32_t vehicle, uint32_t which, uint32_t argument);          /* only for a player's */
void swd_float_number(kr_ctx *c, int32_t number, uint32_t place, uint32_t flies);        /* vectors */
static inline void swd_say(kr_ctx *c, uint32_t text) {                                  /* not in C yet */
    c->r[4] = text;
    CALL(0x8C0514E0u);
}

void swd_nothing(kr_ctx *c);                        /* what arenas call when they end */

/* What a controller shall do with its motor: the first number for a hit, the other three for what goes on longer */
void swd_rumble(kr_ctx *c, int32_t player, uint32_t hit, uint32_t a, uint32_t b, uint32_t d);
void swd_rumble_once(kr_ctx *c, int32_t player, uint32_t hit);
void swd_rumble_softly(kr_ctx *c, int32_t player, uint32_t a, uint32_t b, uint32_t d);

#endif
