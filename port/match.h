/* OpenDemolition's port: a match, as far as more than one file needs to know about it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MATCH_H
#define SWD_MATCH_H

#include "controllers.h"

#include <stddef.h>

#define ITS_MODE 0x8C0E5407u
#define MODE (*VIEW(int8_t, ITS_MODE))              /* which kind of match it is, below 0 before one is chosen: */
enum {
    TOURNAMENT = 0, BATTLE = 1, BATTLE_TOO = 2, HIGH_STAKES = 3, HUNT = 4,
    A_DEMO = 5,                                     /* one that the computer plays while nobody presses anything */
    DUEL = 6, TOGETHER = 7, TOURNAMENT_TOGETHER = 8, HIGH_STAKES_OF_TWO = 9, HUNT_OF_TWO = 10,      /* with two players, */
    EACH_FOR_HIMSELF = 11, TEAMS_OF_TWO = 12, ALL_AGAINST_ONE = 13                                 /* and with up to four */
};
#define MONEY_COUNTS 0x8C0E540Du                    /* uint8_t */
#define FOR_MONEY (*VIEW(uint8_t, MONEY_COUNTS) != 0)
#define IN_MENUS  (*VIEW(uint8_t, 0x8C0E540Au) != 0)
#define RECORDED  0x8C1E94F0u                       /* uint32_t: the players' presses are, so everything has to go as it did then */
#define FRAMES     0x8C0E53FCu                      /* uint32_t: since it began */
#define OPTIONS    0x8C0E5414u                      /* uint32_t: a bit for each */
enum {
    OPTION_AIMS = 1, OPTION_NOTES = 2, OPTION_STATIONS = 4, OPTION_DROIDS = 8, OPTION_THINGS = 0x10, OPTION_HOLDS = 0x20,
    /* The menus only have those. A secret name can do more (page_options.c): */
    OPTION_SLOW = 0x100,                            /* a tick each frame, however long it took */
    OPTION_LIGHT = 0x200,                           /* half the gravity */
    OPTION_ALONE = 0x400,                           /* no opponents */
    OPTION_NEVER_HURT = 0x800, OPTION_VICTORIES = 0x1000,                       /* The second one shows films. */
    OPTION_SAME = 0x2000,                           /* vehicles can be chosen twice, */
    OPTION_EVERYBODY = 0x4000,                      /* and all of them */
    OPTION_VIEWS = 0x8000,                          /* a button can be set to change the view */
    OPTION_NO_REST = 0x10000,                       /* weapons are ready at once */
    OPTION_TRAP = 0x20000,                          /* three can hunt the same one */
    OPTION_DEFEATS = 0x40000,                       /* more films */
    OPTION_HEAVY = 0x80000, OPTION_NO_DRAG = 0x100000,
    OPTION_GUNGANS = 0xC00000, OPTION_GUNGANS_BURST = 0x800000                  /* instead of droids, and what they do when caught */
};
#define SCREEN_SPLIT 0x8C0E4B34u                    /* int32_t: for two players, 0: one above the other, 1: side by side */
#define DIFFICULTY 0x8C214398u                      /* uint8_t */

/* Players have the numbers -1 to -4 as objects, and 0 to 3 in tables. */
#define TEAMS      0x8C20C1CCu                      /* int8_t[4] */
#define VIEWS      0x8C20C1E0u                      /* uint32_t[4]: struct view */
#define PROFILES   0x8C214248u                      /* struct profile[8], of which each player has one */
#define VEHICLE_OF 0x8C20C200u                      /* int8_t[]: which a player has, and from [2] on the others; below 0: none */
#define PROFILE_OF 0x8C20C138u                      /* uint8_t[4]: which one a player has */
struct profile {
    char name[9];                                   /* empty if it has none */
    uint8_t known[13];                              /* for each vehicle: 0 while it cannot be chosen, then 1, and more for each */
                                                    /* tournament that was won with it, from 3 on */
    uint8_t difficulty;                             /* 0 easy, 1 medium, 2 hard: less strength, and hits in a row are worth more */
    uint8_t damage;                                 /* 0 low, 1 medium, 2 high: all it hits with counts so many times more */
    uint16_t won, lost;
    uint16_t droids, hunts;                         /* how many it has caught in how many hunts */
    int32_t money;                                  /* that it has won in High Stakes */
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
#define MONEY_BEFORE 0x8C20C1C0u                    /* int32_t: what the first one had when it began */
#define LEFT_TO_COME 0x8C20C130u                    /* int8_t[]: how often one of the computer's vehicles comes back, from number 1 on */
#define DESTROYED_COUNT 0x8C1E8C44u                 /* int32_t: how many vehicles there were to destroy */
#define WINS       0x8C214378u                      /* int32_t[4]: how many matches each of them, or of the sides, has won so far. */
/* In High Stakes these are all that the two have ever won, or their vehicles, and these the others: */
#define LOSSES     0x8C20C1ACu
#define ODDS       0x8C20C1C4u                      /* int32_t[2]: what one gets for how much */
#define BETS       0x8C20C17Cu                      /* int32_t[2] */
void swd_set_odds(kr_ctx *c, uint32_t vehicle, uint32_t other, int other_is_person);            /* and how much each may bet */
/* Who has won: 1 if the first player has. Once the results have been written it is which one, or 0 for the first, and 128 if
 * anyone has. */
#define HAS_WON    0x8C0E5409u                      /* uint8_t */

#define ARENA_NUMBER 0x8C1E87F0u                    /* int8_t: 0 the desert, 1 Hoth, 2 Naboo, 3 the Death Star, 4 Dagobah, 5 Mos Eisley, 6 Yavin, 7 Cloud City */
#define ROUND        0x8C0E5406u                    /* int8_t: of a tournament */
#define SONG_AFTER   0x8C0E5408u                    /* int8_t: which song follows the arena's own */
#define COMES_NEXT   0x8C0E5404u                    /* int8_t: when the match is over: */
enum {
    THE_FILMS = 0,                                  /* only when the game was just started */
    THE_TITLE = 1, THE_TITLE_TOO = 4,
    THE_MENUS = 5,                                  /* as after a match */
    SAME_MATCH_AGAIN = 6
};
#define MATCH_OVER   0x8C0E4B08u                    /* uint32_t: 1 has the match end after this frame */
#define NEARLY_OVER 0x8C1E87F8u                     /* uint32_t: 1 */

#define PAUSED     0x8C0E4CA8u                      /* uint32_t: 0 while it goes on. Otherwise what stands on the screen instead: */
enum {
    PAUSED_BY = 7,                                  /* the player who may choose, from 1 on, or 0 for any */
    HAS_PAUSED = 8, IS_SHOWN = 0x20, ONLY_SHOW = 0x80,
    PAGE = 0xFFFFFF00u,                             /* and which page: 0 for the pause itself, how the match ended, */
    PAGE_RESULTS = 0x200, PAGE_LEAVES = 0x400       /* or none, since the match is left */
};
/* Shows the page (pause.c). Returns what PAUSED is to be: 0 if the match goes on, below 0 if it is left. */
uint32_t swd_show_pause(kr_ctx *c, uint32_t font, uint32_t state);

/* What a thing that can be picked up, or a place where things are to be found, is good for: flags of it */
enum {
    GIVES_STRENGTH = 0x2000000, GIVES_POWER = 0x7000000, GIVES_HELP = 0x8000000, GIVES_WEAPON = 0x40000000,
    FILLS_SHIELD = 0x8000000, FILLS_ENERGY = 0x10000000, /* these two are places */
    GOOD_FOR_ANYTHING = 0x78000000
};
#define A_TARGET 0x80000000u                        /* one can fire at it */

/* Who can be chosen: four texts for each vehicle. The first two are names of files. */
struct contestant { uint32_t film, module, driver, vehicle; };
static inline const struct contestant *swd_contestant(uint32_t vehicle) { return VIEW(struct contestant, 0x8C0E5418u + 16u * vehicle); }

/* What is written on the screen (display.c): notes in the middle, lines at the top, numbers that fly off */
enum {
    NOTE_SHIELD, NOTE_ENERGY, NOTE_SHIELD_LOW, NOTE_ENERGY_LOW, NOTE_WEAK, NOTE_SHIELD_GONE, NOTE_ENERGY_FULL = 7,
    NOTE_SHIELD_FULL, NOTE_NO_MONEY = 10, NOTE_NO_TARGET, NOTE_TARGET
};
void swd_note(kr_ctx *c, uint32_t vehicle, uint32_t which, uint32_t argument);          /* only for a player's */
void swd_float_number(kr_ctx *c, int32_t number, uint32_t place, uint32_t flies);        /* vectors */
void swd_say(kr_ctx *c, uint32_t text);             /* to all, in the middle of the screen, letter by letter */

/* What is written on the whole screen after a match, and before one of High Stakes (results.c) */
#define PAGE_TEXT  0x8C1E8810u                      /* text */
void swd_write_results(kr_ctx *c, uint32_t text);
void swd_write_bets(kr_ctx *c, uint32_t text, uint32_t done);                   /* done: a bit for each who does not bet any more */
void swd_load_display(kr_ctx *c);                   /* before a match */
void swd_show_display(kr_ctx *c, uint32_t vehicle, uint32_t place);             /* its bars and all that; one of several places */
void swd_mark_target(kr_ctx *c, uint32_t vehicle, uint32_t view);               /* what it aims at. The view is a matrix. */
void swd_show_note(kr_ctx *c, uint32_t player, int32_t time);                   /* swd_note's, so many ticks later */
void swd_end_display(kr_ctx *c);
void swd_nothing(kr_ctx *c);                        /* what arenas call when they end */
void swd_end_note(kr_ctx *c, int32_t player);

#endif
