/* OpenDemolition's port: the pictures behind the menus, one after the other.
 *
 * Each is a texture of its own. One that is not needed any more is still in the picture that the chip draws at the moment, so
 * it is only freed when another one has been drawn after that: there is one list for each of two pictures.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "disc.h"
#include "menus.h"
#include "screen.h"

#include <stddef.h>

struct kept {
    struct texture is;
    int32_t stays;                                  /* -1: only until its list's picture is done, below that for more of them, */
    uint32_t next;                                  /* and from 0 on for good */
};
_Static_assert(sizeof(struct kept) == 40, "a texture that is kept");
#define TEXTURES       0x8C204934u                  /* struct kept[128] */
#define TEXTURE_COUNT  128u
#define NOT_USED       0x8C203CA0u                  /* uint32_t: the first of those, */
#define USED           0x8C205D6Cu                  /* and of the others */
#define BEFORE_USED    (USED - 36u)                 /* As if that were a struct kept */
#define TO_BE_FREED    0x8C2048BCu                  /* struct kept[2], of which only `next` counts */
#define FREED_LATER    0x8C0E7BA4u                  /* uint32_t: the one of the two that is filled at the moment, */
#define FREED_NEXT     0x8C0E7BACu                  /* and the number of the other one */
#define STAYS          0x8C0E7BA0u                  /* int32_t: always -1 */
#define KEEPS_PICTURES 0x8C0E7BA8u                  /* uint32_t: a bit for each picture to come: if it is to be kept as a texture */

static uint32_t next_of(uint32_t kept) { return VIEW(struct kept, kept)->next; }
static void set_next(uint32_t kept, uint32_t next) { EDIT(struct kept, kept)->next = next; }
static void put_back(kr_ctx *c, uint32_t kept) {
    c->r[4] = kept;
    CALL(0x8C0C39E0u);                              /* frees the chip's memory */
    EDIT(struct kept, kept)->is.address = 0;
    set_next(kept, *VIEW(uint32_t, NOT_USED));
    *EDIT(uint32_t, NOT_USED) = kept;
}

/* 0x8C05EB40 */
static void free_old(kr_ctx *c, uint32_t list) {
    ENTER(0x8c05eb40u);
    FRAME(28);
    uint32_t last = list;
    for (uint32_t kept = next_of(list); kept;) {
        uint32_t next = next_of(kept);
        int32_t *stays = &EDIT(struct kept, kept)->stays;
        if (*stays != -1) {
            if (*stays < 0) ++*stays;
            set_next(last, kept);
            last = kept;
        } else {
            put_back(c, kept);
        }
        kept = next;
        if (kept) SPEND(27);
    }
    set_next(last, 0);
}
PORT(8c05eb40) { free_old(c, c->r[4]); }

/* 0x8C05E620: BEFORE_NEXT, while there are menus */
void swd_after_picture(kr_ctx *c) {
    ENTER(0x8c05e620u);
    FRAME(24);
    uint32_t *which = EDIT(uint32_t, FREED_NEXT), *keeps = EDIT(uint32_t, KEEPS_PICTURES);
    free_old(c, TO_BE_FREED + 40u * *which);
    if (*keeps & 1u) swd_keep_picture(c);
    *keeps = (uint32_t)((int32_t)*keeps >> 1);
    *EDIT(uint32_t, FREED_LATER) = TO_BE_FREED + 40u * *which;
    *which ^= 1u;
}
PORT(8c05e620) { swd_after_picture(c); }

/* 0x8C05EBC0: it is not needed any more. */
void swd_free_backdrop(kr_ctx *c, uint32_t kept) {
    ENTER(0x8c05ebc0u);
    uint32_t before = BEFORE_USED;
    while (next_of(before) && next_of(before) != kept) {
        before = next_of(before);
        if (next_of(before)) SPEND(6);
    }
    if (!next_of(before)) {
        kr_trapa(c, 0, 0x8C05EC00u);
        return;
    }
    set_next(before, next_of(kept));
    uint32_t list = *VIEW(uint32_t, FREED_LATER);
    set_next(kept, next_of(list));
    set_next(list, kept);
    int32_t stays = *VIEW(int32_t, STAYS);
    EDIT(struct kept, kept)->stays = stays < 0 ? -1 : stays;
}
PORT(8c05ebc0) { swd_free_backdrop(c, c->r[4]); }

/* 0x8C05EC20: all of them, at once */
void swd_free_backdrops(kr_ctx *c) {
    ENTER(0x8c05ec20u);
    FRAME(20);
    for (uint32_t kept = *VIEW(uint32_t, USED); kept;) {
        uint32_t next = next_of(kept);
        put_back(c, kept);
        kept = next;
        if (kept) SPEND(10);
    }
}
PORT(8c05ec20) { swd_free_backdrops(c); }

/* 0x8C05EC80 */
void swd_begin_backdrops(kr_ctx *c) {
    ENTER(0x8c05ec80u);
    FRAME(8);
    swd_free_backdrops(c);
    for (uint32_t i = 0; i < TEXTURE_COUNT - 1u; i++) {
        if (i) SPEND(6);
        set_next(TEXTURES + 40u * i, TEXTURES + 40u * (i + 1u));
    }
    set_next(TEXTURES + 40u * (TEXTURE_COUNT - 1u), 0);
    *EDIT(uint32_t, NOT_USED) = TEXTURES;
    *EDIT(uint32_t, USED) = 0;
    set_next(TO_BE_FREED + 40u, 0);
    set_next(TO_BE_FREED, 0);
    *EDIT(uint32_t, FREED_LATER) = TO_BE_FREED;
    *EDIT(uint32_t, KEEPS_PICTURES) = 0;
    *EDIT(uint32_t, FREED_NEXT) = 1;
}
PORT(8c05ec80) { swd_begin_backdrops(c); }

/* 0x8C05ED00: one that is not used, or 0 */
static uint32_t take_one(kr_ctx *c) {
    ENTER(0x8c05ed00u);
    uint32_t kept = *VIEW(uint32_t, NOT_USED);
    if (!kept) return 0;
    *EDIT(uint32_t, NOT_USED) = next_of(kept);
    set_next(kept, *VIEW(uint32_t, USED));
    *EDIT(uint32_t, USED) = kept;
    EDIT(struct kept, kept)->stays = *VIEW(int32_t, STAYS);
    return kept;
}
PORT(8c05ed00) { c->r[0] = take_one(c); }

/* 0x8C05ED40: how much of the texture the picture fills, and if the file says so */
static void load(kr_ctx *c, uint32_t file, uint32_t texture, uint32_t *width, uint32_t *height, uint32_t *known) {
    ENTER(0x8c05ed40u);
    FRAME(44);
    uint32_t at = IN_FRAME(0);
    const struct picture_in_file *p = VIEW(struct picture_in_file, at);
    swd_first_picture_in(c, file, at);
    *known = *VIEW(uint32_t, PICTURE_KIND);
    *width = *VIEW(uint32_t, PICTURE_WIDTH);
    *height = *VIEW(uint32_t, PICTURE_HEIGHT);
    ON_STACK(4) swd_load_texture(c, texture, p->pixels, p->kind, p->width, p->height);
}
PORT(8c05ed40) {
    load(c, c->r[4], c->r[5], EDIT(uint32_t, c->r[6]), EDIT(uint32_t, c->r[7]), EDIT(uint32_t, *VIEW(uint32_t, c->r[15])));
}

/* 0x8C05EDC0 */
void swd_load_backdrop(kr_ctx *c, uint32_t file, int32_t x, int32_t y, struct backdrop *b) {
    ENTER(0x8c05edc0u);
    FRAME(32);
    uint32_t texture = take_one(c), width, height, known;
    b->texture = texture;
    if (!texture) kr_trapa(c, 0, 0x8C05EDDEu);
    ON_STACK(4) load(c, file, texture, &width, &height, &known);
    b->x = (float)x;
    b->y = (float)y;
    b->width = (float)(int32_t)width;
    b->height = (float)(int32_t)height;
    b->known = known;
}
PORT(8c05edc0) { swd_load_backdrop(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], EDIT(struct backdrop, c->r[7])); }

/* 0x8C05F0A0 */
void swd_show_backdrop(kr_ctx *c, const struct backdrop *b) {
    ENTER(0x8c05f0a0u);
    FRAME(44);
    float *next = EDIT(float, NEXT_ON_TOP);
    *next += 0.1f;
    struct picture p = {b->x, b->y, b->width, b->height, {0.0f, 0.0f}, *next + 1.0f, {1.0f, 1.0f}, 0xFFFFFFFFu};
    swd_show_picture(c, PICTURE_ON_TOP, b->texture, &p);
}
PORT(8c05f0a0) { swd_show_backdrop(c, VIEW(struct backdrop, c->r[4])); }

/* 0x8C05F160: whose library plays the films */
#define CRI_LOGO 0x8C0DB558u                        /* "CRILOGO.PVR" */
void swd_show_makers_logo(kr_ctx *c) {
    ENTER(0x8c05f160u);
    FRAME(36);
    struct backdrop *b = EDIT(struct backdrop, IN_FRAME(0));
    uint32_t file = swd_load(c, CRI_LOGO);
    swd_load_backdrop(c, file, 0, 0, b);
    swd_free(c, file);
    swd_open_picture(c);
    swd_show_backdrop(c, b);
    swd_close_picture(c);
    swd_free_backdrop(c, b->texture);
}
PORT(8c05f160) { swd_show_makers_logo(c); }

/* 0x8C05E700: the menus' own, as DRAWS_BEHIND (windows.h) */
PORT(8c05e700) {
    ENTER(0x8c05e700u);
    FRAME(4);
    swd_show_backdrop(c, VIEW(struct backdrop, MENU_BACKDROP));
}
