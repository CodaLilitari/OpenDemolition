/* OpenDemolition's port: the controllers.
 *
 * At every vertical blank all four are read, and the last eight readings are kept in a ring. A frame takes one of them, with
 * which each player's pad is filled the way that player has set the buttons.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "match.h"

/* ---- readings ---------------------------------------------------------------------------------------------------- */

struct reading {                                    /* of one controller, as the library gives it */
    uint32_t kind, can;
    uint32_t held, not_held, pressed, released;     /* The last three are not used. */
    uint16_t right, left;                           /* the triggers, 0 to 255 */
    int16_t x, y;                                   /* the stick, -128 to 127; down is above 0 */
    uint32_t unknown[4];
    uint32_t about;                                 /* The first bit of what is there says that it is a controller. */
};
_Static_assert(sizeof(struct reading) == 52, "a reading");
#define LEFT_IS_PULLED  0x20000u                    /* of `held`: the triggers as buttons */
#define RIGHT_IS_PULLED 0x10000u
#define READINGS     0x8C1B6464u                    /* struct reading[8][4] */
#define NEXT_READING 0x8C0E4C90u                    /* uint32_t: where the next ones go */

/* 0x8C04D740 */
void swd_read_controllers(kr_ctx *c) {
    ENTER(0x8c04d740u);
    FRAME(32);
    uint32_t *next = EDIT(uint32_t, NEXT_READING), to = READINGS + 4u * (uint32_t)sizeof(struct reading) * *next;
    *next = (*next + 1u) & 7u;
    for (uint32_t port = 0; port < 4; port++, to += sizeof(struct reading)) {
        if (port) SPEND(54);
        c->r[4] = 6u * port;                        /* and what is plugged into it has the next five numbers */
        CALL(0x8C02B84Cu);
        *EDIT(struct reading, to) = *VIEW(struct reading, c->r[0]);
        *EDIT(uint32_t, CAN_DO + 4u * port) = VIEW(struct reading, to)->can;
    }
}
PORT(8c04d740) { swd_read_controllers(c); }

/* What a frame knows of each controller, four of each */
#define IS_THERE    0x8C1B6250u                     /* uint32_t */
#define BUTTONS     0x8C1B6240u                     /* uint32_t */
#define BUTTONS_WERE 0x8C1B7100u                    /* uint32_t: the frame before */
#define JUST_PRESSED 0x8C1B6FF4u                    /* uint32_t */
#define AXES        0x8C1B70BCu
struct axes { int32_t x, y, left, right; };

/* 0x8C04D8C0. Which reading it is, native/swd_pad.c decides, at 0x8C04D820. */
void swd_take_reading(kr_ctx *c) {
    ENTER(0x8c04d8c0u);
    FRAME(52);
    CALL(0x8C04D820u);
    uint32_t from = c->r[0];
    for (uint32_t port = 0; port < 4; port++, from += sizeof(struct reading)) {
        if (port) SPEND(62);
        const struct reading *r = VIEW(struct reading, from);
        *EDIT(uint32_t, IS_THERE + 4u * port) = *VIEW(uint32_t, r->about) & 1u;
        *EDIT(struct axes, AXES + 16u * port) = (struct axes){r->x, r->y, r->left, r->right};
        uint32_t *buttons = EDIT(uint32_t, BUTTONS + 4u * port), before = *buttons;
        *EDIT(uint32_t, BUTTONS_WERE + 4u * port) = before;
        *buttons = r->held | (r->held & LEFT_IS_PULLED ? TRIGGER_LEFT : 0u) | (r->held & RIGHT_IS_PULLED ? TRIGGER_RIGHT : 0u);
        *EDIT(uint32_t, JUST_PRESSED + 4u * port) = *buttons & ~before;
    }
}
PORT(8c04d8c0) { swd_take_reading(c); }

/* 0x8C04D9E0 */
void swd_take_next_reading(kr_ctx *c) {
    ENTER(0x8c04d9e0u);
    FRAME(4);
    swd_take_reading(c);
}
PORT(8c04d9e0) { swd_take_next_reading(c); }

/* ---- pads ------------------------------------------------------------------------------------------------------------ */

#define USUAL_BUTTONS 0x8C0E539Cu                   /* uint8_t[16]: for a demo, which was recorded with these */

#define HELD_BEFORE   0x8C0EC972u                   /* uint16_t[4] */
#define START_OVER    0x8C1B7034u                   /* uint32_t: somebody has pressed Start with the other four */
#define FAR           64                            /* the stick is held to a side from there on */

/* 0x8C053E40: each button's bit, and the one in the upper half, to where the player wants it */
static uint32_t as_set(kr_ctx *c, uint32_t buttons, uint32_t where) {
    ENTER(0x8c053e40u);
    uint32_t result = 0;
    for (uint16_t left = (uint16_t)buttons; left; where++, buttons >>= 1) {
        result |= (buttons & (PRESSED(1) | 1u)) << (*VIEW(uint8_t, where) & 31u);
        if ((left >>= 1) != 0) SPEND(10);
    }
    return result;
}
PORT(8c053e40) { c->r[0] = as_set(c, c->r[4], c->r[5]); }

/* The stick and the triggers, a byte each, with up above 0 */
struct bytes { int8_t of[4]; };
static struct bytes bytes_of(uint32_t port) {
    const struct axes *a = VIEW(struct axes, AXES + 16u * port);
    return (struct bytes){{(int8_t)a->x, (int8_t)-(a->y < -127 ? -127 : a->y), (int8_t)a->left, (int8_t)a->right}};
}

/* Directions that were pressed: on the pad itself, or with the stick, which has only now gone so far */
static uint32_t new_directions(const struct pad *p, int32_t x, int32_t y) {
    uint32_t pressed = p->buttons & PRESSED(BUTTON_LEFT | BUTTON_RIGHT | BUTTON_UP | BUTTON_DOWN);
    if (x < -FAR && p->stick_x >= -FAR) pressed |= PRESSED(BUTTON_LEFT);
    if (x > FAR && p->stick_x <= FAR) pressed |= PRESSED(BUTTON_RIGHT);
    if (y > FAR && p->stick_y <= FAR) pressed |= PRESSED(BUTTON_UP);
    if (y < -FAR && p->stick_y >= -FAR) pressed |= PRESSED(BUTTON_DOWN);
    return pressed;
}

/* 0x8C053FE0 */
uint32_t swd_fill_pads(kr_ctx *c) {
    ENTER(0x8c053fe0u);
    FRAME(72);
    uint32_t first_port = *VIEW(uint32_t, FIRST_PORT), paused = *VIEW(uint32_t, PAUSED);
    uint32_t *hold = kr_port_edit(PLAYERS_HOLD, 16);
    int stick_steers = !IN_MENUS && (!paused || (paused & PAGE) == PAGE_RESULTS);
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(235);
        uint32_t port = i ? i : first_port;
        struct pad *p = EDIT(struct pad, PADS + sizeof(struct pad) * i);
        p->connected = i && port == first_port ? 0 : (int16_t)*VIEW(uint32_t, IS_THERE + 4u * port);
        uint32_t held = (uint16_t)*VIEW(uint32_t, BUTTONS + 4u * port);
        struct bytes now = bytes_of(port);
        p->x = p->y = 0;
        memset(p->unknown, 0, sizeof p->unknown);
        uint32_t axes = *VIEW(uint16_t, SET_AXES + 2u * port);
        for (unsigned n = 0; n < 4; n++, axes >>= 4)
            if (axes & 15u) *((uint8_t *)p + offsetof(struct pad, x) - 1u + (axes & 15u)) = (uint8_t)now.of[n];
        if (!stick_steers) {                        /* then it chooses */
            memcpy(&p->x, now.of, 4);
            if (now.of[0] < -FAR) held |= BUTTON_LEFT;
            if (now.of[0] > FAR) held |= BUTTON_RIGHT;
            held |= now.of[1] < -FAR ? BUTTON_DOWN : now.of[1] > FAR ? BUTTON_UP : 0u;
        }
        uint16_t *before = EDIT(uint16_t, HELD_BEFORE + 2u * i);
        hold[i] = PRESSED(held & ~(uint32_t)*before) | held;
        *before = (uint16_t)held;
        swd_motor_of(i)->wanted = *VIEW(uint8_t, SET_BUTTONS + 16u * port + START_BIT) & 1u;
    }
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(163);
        uint32_t port = i ? i : first_port;
        struct pad *p = EDIT(struct pad, PADS + sizeof(struct pad) * i);
        struct bytes now = bytes_of(port);
        p->buttons = hold[port];
        p->held = as_set(c, hold[port] & ~(PRESSED(BUTTON_START) | BUTTON_START),
                         *VIEW(uint32_t, RECORDED) ? USUAL_BUTTONS : SET_BUTTONS + 16u * port);
        uint32_t pressed = new_directions(p, now.of[0], now.of[1]);
        memcpy(&p->stick_x, now.of, 4);
        if (pressed) {
            p->moves = p->moves << 4 | (pressed & PRESSED(BUTTON_LEFT) ? 1u : pressed & PRESSED(BUTTON_DOWN) ? 2u :
                                        pressed & PRESSED(BUTTON_RIGHT) ? 3u : 4u);
            p->moves_stay = 20;
        } else if (p->moves_stay && !--p->moves_stay) {
            p->moves = 0;
        }
        if (hold[i] & PRESSED(BUTTON_START) && (hold[i] & ALL_BUTTONS) == ALL_BUTTONS) *EDIT(uint32_t, START_OVER) = 1;
    }
    return *EDIT(uint32_t, ANYONE_HOLDS) = hold[0] | hold[1] | hold[2] | hold[3];
}
PORT(8c053fe0) { c->r[0] = swd_fill_pads(c); }

/* 0x8C0543E0 */
uint32_t swd_look_at_controllers(kr_ctx *c) {
    ENTER(0x8c0543e0u);
    FRAME(8);
    swd_take_reading(c);
    uint32_t held = swd_fill_pads(c);
    if (IN_MENUS) swd_go_on_with_music(c);
    return held;
}
PORT(8c0543e0) { c->r[0] = swd_look_at_controllers(c); }

/* 0x8C053E80: does nothing, once a match */
PORT(8c053e80) { ENTER(0x8c053e80u); }

/* ---- their motors ------------------------------------------------------------------------------------------------------ */

/* 0x8C054420, 0x8C054460 and 0x8C054480. There is none in a demo. */
static struct motor *motor_of(int32_t player) { return swd_motor_of((uint32_t)player); }
void swd_rumble(kr_ctx *c, int32_t player, uint32_t hit, uint32_t a, uint32_t b, uint32_t d) {
    ENTER(0x8c054420u);
    if (MODE == A_DEMO) return;
    struct motor *m = motor_of(player);
    m->hit = (uint8_t)hit;
    m->level = (uint8_t)a;
    m->stays = (uint8_t)b;
    m->falls = (uint8_t)d;
}
void swd_rumble_once(kr_ctx *c, int32_t player, uint32_t hit) {
    ENTER(0x8c054460u);
    if (MODE != A_DEMO) motor_of(player)->hit = (uint8_t)hit;
}
void swd_rumble_softly(kr_ctx *c, int32_t player, uint32_t a, uint32_t b, uint32_t d) {
    ENTER(0x8c054480u);
    if (MODE == A_DEMO) return;
    struct motor *m = motor_of(player);
    m->level = (uint8_t)a;
    m->stays = (uint8_t)b;
    m->falls = (uint8_t)d;
}
PORT(8c054420) { swd_rumble(c, (int32_t)c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15])); }
PORT(8c054460) { swd_rumble_once(c, (int32_t)c->r[4], c->r[5]); }
PORT(8c054480) { swd_rumble_softly(c, (int32_t)c->r[4], c->r[5], c->r[6], c->r[7]); }

static int has_motor(kr_ctx *c, uint32_t unit) {
    c->r[4] = unit;
    CALL(0x8C02BC8Cu);
    return c->r[0] != 0;
}

/* 0x8C053EA0 */
void swd_run_motors(kr_ctx *c) {
    ENTER(0x8c053ea0u);
    FRAME(68);
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(110);
        struct motor *m = swd_motor_of(i);
        uint8_t strength = 0;
        if (m->wanted) {
            if (m->stays) m->stays--;
            else m->level = m->level >= m->falls ? (uint8_t)(m->level - m->falls) : 0;
            strength = m->level >> 5;
            if (m->hit) {
                m->hit--;
                strength = 7;
            }
        }
        uint32_t unit = 6u * i + 1u;                /* It is in one of the two places for a memory unit. */
        if (!has_motor(c, unit) && !has_motor(c, ++unit)) unit = 0;
        if (unit && strength != m->runs) {
            const uint8_t order[] = {1, 1, strength, 15, 0};
            memcpy(kr_port_edit(IN_FRAME(0), sizeof order), order, sizeof order);
            c->r[4] = unit;
            c->r[5] = IN_FRAME(0);
            CALL(0x8C02BCF6u);
        }
        m->unit = (uint8_t)unit;
        m->runs = strength;
    }
}
PORT(8c053ea0) { swd_run_motors(c); }

/* 0x8C054580: before the console is left */
#define LAST_ANSWER 0x8C1E9500u                     /* uint32_t */
void swd_stop_motors(kr_ctx *c) {
    ENTER(0x8c054580u);
    FRAME(32);
    int some = 0;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(38);
        const struct motor *m = swd_motor_of(i);
        if (!m->wanted || !m->unit) continue;
        ON_STACK(4) swd_rumble(c, (int32_t)i, 0, 0, 0, 0);
        for (int n = 0; n < 10; n++) {
            if (n) SPEND(6);
            c->r[4] = m->unit;
            CALL(0x8C02BD24u);
            *EDIT(uint32_t, LAST_ANSWER) = c->r[0];
        }
        some = 1;
    }
    for (int n = 0; some && n < 10; n++) {
        if (n) SPEND(7);
        swd_run_motors(c);
        CALL(0x8C02B746u);
    }
}
PORT(8c054580) { swd_stop_motors(c); }
