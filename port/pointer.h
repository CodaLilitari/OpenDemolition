/* OpenDemolition's port: the mouse in the menus, Esc, and names written with the keyboard (pointer.c).
 *
 * In a match the window holds the mouse, which steers and fires. Everywhere else there is an arrow that points at things. The game was
 * made for a pad and knows nothing of that. So whatever draws something that can be chosen says here where it is, and how the player
 * would come to it with a pad: so many presses down or to the right, and then a button. The arrow has these buttons pressed
 * (kr_overlay_register_pointer), and for the game it is as if the player had done so. That is why it works online too.
 *
 * All of this is about what a window shows, and nothing of it is in the game's memory.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_POINTER_H
#define SWD_POINTER_H

#include <stdint.h>

struct spot {
    int32_t x, y, width, height;                    /* in pixels, 640 by 480; a wide window has more at both sides */
    int32_t right, down;                            /* how many presses away it is now: below 0 to the left, or up */
    uint32_t button;                                /* what a click on it does then (controllers.h), or 0 */
    uint32_t player;                                /* 1 to 4 if only this player can choose it, else 0 */
    int stays;                                      /* It is pressed for as long as the mouse's button is, as a volume wants. */
    int only_clicked;                               /* To point at it is not enough to choose it, a letter in a name for example. */
};
/* It is in the picture that is drawn now. Where two overlap, the one that was named last counts. */
void swd_can_point_at(struct spot spot);
void swd_can_point_at_pairs(struct spot spot);      /* the same in pairs of pixels, in which menus place their texts */
void swd_forget_spots(void);                        /* all of this picture so far */

/* Three in a row for what is changed to the left and to the right: the outer parts do that, and a click in the middle presses A. For
 * player 1 to 4, or 0 */
void swd_can_go_sideways(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t player);

/* The columns with what one or two players bet: to the left of a number is less, to the right of it more. */
void swd_can_bet(int two);

void swd_click_does(uint32_t button);               /* A click anywhere else in this picture presses this. */
enum { WHEEL_TURNS_LINES, WHEEL_TURNS_PICTURES, WHEEL_TURNS_A_NUMBER };                      /* Up is up, or left as what comes before, or right as more. */
void swd_wheel_turns(int what);

void swd_mouse_steers(void);                        /* This picture is one of a match that goes on. */
/* What Esc does in this picture: a button, or one of these. Where nothing is said it is Start, which pauses a match and skips a film, and
 * where one can point at something B, which goes back. */
enum { ENDS_THE_GAME = 1 << 16, DOES_NOTHING = 2 << 16 };   /* The latter counts for the right button too, which else is B as well. */
void swd_escape_does(uint32_t what);
/* In this picture a player, 1 to 4 or 0 for anyone, is asked for a name. So the letters of a keyboard are letters now. */
void swd_can_write(uint32_t player);
/* Puts what he has written since then into the name, which has `length` places. `at` is the one that comes next, from 1 on, `blank` what an
 * empty one has in it, and `a` an A. Returns whether there was anything. */
int swd_take_letters(uint32_t player, uint8_t *name, int32_t length, int32_t *at, uint8_t blank, uint8_t a);

void swd_spots_are_up(void);                        /* This picture is ready (screen.c). */

#endif
