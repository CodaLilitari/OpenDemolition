/* OpenDemolition's port: memory units, in place of the library that came with the console.
 *
 * Katana's save library (runtime/lib/kr_backup.c) works on their files. What is here puts its functions where the game looks for them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"

#include "kr/kr_backup.h"

PORT(8c02f43c) { kr_backup_on_complete(c); }
PORT(8c02f442) { kr_backup_on_progress(c); }
PORT(8c02f4d6) { kr_backup_unmount(c); }
PORT(8c02f5c4) { kr_backup_info(c); }
PORT(8c02f620) { kr_backup_find_first(c); }
PORT(8c02f64e) { kr_backup_find_next(c); }
PORT(8c02f8fa) { kr_backup_delete(c); }
PORT(8c02fb70) { kr_backup_load(c); }
PORT(8c02fbc8) { kr_backup_save(c); }
PORT(8c02fdc4) { kr_backup_mount(c); }

#define ARE_SERVED 0x8C3851ACu                      /* uint32_t */

/* 0x8C02F30C: once a frame. What a unit was told to do is done now. */
void swd_serve_units(kr_ctx *c) {
    if (*VIEW(uint32_t, ARE_SERVED)) kr_backup_serve(c);
}

/* 0x8C02F1B4: r5 which sockets, a bit for each; r6 whether a unit is mounted as soon as it is there; r7 what to call when all is ready */
PORT(8c02f1b4) {
    uint32_t sockets = c->r[5], mount = c->r[6], ready = c->r[7];
    kr_backup_start(sockets, mount != 0);
    *EDIT(uint32_t, ARE_SERVED) = 1;
    if (ready) CALL(ready);
    c->r[0] = 0;
}

/* 0x8C02F29A: -1 while something is not done yet. Then the game asks again. */
PORT(8c02f29a) {
    if (kr_backup_busy()) {
        c->r[0] = (uint32_t)-1;
        return;
    }
    *EDIT(uint32_t, ARE_SERVED) = 0;
    kr_backup_finish();
    c->r[0] = 0;
}

/* ---- their screens --------------------------------------------------------------------------------------------------------------- */

/* A memory unit is a file here. 0x8C02AE88: It has no screen, so nobody goes on to ask 0x8C02AF3C, which way up that is, or for 0x8C02ADD8, to
 * show a picture there. 0x8C02B2EC: And it does not beep. */
PORT(8c02ae88) { c->r[0] = 0; }
PORT(8c02af3c) { c->r[0] = 0; }
PORT(8c02add8) { c->r[0] = (uint32_t)-2; }
PORT(8c02b2ec) { (void)c; }
