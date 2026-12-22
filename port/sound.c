/* OpenDemolition's port: sounds.
 *
 * The sound chip has 64 voices, and a driver of the console's maker on its own CPU serves them. What is here decides which
 * sounds get one: the game may have 254 going on, each with a place, and once a frame each is told how loud it is where the
 * players are and from which side it comes.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "objects.h"
#include "sound.h"

#include <stddef.h>

/* ---- the driver's side ------------------------------------------------------------------------------------------------------- */

struct port {                                       /* what the driver knows of a sound */
    uint32_t rate;                                  /* as its chip has it */
    uint32_t unknown;
    uint32_t volume, side;                          /* 0 to 127, both */
    uint32_t unknown_too[4];
    uint32_t loops, from, to;                       /* whether it begins again at its end, and between where and where */
    uint32_t voice;
    uint32_t unknown_30, kind, is_open, unknown_3c;
};
_Static_assert(sizeof(struct port) == 64 && offsetof(struct port, is_open) == 0x38, "what the driver knows of a sound");
enum { VOICES_OF_CHIP = 64 };

#define STATES      0x8C203A20u                     /* int8_t[64]: of the chip's voices */
enum { PLAYS = 1, PLAYS_ON = 2 };                   /* the second if it loops: then the driver does not say that it is over */
#define LOUDNESS    0x8C202890u                     /* uint8_t[128]: the driver's volumes, evenly louder for the ear */
#define NOT_STOPPED 0x8C0E568Cu                     /* int32_t: so many the driver could not stop yet, */
#define TO_STOP     0x8C202914u                     /* and struct port[64] of them */

static void tell(kr_ctx *c, uint32_t routine, uint32_t port, uint32_t what) {
    c->r[4] = port;
    c->r[5] = what;
    kr_port_call(c, routine);
}
static void set_driver_volume(kr_ctx *c, uint32_t port, uint32_t volume) { tell(c, 0x8C0D5876u, port, volume); }
static void set_driver_rate(kr_ctx *c, uint32_t port, uint32_t rate) { tell(c, 0x8C0D57F0u, port, rate); }
static uint32_t voice_of(kr_ctx *c, uint32_t port) {
    uint32_t voice = 0;
    WITH_ROOM(room, 4) {
        tell(c, 0x8C0D5786u, port, room);
        voice = *VIEW(uint32_t, room);
    }
    return voice;
}
static int stop_now(kr_ctx *c, uint32_t port) {
    c->r[4] = port;
    CALL(0x8C0D59C4u);
    return c->r[0] != 0;
}

/* 0x8C05B420: the driver calls this at the end of a sound, with the number of its voice. */
PORT(8c05b420) {
    ENTER(0x8c05b420u);
    uint32_t state = STATES + c->r[4];
    if (!(*VIEW(uint8_t, state) & PLAYS_ON)) *EDIT(uint8_t, state) = 0;
    c->r[0] = STATES;
}

/* 0x8C05B680. Returns 0 if it is over, else -1. */
static int stop_port(kr_ctx *c, uint32_t at) {
    ENTER(0x8c05b680u);
    struct port *p = EDIT(struct port, at);
    uint32_t loops = p->loops;
    uint32_t before = swd_block(c);
    p->loops = 0;
    uint32_t voice = voice_of(c, at);
    if (voice < VOICES_OF_CHIP) *EDIT(uint8_t, STATES + voice) &= (uint8_t)~PLAYS_ON;
    swd_unblock(c, before);
    int result = -1;
    if (voice < VOICES_OF_CHIP) {
        if (stop_now(c, at) || !p->is_open) {
            result = 0;
        } else {
            int32_t *count = EDIT(int32_t, NOT_STOPPED);
            int32_t which = *count;
            if (which > VOICES_OF_CHIP) kr_trapa(c, 0u, 0x8C05B6FCu);
            swd_copy_blocks(c, EDIT(struct port, TO_STOP + 64u * (uint32_t)which), p, 4);
            *count = which + 1;
        }
    }
    p->loops = loops;
    return result;
}
PORT(8c05b680) { c->r[0] = (uint32_t)stop_port(c, c->r[4]); }

/* 0x8C05B760 */
static void stop_the_rest(kr_ctx *c) {
    ENTER(0x8c05b760u);
    int32_t *count = EDIT(int32_t, NOT_STOPPED);
    while (*count) {
        if (!stop_now(c, TO_STOP + 64u * (uint32_t)(*count - 1))) return;
        if (--*count) SPEND(11);
    }
}
PORT(8c05b760) { stop_the_rest(c); }

/* The game's own macro, which works out what it is given up to twice */
static uint32_t at_most_127(kr_ctx *c, float much) {
    uint32_t n = swd_unsigned(c, much);
    if (n > 127) return 127;
    return n ? swd_unsigned(c, much) : 0;
}
static uint32_t side_of(kr_ctx *c, float balance) {
    uint32_t side = swd_unsigned(c, 128.0f * balance);
    return side > 127 ? 127 : side;
}

/* 0x8C05B7C0: `balance` is 0 on the left and 1 on the right. */
static void set_port(kr_ctx *c, uint32_t at, float volume, float balance) {
    ENTER(0x8c05b7c0u);
    uint32_t loud = at_most_127(c, volume * 127.0f);
    tell(c, 0x8C0D58C8u, at, side_of(c, balance));
    set_driver_volume(c, at, *VIEW(uint8_t, LOUDNESS + loud));
}
PORT(8c05b7c0) { set_port(c, c->r[4], kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C05B880: returns the number of its voice, or -1. */
static int32_t start_port(kr_ctx *c, uint32_t at, uint32_t rate, float volume, float balance) {
    ENTER(0x8c05b880u);
    struct port *p = EDIT(struct port, at);
    uint32_t loud = at_most_127(c, volume * 127.0f), side = side_of(c, balance);
    c->r[4] = at;
    CALL(0x8C0D56B4u);                              /* looks for a free voice */
    if (!c->r[0]) {
        kr_trapa(c, 0u, 0x8C05B902u);
        return -1;
    }
    uint32_t voice = voice_of(c, at);
    tell(c, 0x8C0D5954u, at, 0x8C05B420u);          /* what it calls at the end */
    p->volume = *VIEW(uint8_t, LOUDNESS + loud);
    p->side = side;
    p->rate = rate;
    c->r[4] = at;
    CALL(0x8C0D5BC0u);
    uint8_t *state = EDIT(uint8_t, STATES + voice);
    if (!c->r[0]) {
        CALL(0x8C0D4300u);                          /* what was wrong; nobody reads it */
        p->voice = voice;
        c->r[4] = at;
        CALL(0x8C0D5482u);
        *state &= (uint8_t)~PLAYS;
        return -1;
    }
    if (p->loops) *state |= PLAYS_ON;
    *state |= PLAYS;
    return (int32_t)voice;
}
PORT(8c05b880) { c->r[0] = (uint32_t)start_port(c, c->r[4], c->r[5], kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C05BEE0: fills in what a kit says about one of its sounds. */
static int describe(kr_ctx *c, uint32_t sounds, uint32_t which, uint32_t at) {
    ENTER(0x8c05bee0u);
    int found = 0;
    WITH_ROOM(room, 64) {
        c->r[4] = sounds;
        c->r[5] = which;
        c->r[6] = room;
        CALL(0x8C0D5524u);
        found = c->r[0] != 0;
        if (found) {
            const struct port *said = VIEW(struct port, room);
            struct port *p = EDIT(struct port, at);
            p->rate = said->rate;
            p->unknown = said->unknown;
            p->loops = said->loops;
            p->from = said->from;
            p->to = said->to;
            p->kind = said->kind;
        } else {
            kr_trapa(c, 0u, 0x8C05BF0Eu);
        }
    }
    return found;
}
PORT(8c05bee0) { c->r[0] = (uint32_t)describe(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the game's side ------------------------------------------------------------------------------------------------------------- */

struct sound {
    uint32_t next;
    uint16_t how;                                   /* as in sound.h, and three more */
    int8_t voice;                                   /* of the chip, or -1 */
    uint8_t waits;                                  /* for so many ticks */
    uint32_t rate, rate_now;                        /* samples a second: as recorded, and with its pitch */
    float volume, volume_before;                    /* and that from before a pause */
    uint32_t unused;
    struct port port;
    uint32_t place;                                 /* vector, or 0 if it is everywhere: usually the next one */
    vector own_place;
    float distance;                                 /* a frame ago */
};
_Static_assert(sizeof(struct sound) == 112 && offsetof(struct sound, place) == 0x5C, "a sound");
enum { AGAIN = 0x2000, HAS_VOICE = 0x4000, WANTED = 0x8000 };
#define ALL_SOUNDS   0x8C1FA540u                    /* struct sound[254]: those that are not used, */
#define FREE_SOUNDS  0x8C203914u                    /* the first of them, */
#define GOING_ON     0x8C0E5640u                    /* and of the others */
#define PORT_OF(at) ((at) + (uint32_t)offsetof(struct sound, port))
static uint32_t sound_of(uint32_t number) { return ALL_SOUNDS + 112u * (number - 1u); }
static uint32_t number_of(uint32_t at) { return (at - ALL_SOUNDS) / 112u + 1u; }

#define HOW_IT_IS    0x8C203A18u                    /* uint32_t */
enum { STEREO = 1, JUMPED = 2, ALL_CHANGED = 4 };   /* the second when somebody looks from another place than before */
#define EFFECTS      0x8C0E5634u                    /* float: how loud all of this is */

/* 0x8C05BD40 */
static uint32_t take_sound(kr_ctx *c) {
    ENTER(0x8c05bd40u);
    uint32_t at = *VIEW(uint32_t, FREE_SOUNDS);
    if (at) {
        *EDIT(uint32_t, FREE_SOUNDS) = VIEW(struct sound, at)->next;
        EDIT(struct sound, at)->next = *VIEW(uint32_t, GOING_ON);
        *EDIT(uint32_t, GOING_ON) = at;
    }
    return at;
}
PORT(8c05bd40) { c->r[0] = take_sound(c); }

/* 0x8C05BD60 */
#define EAR 0x8C20BFA4u                             /* vector: where one listens from, if there is one view */
static void begin(kr_ctx *c, uint32_t at, uint32_t how, uint32_t place) {
    ENTER(0x8c05bd60u);
    struct sound *s = EDIT(struct sound, at);
    s->how = (uint16_t)(how | WANTED);
    s->waits = (uint8_t)(how >> 16);
    tell(c, 0x8C0D56EAu, PORT_OF(at), at + (uint32_t)offsetof(struct sound, rate));
    if (how & A_LITTLE_OFF) {
        int32_t random = swd_random(c);
        s->rate = swd_unsigned(c, (float)s->rate * ((float)random * 7.62939453125e-06f + 0.875f));
    }
    s->rate_now = s->rate;
    if (place && !(how & FOLLOWS)) {
        s->own_place = *VIEW(vector, place);
        s->place = at + (uint32_t)offsetof(struct sound, own_place);
    } else {
        s->place = place;
    }
    if (how & RISES_AND_FALLS) s->distance = swd_distance(c, VIEW(vector, s->place), VIEW(vector, EAR));
}
PORT(8c05bd60) { begin(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C05BE40 */
uint32_t swd_keep_sound(kr_ctx *c) {
    ENTER(0x8c05be40u);
    uint32_t at = take_sound(c);
    if (!at) return 0;
    struct sound *s = EDIT(struct sound, at);
    s->how = KEPT;
    s->volume = *VIEW(float, EFFECTS);
    return number_of(at);
}
PORT(8c05be40) { c->r[0] = swd_keep_sound(c); }

/* 0x8C05BEA0 */
int swd_plays(kr_ctx *c, uint32_t number) {
    ENTER(0x8c05bea0u);
    return number && VIEW(struct sound, sound_of(number))->how & HAS_VOICE;
}
PORT(8c05bea0) { c->r[0] = swd_plays(c, c->r[4]) ? 1 : 0; }

/* 0x8C05BF20 */
void swd_play_on(kr_ctx *c, uint32_t number, uint32_t sounds, uint32_t which, uint32_t how, uint32_t place) {
    ENTER(0x8c05bf20u);
    if (!number) return;
    uint32_t at = sound_of(number);
    uint16_t before = VIEW(struct sound, at)->how;
    if (!(before & (WANTED | KEPT))) return;
    if (!describe(c, sounds, which, PORT_OF(at))) {
        kr_trapa(c, 0u, 0x8C05BF60u);
        return;
    }
    begin(c, at, how, place);
    if (before & HAS_VOICE) EDIT(struct sound, at)->how |= HAS_VOICE | AGAIN;
}
PORT(8c05bf20) { swd_play_on(c, c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15])); }

/* 0x8C05BFC0 */
uint32_t swd_play(kr_ctx *c, uint32_t sounds, uint32_t which, uint32_t how, uint32_t place) {
    ENTER(0x8c05bfc0u);
    uint32_t at = take_sound(c);
    if (!at) return 0;
    if (!describe(c, sounds, which, PORT_OF(at))) {
        kr_trapa(c, 0u, 0x8C05BFF4u);
        return 0;
    }
    begin(c, at, how, place);
    EDIT(struct sound, at)->volume = *VIEW(float, EFFECTS);
    return number_of(at);
}
PORT(8c05bfc0) { c->r[0] = swd_play(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05C0C0: the next frame ends it. */
void swd_stop_sound(kr_ctx *c, uint32_t number) {
    ENTER(0x8c05c0c0u);
    if (number) EDIT(struct sound, sound_of(number))->how &= (uint16_t)~(WANTED | KEPT);
}
PORT(8c05c0c0) { swd_stop_sound(c, c->r[4]); }

/* 0x8C05C140 */
void swd_set_pitch(kr_ctx *c, uint32_t number, float pitch) {
    ENTER(0x8c05c140u);
    if (!number) return;
    uint32_t at = sound_of(number);
    struct sound *s = EDIT(struct sound, at);
    s->rate_now = swd_unsigned(c, (float)s->rate * pitch);
    if ((s->how & (HAS_VOICE | RISES_AND_FALLS)) == HAS_VOICE) set_driver_rate(c, PORT_OF(at), s->rate_now);
}
PORT(8c05c140) { swd_set_pitch(c, c->r[4], kr_f(c, 4)); }

/* 0x8C05C1C0 */
void swd_set_volume(kr_ctx *c, uint32_t number, float volume) {
    ENTER(0x8c05c1c0u);
    if (number) EDIT(struct sound, sound_of(number))->volume = *VIEW(float, EFFECTS) * volume;
}
PORT(8c05c1c0) { swd_set_volume(c, c->r[4], kr_f(c, 4)); }

/* 0x8C05C200 */
void swd_set_sound_place(kr_ctx *c, uint32_t number, uint32_t place) {
    ENTER(0x8c05c200u);
    if (!number) return;
    uint32_t at = sound_of(number);
    struct sound *s = EDIT(struct sound, at);
    s->own_place = *VIEW(vector, place);
    s->place = at + (uint32_t)offsetof(struct sound, own_place);
}
PORT(8c05c200) { swd_set_sound_place(c, c->r[4], c->r[5]); }

/* ---- how loud, and from where -------------------------------------------------------------------------------------------------------- */

/* Places as a view has them: x to the right. All of these return how loud, and the balance if that is wanted. */
static float at_most_all(float volume) {
    float most = *VIEW(float, EFFECTS);
    return most > volume ? volume : most;
}

/* 0x8C05C240: from how loud it is on the left and on the right */
static float both_sides(kr_ctx *c, float *balance, float left, float right) {
    ENTER(0x8c05c240u);
    float all = right + left;
    if (balance) *balance = all == 0.0f ? 0.5f : left / all;
    return at_most_all(all);
}

/* 0x8C05C280: from how loud it is for each half of the players */
static float louder(kr_ctx *c, float *balance, float one, float other) {
    ENTER(0x8c05c280u);
    float all = one + other;
    if (balance) *balance = all == 0.0f ? 0.5f : one / all;
    return at_most_all(one > other ? one : other);
}

/* 0x8C05C2C0 and 0x8C05C300: half as loud eight away, a third as loud sixteen away */
static float far_and_wide(kr_ctx *c, const vector *v, float volume) {
    ENTER(0x8c05c2c0u);
    return volume * 8.0f / (swd_length(c, v) + 8.0f);
}
static float far_and_wide_from(kr_ctx *c, const vector *v, float *balance, float volume) {
    ENTER(0x8c05c300u);
    float distance = swd_length(c, v), loud = volume * 8.0f / (distance + 8.0f);
    float right = distance == 0.0f ? 0.0f : v->x / distance;
    return both_sides(c, balance, (1.0f - right) * loud, loud * (right + 1.0f));
}

/* 0x8C05C5C0 and 0x8C05C600: nothing from 32 on */
static float near_by(kr_ctx *c, const vector *v, float volume) {
    ENTER(0x8c05c5c0u);
    float nearness = 32.0f - swd_length(c, v);
    return 0.0f > nearness ? 0.0f : nearness * volume * 0.03125f;
}
static float near_by_from(kr_ctx *c, const vector *v, float *balance, float volume) {
    ENTER(0x8c05c600u);
    float distance = swd_length(c, v);
    if (!(32.0f > distance)) return 0.0f;
    float left = distance == 0.0f ? 0.5f : -v->x / distance;
    if (-0.5f > left) left = -0.5f;
    else if (left > 0.5f) left = 0.5f;
    *balance = left + 0.5f;
    return (32.0f - distance) * volume * 0.03125f;
}
PORT(8c05c240) { kr_setf(c, 0, both_sides(c, c->r[4] ? EDIT(float, c->r[4]) : NULL, kr_f(c, 4), kr_f(c, 5))); }
PORT(8c05c280) { kr_setf(c, 0, louder(c, c->r[4] ? EDIT(float, c->r[4]) : NULL, kr_f(c, 4), kr_f(c, 5))); }
PORT(8c05c2c0) { kr_setf(c, 0, far_and_wide(c, VIEW(vector, c->r[4]), kr_f(c, 4))); }
PORT(8c05c300) { kr_setf(c, 0, far_and_wide_from(c, VIEW(vector, c->r[4]), EDIT(float, c->r[5]), kr_f(c, 4))); }
PORT(8c05c5c0) { kr_setf(c, 0, near_by(c, VIEW(vector, c->r[4]), kr_f(c, 4))); }
PORT(8c05c600) { kr_setf(c, 0, near_by_from(c, VIEW(vector, c->r[4]), EDIT(float, c->r[5]), kr_f(c, 4))); }

/* 0x8C05C360 and 0x8C05C680: for all who listen. With more than one view one half of them is on the left. */
#define VIEW_MATRICES 0x8C20BE74u                   /* matrix[4]: each player's */
struct hearing {
    float (*loud)(kr_ctx *c, const vector *v, float volume);
    float (*loud_from)(kr_ctx *c, const vector *v, float *balance, float volume);
};
static const struct hearing FAR_AND_WIDE = {far_and_wide, far_and_wide_from}, NEAR_BY = {near_by, near_by_from};
static float hear(kr_ctx *c, const struct hearing *h, const vector *place, float *balance, float volume) {
    *balance = 0.5f;
    uint32_t views = *VIEW(uint32_t, VIEW_COUNT);
    int stereo = *VIEW(uint32_t, HOW_IT_IS) & STEREO;
    if (views > 3) return 0.0f;
    vector at[4];
    if (!views) {
        swd_place(c, VIEW(matrix, VIEW_MATRIX), place, at);
        return stereo ? h->loud_from(c, at, balance, volume) : h->loud(c, at, volume);
    }
    uint32_t count = views > 2 ? 4 : 2;
    for (uint32_t i = 0; i < count; i++) swd_place(c, VIEW(matrix, VIEW_MATRICES + 64u * i), place, &at[i]);
    float loud[4] = {0};
    for (uint32_t i = 0; i < count; i++) {
        if (count == 2 || *VIEW(uint32_t, PLAYERS + 4u * i)) loud[i] = h->loud(c, &at[i], volume);
    }
    float one = loud[0] > loud[2] ? loud[0] : loud[2], other = loud[1] > loud[3] ? loud[1] : loud[3];
    return louder(c, stereo ? balance : NULL, count == 2 ? loud[0] : one, count == 2 ? loud[1] : other);
}
static float hear_far_and_wide(kr_ctx *c, const vector *place, float *balance, float volume) {
    ENTER(0x8c05c360u);
    return hear(c, &FAR_AND_WIDE, place, balance, volume);
}
static float hear_near_by(kr_ctx *c, const vector *place, float *balance, float volume) {
    ENTER(0x8c05c680u);
    return hear(c, &NEAR_BY, place, balance, volume);
}
PORT(8c05c360) { kr_setf(c, 0, hear_far_and_wide(c, VIEW(vector, c->r[4]), EDIT(float, c->r[5]), kr_f(c, 4))); }
PORT(8c05c680) { kr_setf(c, 0, hear_near_by(c, VIEW(vector, c->r[4]), EDIT(float, c->r[5]), kr_f(c, 4))); }

/* ---- once a frame ------------------------------------------------------------------------------------------------------------------------ */

#define TOO_QUIET 0.007874015718698502f             /* the least the driver's volumes have, 1 / 127 */

static int start(kr_ctx *c, uint32_t at, struct sound *s, float volume, float balance) {
    s->voice = (int8_t)start_port(c, PORT_OF(at), s->rate_now, volume, balance);
    return s->voice >= 0;
}

/* The pitch of what comes nearer is higher. It takes turns with others: each fourth frame. */
static void change_pitch(kr_ctx *c, uint32_t at, uint32_t time) {
    struct sound *s = EDIT(struct sound, at);
    float distance = swd_distance(c, VIEW(vector, s->place), VIEW(vector, EAR));
    if (!(*VIEW(uint32_t, HOW_IT_IS) & JUMPED) && (*VIEW(uint32_t, FRAMES) & 3u) == ((uint32_t)s->voice & 3u)) {
        float nearer = (s->distance - distance) / (float)time;
        set_driver_rate(c, PORT_OF(at), swd_unsigned(c, (float)s->rate_now * (nearer + 1.71875f) * 0.581818163394928f));
    }
    s->distance = distance;
}

/* Returns 0 if a sound is over and nobody has its number. */
static int serve(kr_ctx *c, uint32_t at, uint32_t time, const uint8_t *playing) {
    struct sound *s = EDIT(struct sound, at);
    uint16_t how = s->how;
    if (how & WANTED) {
        float volume = 0.0f, balance = 0.5f;
        int same = (how & (HAS_VOICE | AGAIN | ONLY_WHILE_HEARD | RISES_AND_FALLS | IS_MOVED | FOLLOWS)) == HAS_VOICE &&
                   !(*VIEW(uint32_t, HOW_IT_IS) & ALL_CHANGED);
        if (!same) {
            if (!s->place) volume = s->volume;
            else if (how & ENDS_AT_32) volume = hear_near_by(c, VIEW(vector, s->place), &balance, s->volume);
            else volume = hear_far_and_wide(c, VIEW(vector, s->place), &balance, s->volume);
        }
        int unheard = how & ONLY_WHILE_HEARD && TOO_QUIET > volume, over = 0;
        if (!(how & HAS_VOICE)) {
            if (unheard) return 1;
            if (s->waits) {
                s->waits = s->waits >= time ? (uint8_t)(s->waits - time) : 0;
                if (s->waits) return 1;
            }
            if (!start(c, at, s, volume, balance)) return (how & (GOES_ON | KEPT)) != 0;
            s->how = how |= HAS_VOICE;
        } else if (how & AGAIN) {
            stop_port(c, PORT_OF(at));
            if (start(c, at, s, volume, balance)) s->how = how &= (uint16_t)~AGAIN;
        } else if (s->voice >= 0 && playing[s->voice] && !unheard) {
            SPEND(33);
        } else {
            over = 1;
        }
        if (!over) {
            if (!same) set_port(c, PORT_OF(at), volume, balance);
            if (how & RISES_AND_FALLS && !*VIEW(uint32_t, VIEW_COUNT)) change_pitch(c, at, time);
            return 1;
        }
        if (!(how & GOES_ON)) how &= (uint16_t)~WANTED;
    }
    /* If the driver stops it at once, `how` still says until the next frame that it has a voice. */
    if (s->voice < 0 || !playing[s->voice] || stop_port(c, PORT_OF(at))) s->how = how &= (uint16_t)~HAS_VOICE;
    return (how & (WANTED | KEPT)) != 0;
}

/* 0x8C05C8E0: `time` is how many ticks it was since the last one. */
PORT(8c05c8e0) {
    ENTER(0x8c05c8e0u);
    uint32_t time = c->r[4], link = GOING_ON;
    uint8_t playing[VOICES_OF_CHIP];                /* before any of this */
    stop_the_rest(c);
    for (uint32_t i = 0; i < VOICES_OF_CHIP; i++) {
        if (i) SPEND(6);
        playing[i] = *VIEW(uint8_t, STATES + i);
    }
    for (uint32_t at = *VIEW(uint32_t, link), next; at; at = next) {
        next = VIEW(struct sound, at)->next;
        if (serve(c, at, time, playing)) {
            link = at;
        } else {
            EDIT(struct sound, at)->next = *VIEW(uint32_t, FREE_SOUNDS);
            *EDIT(uint32_t, FREE_SOUNDS) = at;
            *EDIT(uint32_t, link) = next;
        }
        if (next) SPEND(385);
    }
    *EDIT(uint32_t, HOW_IT_IS) &= ~(uint32_t)JUMPED;
}

/* 0x8C05BD20: the next frame leaves pitches as they are. */
PORT(8c05bd20) {
    ENTER(0x8c05bd20u);
    *EDIT(uint32_t, HOW_IT_IS) |= JUMPED;
}

/* 0x8C05BB40 and 0x8C05BBE0: a pause ends what does not loop, and what does is not heard. */
PORT(8c05bb40) {
    ENTER(0x8c05bb40u);
    for (uint32_t at = *VIEW(uint32_t, GOING_ON); at;) {
        struct sound *s = EDIT(struct sound, at);
        if (s->how & HAS_VOICE) {
            if (s->port.loops) {
                s->volume_before = s->volume;
                s->volume = 0.0f;
                set_driver_volume(c, PORT_OF(at), 0);
            } else {
                stop_port(c, PORT_OF(at));
            }
        }
        at = s->next;
        if (at) SPEND(37);
    }
    *EDIT(uint32_t, HOW_IT_IS) |= ALL_CHANGED;
}
PORT(8c05bbe0) {
    ENTER(0x8c05bbe0u);
    for (uint32_t at = *VIEW(uint32_t, GOING_ON); at;) {
        struct sound *s = EDIT(struct sound, at);
        if (s->how & HAS_VOICE) s->volume = s->volume_before;
        at = s->next;
        if (at) SPEND(12);
    }
    *EDIT(uint32_t, HOW_IT_IS) |= ALL_CHANGED;
}

/* ---- what the options say -------------------------------------------------------------------------------------------------------------------- */

#define ONE_SPEAKER 0x8C0E562Cu                     /* uint8_t */
#define FOR_MUSIC   0x8C0E562Eu                     /* int16_t: volumes up to 16,384, for the music */
#define FOR_EFFECTS 0x8C0E5630u                     /* and for all of the above */
#define NOT_SET_YET 0x8C0E5690u                     /* uint32_t */

/* 0x8C05BA00 */
PORT(8c05ba00) {
    ENTER(0x8c05ba00u);
    FRAME(16);
    int stereo = c->r[4] != 0;
    int32_t music = (int32_t)c->r[5], effects = (int32_t)c->r[6];
    c->r[4] = stereo ? 0 : 63;
    c->r[5] = stereo ? 127 : 63;
    CALL(0x8C0D28ACu);                              /* where the disc's two channels are heard, */
    c->r[4] = c->r[5] = (uint32_t)(music >> 7);
    CALL(0x8C0D2828u);                              /* and how loud */
    *EDIT(int16_t, FOR_EFFECTS) = (int16_t)effects;
    *EDIT(float, EFFECTS) = (float)(int16_t)effects * 6.103888154029846e-05f;
    *EDIT(int16_t, FOR_MUSIC) = (int16_t)music;
    *EDIT(uint8_t, ONE_SPEAKER) = !stereo;
    uint32_t *how = EDIT(uint32_t, HOW_IT_IS), *not_set = EDIT(uint32_t, NOT_SET_YET);
    if (*not_set || (*how & STEREO ? 1 : 0) != stereo) {
        c->r[4] = !stereo;
        CALL(0x8C02C308u);                          /* the same for movies */
        *not_set = 0;
    }
    *how = (*how & ~(uint32_t)STEREO) | ALL_CHANGED | (stereo ? STEREO : 0);
}

/* 0x8C05BAE0: each only if it is wanted */
PORT(8c05bae0) {
    ENTER(0x8c05bae0u);
    if (c->r[4]) *EDIT(uint32_t, c->r[4]) = *VIEW(uint32_t, HOW_IT_IS) & STEREO;
    if (c->r[5]) *EDIT(int32_t, c->r[5]) = *VIEW(int16_t, FOR_MUSIC);
    if (c->r[6]) *EDIT(int32_t, c->r[6]) = *VIEW(int16_t, FOR_EFFECTS);
}
