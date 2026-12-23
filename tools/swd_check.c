/* What Katana's checker (tools/port/check.c) has to know about this game when it compares whole runs.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "check.h"

#include <string.h>

/* A film was played in some three megabytes that the game gives to the library for films and takes back at the end. The C that stands
 * for the library (port/console_films.c) does not need them, so what is left there is cleared for both. */
enum { MAKE_FILM = 0x8C010B50, FREE_FILM = 0x8C010EF2 };
static uint32_t at, bytes;
void check_before(kr_ctx *c, uint32_t routine) {
    if (routine != MAKE_FILM) return;
    at = kr_read32(c, c->r[4] + 20u);               /* the sixth and the seventh word of its settings */
    bytes = kr_read32(c, c->r[4] + 24u);
}
void check_after(kr_ctx *c, uint32_t routine) {
    (void)c;
    if (routine != FREE_FILM || !bytes || !kr_is_ram(at) || !kr_is_ram(at + bytes - 1u)) return;
    memset(kr_ram + (at & 0x00FFFFFFu), 0, bytes);
    kr_ram_written(at & 0x00FFFFFFu, bytes);
    bytes = 0;
}
