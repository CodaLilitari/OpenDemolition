/* The player's controls, as the start window shows and changes them: the text of controls.txt, one field after the other (controls.c).
 * What can be bound to what, and how that is written, is Katana's to know (kr_input.h, docs/input.md there).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_CONTROLS_H
#define SWD_CONTROLS_H

#include <stdbool.h>
#include <stddef.h>

/* What a player can do, in a match and in the menus. Each has a line in the file, and steering a second one for a gamepad's stick. */
enum { ACTIONS = 12 };
extern const struct action { const char *name, *in_menus, *button, *stick; } actions[ACTIONS];

/* and with what: a field for each. The second has every key after the first. */
enum device { A_KEY, ANOTHER_KEY, THE_MOUSE, THE_GAMEPAD, DEVICES };

/* The file as it is. False if it has a mistake: then why_not says which, and there is nothing to show or to change. */
bool read_controls(const char *text);
const char *why_not(void);
const char *controls_text(void);                    /* and as it has become */

/* What is in a field, in the words of the file, with a space between two: "mouse:wheel-up mouse:wheel-down" */
void get_binding(int action, enum device device, char *to, size_t room);

/* Puts that into it instead, or nothing (""). It does one thing at a time, so another action loses it: returns which, or NO_OTHER.
 * What a stick is pushed to steers as far as it is pushed, beside a button that steers. */
enum { NO_OTHER = -1 };
int set_binding(int action, enum device device, const char *what);

/* What has a few values, one after the other */
enum setting { MOUSE_STEERING, VIBRATION, SEATS, SETTINGS };
void say_setting(enum setting setting, char *to, size_t room);
void step_setting(enum setting setting, int step);
bool mouse_steers(void);

#endif
