/* OpenDemolition: what Katana's native file library needs from this game (US V1.001).
 *
 * The library itself is katana-recomp's runtime/lib/kr_files.c; native/files-us-v1.001.csv
 * puts its functions at this executable's addresses. Two things are the game's own and
 * are done here: the library has the system library call it once a frame and on the
 * drive's interrupt, and it takes those calls back when it is shut down. docs/files.md
 * has how both were read from the executable.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_files.h"
#include "kr/kr_lib.h"

#include <stdlib.h>

#define CALL_ON_EVENT 0x8C02DEF8u    /* system library: R4 event, R5 function, R6 priority, R7 its argument */
#define CALL_NO_MORE  0x8C02E200u    /* system library: R4 what CALL_ON_EVENT returned */
#define FRAME_CALL    0x8C0451A0u    /* where the library keeps the two registrations */
#define DRIVE_CALL    0x8C0451A4u
#define EVERY_FRAME   0x900u
#define DRIVE_EVENT   0xA40u
#define ON_FRAME      0x8C029DD4u    /* kr_files_frame, by the table */
#define ON_DRIVE      0x8C029DBAu    /* kr_files_interrupt */

/* 0x8C02A11C: R4 files, R5 work area, R6 directory entries, R7 directory buffer. */
void swd_files_start(kr_ctx *c) {
    uint32_t arg[4] = {c->r[4], c->r[5], c->r[6], c->r[7]};
    if (!kr_read32(c, FRAME_CALL))
        kr_write32(c, FRAME_CALL, kr_lib_call(c, CALL_ON_EVENT, EVERY_FRAME, ON_FRAME, 80, arg[1]));
    if (!kr_read32(c, DRIVE_CALL))
        kr_write32(c, DRIVE_CALL, kr_lib_call(c, CALL_ON_EVENT, DRIVE_EVENT, ON_DRIVE, 16, arg[1]));
    for (int i = 0; i < 4; i++) c->r[4 + i] = arg[i];
    kr_files_instant(getenv("SWD_INSTANT_FILES") != NULL);      /* an experiment: see docs/files.md */
    kr_files_start(c);
}

/* 0x8C02A328. */
void swd_files_finish(kr_ctx *c) {
    for (uint32_t at = FRAME_CALL; at <= DRIVE_CALL; at += 4) {
        uint32_t call = kr_read32(c, at);
        if (call) kr_lib_call(c, CALL_NO_MORE, call, 0, 0, 0);
        kr_write32(c, at, 0);
    }
    kr_files_finish(c);
}
