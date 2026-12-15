/* OpenDemolition: which controller reading the game acts on (US V1.001).
 *
 * The game copies the four ports' state into a ring of eight snapshots once a vertical
 * blank (0x8C04D740, from the system library's chain) and its own loop takes one out per
 * pass (0x8C04D820). The reader moves on by one unless that would reach the writer, so
 * it only ever catches up when the loop runs more often than the blank. While a level
 * loads the writer goes round the ring many times, and when play starts the reader is
 * wherever that left it: between zero and seven blanks behind, for the rest of the
 * level. On the baseline's timing the Desert level is played on readings four blanks
 * old, 67 ms (docs/controls.md).
 *
 * native/pad-us-v1.001.csv puts this at the reader. Without SWD_FRESH_INPUT it runs the
 * game's own code. With it set the game is given the newest snapshot every time, so what
 * a player does reaches the game on the next pass whatever loading took. That is a
 * change to how the game behaves, which is why it has to be asked for.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr.h"

#include <stdlib.h>

#define RING     0x8C1B6464u         /* eight snapshots of 0xD0 bytes: four ports of 52 */
#define READ_AT  0x8C0E4C8Cu         /* the snapshot the game takes next */
#define WRITE_AT 0x8C0E4C90u         /* where the next one will be written */

void f_8c04d820(kr_ctx *c);          /* the game's own reader */

void swd_pad_read(kr_ctx *c) {
    static int fresh = -1;
    if (fresh < 0) fresh = getenv("SWD_FRESH_INPUT") != NULL;
    if (!fresh) {
        f_8c04d820(c);
        return;
    }
    /* The one caller, 0x8C04D8C0, uses only the address returned in R0. The read index is
     * left on the snapshot taken, where the game's own code leaves it once it has caught up. */
    uint32_t newest = (kr_read32(c, WRITE_AT) - 1u) & 7u;
    kr_write32(c, READ_AT, newest);
    c->r[0] = RING + newest * 0xD0u;
}
