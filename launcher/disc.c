/* The start window looks at a disc image the way the game will: with the game's own reader (runtime/src/kr_disc.c of
 * katana-recomp), and for the same boot file. So what is right here is right there.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "disc.h"
#include "assets.h"

#include "kr/kr.h"
#include "kr/kr_disc.h"
#include "kr/kr_mixer.h"
#include "kr/kr_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The reader also hands music to a mixer, sectors to a console's memory and its place to a save state. The window does none
 * of that, so there is nothing behind these names. */
uint64_t kr_cycles;
uint8_t *kr_ram;
uint8_t kr_ram_pages[4096];
int kr_aside;
void kr_keep_page(uint32_t page) { (void)page; }
void kr_ram_written(uint32_t offset, size_t bytes) { (void)offset; (void)bytes; }
void kr_write8_slow(kr_ctx *c, uint32_t a, uint8_t v) { (void)c; (void)a; (void)v; }
void kr_mixer_cd(kr_mixer_cd_source source, void *user) { (void)source; (void)user; }
void kr_mixer_render(uint64_t tick) { (void)tick; }
void kr_state_block(const char *name, void *data, size_t size, unsigned flags) { (void)name; (void)data; (void)size; (void)flags; }
void kr_state_part(const char *name, const kr_state_code *code, unsigned flags) { (void)name; (void)code; (void)flags; }

static void text_of(char *out, const uint8_t *from, size_t n) {
    size_t length = 0;
    while (length < n && from[length] >= 0x20 && from[length] < 0x7F) length++;
    while (length && from[length - 1] == ' ') length--;
    memcpy(out, from, length);
    out[length] = 0;
}

enum disc_is check_disc(const char *path, char *name, size_t room) {
    enum { HIGH_DENSITY = 45000, SECTOR = 2048 };
    static uint8_t ip[16 * SECTOR];
    char boot[17], product[11], version[7], title[129];
    uint32_t lba, size;
    uint8_t digest[32];
    snprintf(name, room, "%s", "");
    if (!kr_disc_open(path) || kr_disc_read(HIGH_DENSITY, 16, ip) != 16 || memcmp(ip, "SEGA SEGAKATANA ", 16)) return NOT_A_DISC;
    text_of(product, ip + 0x40, 10);
    text_of(version, ip + 0x4A, 6);
    text_of(boot, ip + 0x60, 16);
    text_of(title, ip + 0x80, 128);
    snprintf(name, room, "%s (%s %s)", title, product, version);
    if (!boot[0] || !kr_disc_find(boot, &lba, &size) || size != swd_boot_bytes) return ANOTHER_DISC;
    uint32_t sectors = (size + SECTOR - 1u) / SECTOR;
    uint8_t *file = malloc((size_t)sectors * SECTOR);
    enum disc_is result = NOT_A_DISC;                   /* what cannot be read to its end is damaged */
    if (file && kr_disc_read(lba, sectors, file) == sectors) {
        kr_sha256(file, size, digest);
        result = memcmp(digest, swd_boot_sha256, sizeof digest) ? ANOTHER_DISC : THE_RIGHT_DISC;
    }
    free(file);
    return result;
}
