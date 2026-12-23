/* OpenDemolition's port: an arena, as it comes from its file (loading.c, crossings.c, surface.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_LOADING_H
#define SWD_LOADING_H

#include "maths.h"

/* Loads it, puts everything in its place and begins the match. `tip` is what one can read in the meantime, or 0: the game
 * has something to say then. `picture`: which of the file's pictures is shown, 0 for one player. */
void swd_load_arena(kr_ctx *c, uint32_t path, uint32_t tip, uint32_t picture);

/* Its colours: red, green and blue, a byte each */
#define COLOUR_BEHIND  0x8C1F1A64u                  /* where nothing else is */
#define FOG_COLOUR     0x8C1F1A44u
#define FAR_COLOUR     0x8C1F7F90u                  /* of water */
#define SUNS_COLOUR    0x8C1F8EA0u                  /* Things are lit by the sun, */
#define ABOVES_COLOUR  0x8C1F8044u                  /* from above */
#define BEHINDS_COLOUR 0x8C1F9AB8u                  /* and from where the sun is not. */
#define TOP_OF_SKY     0x8C1F8654u                  /* uint32_t: what is behind the arena goes from this colour */
#define FOOT_OF_SKY    0x8C1F7F94u                  /* to this one. */

/* The game was once put together from modules, files of their own with one routine each: the method of something. They are all
 * part of it now, and are still found by the name of the file. Returns 0 if there is none. */
enum { OF_ARENAS = 0, OF_VEHICLES = 2 };
uint32_t swd_method_named(kr_ctx *c, uint32_t kind, uint32_t name);

/* ---- parts of the file ---------------------------------------------------------------------------------------------------------- */

/* Each takes the content of a chunk, and some how many bytes that has. The net of roads (crossings.c): */
void swd_read_road(kr_ctx *c, uint32_t data, int32_t bytes);        /* XRTP: what a kind of road looks like */
void swd_read_crossing(kr_ctx *c, uint32_t data, int32_t bytes);    /* JUNC: a place where curves end, */
void swd_read_curve(kr_ctx *c, uint32_t data, int32_t bytes);       /* RSEG: and one between two of those */
void swd_make_roads(kr_ctx *c);                                     /* once all is there */
/* What the ground is like, and the colours of the arena (surface.c): */
void swd_read_colours(kr_ctx *c, uint32_t data);                    /* COLS */
void swd_read_ground(kr_ctx *c, uint32_t data, int32_t bytes);      /* XBMP: one texture with all kinds of ground in it, */
void swd_read_kinds(kr_ctx *c, uint32_t data);                      /* TINF or XTIN: and what each of these is */
void swd_read_kinds_too(kr_ctx *c, uint32_t data);
/* The map itself (terrain.c), what is behind it (sky.c), and the water's texture (textures.c) */
void swd_read_block(kr_ctx *c, uint32_t data);                      /* ZONE */
void swd_lay_out_blocks(kr_ctx *c, uint32_t data);                  /* ZMAP */
void swd_read_sky(kr_ctx *c, uint32_t data, int32_t bytes);         /* XBGM */
void swd_read_water(kr_ctx *c, uint32_t data, int32_t bytes);       /* XWAT */

#endif
