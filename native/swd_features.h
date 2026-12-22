/* What two players agree on before an online match.
 *
 * Both computers must run the same game, so anything of ours that changes how it plays has a
 * bit here. A player offers the bits its build has; as they connect, Katana works out what both
 * offered (kr_overlay_register_net_features), and only that is used in the match. v0.3.x offers
 * nothing, so against it the game plays as it did there. Never give a bit a second meaning.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_FEATURES_H
#define SWD_FEATURES_H

enum { SWD_NEWEST_READING = 1 };     /* swd_pad.c, from v0.4.0 */

#endif
