/* OpenDemolition's port: flat things on the screen: rectangles, pictures and frames.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "wide.h"

/* A rectangle as four vertices of one strip, with a part of a texture on it if `from` and `to` are given */
struct edges { float left, top, right, bottom; };
static uint32_t send_edges(kr_ctx *c, uint32_t queue, const struct edges *e, float depth, uint32_t colour, const spot *from,
                           const spot *to, int nothing_added) {
    for (int i = 0; i < 4; i++, queue += 32u) {
        struct vertex *v = QUEUE(struct vertex, queue);
        v->control = i == 3 ? LAST_VERTEX : VERTEX;
        v->x = i & 1 ? e->right : e->left;
        v->y = i & 2 ? e->bottom : e->top;
        v->depth = depth;
        v->colour = colour;
        if (nothing_added) v->added = 0;
        if (from) v->texture.at = (spot){i & 1 ? to->x : from->x, i & 2 ? to->y : from->y};
        SEND(queue);
    }
    return queue;
}

/* What has been sent to the store of things that can be seen through becomes a piece there. */
static void keep_late(kr_ctx *c, uint32_t queue, float nearness) {
    if (swd_keep(c, *VIEW(uint32_t, LATE), queue, nearness)) swd_close_queue(LATE, queue);
}

/* Things on top of everything else are given places in a row before the eye, each a little nearer than the last. */

/* 0x8C04EB00: one colour, by a description. Its place is counted from the corner of the player's window. */
void swd_fill_rectangle(kr_ctx *c, uint32_t description, const struct rectangle *r, uint32_t colour) {
    ENTER(0x8c04eb00u);
    FRAME(40);
    swd_make_header(c, STRIPS, description);
    uint32_t queue = swd_open_strip(c, STRIPS);
    const spot *corner = &VIEW(struct window, WINDOW)->corner;
    float x = corner->x + r->x, y = corner->y + r->y;
    struct edges e = {x, y, x + r->width - 1.0f, y + r->height - 1.0f};
    swd_close_strip(c, STRIPS, send_edges(c, queue, &e, 5120.0f, colour, NULL, NULL, 0));
}
PORT(8c04eb00) { swd_fill_rectangle(c, c->r[4], VIEW(struct rectangle, c->r[5]), *VIEW(uint32_t, c->r[15])); }

/* ---- pictures ------------------------------------------------------------------------------------------- */

#define MARGIN 0.4f                                 /* so much less than a pixel is left out, to the right and below */

static struct edges edges_of(const struct picture *p, float margin) {
    return (struct edges){p->x, p->y, p->x + p->width - margin, p->y + p->height - margin};
}

static uint32_t red_and_blue_swapped(uint32_t colour) {
    return (colour & 0xFF00FF00u) | (colour & 255u) << 16 | (colour >> 16 & 255u);
}

/* 0x8C0BDD20 and 0x8C0BDEC0, which only differ in how they mix with what is there */
void swd_show_picture(kr_ctx *c, uint32_t description, uint32_t texture, const struct picture *p) {
    ENTER(0x8c0bdd20u);
    FRAME(24);
    uint32_t colour = red_and_blue_swapped(p->colour);
    swd_describe_texture(c, description, texture);
    swd_make_header(c, STRIPS, description);
    swd_send_made_header(c, STRIPS);
    const struct strips *s = VIEW(struct strips, STRIPS);
    uint32_t place = s->places + 4u * *VIEW(uint32_t, s->made);
    struct edges e = edges_of(p, MARGIN);
    spot to = {p->from.x + p->size.x, p->from.y + p->size.y};
    swd_close_queue(place, send_edges(c, swd_open_queue(c, place), &e, p->depth, colour, &p->from, &to, 0));
}
PORT(8c0bdd20) { swd_show_picture(c, PICTURE_ON_TOP, c->r[4], VIEW(struct picture, c->r[5])); }
PORT(8c0bdec0) { swd_show_picture(c, PICTURE_BEHIND, c->r[4], VIEW(struct picture, c->r[5])); }

/* 0x8C0BE180: without a texture */
PORT(8c0be180) {
    ENTER(0x8c0be180u);
    FRAME(20);
    const struct picture *p = VIEW(struct picture, c->r[4]);
    swd_make_header(c, STRIPS, PLAIN_LATE);
    swd_send_made_header(c, STRIPS);
    const struct strips *s = VIEW(struct strips, STRIPS);
    uint32_t place = s->places + 4u * *VIEW(uint32_t, s->made);
    struct edges e = {p->x, p->y, p->x + p->width, p->y + p->height};
    swd_close_queue(place, send_edges(c, swd_open_queue(c, place), &e, p->depth, p->colour, NULL, NULL, 0));
}

/* 0x8C0BE060: the same among what can be seen through */
void swd_fill_late(kr_ctx *c, const struct picture *p) {
    ENTER(0x8c0be060u);
    FRAME(16);
    uint32_t queue = swd_send_header(c, swd_open_queue(c, LATE), VIEW(struct header, HEADER_OF(PLAIN_LATE)));
    struct edges e = {p->x, p->y, p->x + p->width, p->y + p->height};
    keep_late(c, send_edges(c, queue, &e, p->depth, p->colour, NULL, NULL, 0), p->depth);
}
PORT(8c0be060) { swd_fill_late(c, VIEW(struct picture, c->r[4])); }

/* 0x8C051780 */
void swd_spare_the_screen(kr_ctx *c) {
    ENTER(0x8c051780u);
    FRAME(44);
    float *next = EDIT(float, NEXT_ON_TOP);
    *next += 0.4f;
    float more = (float)swd_margin();
    swd_fill_late(c, &(struct picture){.x = 0.0f - more, .width = 640 + 2 * more, .height = 480, .depth = *next + 5120.0f, .colour = 0xC0000000u});
}
PORT(8c051780) { swd_spare_the_screen(c); }

static uint32_t solid_colour(uint32_t colour) { return red_and_blue_swapped(colour) | 0xFF000000u; }

static float next_on_top(void) {
    float place = *VIEW(float, NEXT_ON_TOP) + 0.1f;
    *EDIT(float, NEXT_ON_TOP) = place;
    return place;
}

/* 0x8C058580 */
void swd_fill_panel(kr_ctx *c, const struct panel *b, uint32_t colour) {
    ENTER(0x8c058580u);
    FRAME(44);
    struct picture p = {.x = b->x, .y = b->y, .width = b->width, .height = b->height, .colour = solid_colour(colour)};
    p.depth = next_on_top() + 5120.0f;
    swd_fill_late(c, &p);
}
PORT(8c058580) { swd_fill_panel(c, VIEW(struct panel, c->r[4]), c->r[5]); }

/* 0x8C058660 */
void swd_frame_panel(kr_ctx *c, const struct panel *b, uint32_t colour) {
    ENTER(0x8c058660u);
    FRAME(76);
    float x = b->x, y = b->y, width = b->width, height = b->height;
    struct picture p = {.x = x, .y = y, .width = width, .height = 1.0f, .colour = solid_colour(colour)};
    p.depth = next_on_top() + 5120.0f;
    swd_fill_late(c, &p);
    p.y = y + height;
    swd_fill_late(c, &p);
    p.x = x;
    p.y = y;
    p.width = 1.0f;
    p.height = height;
    swd_fill_late(c, &p);
    p.x = x + width;
    swd_fill_late(c, &p);
}
PORT(8c058660) { swd_frame_panel(c, VIEW(struct panel, c->r[4]), c->r[5]); }

/* ---- what is shown over a player's view -------------------------------------------------------------------- */

/* 0x8C07E4C0: with a texture */
void swd_show_overlay(kr_ctx *c, uint32_t description, uint32_t texture, const struct overlay *o, uint32_t colour) {
    ENTER(0x8c07e4c0u);
    FRAME(28);
    swd_describe_texture(c, description, texture);
    uint32_t queue = swd_send_header(c, swd_open_queue(c, LATE), &VIEW(struct description, description)->header);
    const spot *corner = &VIEW(struct window, WINDOW)->corner;
    float x = corner->x + o->x, y = corner->y + o->y;
    struct edges e = {x, y, x + o->width - MARGIN, y + o->height - MARGIN};
    spot to = {o->from.x + o->size.x, o->from.y + o->size.y};
    keep_late(c, send_edges(c, queue, &e, o->depth, colour, &o->from, &to, 1), *VIEW(float, NEXT_ON_TOP));
    *EDIT(float, NEXT_ON_TOP) += 0.2f;
}
PORT(8c07e4c0) { swd_show_overlay(c, c->r[4], c->r[5], VIEW(struct overlay, c->r[6]), c->r[7]); }

/* 0x8C07E6A0: without one */
void swd_fill_overlay(kr_ctx *c, uint32_t description, const struct overlay *o, uint32_t colour) {
    ENTER(0x8c07e6a0u);
    FRAME(24);
    uint32_t queue = swd_send_header(c, swd_open_queue(c, LATE), &VIEW(struct description, description)->header);
    const spot *corner = &VIEW(struct window, WINDOW)->corner;
    float x = corner->x + o->x, y = corner->y + o->y;
    struct edges e = {x, y, x + o->width, y + o->height};
    keep_late(c, send_edges(c, queue, &e, o->depth, colour, NULL, NULL, 0), *VIEW(float, NEXT_ON_TOP));
    *EDIT(float, NEXT_ON_TOP) += 0.2f;
}
PORT(8c07e6a0) { swd_fill_overlay(c, c->r[4], VIEW(struct overlay, c->r[5]), c->r[6]); }
