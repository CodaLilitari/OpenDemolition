/* OpenDemolition's port: the players' profiles, and what a match in the menus begins with: who takes part, and where.
 *
 * There are thirteen vehicles. Six are there from the start, and others for whoever wins tournaments. The last three, from
 * number 10 on, are for what they are worth: nobody meets them before.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "menus.h"

#include <string.h>

#define VEHICLES 13
enum { THE_LAST_THREE = 7u << 10 };                 /* one bit for each vehicle */

static struct profile *profile_at(uint32_t number) { return EDIT(struct profile, PROFILES + 36u * number); }
static int32_t any_vehicle(kr_ctx *c) { return swd_random(c) * VEHICLES / 32768; }

/* 0x8C05F580: a new one */
void swd_clear_profile(kr_ctx *c, uint32_t number) {
    ENTER(0x8c05f580u);
    struct profile *p = profile_at(number);
    memset(p, 0, sizeof *p);
    p->difficulty = p->damage = 1;
    for (int i = 0; i < 6; i++) {
        if (i) SPEND(4);
        p->known[i] = 1;
    }
}
PORT(8c05f580) { swd_clear_profile(c, c->r[4]); }

/* 0x8C05F320: is there a vehicle that cannot be chosen? Nobody wants to know. */
static uint32_t is_any_unknown(kr_ctx *c, uint32_t number) {
    ENTER(0x8c05f320u);
    uint32_t unknown = 0;
    for (int i = 0; i < VEHICLES; i++) {
        if (i) SPEND(6);
        unknown |= !profile_at(number)->known[i];
    }
    return unknown;
}
PORT(8c05f320) { c->r[0] = is_any_unknown(c, c->r[4]); }

/* 0x8C05F360: which of the last three */
uint32_t swd_unknown_vehicles(kr_ctx *c, uint32_t number) {
    ENTER(0x8c05f360u);
    uint32_t unknown = 0;
    for (uint32_t i = 10; i < VEHICLES; i++) {
        if (i > 10) SPEND(9);
        if (!profile_at(number)->known[i]) unknown |= 1u << i;
    }
    return unknown;
}
PORT(8c05f360) { c->r[0] = swd_unknown_vehicles(c, c->r[4]); }

/* 0x8C05F600: a player's name in brackets */
#define NAMES_OF_PLAYERS 0x8C0E7BD0u                /* uint32_t[4]: texts, as long as they have none of their own */
#define IN_BRACKETS      0x8C0DB594u                /* "[%s]" */
#define NAME_ROOM        0x8C0EC9ACu
uint32_t swd_name_of_player(kr_ctx *c, uint32_t player) {
    ENTER(0x8c05f600u);
    FRAME(8);
    uint32_t profile = swd_profile_of((int32_t)player);
    swd_print(c, NAME_ROOM, IN_BRACKETS, 1, (uint32_t[]){*VIEW(char, profile) ? profile : *VIEW(uint32_t, NAMES_OF_PLAYERS + 4u * player)});
    return NAME_ROOM;
}
PORT(8c05f600) { c->r[0] = swd_name_of_player(c, c->r[4]); }

/* All of them, as when the game has just begun: nobody has chosen anything. */
void swd_begin_profiles(kr_ctx *c) {
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(5);
        swd_clear_profile(c, i);
    }
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(5);
        *EDIT(uint8_t, PROFILE_OF + i) = (uint8_t)i;
    }
    is_any_unknown(c, *VIEW(uint8_t, PROFILE_OF));
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(4);
        *EDIT(int8_t, VEHICLE_OF + i) = -1;
    }
}

/* ---- a match's setting ------------------------------------------------------------------------------------------------------------ */

#define OF_COMPUTER 0x8C214440u                     /* uint8_t[6]: if each of the others is really there */

/* 0x8C051420 */
void swd_keep_setting(kr_ctx *c, uint32_t to) {
    ENTER(0x8c051420u);
    struct setting *s = EDIT(struct setting, to);
    s->mode = MODE;
    s->arena = *VIEW(int8_t, ARENA_NUMBER);
    s->views = (uint8_t)*VIEW(uint32_t, VIEW_COUNT);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(5);
        s->vehicles[i] = *VIEW(int8_t, VEHICLE_OF + i);
    }
    for (uint32_t i = 0; i < 6; i++) {
        if (i) SPEND(5);
        s->is_there[i] = *VIEW(uint8_t, OF_COMPUTER + i);
    }
}
PORT(8c051420) { swd_keep_setting(c, c->r[4]); }

/* 0x8C051480 */
void swd_take_setting(kr_ctx *c, uint32_t from) {
    ENTER(0x8c051480u);
    const struct setting *s = VIEW(struct setting, from);
    *EDIT(int8_t, ITS_MODE) = s->mode;
    *EDIT(int8_t, ARENA_NUMBER) = s->arena;
    *EDIT(uint32_t, VIEW_COUNT) = s->views;
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(5);
        *EDIT(int8_t, VEHICLE_OF + i) = s->vehicles[i];
    }
    for (uint32_t i = 0; i < 6; i++) {
        if (i) SPEND(5);
        *EDIT(uint8_t, OF_COMPUTER + i) = s->is_there[i];
    }
}
PORT(8c051480) { swd_take_setting(c, c->r[4]); }

/* 0x8C05F260: so many of the computer's, any but those whose bits are set */
void swd_choose_others(kr_ctx *c, struct setting *s, int32_t count, uint32_t taken) {
    ENTER(0x8c05f260u);
    FRAME(40);
    for (int32_t i = 0; i < 6; i++) {
        if (i) SPEND(57);
        int8_t *vehicle = &s->vehicles[2 + i];
        s->is_there[i] = count > i;
        *vehicle = -1;
        if (count <= i) continue;
        int32_t which;
        while (taken & 1u << (which = any_vehicle(c))) SPEND(14);
        *vehicle = (int8_t)which;
        taken |= 1u << which;
    }
}
PORT(8c05f260) { swd_choose_others(c, EDIT(struct setting, c->r[4]), (int32_t)c->r[5], c->r[6]); }

/* 0x8C05F3A0: a tournament: four arenas, and one of the computer's vehicles more in each. It is always the same one for the same
 * vehicle, until that has won it. Whoever wins with one of the first ten for the first or second time gets another vehicle, which
 * he then meets at the end. */
#define PLAN   0x8C20C190u                          /* int8_t[]: the arenas, then who else takes part: one in the first round, two in */
#define OTHERS (PLAN + 4u)                          /* the second and so on */
#define AT_THE_END 0x8C0E7BC4u                      /* int8_t[10]: who that is */
enum { NOT_YET = 1u << 3 | 1u << 7 };               /* two arenas that one does not get to before that: a bit for each */
void swd_plan_tournament(kr_ctx *c, uint32_t vehicle, uint32_t together) {
    ENTER(0x8c05f3a0u);
    FRAME(44);
    uint32_t known = VIEW(struct profile, swd_profile_of(0))->known[vehicle], taken = 1u << vehicle;
    int32_t at_end = vehicle <= 9 && known <= 2 ? *VIEW(int8_t, AT_THE_END + vehicle) : 0;
    if (at_end) {
        taken |= THE_LAST_THREE;
        if (!(taken >> at_end & 1u)) taken = (taken | 1u << at_end) & ~(1u << 10);
    }
    uint32_t been = 0;
    if (known <= 2) {
        been = NOT_YET;
        known = 1;
    }
    swd_seed(c, vehicle * 0x11111111u ^ known * 0x1010101u ^ 0x31415926u);
    uint32_t others = OTHERS;
    for (uint32_t round = 0; round < 4; round++) {
        if (round) SPEND(102);
        int32_t so_many = (int32_t)round + 1 - (round == 3 ? (together != 0) + (at_end != 0) : 0), arena;
        while (been & 1u << (arena = swd_random(c) / 4096)) SPEND(21);
        *EDIT(int8_t, PLAN + round) = (int8_t)arena;
        been |= 1u << arena;
        for (int32_t i = 0; i < so_many; i++) {
            if (i) SPEND(38);
            int32_t which;
            while (taken & 1u << (which = any_vehicle(c))) SPEND(24);
            *EDIT(int8_t, others++) = (int8_t)which;
            taken |= 1u << which;
        }
    }
    if (at_end) *EDIT(int8_t, others++) = (int8_t)at_end;
    if (together) *EDIT(int8_t, others) = -1;
}
PORT(8c05f3a0) { swd_plan_tournament(c, c->r[4], c->r[5]); }

/* 0x8C05F1E0: names that are something else: from 8 on, or -1. They are scrambled, so that nobody finds them in the file. */
#define SECRETS 0x8C0E88C4u                         /* uint8_t[][10] */
int32_t swd_secret_name(kr_ctx *c, uint32_t name) {
    ENTER(0x8c05f1e0u);
    FRAME(32);
    uint8_t *scrambled = kr_port_edit(IN_FRAME(0), 10);
    uint8_t key = 123;
    for (uint32_t i = 0; i < 10; i++) {
        if (i) SPEND(15);
        int8_t letter = *VIEW(int8_t, name + i);
        key = (uint8_t)(key * 43 + 67);
        scrambled[i] = (uint8_t)((letter ? letter + 64 : 95) ^ key);
    }
    int32_t which = 8;
    for (uint32_t secret = SECRETS; *VIEW(uint8_t, secret); secret += 10u, which++) {
        SPEND(13);
        if (swd_same_bytes(c, secret, IN_FRAME(0), 10)) return which;
    }
    return -1;
}
PORT(8c05f1e0) { c->r[0] = (uint32_t)swd_secret_name(c, c->r[4]); }
