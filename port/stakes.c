/* OpenDemolition's port: High Stakes, where two players bet on who wins: what the odds are, and how much one may bet.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"

#define CHANCES     0x8C0E8C98u                     /* 44 bytes for each vehicle: uint16_t, how many of a hundred matches it would win */
#define WON         0x8C214378u                     /* int32_t[2]: matches of the two, or their vehicles, */
#define LOST        0x8C20C1ACu
#define ODDS        0x8C20C1C4u                     /* and what one gets for how much */
#define MOST_TO_BET 0x8C20C17Cu

/* 0x8C079200: the largest number that divides both */
static int32_t common_factor(kr_ctx *c, int32_t a, int32_t b) {
    ENTER(0x8c079200u);
    for (;;) {
        a -= swd_quotient(c, a, b) * b;
        if (!a) return b;
        b -= swd_quotient(c, b, a) * a;
        if (!b) return a;
        SPEND(18);
    }
}
PORT(8c079200) { c->r[0] = (uint32_t)common_factor(c, (int32_t)c->r[4], (int32_t)c->r[5]); }

struct record { int32_t won, lost; };
static struct record record_of(int32_t player, uint32_t vehicle, int is_person) {
    const struct profile *p = VIEW(struct profile, swd_profile_of(player));
    if (is_person && p->name[0]) return (struct record){p->won, p->lost};
    int32_t chance = *VIEW(uint16_t, CHANCES + 44u * vehicle);
    return (struct record){chance, 100 - chance};
}
/* Of how many matches one is won. Who has never won counts as if the next one were, after as many again. */
static int32_t matches(struct record *r) {
    int32_t all = r->won + r->lost;
    if (!r->won) {
        r->won = 1;
        all = all ? all + all : 2;
    }
    return all;
}

/* 0x8C079240 */
PORT(8c079240) {
    ENTER(0x8c079240u);
    struct record one = record_of(0, c->r[4], 1), other = record_of(1, c->r[5], c->r[6] != 0);
    int32_t *won = kr_port_edit(WON, 8), *lost = kr_port_edit(LOST, 8), *odds = kr_port_edit(ODDS, 8), *most = kr_port_edit(MOST_TO_BET, 8);
    won[0] = one.won;
    won[1] = other.won;
    lost[0] = one.lost;
    lost[1] = other.lost;
    int32_t all_other = matches(&other), all_one = matches(&one);
    int32_t a = all_other * one.won, b = all_one * other.won;
    for (;;) {                                      /* until one of the two numbers is no more than nine */
        int32_t factor = common_factor(c, a, b);
        a = swd_quotient(c, a, factor);
        b = swd_quotient(c, b, factor);
        if ((b > a ? a : b) <= 9) break;
        a >>= 1;
        b >>= 1;
        SPEND(20);
    }
    odds[0] = a;
    odds[1] = b;
    for (uint32_t i = 0; i < 2; i++) {              /* half of what one has, in hundreds, or at least one of them */
        int32_t money = *VIEW(int32_t, MONEY + 4u * i), least = 100 > money ? money : 100, half = (money + 100) / 200 * 100;
        most[i] = least >= half ? least : half;
    }
}
