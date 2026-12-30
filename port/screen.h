/* OpenDemolition's port: a picture from its beginning to its end (screen.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SCREEN_H
#define SWD_SCREEN_H

#include "graphics.h"

#define SETTINGS 0x8C1B6268u                        /* struct picture_settings (start.c) */
struct picture_settings {                           /* for all pictures, from the start on */
    uint32_t bytes, flags;
    uint32_t pictures, picture_count;               /* where: two pointers, to what it notes about each of two pictures */
    uint32_t unknown_10, texture_memory, texture_count, unknown_1c;
    uint32_t textures;                              /* memory in which it keeps the list of them */
    uint32_t strips, buffer_count;                  /* struct strips, and memory for the four lists that are not sent at once, which is */
    uint32_t buffer, buffer_bytes;                  /* not looked at through the cache, as the chip read it itself */
    uint32_t pass_count;
    struct pass {                                   /* A picture is drawn in two passes, the second over the first. */
        uint32_t as_sent, unknown_04[2], unknown_0c;            /* 1 if what is seen through is not sorted */
        float share[5];                             /* of the buffer for each of its five lists, in percent */
        uint32_t unknown_24[5];
    } pass[8];
};
_Static_assert(sizeof(struct picture_settings) == 504 && offsetof(struct picture_settings, pass) == 0x38, "a picture's settings");
void swd_set_border(kr_ctx *c, uint32_t colour);    /* around the picture on a television */
void swd_let_stay(kr_ctx *c, uint32_t blanks);       /* each picture for so many vertical blanks at least */
uint32_t swd_blanks_in_match(int has_halves);       /* and that is how many in a match; `has_halves`: it is drawn as two pictures */
#define DRAWN_PART 0x8C1B8774u                      /* int16_t[4]: x, y, width and height of what a picture changes */
void swd_open_picture(kr_ctx *c);                   /* of the whole screen */
void swd_close_picture(kr_ctx *c);                  /* and has it drawn */
#define BEFORE_NEXT 0x8C0E7BB0u                     /* uint32_t: a routine that is called when the one before is done, or 0 */
#define WIPE        0x8C0E7BBCu                     /* uint32_t: 1 has some memory cleared once, before the next one is drawn */

/* Its parts, for one that is made of more than one view. The three lists that the game fills only show in some of the
 * picture's 20 by 15 tiles, 32 pixels each. */
struct tiles { int32_t left, top, right, bottom; };
void swd_begin_scene(kr_ctx *c);
void swd_begin_pass(kr_ctx *c);
void swd_end_pass(kr_ctx *c);
enum { NOT_CUT = 0, CUT = 2 };                      /* what follows shows everywhere after all, or only in these tiles */
void swd_cut_lists(kr_ctx *c, const struct tiles *t, uint32_t how, unsigned cycles);          /* needs 16 bytes of FRAME */
void swd_cut_to_window(kr_ctx *c, unsigned cycles); /* NOT_CUT */
void swd_draw_picture(kr_ctx *c, int32_t half);     /* 1 for the upper one of two that are drawn one after the other */
void swd_draw_only(kr_ctx *c, int32_t left, int32_t top, int32_t right, int32_t bottom);         /* these pixels of it */

/* While the game loads, the last picture leaves. It goes on by itself whenever the game waits for the disc. */
void swd_keep_picture(kr_ctx *c);                   /* as a texture */
void swd_begin_to_load(kr_ctx *c);
void swd_end_to_load(kr_ctx *c, int at_once);       /* The other way it goes on until it has left. */

#endif
