/* OpenDemolition's port: the memory units that the players' progress is saved to, and their small screens (saves.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SAVES_H
#define SWD_SAVES_H

#include "kr/kr_port.h"

#include <stddef.h>

#define SAVE_UNIT  0x8C0E7B8Cu                      /* int32_t: the one in use: two for each controller, or below 0 */
#define UNIT_GONE  0x8C0E7B98u                      /* uint32_t: 1 if it has been pulled out, until the player was told */
void swd_look_for_saves(kr_ctx *c);                 /* at every vertical blank */
void swd_start_saves(kr_ctx *c);                    /* the library for them */
void swd_end_saves(kr_ctx *c);

/* What the game knows of one. The library tells it when something is done; until then `operation` says what it does. */
struct unit {
    int16_t is_mounted, is_known;                   /* the second: `room` is right */
    int32_t result;                                 /* of the last thing that was done, below 0 if it has failed */
    uint32_t step, steps;                           /* how far it is with this one, */
    uint32_t operation;                             /* or 0 */
    uint16_t known[19], room, unknown[8];           /* what the library says of it: how many blocks are free, among others */
    uint32_t is_there;
    uint32_t work_area, work_bytes, work_blocks;    /* memory that the library needs for it */
};
_Static_assert(sizeof(struct unit) == 92 && offsetof(struct unit, room) == 0x3A && offsetof(struct unit, is_there) == 0x4C, "a unit");
enum { UNIT_MOUNTS = 1, UNIT_REMOVED = 2, UNIT_LOADS = 11, UNIT_SAVES = 12, UNIT_IS_FOUND = 18, UNIT_REMOVED_TOO = 19 };
#define TELL_OF_UNITS 0x8C21CC90u                   /* uint32_t: a routine that is called when something is done, or 0: */
#define NOTE_CHANGES  0x8C05E580u                   /* one that notes it for a list (UNITS_CHANGED in windows.h), */
#define NOTE_THE_ONE  0x8C05E5E0u                   /* or if the one in use comes or goes */
uint32_t swd_save_unit(kr_ctx *c, uint32_t unit);   /* struct unit */
void swd_mount_unit(kr_ctx *c, uint32_t unit);
void swd_unmount_unit(kr_ctx *c, uint32_t unit);
int32_t swd_load_from_unit(kr_ctx *c, uint32_t unit, uint32_t name, uint32_t to);       /* 0 if it has begun to */
void swd_save_to_unit(kr_ctx *c, uint32_t unit, uint32_t name, uint32_t from, uint32_t blocks);
void swd_delete_from_unit(kr_ctx *c, uint32_t unit, uint32_t name);
void swd_wait_for_unit(kr_ctx *c, uint32_t unit);   /* until that is done, but no more than three seconds */

/* Pictures for the screens. A unit is counted another way here (0x8C0E7CF0). */
enum { UNIT_SHOWS_NOTHING, UNIT_SHOWS_ONE_AND_BEEPS, UNIT_SHOWS_TWO_AND_BEEPS, UNIT_SHOWS_WORK, UNIT_SHOWS_LOGO };
void swd_show_on_unit(kr_ctx *c, uint32_t picture, uint32_t screen);
void swd_show_logo_on_units(kr_ctx *c);             /* on all of them */

#endif
