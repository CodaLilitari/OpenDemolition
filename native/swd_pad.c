/* OpenDemolition: which controller reading the game acts on, and how strongly its controllers shake (US V1.001).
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
 * native/pad-us-v1.001.csv puts this at the reader. A player is given the newest snapshot
 * every time, so what they do reaches the game on the next pass whatever loading took. A
 * pass that took longer than a blank skips the snapshots before it; a button pressed and
 * let go within those, or a trigger pulled and let go, is handed on with the newest, so
 * that no press is lost. The game works out for itself what was pressed since its last pass.
 *
 * That changes how the game behaves, so it is left out where the game must be the
 * original's: the headless checks (unless SWD_FRESH_INPUT is set, and not to 0), classic
 * mode, and an online match with a player who does not have it (swd_features.h).
 * SWD_FRESH_INPUT=0 leaves it out of a player too, and out of what it offers online.
 *
 * The other way, the game works out at each vertical blank how strongly each player's controller shakes, 0 to 7, for a
 * vibration pack (0x8C053EA0, port/controllers.c). The window looks at that number and has the player's gamepad shake.
 * Looking changes nothing for the game.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr.h"
#include "kr/kr_overlay.h"
#include "swd_features.h"

#define RING     0x8C1B6464u         /* eight snapshots of 0xD0 bytes: four ports of 52 */
#define SNAPSHOT 0xD0u
#define PORT     52u
#define HELD     8u                  /* in a port: the buttons held, a bit each */
#define TRIGGERS 24u                 /* the right and the left trigger, 16 bits each */
#define READ_AT  0x8C0E4C8Cu         /* the snapshot the game takes next */
#define WRITE_AT 0x8C0E4C90u         /* where the next one will be written */

#define MOTORS     0x8C1E94D0u       /* eight bytes for each player, and the first is that number */
#define FIRST_PORT 0x8C0E5564u       /* which controller the first player has. The others have their own. */

/* the game's own reader */
#ifdef KR_TRANSLATES
#include "kr_translate.h"
static void own_reader(kr_ctx *c) { kr_translated(c, 0x8C04D820u); }
#elif defined(KR_STANDALONE)
/* Reads this slot, then moves on for the next pass unless the writer still owns that slot. This also holds across the 7 -> 0 wrap. */
static void own_reader(kr_ctx *c) {
    uint32_t slot = kr_read32(c, READ_AT) & 7u, next = (slot + 1u) & 7u;
    if (next != kr_read32(c, WRITE_AT)) kr_write32(c, READ_AT, next);
    c->r[0] = RING + slot * SNAPSHOT;
}
#else
void f_8c04d820(kr_ctx *c);
static void own_reader(kr_ctx *c) { f_8c04d820(c); }
#endif

static int asked(void) { return swd_asked("SWD_FRESH_INPUT"); }

/* All that this build has */
static uint8_t offered(void) {
    unsigned all = asked() != 0 ? SWD_NEWEST_READING : 0u;
#ifdef KR_STANDALONE
    if (swd_asked("SWD_FULL_RATE") != 0) all |= SWD_FULL_RATE;
    if (swd_asked("SWD_QUICK_LOADING") != 0) all |= SWD_QUICK_LOADING;
#endif
    return (uint8_t)all;
}

/* How strongly the controller in this port shakes, 0 to 255 */
static unsigned shakes(kr_ctx *c, unsigned port) {
    uint32_t first = kr_read32(c, FIRST_PORT), player = port == first ? 0 : port;
    if (!player && port != first) return 0;                 /* The first player has another one. */
    unsigned runs = kr_read8(c, MOTORS + 8u * player);
    return runs < 7u ? runs * 255u / 7u : 255u;
}

/* Before the game starts, and before a connection is made. */
__attribute__((constructor)) static void offer(void) {
    kr_overlay_register_net_features(0, offered);
    kr_overlay_register_rumble(shakes);
}

static int newest_wanted(void) {
    if (kr_overlay_is_online()) return (kr_overlay_net_features() & SWD_NEWEST_READING) != 0;
    if (asked() >= 0) return asked();
    return kr_overlay_is_player() && !kr_overlay_classic_mode();
}

void swd_pad_read(kr_ctx *c) {
    static int fresh = -1;
    if (fresh < 0) fresh = newest_wanted();
    if (!fresh) {
        own_reader(c);
        return;
    }
    uint32_t last = kr_read32(c, READ_AT) & 7u, newest = (kr_read32(c, WRITE_AT) - 1u) & 7u;
    for (uint32_t i = (last + 1u) & 7u; last != newest && i != newest; i = (i + 1u) & 7u) {
        for (uint32_t port = 0; port < 4u * PORT; port += PORT) {
            uint32_t seen = RING + last * SNAPSHOT + port, skipped = RING + i * SNAPSHOT + port,
                     given = RING + newest * SNAPSHOT + port;
            uint32_t missed = kr_read32(c, skipped + HELD) & ~kr_read32(c, seen + HELD);
            kr_write32(c, given + HELD, kr_read32(c, given + HELD) | missed);
            for (uint32_t t = TRIGGERS; t < TRIGGERS + 4u; t += 2u) {
                uint16_t pulled = kr_read16(c, skipped + t);
                if (pulled > kr_read16(c, seen + t) && pulled > kr_read16(c, given + t))
                    kr_write16(c, given + t, pulled);
            }
        }
    }
    /* The one caller, 0x8C04D8C0, uses only the address returned in R0. The read index is
     * left on the snapshot taken, where the game's own code leaves it once it has caught up. */
    kr_write32(c, READ_AT, newest);
    c->r[0] = RING + newest * SNAPSHOT;
}
