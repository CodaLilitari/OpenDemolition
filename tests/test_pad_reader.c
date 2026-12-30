/* The reader of controller snapshots (native/swd_pad.c) against a model of the game's own ring
 * and of what the game makes of a snapshot. No disc data, no window.
 *
 * Run with no argument for the reader itself; "own" and "newest" say which reader the
 * settings below must give: player, classic, online, offered bits (argv 2 to 5). In the
 * native game it also says which of the port's features (port/faster.c) they give.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "../native/swd_pad.c"
#ifdef KR_STANDALONE
#include "../port/faster.c"
#endif
#include <assert.h>
#include <stdio.h>

static uint8_t ram[16u << 20];
uint8_t *kr_ram = ram;
uint8_t kr_ram_pages[4096];
static int player = 1, classic, online, own_reads;
static uint8_t agreed, (*probe)(void);
static unsigned (*strength)(kr_ctx *c, unsigned port);

int kr_overlay_is_player(void) { return player; }
int kr_overlay_classic_mode(void) { return classic; }
int kr_overlay_is_online(void) { return online; }
uint8_t kr_overlay_net_features(void) { return agreed; }
void kr_overlay_register_net_features(uint64_t revision, uint8_t (*offered_bits)(void)) {
    assert(!revision && offered_bits && !probe);     /* a revision would shut v0.3.x out */
    probe = offered_bits;
}
void kr_overlay_register_rumble(unsigned (*of_port)(kr_ctx *c, unsigned port)) {
    assert(of_port && !strength);
    strength = of_port;
}
uint8_t kr_read8_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; abort(); }
uint32_t kr_read32_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; abort(); }
uint16_t kr_read16_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; abort(); }
void kr_write32_slow(kr_ctx *c, uint32_t a, uint32_t v) { (void)c; (void)a; (void)v; abort(); }
void kr_write16_slow(kr_ctx *c, uint32_t a, uint16_t v) { (void)c; (void)a; (void)v; abort(); }
#ifdef KR_STANDALONE
int kr_aside;                       /* Nothing is done aside here. */
void kr_keep_page(uint32_t page) { (void)page; abort(); }
#endif

static kr_ctx cpu;

#ifndef KR_STANDALONE
/* 0x8C04D820: the snapshot at the read index, which moves on unless it would reach the writer. */
void f_8c04d820(kr_ctx *c) {
    uint32_t at = kr_read32(c, READ_AT), next = (at + 1u) & 7u;
    own_reads++;
    if (next != kr_read32(c, WRITE_AT)) kr_write32(c, READ_AT, next);
    c->r[0] = RING + at * SNAPSHOT;
}
#else
/* No definition for the old reader. Even an untaken fallback must fail to link. */
static void classic_slots(void) {
    classic = 1;
    for (uint32_t read = 0; read < 8; read++) {
        for (uint32_t write = 0; write < 8; write++) {
            kr_write32(&cpu, READ_AT, read);
            kr_write32(&cpu, WRITE_AT, write);
            swd_pad_read(&cpu);
            assert(cpu.r[0] == RING + read * SNAPSHOT);
            assert(kr_read32(&cpu, WRITE_AT) == write);
            uint32_t distance = (write - read) & 7u;
            assert(kr_read32(&cpu, READ_AT) == (distance == 1 ? read : (read + 1) & 7u));
        }
    }
}
#endif

typedef struct { uint32_t held; uint16_t right, left; int16_t x, y; } reading;

/* 0x8C04D740, once a blank. */
static void blank(const reading r[4]) {
    uint32_t at = kr_read32(&cpu, WRITE_AT);
    for (uint32_t p = 0; p < 4; p++) {
        uint32_t to = RING + at * SNAPSHOT + p * PORT;
        kr_write32(&cpu, to, 0x1234u + p);
        kr_write32(&cpu, to + 8, r[p].held);
        kr_write32(&cpu, to + 12, ~r[p].held);
        kr_write16(&cpu, to + 24, r[p].right);
        kr_write16(&cpu, to + 26, r[p].left);
        kr_write16(&cpu, to + 28, (uint16_t)r[p].x);
        kr_write16(&cpu, to + 30, (uint16_t)r[p].y);
        kr_write32(&cpu, to + 48, 0x8c001000u);
    }
    kr_write32(&cpu, WRITE_AT, (at + 1u) & 7u);
}

/* 0x8C04D8C0, once a pass: what is held, and what was pressed since the last pass. */
static uint32_t was[4], pressed[4];
static reading got[4];
static void pass(void) {
    cpu.r[0] = 0;
    swd_pad_read(&cpu);
    uint32_t at = cpu.r[0];
    assert(at >= RING && (at - RING) % SNAPSHOT == 0 && (at - RING) / SNAPSHOT < 8);
    for (uint32_t p = 0; p < 4; p++) {
        uint32_t from = at + p * PORT;
        got[p] = (reading){kr_read32(&cpu, from + 8), kr_read16(&cpu, from + 24), kr_read16(&cpu, from + 26),
                           (int16_t)kr_read16(&cpu, from + 28), (int16_t)kr_read16(&cpu, from + 30)};
        assert(kr_read32(&cpu, from) == 0x1234u + p && kr_read32(&cpu, from + 48) == 0x8c001000u);
        pressed[p] = (was[p] ^ got[p].held) & got[p].held;
        was[p] = got[p].held;
    }
}

static uint32_t seed = 2463534242u;
static uint32_t any(uint32_t n) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed % n; }

/* Buttons go down and up at random for one to six blanks at a time, and a pass takes up to six
 * blanks, or none. Whatever a pass skipped, a press is seen exactly once, on the first pass
 * after it, and a pass with no new snapshot changes nothing. */
static void never_lost(void) {
    reading now[4] = {{0, 0, 0, 0, 0}};
    int left[4][4] = {{0}};
    unsigned long presses = 0, short_ones = 0, passes = 200000;
    for (unsigned long n = 0; n < passes; n++) {
        uint32_t before[4], down[4] = {0}, went_up[4] = {0}, again[4] = {0};
        uint16_t given_right[4], peak[4] = {0};
        for (int p = 0; p < 4; p++) { before[p] = got[p].held; given_right[p] = got[p].right; }
        uint32_t blanks = any(3) ? 1u : any(7);
        for (uint32_t b = 0; b < blanks; b++) {
            for (int p = 0; p < 4; p++) {
                for (int k = 0; k < 4; k++) {
                    if (left[p][k]-- > 0) continue;
                    uint32_t bit = 1u << (k * 5);
                    if (!(now[p].held & bit)) {
                        if (went_up[p] & bit || down[p] & bit) again[p] |= bit;    /* twice within one pass */
                        down[p] |= bit;
                    } else went_up[p] |= bit;
                    now[p].held ^= bit;
                    left[p][k] = (int)any(6);
                }
                now[p].right = (uint16_t)(any(4) ? now[p].right : any(256));
                now[p].left = (uint16_t)any(256);
                now[p].x = (int16_t)((int)any(256) - 128);
                now[p].y = (int16_t)((int)any(256) - 128);
                if (now[p].right > peak[p]) peak[p] = now[p].right;
            }
            blank(now);
        }
        pass();
        for (int p = 0; !blanks && p < 4; p++)
            assert(got[p].held == before[p] && !pressed[p] && got[p].right == given_right[p]);
        for (int p = 0; blanks && p < 4; p++) {
            /* every press since the last pass, but for one the game still had as held */
            uint32_t due = down[p] & ~before[p];
            assert((pressed[p] & due) == due);
            assert(!(pressed[p] & ~down[p]));                          /* and nothing nobody pressed */
            assert((got[p].held & now[p].held) == now[p].held);        /* what is held now is held */
            assert(!(got[p].held & ~now[p].held & ~due));              /* what was let go is let go */
            assert(got[p].x == now[p].x && got[p].y == now[p].y);      /* the stick is the newest */
            assert(got[p].right >= now[p].right && got[p].right <= peak[p]);
            if (peak[p] > given_right[p]) assert(got[p].right == peak[p]);
            else assert(got[p].right == now[p].right);
            for (uint32_t v = due; v; v &= v - 1) presses++;
            for (uint32_t v = due & ~now[p].held & ~again[p]; v; v &= v - 1) short_ones++;
        }
    }
    printf("%lu passes, %lu presses, %lu of them over before the pass: none lost\n", passes, presses, short_ones);
    assert(presses > 100000 && short_ones > 1000);
}

static void by_hand(void) {
    reading r[4] = {{0, 0, 0, 0, 0}};
    blank(r); pass();
    assert(!got[0].held && !pressed[0]);
    r[1] = (reading){4, 200, 0, 0, 0}; blank(r);                       /* a tap and a click, one blank long */
    r[1] = (reading){0, 0, 0, 9, -9}; blank(r); blank(r);
    pass();
    assert(got[1].held == 4 && pressed[1] == 4 && got[1].right == 200 && got[1].x == 9 && got[1].y == -9);
    assert(!got[0].held && !got[2].held && !got[3].held);
    pass();                                                            /* the loop is quicker than the blank */
    assert(got[1].held == 4 && !pressed[1] && got[1].right == 200);
    blank(r); pass();
    assert(!got[1].held && !pressed[1] && !got[1].right);
    r[0].held = 1; blank(r); pass();                                   /* held, let go within a long pass: let go */
    r[0].held = 1; blank(r); blank(r); r[0].held = 0; blank(r);
    pass();
    assert(!got[0].held && !pressed[0]);
    r[0].held = 16; for (int i = 0; i < 30; i++) blank(r);             /* a load: round the ring many times */
    pass();
    assert(got[0].held == 16 && pressed[0] == 16 && kr_read32(&cpu, READ_AT) == ((kr_read32(&cpu, WRITE_AT) - 1u) & 7u));
    blank(r); pass();
    assert(got[0].held == 16 && !pressed[0] && !own_reads);
}

/* The first player can have any of the four controllers, and shakes that one. */
static void motors(void) {
    static const uint8_t runs[4] = {7, 1, 0, 3};
    for (uint32_t i = 0; i < 4; i++) ram[(MOTORS & 0xFFFFFFu) + 8u * i] = runs[i];
    kr_write32(&cpu, FIRST_PORT, 0);
    assert(strength(&cpu, 0) == 255 && strength(&cpu, 1) == 36 && !strength(&cpu, 2) && strength(&cpu, 3) == 109);
    kr_write32(&cpu, FIRST_PORT, 2);
    assert(!strength(&cpu, 0) && strength(&cpu, 1) == 36 && strength(&cpu, 2) == 255 && strength(&cpu, 3) == 109);
    ram[MOTORS & 0xFFFFFFu] = 200;                                     /* There is no such number. */
    assert(strength(&cpu, 2) == 255);
}

int main(int argc, char **argv) {
    assert(probe && strength);
#ifdef KR_STANDALONE
    if (argc == 2 && !strcmp(argv[1], "slots")) {
        classic_slots();
        return 0;
    }
#endif
    if (argc == 1) {
        by_hand();
        never_lost();
        motors();
        assert(!own_reads);
        return 0;
    }
    assert(argc == 6);
    player = atoi(argv[2]); classic = atoi(argv[3]); online = atoi(argv[4]); agreed = (uint8_t)atoi(argv[5]);
    reading r[4] = {{0, 0, 0, 0, 0}};
    for (int i = 0; i < 5; i++) blank(r);
    pass();
#ifdef KR_STANDALONE
    own_reads = kr_read32(&cpu, READ_AT) == 1;
#endif
    printf("%s, offers %u", own_reads ? "own" : "newest", probe());
#ifdef KR_STANDALONE
    printf(", full rate %d, quick loading %d", swd_has_full_rate(), swd_has_quick_loading());
#endif
    printf("\n");
    return strcmp(own_reads ? "own" : "newest", argv[1]) != 0;
}
