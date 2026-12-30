/* One's own view online (port/own_view.h) without a disc and without a window: whose it is, F8, and for whom the picture flashes.
 * Linked like tests/test_port_ground.c, by tests/test_port.py.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "../port/effects.c"
#include "../port/own_view.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>

#define SOMEBODY 0x8C600000u                        /* two vehicles; nobody looks at more than whether they are there */
#define PLACE    0x8C610000u
void kr_runtime_init(void);

const kr_fn_entry kr_fn_table[] = {{0, 0}};
const uint32_t kr_fn_count = 0;
const kr_fn_entry kr_continuation_table[] = {{0, 0}};
const uint32_t kr_continuation_count = 0;

/* The window that is not there */
static int is_online;
static unsigned here;
static void (*press_f8)(void);
int kr_overlay_is_online(void) { return is_online; }
unsigned kr_overlay_net_port(void) { return here; }
void kr_overlay_register_view_key(void (*pressed)(void)) { press_f8 = pressed; }

static uint32_t light_at(uint32_t frame, uint32_t player) {
    *EDIT(uint32_t, FRAMES) = frame;
    swd_flash_alone(player);
    uint32_t light = *VIEW(uint32_t, ADDED_LIGHT);
    *EDIT(uint32_t, ADDED_LIGHT) = 0;
    return light;
}

int main(void) {
    static kr_ctx context;
    kr_ctx *c = &context;
    c->r[15] = 0x8CFF0000u;
    kr_runtime_init();
    assert(press_f8);

    *EDIT(uint32_t, VIEW_COUNT) = 2;
    *EDIT(uint32_t, PLAYERS) = SOMEBODY;
    *EDIT(uint32_t, PLAYERS + 4u) = SOMEBODY + 0x1000u;
    here = 1;
    assert(swd_player_here() == -1);                /* on one computer */
    is_online = 1;
    assert(swd_player_here() == 1);
    press_f8();
    assert(swd_player_here() == -1);
    press_f8();
    assert(swd_player_here() == 1);
    here = 2;
    assert(swd_player_here() == -1);                /* This one is out, and may look on. */
    here = 0;
    assert(swd_player_here() == 0);
    *EDIT(uint32_t, VIEW_COUNT) = 0;
    assert(swd_player_here() == -1);                /* a match for one, or the menus */
    puts("Online everybody has a view, and F8 is for all of them");

    /* Both look the same way, but something between them is before the first and behind the second. */
    *EDIT(uint32_t, VIEW_COUNT) = 2;
    for (uint32_t i = 0; i < 2; i++)
        *EDIT(matrix, VIEW_MATRICES + 64u * i) = (matrix){{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, i ? -20.0f : 0.0f, 1}};
    *EDIT(vector, PLACE) = (vector){1, 2, 10};
    *EDIT(uint32_t, FRAMES) = 100;
    swd_flash(c, PLACE, 0x20C08040u);               /* 32 less with each frame */
    assert(!light_at(100, 0) && light_at(101, 0) == 0xC08040u && light_at(102, 0) == 0x906030u && light_at(104, 0) == 0x302010u);
    assert(!light_at(105, 0) && !light_at(101, 1) && !light_at(101, 2));
    *EDIT(uint32_t, FRAMES) = 102;
    swd_flash(c, PLACE, 0x40FFFF00u);               /* another one on top, which cannot be brighter than white */
    assert(light_at(103, 0) == 0xFFFF20u && light_at(104, 0) == 0xAF9F10u);
    EDIT(vector, PLACE)->x = 7;                     /* out of sight: to the right, to the left, and too high up */
    swd_flash(c, PLACE, 0x20FFFFFFu);
    EDIT(vector, PLACE)->x = -7;
    swd_flash(c, PLACE, 0x20FFFFFFu);
    *EDIT(vector, PLACE) = (vector){0, -5, 10};
    swd_flash(c, PLACE, 0x20FFFFFFu);
    assert(light_at(105, 0) == 0);
    swd_light_up(c, 0x20404040u);                   /* wherever one looks */
    assert(light_at(106, 0) == 0x404040u && light_at(106, 1) == 0x404040u);
    *EDIT(uint32_t, FRAMES) = 200;
    EDIT(struct object, SOMEBODY + 0x1000u)->number = -2;
    swd_light_up_once(c, SOMEBODY + 0x1000u, 0x40808080u);                      /* for the second player: comes and goes */
    assert(!light_at(202, 0) && !light_at(201, 1) && light_at(202, 1) == 0x404040u && light_at(203, 1) == 0x808080u);
    assert(light_at(204, 1) == 0x404040u && !light_at(205, 1));
    swd_no_flashes();
    assert(!light_at(203, 1));
    puts("Flashes are for whoever has them in sight");
    return 0;
}
