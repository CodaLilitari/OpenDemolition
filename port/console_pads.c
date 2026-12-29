/* OpenDemolition's port: the controllers, in place of the library that came with the console.
 *
 * Whatever somebody plays with, Katana knows it as one of the console's controllers (kr_maple.h, docs/input.md there). At each
 * vertical blank all four are looked at, and the game gets that when it asks for it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"
#include "controllers.h"

#include "kr/kr_maple.h"
#include "kr/kr_overlay.h"

#include <stdlib.h>
#include <string.h>

enum { PORTS = 4, NUMBERS = 6 * PORTS };

/* What there is under each number */
#define ABOUT(number) (0x8C385CB8u + (uint32_t)sizeof(struct about) * (number))
struct about {
    uint32_t is;                                    /* IS_CONTROLLER, or 0 for nothing */
    uint32_t unused[4];
    char name[100];
};
_Static_assert(sizeof(struct about) == 120, "what there is under a number");
enum { IS_CONTROLLER = 1 };
#define NO_DEVICE 0x8C0429B8u                       /* text: the name of nothing */
enum { FIFTEEN_THINGS = 0x000F06FE };               /* what a controller can do: 9 buttons, two triggers and one stick */

/* As they were at the last vertical blank */
#define SEEN 0x8C38522Cu                            /* struct seen[PORTS] */
struct seen { uint16_t held; uint8_t is_there, x, y, left, right, unused; };

/* 0x8C035A08: at each vertical blank. What is under a number changes only when something is plugged in or pulled out. */
PORT(8c035a08) {
    ENTER(0x8c035a08u);
    WAIT(8);                                       /* the call at 0x8C035EE8 reads the scan line */
    for (unsigned port = 0; port < PORTS; port++) {
        struct seen now = {0}, *seen = EDIT(struct seen, SEEN + 8u * port);
        now.is_there = (uint8_t)kr_maple_port_read(port, &now.held, &now.x, &now.y, &now.left, &now.right);
        if (now.is_there != seen->is_there) EDIT(struct about, ABOUT(6u * port))->is = now.is_there ? IS_CONTROLLER : 0;
        *seen = now;
    }
}

/* 0x8C035A14: later in the same one */
PORT(8c035a14) {
    ENTER(0x8c035a14u);
    WAIT(8);                                       /* again in the call at 0x8C036062 */
    swd_serve_units(c);
}

/* ---- what the game asks for ------------------------------------------------------------------------------------------------------- */

/* The triggers are buttons as well: held from 192 on, and until they are back at 160. */
#define PULLED(side) (0x8C37B1B6u + 24u * (side))   /* uint8_t[NUMBERS] for each side */
enum { LEFT, RIGHT, LEFT_BUTTON = 0x20000, RIGHT_BUTTON = 0x10000 };
static uint32_t as_button(uint32_t number, int side, uint8_t pulled) {
    uint8_t *is_held = EDIT(uint8_t, PULLED((uint32_t)side) + number);
    if (pulled >= 192) *is_held = 1;
    else if (pulled <= 160) *is_held = 0;
    return !*is_held ? 0u : side == LEFT ? LEFT_BUTTON : RIGHT_BUTTON;
}

static void fill(struct reading *r, uint32_t number, const struct seen *s) {
    r->kind = r->can = FIFTEEN_THINGS;
    r->name = r->about + (uint32_t)offsetof(struct about, name);
    r->held = s->held | as_button(number, LEFT, s->left) | as_button(number, RIGHT, s->right);
    r->left = s->left;
    r->right = s->right;
    r->x = (int16_t)(s->x - 128);
    r->y = (int16_t)(s->y - 128);
    r->other_x = r->other_y = 0;
}
static void clear(struct reading *r) {
    uint32_t about = r->about, before = r->held_before;
    *r = (struct reading){.not_held = ~0u, .name = NO_DEVICE, .held_before = before, .about = about};
}

/* 0x8C02B746 */
void swd_ask_controllers(kr_ctx *c) {
    ENTER(0x8c02b746u);
    for (uint32_t number = 0; number < NUMBERS; number++) {
        struct reading *r = EDIT(struct reading, swd_reading_of(number));
        r->about = ABOUT(number);
        r->held_before = r->held;
        if (number % 6u) {                          /* what is plugged into a controller holds nothing */
            r->name = r->about + (uint32_t)offsetof(struct about, name);
            continue;
        }
        if (VIEW(struct about, r->about)->is) fill(r, number, VIEW(struct seen, SEEN + 8u * (number / 6u)));
        else clear(r);
        uint32_t changed = r->held ^ r->held_before;
        r->not_held = ~r->held;
        r->pressed = r->held & changed;
        r->released = r->not_held & changed;
    }
}
PORT(8c02b746) { swd_ask_controllers(c); }
PORT(8c02b84c) { c->r[0] = swd_reading_of(c->r[4]); }

/* For a player every controller has a motor, in the second place that it has for such things, and so the game lets him choose
 * whether it runs (page_options.c). That is so on every computer of a match. In a check against the original nobody has one, unless
 * SWD_MOTORS=1 says so. How strongly it runs is in struct motor: the window looks there (native/swd_pad.c), so nothing is done here. */
static int have_motors(void) {
    static int have = -1;
    if (have < 0) {
        const char *set = kr_overlay_is_online() ? NULL : getenv("SWD_MOTORS");
        have = set ? strcmp(set, "0") != 0 : kr_overlay_is_player();
    }
    return have;
}
static int is_motor(uint32_t number) {
    return have_motors() && number < NUMBERS && number % 6u == A_MOTOR && VIEW(struct about, ABOUT(number - A_MOTOR))->is;
}
enum { FAILED = -2 };
PORT(8c02bc8c) { c->r[0] = (uint32_t)is_motor(c->r[4]); }
PORT(8c02bcf6) { c->r[0] = is_motor(c->r[4]) ? 0 : (uint32_t)FAILED; }
PORT(8c02bd24) { c->r[0] = is_motor(c->r[4]) ? 0 : (uint32_t)FAILED; }

/* ---- its beginning and its end --------------------------------------------------------------------------------------------------------- */

#define EVENTS 0x8C3851A0u                          /* uint32_t[2] */

/* 0x8C02B350 */
void swd_start_controllers(kr_ctx *c) {
    ENTER(0x8c02b350u);
    memset(kr_port_edit(SEEN, PORTS * sizeof(struct seen)), 0, PORTS * sizeof(struct seen));
    for (uint32_t number = 0; number < NUMBERS; number++) {
        struct reading *r = EDIT(struct reading, swd_reading_of(number));
        r->about = ABOUT(number);
        r->held_before = 0;
        clear(r);
        memset(EDIT(struct about, ABOUT(number)), 0, sizeof(struct about));
        *EDIT(uint8_t, PULLED(LEFT) + number) = *EDIT(uint8_t, PULLED(RIGHT) + number) = 0;
    }
    uint32_t *events = kr_port_edit(EVENTS, 8);
    events[0] = swd_on_event(c, EACH_BLANK, 0x8C035A08u, FIRST_OF_ALL, 0);
    events[1] = swd_on_event(c, EACH_BLANK, 0x8C035A14u, LAST_OF_ALL, 0);
}
PORT(8c02b350) { swd_start_controllers(c); }

/* 0x8C02B870 */
void swd_end_controllers(kr_ctx *c) {
    ENTER(0x8c02b870u);
    uint32_t *events = kr_port_edit(EVENTS, 8);
    for (unsigned i = 0; i < 2; i++) {
        if (events[i]) swd_on_event_no_more(c, events[i]);
        events[i] = 0;
    }
}
PORT(8c02b870) { swd_end_controllers(c); }
