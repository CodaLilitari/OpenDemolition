/* OpenDemolition's port: the disc, in place of the library that came with the console.
 *
 * Katana's file library (runtime/lib/kr_files.c) does the work: it finds files in the disc image and reads them from there. What is
 * here puts its functions where the game looks for them, and goes on with them once a frame. The names in kr_files.h say what each
 * does. Some are only called by the other libraries.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"

#include "kr/kr_files.h"

/* ---- files ------------------------------------------------------------------------------------------------------------------ */

PORT(8c028f20) { kr_files_wait(c); }
PORT(8c029000) { kr_files_dir_prepare(c); }
PORT(8c029024) { kr_files_close(c); }
PORT(8c02905c) { kr_files_size(c); }
PORT(8c029076) { kr_files_sectors(c); }
PORT(8c0290aa) { kr_files_seek(c); }
PORT(8c0290f6) { kr_files_tell(c); }
PORT(8c02910c) { kr_files_at_end(c); }
PORT(8c02914e) { kr_files_read_wait(c); }
PORT(8c0291dc) { kr_files_read_unaligned(c); }
PORT(8c0292b4) { kr_files_read(c); }
PORT(8c0295d4) { kr_files_state(c); }
PORT(8c0295ec) { kr_files_transferred(c); }
PORT(8c029602) { kr_files_stop(c); }
PORT(8c029730) { kr_files_error(c); }
PORT(8c0297c8) { kr_files_on_file_error(c); }
PORT(8c02a38a) { kr_files_dir_load(c); }
PORT(8c02a49a) { kr_files_dir_set(c); }
PORT(8c02a502) { kr_files_info(c); }
PORT(8c02a5bc) { kr_files_open(c); }
PORT(8c02a638) { kr_files_open_range(c); }

/* ---- the drive, and the music that it plays ------------------------------------------------------------------------------------ */

PORT(8c02a6aa) { kr_files_serve(c); }
PORT(8c02a6d6) { kr_files_busy(c); }
PORT(8c02a6de) { kr_files_drive(c); }
PORT(8c02a770) { kr_files_drive_status(c); }
PORT(8c02a7a8) { kr_files_audio_poll(c); }
PORT(8c02a838) { kr_files_on_error(c); }
PORT(8c02a878) { kr_files_audio_play(c); }
PORT(8c02aa7c) { kr_files_audio_pause(c); }
PORT(8c02ab26) { kr_files_audio_pause(c); }
PORT(8c02abe2) { kr_files_audio_resume(c); }

/* ---- its beginning and its end ---------------------------------------------------------------------------------------------------- */

#define AT_FRAMES  0x8C0451A0u                      /* uint32_t, both: what the system library gave for these */
#define AT_READS   0x8C0451A4u
enum { SOON = 16 };

/* 0x8C029DD4: once a frame. What has been read is only now said to be there. 0x8C029DBA: the drive itself never says anything. */
PORT(8c029dd4) { kr_files_frame(c); }
PORT(8c029dba) { kr_files_interrupt(c); }

/* 0x8C02A11C: so many files at a time, room for them, and the same for the names in a folder */
PORT(8c02a11c) {
    uint32_t files = c->r[4], room = c->r[5], names = c->r[6], names_room = c->r[7];
    uint32_t *frames = EDIT(uint32_t, AT_FRAMES), *reads = EDIT(uint32_t, AT_READS);
    if (!*frames) *frames = swd_on_event(c, EACH_BLANK, 0x8C029DD4u, FILES_COME, room);
    if (!*reads) *reads = swd_on_event(c, DRIVE_IS_DONE, 0x8C029DBAu, SOON, room);
    c->r[4] = files;
    c->r[5] = room;
    c->r[6] = names;
    c->r[7] = names_room;
    kr_files_start(c);
}

/* 0x8C02A328 */
PORT(8c02a328) {
    for (uint32_t at = AT_FRAMES; at <= AT_READS; at += 4u) {
        uint32_t *event = EDIT(uint32_t, at);
        if (*event) swd_on_event_no_more(c, *event);
        *event = 0;
    }
    kr_files_finish(c);
}
