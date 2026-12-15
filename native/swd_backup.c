/* OpenDemolition: what Katana's native save library needs from this game (US V1.001).
 *
 * The library itself is katana-recomp's runtime/lib/kr_backup.c; native/backup-us-v1.001.csv
 * puts its functions at this executable's addresses. Starting and stopping are the game's
 * own and are done here: the library had the system library call its service once a frame,
 * through a slot whose number it kept, called the game's function once it had started, and
 * took the slot back when it was stopped. docs/saves.md has how this was read from the
 * executable.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_backup.h"
#include "kr/kr_lib.h"

#define SET_SERVICE  0x8C0368CAu    /* system library: R4 slot (0 to 31), R5 function, or 0 for none */
#define SERVICE_SLOT 0x8C0430A0u    /* the number of the library's slot */
#define SERVICE      0x8C02F30Cu    /* kr_backup_serve, by the table */

/* 0x8C02F1B4: R4 how often the library polled the bus (nothing to do with it here), R5 the
 * drives, R6 whether a unit put in is mounted at once, R7 the game's function or 0. The
 * library returned 0 whatever it was given. */
void swd_backup_start(kr_ctx *c) {
    uint32_t drives = c->r[5], mount = c->r[6], started = c->r[7];
    kr_backup_start(drives, mount != 0);
    kr_lib_call(c, SET_SERVICE, kr_read32(c, SERVICE_SLOT), SERVICE, 0, 0);
    if (started) kr_lib_call(c, started, 0, 0, 0, 0);
    c->r[0] = 0;
}

/* 0x8C02F29A: -1 while an operation is outstanding, and the game asks again; else 0. */
void swd_backup_stop(kr_ctx *c) {
    if (kr_backup_busy()) {
        c->r[0] = 0xFFFFFFFFu;
        return;
    }
    kr_lib_call(c, SET_SERVICE, kr_read32(c, SERVICE_SLOT), 0, 0, 0);
    kr_backup_finish();
    c->r[0] = 0;
}
