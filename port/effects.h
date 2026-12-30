/* OpenDemolition's port: what lights up, bursts, burns and flies about (effects.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_EFFECTS_H
#define SWD_EFFECTS_H

#include "objects.h"

/* Lights up the whole picture for a moment, if a place can be seen. The lowest three bytes are the colour, red first,
 * and the highest is how fast it goes by. */
void swd_flash(kr_ctx *c, uint32_t place, uint32_t how);
void swd_light_up(kr_ctx *c, uint32_t how);         /* wherever one looks */
void swd_light_up_once(kr_ctx *c, uint32_t vehicle, uint32_t how);              /* the same, for the one who drives this */
void swd_flash_alone(uint32_t player);              /* what of all that a view of one's own has now (own_view.h) */
void swd_no_flashes(void);                          /* before a match */

/* The methods of an object that is there until its movement ends: by itself, or in the list of what is drawn after
 * everything else */
#define A_LIGHT  0x8C08D6C0u
#define A_SPLASH 0x8C08E7E0u

/* One of the arena's pieces that plays its movement once, at a place (an address). Returns the object. */
uint32_t swd_effect(kr_ctx *c, uint32_t place, uint32_t which);
uint32_t swd_effect_of(kr_ctx *c, uint32_t place, uint32_t kit, uint32_t which);                 /* or of another kit */
void swd_light_on(kr_ctx *c, uint32_t parent, const vector *place, uint32_t which);              /* or on something that goes on */
void swd_effect_as_large(kr_ctx *c, uint32_t place, uint32_t which, uint32_t bounds);            /* as a box, if there is one */
/* One that hurts what it touches, the more the stronger it is, and one that shakes whoever is near for so many ticks */
uint32_t swd_burst(kr_ctx *c, uint32_t place, uint32_t which, uint32_t strength);
void swd_shake(kr_ctx *c, uint32_t place, uint32_t ticks);
uint32_t swd_quake(kr_ctx *c, float strength, float less);              /* shakes everybody: how much, and by how much less each time */
uint32_t swd_growing_quake(kr_ctx *c, float strength, float more);      /* or first by how much more */
/* So many of a piece fly off in a direction (vectors, matrices: addresses). `falls`: more of them that way, and down. */
void swd_sparks(kr_ctx *c, uint32_t matrix, uint32_t direction, uint32_t which, int32_t count, uint32_t falls);
void swd_sparks_of(kr_ctx *c, uint32_t matrix, uint32_t direction, uint32_t kit, uint32_t which, int32_t count, uint32_t falls);
/* A piece's own fragments fly off to all sides. */
void swd_fragments(kr_ctx *c, uint32_t matrix, uint32_t which);
/* An object to hang on another that leaves a piece behind every so many ticks */
uint32_t swd_trail(kr_ctx *c, uint32_t kit, uint32_t which, uint32_t ticks);
/* One that smokes, or burns: it throws up a piece again and again. Its place is a vector's address. */
uint32_t swd_smoke(kr_ctx *c, uint32_t kit, uint32_t which, uint32_t place);
struct smoke {
    struct object is;
    int16_t waits, each;                            /* ticks until the next puff, below 0: there are no more; and between them */
    float wide, up;                                 /* how fast a puff goes to a side, and up */
    uint32_t unknown_b4[4];
    uint16_t which, unknown_c6;                     /* piece */
    uint32_t kit;
};
_Static_assert(sizeof(struct smoke) == 204 && offsetof(struct smoke, kit) == 0xC8, "smoke");

/* Puts an object in its place and enters it into the list of what is drawn after everything else. */
void swd_show_second(kr_ctx *c, uint32_t object);

/* ---- what bursts (bursts.c) ------------------------------------------------------------------------------------------------- */

/* Something that has flown off, if it is large: it turns, jumps from the ground and pushes a vehicle that it hits. */
struct part {
    struct object is;
    vector turns;                                   /* in a tick */
    uint8_t unknown_b4, jumps;                      /* how often it still jumps from the ground */
    uint8_t unknown_b6[2];
    vector flies;
};
_Static_assert(sizeof(struct part) == 196 && offsetof(struct part, flies) == 0xB8, "a part");
#define SPINNING 0x8C08D900u                        /* its method */
static inline uint8_t swd_jumps_of(float radius) { return 0.15625f > radius ? 3 : 0.46875f > radius ? 2 : 1; }
void swd_turn_somehow(kr_ctx *c, struct part *p, float each);                   /* so far around each axis, at most 255 times */

/* A kit says what becomes of an object without strength: a piece that is only for that, with what flies off then. */
uint32_t swd_becomes(kr_ctx *c, uint32_t object);                               /* which piece, or 0 */
uint32_t swd_leave_wreck(kr_ctx *c, uint32_t object);                           /* Returns whether there is one. */
void swd_burst_into(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t piece);  /* What flies off is below that piece. */
/* An object is made from another piece now, and has these children. */
void swd_become(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t piece, uint32_t children);
/* Lets go of a piece and those beside it, from where a matrix is (an address). With a number, what does not fly off
 * stays: the first one of it is returned, for that object. */
uint32_t swd_scatter(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t from, int32_t number);
uint32_t swd_fly_off(kr_ctx *c, uint32_t object);                               /* by itself. Returns where it is now. */

#endif
