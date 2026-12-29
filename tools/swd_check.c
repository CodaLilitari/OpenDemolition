/* What Katana's checker (tools/port/check.c) has to know about this game when it compares whole runs.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "check.h"
#include "kr/kr_state.h"

#include <stdlib.h>
#include <string.h>

/* Katana has no vibration pack, so the original's library would find no motor in any controller. In a run with SWD_MOTORS=1 there is
 * one in each, for the original and for ours: both are told what the C says (port/console_pads.c). */
void port_8c02bc8c(kr_ctx *c), port_8c02bcf6(kr_ctx *c), port_8c02bd24(kr_ctx *c);
int check_answers(kr_ctx *c, uint32_t routine) {
    static int motors = -1;
    if (motors < 0) motors = getenv("SWD_MOTORS") != NULL;
    if (!motors) return 0;
    if (routine == 0x8C02BC8Cu) port_8c02bc8c(c);
    else if (routine == 0x8C02BCF6u) port_8c02bcf6(c);
    else if (routine == 0x8C02BD24u) port_8c02bd24(c);
    else return 0;
    return 1;
}

/* A film was played in some three megabytes that the game gives to the library for films and takes back at the end. The C that stands
 * for the library (port/console_films.c) does not need them, so what is left there is cleared for both. So are its two textures, since its
 * decoder rounds in another way. */
enum { MAKE_FILM = 0x8C010B50, FREE_FILM = 0x8C010EF2 };
#define FILM_TEXTURES 0x8C388828u                   /* for both: eight words each, the sixth how many bytes and the last where they are */
static uint32_t memory[2];                          /* where that was, and how much; none: 0 bytes */
__attribute__((constructor)) static void keep_with_checkpoints(void) {      /* `rewind` goes back across a film's end as well */
    kr_state_block("swd-check-film", memory, sizeof memory, KR_STATE_REWIND_ONLY);
    kr_state_block("swd-check-textures", &kr_capture_no_textures, sizeof kr_capture_no_textures, KR_STATE_REWIND_ONLY);
}
static void clear_textures(kr_ctx *c) {
    static const uint32_t nothing[2048];
    for (uint32_t texture = FILM_TEXTURES; texture < FILM_TEXTURES + 64u; texture += 32u) {
        uint32_t all = kr_read32(c, texture + 20u), to = kr_read32(c, texture + 28u);
        for (uint32_t done = 0; done < all && all <= 4u << 20; done += (uint32_t)sizeof nothing)
            kr_vram_put(to + done, nothing, (all - done < sizeof nothing ? all - done : (uint32_t)sizeof nothing) / 4u);
    }
}
void check_before(kr_ctx *c, uint32_t routine) {
    if (routine == FREE_FILM) {
        clear_textures(c);
        kr_capture_no_textures = 0;
    }
    if (routine != MAKE_FILM) return;
    kr_capture_no_textures = 1;
    memory[0] = kr_read32(c, c->r[4] + 20u);        /* the sixth and the seventh word of its settings */
    memory[1] = kr_read32(c, c->r[4] + 24u);
}
void check_after(kr_ctx *c, uint32_t routine) {
    (void)c;
    uint32_t at = memory[0], bytes = memory[1];
    if (routine != FREE_FILM || !bytes || !kr_is_ram(at) || !kr_is_ram(at + bytes - 1u)) return;
    memset(kr_ram + (at & 0x00FFFFFFu), 0, bytes);
    kr_ram_written(at & 0x00FFFFFFu, bytes);
    memory[1] = 0;
}
