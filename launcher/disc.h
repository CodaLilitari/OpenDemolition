/* SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum) */
#ifndef SWD_LAUNCHER_DISC_H
#define SWD_LAUNCHER_DISC_H

#include <stddef.h>

/* Which disc an image is. `name` is what it calls itself, for another one. */
enum disc_is { THE_RIGHT_DISC, ANOTHER_DISC, NOT_A_DISC };
enum disc_is check_disc(const char *path, char *name, size_t room);

#endif
