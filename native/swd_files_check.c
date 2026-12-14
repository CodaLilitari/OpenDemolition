/* OpenDemolition: check Katana's native file library against the game's own (US V1.001).
 *
 * A build with native/files-check-us-v1.001.csv and this file runs the game on its own
 * file library as before, and at every call of a replaced function also runs the
 * replacement in a second copy of memory and compares the two (kr_files_check). The
 * library's calls to itself are let through unchecked: they are told by where they
 * return to. docs/files.md has what the check found.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_files.h"

/* Code of the file library and of its directory routines. The stubs the game calls it
 * through lie in the middle of it, and two of them call instead of jumping. */
#define STUB(pr) ((pr) >= 0x8C029848u && (pr) < 0x8C029A70u)
#define INSIDE(pr) ((((pr) >= 0x8C028F00u && (pr) < 0x8C02AE00u) || ((pr) >= 0x8C035470u && (pr) < 0x8C035900u)) && !STUB(pr))

#define CHECK(address, native) \
    void f_##address(kr_ctx *c); \
    void swd_check_##address(kr_ctx *c) { \
        if (INSIDE(c->pr)) f_##address(c); \
        else kr_files_check(c, f_##address, native, #native); \
    }

CHECK(8c028f20, kr_files_wait)
CHECK(8c029000, kr_files_dir_prepare)
CHECK(8c029024, kr_files_close)
CHECK(8c02905c, kr_files_size)
CHECK(8c029076, kr_files_sectors)
CHECK(8c0290aa, kr_files_seek)
CHECK(8c0290f6, kr_files_tell)
CHECK(8c02910c, kr_files_at_end)
CHECK(8c02914e, kr_files_read_wait)
CHECK(8c0291dc, kr_files_read_unaligned)
CHECK(8c0292b4, kr_files_read)
CHECK(8c0295d4, kr_files_state)
CHECK(8c0295ec, kr_files_transferred)
CHECK(8c029602, kr_files_stop)
CHECK(8c029730, kr_files_error)
CHECK(8c0297c8, kr_files_on_file_error)
CHECK(8c029dba, kr_files_interrupt)
CHECK(8c029dd4, kr_files_frame)
CHECK(8c02a11c, kr_files_start)
CHECK(8c02a328, kr_files_finish)
CHECK(8c02a38a, kr_files_dir_load)
CHECK(8c02a49a, kr_files_dir_set)
CHECK(8c02a502, kr_files_info)
CHECK(8c02a5bc, kr_files_open)
CHECK(8c02a638, kr_files_open_range)
CHECK(8c02a6aa, kr_files_serve)
CHECK(8c02a6d6, kr_files_busy)
CHECK(8c02a6de, kr_files_drive)
CHECK(8c02a770, kr_files_drive_status)
CHECK(8c02a7a8, kr_files_audio_poll)
CHECK(8c02a838, kr_files_on_error)
CHECK(8c02a878, kr_files_audio_play)
CHECK(8c02aa7c, kr_files_audio_pause)
CHECK(8c02ab26, kr_files_audio_pause)
CHECK(8c02abe2, kr_files_audio_resume)
