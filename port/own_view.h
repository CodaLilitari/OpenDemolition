/* OpenDemolition's port: a match online, where everybody has a screen of their own (own_view.c).
 *
 * On a console all players look at one television, so the game shows what each of them sees next to each other. Online it still
 * does, on every computer, since it has to be the same game there. But a window can show something else than the game's picture
 * (kr_picture.h). So it shows the view of the player who sits in front of it, on the whole screen, as in a match for one. That is
 * drawn aside and then undone, and neither the game nor the others ever find out. It is the same with what is heard: the game
 * works out how loud everything is for all ears together, and the loudspeakers get it for this player's (sound.c). What the game only
 * does with one view, flashes and sounds that rise and fall, is there again (effects.c, sound.c).
 *
 * Players who share a computer share its screen and its loudspeakers, as ever.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_OWN_VIEW_H
#define SWD_OWN_VIEW_H

#include "swd_port.h"

/* Whose view the window has, 0 to 3, or -1 if it has the game's picture: offline, in a match for one, when this player has no
 * vehicle any more and can only watch the others, and if F8 says so. */
int32_t swd_player_here(void);

/* What is drawn now is that view, and not one of several. */
int swd_is_own_view(void);
void swd_begin_own_view(int is);

#endif
