/* OpenDemolition's port: what is faster for a player than on the console, and changes how the game goes (faster.c).
 *
 * The pictures that are drawn aside (wide.h, own_view.h) change nothing for the game, so everybody may have their own. These do change
 * something: a match does not go the same way to the last digit, or not at the same moment. So the test runner leaves them out, which
 * is compared with the original, and players online have what all of them offer (native/swd_features.h).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_FASTER_H
#define SWD_FASTER_H

int swd_has_full_rate(void);                        /* a picture at every blank, also where the console took two for it */
int swd_has_quick_loading(void);                    /* files are there at once, and the bar that says how far it is waits less */

#endif
