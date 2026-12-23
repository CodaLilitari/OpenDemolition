/* OpenDemolition's port: what is written on the screen after a match, and before one of High Stakes. It also counts who has won,
 * moves the money, and sees which vehicles a player has earned.
 *
 * The texts are the game's own and stay where it has them. They are formats: colours and places are bytes in between.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "objects.h"
#include "vehicles.h"

/* ---- texts ----------------------------------------------------------------------------------------------------------------------- */

#define THE_COMPUTER    0x8C0DAA40u
#define BETS_PAGE       0x8C0DAA44u
#define HOW_IT_WENT     0x8C0DAB48u                 /* how long it took, and how many of whom were destroyed how */
#define POOR            0x8C0DABB4u
#define AVERAGE         0x8C0DABACu
#define GOOD            0x8C0DAB98u
#define EXCELLENT       0x8C0DABA0u
#define WINS_OR_LOSES   0x8C0E553Cu                 /* uint32_t[2]: "loses", "wins" */
#define ROUND_WON       0x8C0DABCCu
#define TOO_LITTLE      0x8C0DAC24u                 /* under 10,000 at the end of a tournament, */
#define NO_NEW_ONE      0x8C0DAC3Cu                 /* and so no new vehicle */
#define ALL_WON         0x8C0DAC5Cu
#define NEW_ONE         0x8C0DAC84u
#define SECRET_ONES     0x8C0DAC94u
#define ROUND_LOST      0x8C0DACA8u
#define MINUS_DOLLARS   0x8C0DAD08u
#define DOLLARS         0x8C0DAD0Cu
#define NOTHING_LEFT    0x8C0DAD4Cu
#define BATTLE_ENDS     0x8C0DAD74u
#define AGAINST_OTHERS  0x8C0DAD9Cu                 /* how often the player has won, and how often the others */
#define LOSES_MONEY     0x8C0DADC8u
#define WINS_MONEY      0x8C0DADD0u
#define STAKES_END      0x8C0DADDCu
#define STAKES_WON      0x8C0DAE6Cu                 /* somebody has 10,000 */
#define STAKES_LOST     0x8C0DAE94u
#define DUEL_ENDS       0x8C0DAF0Cu
#define DUELS           0x8C0DAFA4u
#define TOGETHER_ENDS   0x8C0DAFC4u
#define TOGETHER_WIN    0x8C0DAFF0u
#define TOGETHER_LOSE   0x8C0DAFF4u
#define TOGETHER_SO_FAR 0x8C0DAFFCu
#define HUNT_ENDS       0x8C0DB028u
#define HUNT_OF_TWO_ENDS 0x8C0DB068u
#define ONE_WINS        0x8C0DB0C4u
#define NOBODY_WINS     0x8C0DB0E0u
#define FOUR_SO_FAR     0x8C0DB0F4u
#define TEAM_WINS       0x8C0DB15Cu
#define TEAMS_SO_FAR    0x8C0DB174u
#define SIDE_WINS       0x8C0DB1A8u
#define OTHERS_WIN      0x8C0DB1B8u
#define FIRST_WINS      0x8C0DB1C8u
#define SIDES_SO_FAR    0x8C0DB1D8u
/* and what one can press then */
#define TO_REPEAT       0x8C0DAD10u
#define TO_GO_ON_OR_NOT 0x8C0DAEACu
#define TO_GO_ON        0x8C0DAEE4u
#define TO_RESTART      0x8C0DB210u

#define WRITE(at, format, ...) do {                                                                 \
        const uint32_t words[] = {__VA_ARGS__};                                                     \
        swd_print(c, at, format, sizeof words / sizeof *words, words);                              \
    } while (0)

/* ---- pieces ----------------------------------------------------------------------------------------------------------------------- */

#define A_FORTUNE       10000

static uint32_t player_at(uint32_t i) { return *VIEW(uint32_t, PLAYERS + 4u * i); }
static struct vehicle *vehicle_at(uint32_t i) { return EDIT(struct vehicle, player_at(i)); }
static int is_left(uint32_t vehicle) { return vehicle && VIEW(struct object, vehicle)->strength; }
static struct profile *profile_at(uint32_t i) { return EDIT(struct profile, swd_profile_of((int32_t)i)); }
static int32_t round_number(void) { return *VIEW(int8_t, ROUND) + 1; }
static uint32_t wins_or_loses(int wins) { return *VIEW(uint32_t, WINS_OR_LOSES + (wins ? 4u : 0u)); }
static int32_t to_fives(int32_t x) { return (x + 2) / 5 * 5; }                 /* All money is a multiple of five. */
static int32_t size_of(int32_t x) { return x < 0 ? -x : x; }
static uint32_t win_for(uint32_t who) { return (uint32_t)++*EDIT(int32_t, WINS + 4u * who); }

/* 0x8C0519E0 */
static void write_how_it_went(kr_ctx *c, uint32_t text, uint32_t vehicle) {
    ENTER(0x8c0519e0u);
    FRAME(20);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t end = text + swd_text_length(c, text);
    int32_t frames = *VIEW(int32_t, FRAMES);
    WRITE(end, HOW_IT_WENT, (uint32_t)(frames / 3600), (uint32_t)(frames / 60 % 60), v->force_hits, v->final_blows, *VIEW(uint32_t, DESTROYED_COUNT));
}
PORT(8c0519e0) { write_how_it_went(c, c->r[4], c->r[5]); }

/* 0x8C051A80: what one is told for so many droids */
static uint32_t grade(kr_ctx *c, int32_t droids) {
    ENTER(0x8c051a80u);
    return droids > 29 ? EXCELLENT : droids > 19 ? GOOD : droids > 9 ? AVERAGE : POOR;
}
PORT(8c051a80) { c->r[0] = grade(c, (int32_t)c->r[4]); }

/* 0x8C051860 */
void swd_write_bets(kr_ctx *c, uint32_t text, uint32_t done) {
    ENTER(0x8c051860u);
    FRAME(48);
    const int32_t *odds = kr_port_view(ODDS, 8), *bets = kr_port_view(BETS, 8), *wins = kr_port_view(WINS, 8), *losses = kr_port_view(LOSSES, 8);
    const int32_t *money = kr_port_view(MONEY, 8);
    uint32_t one = swd_name_of(c, player_at(0)), other = MODE == HIGH_STAKES ? THE_COMPUTER : swd_name_of(c, player_at(1));
    int32_t for_one = to_fives(swd_quotient(c, bets[0] * odds[1], odds[0]));        /* what they would win */
    int32_t for_other = to_fives(swd_quotient(c, bets[1] * odds[0], odds[1]));
    uint32_t less = done & 1u ? ' ' : '<', more = done & 1u ? ' ' : '>', other_less = done & 2u ? ' ' : '<', other_more = done & 2u ? ' ' : '>';
    WRITE(text, BETS_PAGE, (uint32_t)round_number(), one, other, (uint32_t)odds[0], (uint32_t)odds[1], (uint32_t)wins[0], (uint32_t)losses[0],
          (uint32_t)wins[1], (uint32_t)losses[1], (uint32_t)money[0], (uint32_t)money[1], less, (uint32_t)bets[0], more, other_less,
          (uint32_t)bets[1], other_more, (uint32_t)for_one, (uint32_t)for_other);
}
PORT(8c051860) { swd_write_bets(c, c->r[4], c->r[5]); }

/* ---- each kind of match -------------------------------------------------------------------------------------------------------------- */

/* They write their part of the page and say who has won. `last` is what one can press then. */
struct outcome { uint32_t who, last; };

/* A tournament has four rounds. Repairs cost up to 500, by how much of the vehicle is gone, and a round that is lost costs 500 and
 * comes once more. Who has 10,000 at the end can have a new vehicle: for each two of the first six that have both won one, the
 * seventh, eighth or ninth. These three together bring the tenth, and that one the last three. */
static uint32_t vehicle_to_earn(uint32_t vehicle, const uint8_t *known) {
    enum { HAS_WON_ONE = 3 };
    uint32_t earned;
    if (vehicle < 6) {
        earned = known[vehicle ^ 1u] >= HAS_WON_ONE ? 6u + vehicle / 2u : 0;
    } else if (vehicle < 9) {
        uint32_t a = vehicle == 6 ? 8 : 6, b = vehicle == 7 ? 8 : 7;
        earned = known[a] >= HAS_WON_ONE && known[b] >= HAS_WON_ONE ? 9 : 0;
    } else {
        earned = vehicle == 9 ? 10 : 0;
    }
    return earned && !known[earned] ? earned : 0;
}

static void end_tournament(kr_ctx *c, uint32_t text) {
    uint32_t vehicle = (uint32_t)*VIEW(int8_t, VEHICLE_OF);
    uint8_t *known = profile_at(0)->known;
    uint32_t earned = vehicle_to_earn(vehicle, known);
    if (*VIEW(int32_t, MONEY) < A_FORTUNE) {
        swd_append(c, text, TOO_LITTLE);
        if (earned) swd_append(c, text, NO_NEW_ONE);
        if (known[vehicle] == 1) known[vehicle] = 2;
        return;
    }
    swd_append(c, text, ALL_WON);
    if (earned) {
        uint32_t end = text + swd_text_length(c, text);
        WRITE(end, NEW_ONE, earned > 9 ? SECRET_ONES : swd_contestant(earned)->driver);
        known[earned] = 1;
        if (earned == 10) known[11] = known[12] = 1;
    }
    known[vehicle] = known[vehicle] < 3 ? 3 : known[vehicle] < 255 ? (uint8_t)(known[vehicle] + 1) : 255;
}

static struct outcome tournament(kr_ctx *c, uint32_t text) {
    int32_t *money = EDIT(int32_t, MONEY), before = *money;
    if (!*VIEW(uint8_t, HAS_WON)) {
        int32_t at_first = *VIEW(int32_t, MONEY_BEFORE);
        *money = at_first - 500;
        WRITE(text, ROUND_LOST, (uint32_t)(*VIEW(int8_t, ROUND) + '1'), (uint32_t)at_first, *money < 0 ? MINUS_DOLLARS : DOLLARS, (uint32_t)size_of(*money));
        --*EDIT(int8_t, ROUND);
        if (*money > 0) return (struct outcome){0, TO_REPEAT};
        swd_append(c, text, NOTHING_LEFT);
        return (struct outcome){0, TO_GO_ON};
    }
    const struct object *one = VIEW(struct object, player_at(0));
    int32_t full = one->full_strength, lost = full - one->strength;
    if (MODE == TOURNAMENT_TOGETHER) {
        const struct object *other = VIEW(struct object, player_at(1));
        full += other->full_strength;
        lost += other->full_strength - other->strength;
    }
    int32_t repair = to_fives(swd_quotient(c, lost * 500, full));
    if (repair > *money) repair = *money;
    *money -= repair;
    WRITE(text, ROUND_WON, (uint32_t)(*VIEW(int8_t, ROUND) + '1'), (uint32_t)before, (uint32_t)repair, (uint32_t)*money);
    if (*VIEW(int8_t, ROUND) <= 2) return (struct outcome){0, TO_GO_ON_OR_NOT};
    end_tournament(c, text);
    return (struct outcome){0, TO_GO_ON};
}

static struct outcome battle(kr_ctx *c, uint32_t text) {
    int won = *VIEW(uint8_t, HAS_WON) != 0;
    win_for(won ? 0 : 1);
    if (won) profile_at(0)->won++;
    else profile_at(0)->lost++;
    uint32_t name = swd_name_of(c, player_at(0));
    WRITE(text, BATTLE_ENDS, (uint32_t)round_number(), name, *VIEW(uint32_t, WINS_OR_LOSES + 4u * *VIEW(uint8_t, HAS_WON)));
    write_how_it_went(c, text, player_at(0));
    uint32_t end = text + swd_text_length(c, text);
    name = swd_name_of(c, player_at(0));
    WRITE(end, AGAINST_OTHERS, name, *VIEW(uint32_t, WINS), *VIEW(uint32_t, WINS + 4u));
    return (struct outcome){0, TO_RESTART};
}

static struct outcome high_stakes(kr_ctx *c, uint32_t text) {
    uint32_t one = player_at(0), who;
    uint32_t other = MODE == HIGH_STAKES ? swd_nearest_enemy(c, &VIEW(struct object, one)->place, -1) : player_at(1);
    int32_t *money = kr_port_edit(MONEY, 8), before[2] = {money[0], money[1]};
    const int32_t *bets = kr_port_view(BETS, 8), *odds = kr_port_view(ODDS, 8);
    if (MODE == HIGH_STAKES) {
        who = !*VIEW(uint8_t, HAS_WON);
        if (who) profile_at(0)->lost++;
        else profile_at(0)->won++;
    } else {
        who = !VIEW(struct object, one)->strength;
        *EDIT(uint8_t, HAS_WON) = 1;
        profile_at(who)->won++;
        profile_at(who ^ 1u)->lost++;
    }
    if (who) {
        money[0] -= bets[0];
        money[1] += to_fives(swd_quotient(c, bets[1] * odds[0], odds[1]));
    } else {
        money[0] += to_fives(swd_quotient(c, bets[0] * odds[1], odds[0]));
        money[1] -= bets[1];
    }
    uint32_t name = swd_name_of(c, one), other_name = MODE == HIGH_STAKES ? THE_COMPUTER : swd_name_of(c, other);
    WRITE(text, STAKES_END, (uint32_t)round_number(), name, other_name, wins_or_loses(!who), wins_or_loses((int)who), (uint32_t)before[0],
          (uint32_t)before[1], who ? LOSES_MONEY : WINS_MONEY, who ? '-' : ' ', (uint32_t)size_of(money[0] - before[0]),
          who ? WINS_MONEY : LOSES_MONEY, who ? ' ' : '-', (uint32_t)size_of(money[1] - before[1]), (uint32_t)money[0], (uint32_t)money[1]);
    if (money[0] >= A_FORTUNE || money[1] >= A_FORTUNE) {
        swd_append(c, text, STAKES_WON);
        if (!who || MODE == HIGH_STAKES_OF_TWO) profile_at(who)->money += money[who];
        return (struct outcome){who, TO_GO_ON};
    }
    if (money[0] > 0 && money[1] > 0) return (struct outcome){who, TO_GO_ON_OR_NOT};
    swd_append(c, text, STAKES_LOST);
    return (struct outcome){who, TO_GO_ON};
}

static struct outcome duel(kr_ctx *c, uint32_t text) {
    uint32_t who = !VIEW(struct object, player_at(0))->strength;
    *EDIT(uint8_t, HAS_WON) = 1;
    win_for(who);
    profile_at(who)->won++;
    profile_at(who ^ 1u)->lost++;
    uint32_t one = swd_name_of(c, player_at(0)), other = swd_name_of(c, player_at(1));
    int32_t frames = *VIEW(int32_t, FRAMES);
    const struct vehicle *v = vehicle_at(0), *w = vehicle_at(1);
    WRITE(text, DUEL_ENDS, (uint32_t)round_number(), one, other, wins_or_loses(!who), wins_or_loses((int)who), (uint32_t)(frames / 3600),
          (uint32_t)(frames / 60 % 60), v->force_hits, w->force_hits, v->final_blows, w->final_blows);
    uint32_t end = text + swd_text_length(c, text);
    one = swd_name_of(c, player_at(0));
    other = swd_name_of(c, player_at(1));
    WRITE(end, DUELS, one, other, *VIEW(uint32_t, WINS), *VIEW(uint32_t, WINS + 4u));
    return (struct outcome){who, TO_RESTART};
}

static struct outcome together(kr_ctx *c, uint32_t text) {
    int won = *VIEW(uint8_t, HAS_WON) != 0;
    win_for(won ? 0 : 1);
    vehicle_at(0)->final_blows = (uint8_t)(vehicle_at(0)->final_blows + vehicle_at(1)->final_blows);
    vehicle_at(0)->force_hits = (uint8_t)(vehicle_at(0)->force_hits + vehicle_at(1)->force_hits);
    for (uint32_t i = 0; i < 2; i++) {
        if (won) profile_at(i)->won++;
        else profile_at(i)->lost++;
    }
    uint32_t one = swd_name_of(c, player_at(0)), other = swd_name_of(c, player_at(1));
    WRITE(text, TOGETHER_ENDS, (uint32_t)round_number(), one, other, won ? TOGETHER_WIN : TOGETHER_LOSE);
    write_how_it_went(c, text, player_at(0));
    uint32_t end = text + swd_text_length(c, text);
    WRITE(end, TOGETHER_SO_FAR, *VIEW(uint32_t, WINS), *VIEW(uint32_t, WINS + 4u));
    return (struct outcome){0, TO_RESTART};
}

static void count_hunt(uint32_t player, uint32_t droids) {
    struct profile *p = profile_at(player);
    p->hunts++;
    p->droids = (uint16_t)(p->droids + droids);
}

static struct outcome hunt(kr_ctx *c, uint32_t text) {
    uint32_t droids = vehicle_at(0)->final_blows, name = swd_name_of(c, player_at(0)), how_good = grade(c, (int32_t)droids);
    WRITE(text, HUNT_ENDS, (uint32_t)round_number(), name, droids, how_good);
    count_hunt(0, droids);
    *EDIT(uint8_t, HAS_WON) = droids > 10;
    return (struct outcome){0, TO_RESTART};
}

/* Who is destroyed loses, and otherwise who has fewer droids. If they have the same it is who has more left of the vehicle, but
 * the wrong way round: the other one is said to win. */
static struct outcome hunt_of_two(kr_ctx *c, uint32_t text) {
    const struct object *one = VIEW(struct object, player_at(0)), *other = VIEW(struct object, player_at(1));
    uint32_t droids = vehicle_at(0)->final_blows, others = vehicle_at(1)->final_blows, who;
    if (!one->strength) who = 1;
    else if (!other->strength) who = 0;
    else if (droids != others) who = others > droids;
    else who = other->full_strength - other->strength > one->full_strength - one->strength;
    *EDIT(uint8_t, HAS_WON) = 1;
    win_for(who);
    uint32_t name = swd_name_of(c, player_at(0)), other_name = swd_name_of(c, player_at(1));
    uint32_t how_good = grade(c, (int32_t)droids), other_good = grade(c, (int32_t)others);
    WRITE(text, HUNT_OF_TWO_ENDS, (uint32_t)round_number(), name, other_name, wins_or_loses(!who), wins_or_loses((int)who), droids, others,
          how_good, other_good);
    count_hunt(0, droids);
    count_hunt(1, others);
    return (struct outcome){who, TO_RESTART};
}

static struct outcome each_for_himself(kr_ctx *c, uint32_t text) {
    uint32_t who = 0;
    if (!is_left(player_at(0))) {
        for (who = 1; !is_left(player_at(who));) {
            SPEND(player_at(who) ? 16 : 10);
            if (++who > 3) break;
        }
    }
    if (who < 4) {
        *EDIT(uint8_t, HAS_WON) = 1;
        win_for(who);
        WRITE(text, ONE_WINS, '1' + who);
        write_how_it_went(c, text, player_at(who));
    } else {
        swd_print(c, text, NOBODY_WINS, 0, NULL);
    }
    uint32_t end = text + swd_text_length(c, text);
    const uint32_t *wins = kr_port_view(WINS, 16);
    WRITE(end, FOUR_SO_FAR, wins[0], wins[1], wins[2], wins[3]);
    return (struct outcome){who, TO_RESTART};
}

static struct outcome teams(kr_ctx *c, uint32_t text) {
    uint32_t team = is_left(player_at(2)) || is_left(player_at(3)), first = 2u * team;
    win_for(team);
    if (player_at(first) && player_at(first + 1u))
        vehicle_at(first)->final_blows = (uint8_t)(vehicle_at(first)->final_blows + vehicle_at(first + 1u)->final_blows);
    WRITE(text, TEAM_WINS, '1' + team);
    uint32_t who = first + !player_at(first);
    write_how_it_went(c, text, player_at(who));
    uint32_t end = text + swd_text_length(c, text);
    WRITE(end, TEAMS_SO_FAR, *VIEW(uint32_t, WINS), *VIEW(uint32_t, WINS + 4u));
    return (struct outcome){who, TO_RESTART};
}

static struct outcome all_against_one(kr_ctx *c, uint32_t text) {
    uint32_t who = !is_left(player_at(0));
    win_for(who);
    *EDIT(uint8_t, HAS_WON) = !who;
    if (who) {
        while (!player_at(who)) {
            if (who > 1) SPEND(5);
            who++;
        }
        for (uint32_t i = who + 1u; i < 4; i++) {
            if (i > who + 1u) SPEND(15);
            if (player_at(i)) vehicle_at(who)->final_blows = (uint8_t)(vehicle_at(who)->final_blows + vehicle_at(i)->final_blows);
        }
    }
    WRITE(text, SIDE_WINS, who ? OTHERS_WIN : FIRST_WINS);
    write_how_it_went(c, text, player_at(who));
    uint32_t end = text + swd_text_length(c, text);
    WRITE(end, SIDES_SO_FAR, *VIEW(uint32_t, WINS), *VIEW(uint32_t, WINS + 4u));
    return (struct outcome){0, TO_RESTART};
}

/* ---- all of them ---------------------------------------------------------------------------------------------------------------------- */

/* 0x8C051AE0 */
void swd_write_results(kr_ctx *c, uint32_t text) {
    ENTER(0x8c051ae0u);
    FRAME(60);
    *EDIT(int8_t, COMES_NEXT) = SAME_MATCH_AGAIN;
    struct outcome o = {0, TO_RESTART};
    switch (MODE) {
    case TOURNAMENT_TOGETHER: vehicle_at(0)->final_blows = (uint8_t)(vehicle_at(0)->final_blows + vehicle_at(1)->final_blows);   /* and: */
        /* fall through */
    case TOURNAMENT: o = tournament(c, text); break;
    case BATTLE: case BATTLE_TOO: o = battle(c, text); break;
    case HIGH_STAKES: case HIGH_STAKES_OF_TWO: o = high_stakes(c, text); break;
    case HUNT: o = hunt(c, text); break;
    case DUEL: o = duel(c, text); break;
    case TOGETHER: o = together(c, text); break;
    case HUNT_OF_TWO: o = hunt_of_two(c, text); break;
    case EACH_FOR_HIMSELF: o = each_for_himself(c, text); break;
    case TEAMS_OF_TWO: o = teams(c, text); break;
    case ALL_AGAINST_ONE: o = all_against_one(c, text); break;
    }
    if (o.last == TO_GO_ON) *EDIT(int8_t, COMES_NEXT) = THE_MENUS;
    swd_append(c, text, o.last);
    uint8_t *has_won = EDIT(uint8_t, HAS_WON);
    *has_won = (uint8_t)(*has_won ? o.who | 128u : o.who);
    ++*EDIT(int8_t, ROUND);
}
PORT(8c051ae0) { swd_write_results(c, c->r[4]); }
