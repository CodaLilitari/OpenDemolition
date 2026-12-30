/* OpenDemolition's port: a match in a window that is wider than the console's picture. wide.h has the idea.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "wide.h"

#include "kr/kr_picture.h"

enum { WIDTH = 640, HEIGHT = 480, MOST_OUT = 107 };     /* of the console's picture, and how far out things are on 16:9 */
#define VIEW_WIDTH  0x8C20C038u                     /* int32_t, both (graphics.c) */
#define VIEW_HEIGHT 0x8C20C0C8u

int swd_window_is_wider(void) { return kr_picture_beside(WIDTH, HEIGHT) != 0; }
int32_t swd_margin(void) { return kr_aside ? (int32_t)kr_picture_beside(WIDTH, HEIGHT) : 0; }

void swd_widen_views(kr_ctx *c) {
    int32_t width = *VIEW(int32_t, VIEW_WIDTH), edges = width == WIDTH ? 2 : 1;
    swd_set_window(c, width + edges * swd_margin(), *VIEW(int32_t, VIEW_HEIGHT), 0, 0);
    swd_go_to_view(c, 0, 0);
}

void swd_go_to_view(kr_ctx *c, int32_t x, int32_t y) { swd_set_corner(c, x - swd_margin(), y); }

static int32_t less(int32_t a, int32_t b) { return a < b ? a : b; }

/* How far things go out at the two edges of a view, and how much wider it is there */
struct sides { int32_t left, right, wider_left, wider_right; };
static struct sides sides_now(void) {
    int32_t margin = swd_margin(), out = less(margin, MOST_OUT);
    const struct window *w = VIEW(struct window, WINDOW);
    int is_left = margin && w->corner.x < 0.0f, is_right = margin && w->corner.x + w->width > (float)WIDTH;
    return (struct sides){is_left ? out : 0, is_right ? out : 0, is_left ? margin : 0, is_right ? margin : 0};
}
int32_t swd_at_its_edge(int32_t x) {
    struct sides s = sides_now();
    int32_t width = *VIEW(int32_t, VIEW_WIDTH) - s.wider_left - s.wider_right;
    return x + s.wider_left + (2 * x < width ? -s.left : s.right);
}
int32_t swd_from_the_right(int32_t x) {
    struct sides s = sides_now();
    return *VIEW(int32_t, VIEW_WIDTH) - s.wider_right + s.right - x;
}
int32_t swd_at_the_left(int32_t x) { return x - less(swd_margin(), MOST_OUT); }

spot swd_middle_at_cut(void) { return swd_margin() ? VIEW(struct window, WINDOW)->middle : (spot){320.0f, 240.0f}; }
