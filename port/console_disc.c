/* OpenDemolition's port: the disc, in place of the library that came with the console.
 *
 * Katana's file library (runtime/lib/kr_files.c) does the work: it finds files in the disc image and reads them from there. What is
 * here puts its functions where the game looks for them, and goes on with them once a frame. The names in kr_files.h say what each
 * does.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"
#include "faster.h"

#include "kr/kr_files.h"

/* ---- files ------------------------------------------------------------------------------------------------------------------ */

PORT(8c0298ae) { kr_files_dir_load(c); }
PORT(8c0298da) { kr_files_dir_set(c); }
PORT(8c029906) { kr_files_open(c); }
PORT(8c029000) { kr_files_dir_prepare(c); }
PORT(8c029024) { kr_files_close(c); }
PORT(8c02905c) { kr_files_size(c); }
PORT(8c029076) { kr_files_sectors(c); }
PORT(8c02914e) { kr_files_read_wait(c); }
PORT(8c0292b4) { kr_files_read(c); }
PORT(8c0295d4) { kr_files_state(c); }

/* ---- the drive, and the music that it plays ------------------------------------------------------------------------------------ */

PORT(8c02994c) { kr_files_busy(c); }
PORT(8c029962) { kr_files_drive(c); }
PORT(8c02998e) { kr_files_on_error(c); }
PORT(8c0299bc) { kr_files_drive_status(c); }
PORT(8c0299d4) { kr_files_audio_poll(c); }
PORT(8c0299ec) { kr_files_audio_play(c); }
PORT(8c029a1c) { kr_files_audio_pause(c); }
PORT(8c029a34) { kr_files_audio_pause(c); }
PORT(8c029a56) { kr_files_audio_resume(c); }

/* ---- its beginning and its end ---------------------------------------------------------------------------------------------------- */

#define AT_BLANKS 0x8C0451A0u                       /* uint32_t: what is needed to end that */

/* 0x8C029DD4: once a frame. What has been read is only now said to be there. */
PORT(8c029dd4) { kr_files_frame(c); }

/* 0x8C02A116: so many files at a time, room for them, and the same for the names in a folder. A read takes as long as the console's drive
 * took for it, unless loading is quick. 0x8C02987A: its end */
PORT(8c02a116) {
    uint32_t files = c->r[4], room = c->r[5], names = c->r[6], names_room = c->r[7], *blanks = EDIT(uint32_t, AT_BLANKS);
    if (!*blanks) *blanks = swd_on_event(c, EACH_BLANK, 0x8C029DD4u, FILES_COME, room);
    c->r[4] = files;
    c->r[5] = room;
    c->r[6] = names;
    c->r[7] = names_room;
    kr_files_instant(swd_has_quick_loading());
    kr_files_start(c);
}
PORT(8c02987a) {
    uint32_t *blanks = EDIT(uint32_t, AT_BLANKS);
    swd_on_event_no_more(c, *blanks);
    *blanks = 0;
    kr_files_finish(c);
}
