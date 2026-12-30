/* OpenDemolition's port: what a player sees over the arena: the bars and lamps of his vehicle, what is around it, notes,
 * the mark on what he aims at, and numbers that fly off.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "disc.h"
#include "match.h"
#include "own_view.h"
#include "sound.h"
#include "terrain.h"
#include "text.h"
#include "vehicles.h"
#include "wide.h"

#include <string.h>

#define WITHOUT_ALL  0x8C0E9020u                    /* uint32_t: nothing of this is shown */
#define FONT         0x8C21B480u                    /* uint32_t: struct font */
#define ONTO_SCREEN  5120.0f                        /* how much nearer than NEXT_ON_TOP it is */

/* ---- bars and lamps ---------------------------------------------------------------------------------------------------------- */

/* They are one picture in 256 colours. Its palette says what of them is lit: from 1, 33 and 65 on the three bars, from
 * 97 and 101 how far the two weapons are charged, and from 105 the hits. The second player of two has the other half. */
#define PALETTES     0x8C21BD18u                    /* uint32_t[][256] */
#define PALETTE_NOW  0x8C0E9024u                    /* uint32_t: which */
enum { RED = 0xFFB82020, GREEN = 0xFF309048, BLUE = 0xFF3850B0, YELLOW = 0xFFB8B800, DARK = 0x1F1F1F };

/* 0x8C07EE40: lights so many of a row */
static void light(kr_ctx *c, uint32_t from, uint32_t colour, int32_t all, int32_t lit) {
    ENTER(0x8c07ee40u);
    if (lit > all) lit = all;
    uint32_t *entry = kr_port_edit(PALETTES + (*VIEW(uint32_t, PALETTE_NOW) << 10) + 4u * from, 4u * (uint32_t)all);
    for (int32_t i = 0; i < lit; i++) {
        if (i) SPEND(7);
        *entry++ = colour;
    }
    for (int32_t i = lit; i < all; i++) {
        if (i > lit) SPEND(6);
        *entry++ = 0;
    }
}
PORT(8c07ee40) { light(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* 0x8C07EEC0: a bar with less than a third left flashes, the faster the less it is. */
static void show_bar(kr_ctx *c, uint32_t from, uint32_t colour, int32_t all, int32_t lit) {
    ENTER(0x8c07eec0u);
    FRAME(8);
    if (lit && 3 * lit < all && swd_quotient(c, *VIEW(int32_t, FRAMES), lit) & 2) colour = DARK;
    light(c, from, colour, all, lit);
}
PORT(8c07eec0) { show_bar(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* ---- what is around the vehicle ------------------------------------------------------------------------------------------------- */

/* 0x8C07EBC0: a point for everything, as far as `reach` pixels from the middle. What is farther away is at the edge. */
static float at_most(float *x, float *y, float most) {
    if (*x > most) {
        *y = *y * most / *x;
        *x = most;
    } else if (-most > *x) {
        *y = *y * -most / *x;
        *x = -most;
    }
    return *x;
}
static void show_around(kr_ctx *c, uint32_t vehicle, int32_t x, int32_t y, int32_t reach) {
    ENTER(0x8c07ebc0u);
    FRAME(84);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const float *m = v->is.at.m;
    EACH_NODE(node, ALL, 138) {
        uint32_t other = THING_AT(node);
        const struct object *o = VIEW(struct object, other);
        if (other == vehicle || o->kind == A_WEAPON || !(o->flags & CAN_BE_SEEN)) continue;
        float dx = (o->place.x - m[12]) * 0.5f, dz = (o->place.z - m[14]) * 0.5f;
        float ahead = -(m[8] * dx + m[10] * dz), aside = m[0] * dx + m[2] * dz;
        at_most(&aside, &ahead, (float)reach);
        at_most(&ahead, &aside, (float)reach);
        struct overlay p = {.x = (float)x + aside - 2.0f, .y = (float)y + ahead - 2.0f, .width = 4.0f, .height = 4.0f};
        p.depth = *VIEW(float, NEXT_ON_TOP) + ONTO_SCREEN;
        uint32_t colour = 0x60FF0000u;
        if (v->target == other) colour = 0x6000FF00u;
        else if (o->number < 0 && (MODE == 7 || MODE == 8)) colour = 0x607F7F7Fu;
        swd_fill_overlay(c, PLAIN_LIGHT, &p, colour);
    }
}
PORT(8c07ebc0) { show_around(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* ---- all of it --------------------------------------------------------------------------------------------------------------------- */

#define FRAME_TEXTURE  0x8C21B888u                  /* uint32_t: struct texture. Those of the bars are BARS and BARS_TOO. */
#define WEAPON_TEXTURE 0x8C21B474u
#define POWER_TEXTURE  0x8C21B884u
struct shown { uint32_t texture; float width, height; spot from, size; };       /* `texture`: where that is kept */
_Static_assert(sizeof(struct shown) == 28, "a picture for the display");
#define A_FRAME     0x8C0E8F94u                     /* struct shown */
#define SOME_BARS   0x8C0E8FB0u
#define WEAPON      0x8C0E8F28u                     /* the first of a column */
#define POWERS      0x8C21B890u                     /* [3] */
#define DROID       0x8C21B8E4u                     /* textures: a droid, */
#define BARS        0x8C21BD14u                     /* and the bars of an even player and of an odd one */
#define BARS_TOO    0x8C21B88Cu
#define ITS_PALETTE (IN_COLOURS + (uint32_t)offsetof(struct description, palette))       /* int32_t */
#define PALETTE_AT  0x8C21B470u                     /* int32_t: from which colour on */
#define ALMOST      0xC0FFFFFFu                     /* colour */
struct place { int16_t frame[2], bars[2], power[2]; };          /* in pairs of pixels */
#define PLACES      0x8C0E8EB0u
#define SCREEN      0x8C20C038u                     /* int32_t: how wide a view is, */
#define SCREEN_HIGH 0x8C20C0C8u                     /* and how high */

static uint32_t texture_of(uint32_t shown) { return *VIEW(uint32_t, VIEW(struct shown, shown)->texture); }
/* Smaller when there are four views */
static struct overlay overlay_of(uint32_t shown) {
    const struct shown *s = VIEW(struct shown, shown);
    struct overlay o = {.width = s->width, .height = s->height, .from = s->from, .size = s->size};
    o.depth = *VIEW(float, NEXT_ON_TOP) + ONTO_SCREEN;
    return o;
}
static int four_views(void) { return *VIEW(uint32_t, VIEW_COUNT) > 2; }
static void make_smaller(struct overlay *o) {
    if (!four_views()) return;
    o->width *= 0.75f;
    o->height *= 0.75f;
}
static int32_t quarters(uint8_t charge) { return charge ? (charge >> 6) + 1 : 0; }

/* 0x8C07EF20 */
void swd_show_display(kr_ctx *c, uint32_t vehicle, uint32_t place) {
    ENTER(0x8c07ef20u);
    FRAME(164);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct place *at = VIEW(struct place, PLACES + 12u * place);
    int32_t player = ~(int32_t)v->is.number;
    uint32_t half = (uint32_t)(player & 1) << 7;
    *EDIT(uint32_t, PALETTE_NOW) = four_views() ? (uint32_t)(player / 2) : 0;
    if (*VIEW(uint32_t, WITHOUT_ALL)) return;
    struct font *font = EDIT(struct font, *VIEW(uint32_t, FONT));
    font->set_red = font->set_green = font->set_blue = 128;

    struct overlay o = overlay_of(A_FRAME);
    make_smaller(&o);
    int32_t frame = swd_at_its_edge(2 * at->frame[0]), bars = swd_at_its_edge(2 * at->bars[0]);
    o.x = (float)frame;
    o.y = (float)(2 * at->frame[1]);
    swd_show_overlay(c, WITH_ALPHA, texture_of(A_FRAME), &o, ALMOST);
    o = overlay_of(SOME_BARS);
    make_smaller(&o);
    o.x = (float)bars;
    o.y = (float)(2 * at->bars[1]);
    *EDIT(int32_t, ITS_PALETTE) = 0;
    swd_show_overlay(c, IN_COLOURS, texture_of(SOME_BARS), &o, 0x80FFFFFFu);
    *EDIT(int32_t, ITS_PALETTE) = *VIEW(int32_t, PALETTE_AT) >> 4;
    swd_show_overlay(c, IN_COLOURS, *VIEW(uint32_t, player & 1 ? BARS_TOO : BARS), &o, 0xFFFFFFFFu);

    show_bar(c, half + 1u, BLUE, 32, (uint16_t)v->shown_shield >> 4);
    int32_t strength = swd_quotient(c, 32 * (uint16_t)v->is.strength, (uint16_t)v->is.full_strength);
    show_bar(c, half + 33u, GREEN, 32, strength > 1 ? strength : 1);
    show_bar(c, half + 65u, RED, 32, (uint16_t)v->shown_energy >> 4);
    light(c, half + 101u, RED, 4, quarters(v->shot_charge));
    light(c, half + 97u, RED, 4, quarters(v->special_charge));
    light(c, half | 105u, YELLOW, 8, v->hits);

    if (v->weapon) {
        o = overlay_of(WEAPON);
        make_smaller(&o);
        o.x = (float)(bars + (four_views() ? 42 : 56));
        o.y = (float)(2 * at->bars[1] + (four_views() ? 40 : 54));
        o.from.y = (float)((int8_t)VIEW(struct object, v->weapon)->what - 1) * o.size.y;
        swd_show_overlay(c, WITH_ALPHA, texture_of(WEAPON), &o, ALMOST);
    }
    /* It blinks for the last five seconds. */
    if (v->power && (((uint32_t)(int32_t)v->power_left & 31u) > 20 || (uint32_t)(int32_t)v->power_left > 300)) {
        uint32_t which = POWERS + 28u * (v->power - 1u);
        o = overlay_of(which);
        o.width = 48.0f;
        o.height = 32.0f;
        make_smaller(&o);
        o.x = (float)swd_at_its_edge(2 * at->power[0]);
        o.y = (float)(2 * at->power[1]);
        swd_show_overlay(c, WITH_ALPHA, texture_of(which), &o, ALMOST);
    }
    const spot *corner = &VIEW(struct window, WINDOW)->corner;
    uint32_t text = IN_FRAME(0);
    if (FOR_MONEY && (MODE != 8 || v->is.number == -1)) {
        uint32_t money = *VIEW(uint32_t, MONEY + 4u * (uint32_t)player);
        swd_print(c, text, 0x8C0DE594u, 1, &money);
        ON_STACK(8) swd_draw_text_at(c, *VIEW(uint32_t, FONT), text, whole(corner->x + (float)swd_at_its_edge(16)),
                                     whole(corner->y + (float)*VIEW(int32_t, SCREEN_HIGH) - 64.0f));
    } else if (MODE == 4 || MODE == 10) {           /* how many droids he has caught */
        uint32_t caught = v->final_blows;
        o = (struct overlay){.x = (float)swd_from_the_right(128), .y = (float)(*VIEW(int32_t, SCREEN_HIGH) - 64),
                             .width = 32.0f, .height = 48.0f, .size = {1.0f, 1.0f}};
        o.depth = *VIEW(float, NEXT_ON_TOP) + ONTO_SCREEN;
        swd_show_overlay(c, WITH_ALPHA, *VIEW(uint32_t, DROID), &o, ALMOST);
        swd_print(c, text, 0x8C0DE598u, 1, &caught);
        ON_STACK(8) swd_draw_text_at(c, *VIEW(uint32_t, FONT), text, whole(corner->x + o.x + 52.0f), whole(corner->y + o.y));
    }
    int32_t middle = four_views() ? 39 : 52;
    show_around(c, vehicle, frame + middle, 2 * at->frame[1] + middle, four_views() ? 37 : 50);
}
PORT(8c07ef20) { swd_show_display(c, c->r[4], c->r[5]); }

/* ---- the mark on a target ------------------------------------------------------------------------------------------------------------- */

#define MARK        0x8C21B8E8u                     /* uint32_t: its model. Three of its textures say how it is with the target. */
#define HOW_FULL    0x8C21B8F0u                     /* uint16_t[9]: textures, from full to empty */

/* 0x8C07F6E0: it comes nearer to the target while one aims (0 to 256), and turns by half until then. */
static void show_mark(kr_ctx *c, const vector *place, uint32_t model, const matrix *view, float size, float aim) {
    ENTER(0x8c07f6e0u);
    FRAME(84);
    matrix m = {{0}};
    vector v;
    swd_place(c, view, place, &v);
    if (size + size > v.z) size = 0.5f * v.z;
    v.x = v.x * aim * 0.00390625f;
    v.y = v.y * aim * 0.00390625f;
    v.z = v.z * aim * 0.00390625f;
    if (24.0f * v.z > 256.0f * size) {              /* It never becomes smaller than this. */
        float nearer = 10.666666984558105f * size / v.z;
        v.x *= nearer;
        v.y *= nearer;
        v.z *= nearer;
    }
    float half = 320.0f + (float)swd_margin();
    if (!(v.z * half > (v.x - size) * 512.0f) || !((v.x + size) * 512.0f > -v.z * half)) return;
    if (!(v.z * 240.0f > (v.y - size) * 512.0f) || !((v.y + size) * 512.0f > -v.z * 240.0f)) return;
    uint32_t turn = (uint32_t)whole(aim * 128.0f + 32768.0f);
    float cos = kr_turn_sine(turn + 0x4000u) * size * 0.0625f, sin = kr_turn_sine(turn) * size * 0.0625f;
    m.m[0] = m.m[5] = cos;
    m.m[1] = sin;
    m.m[4] = -sin;
    m.m[10] = 1.0f;
    m.m[12] = v.x;
    m.m[13] = v.y;
    m.m[14] = v.z;
    swd_draw_thing(c, model, &m);
}
PORT(8c07f6e0) {
    show_mark(c, VIEW(vector, c->r[4]), c->r[5], VIEW(matrix, c->r[6]), kr_f(c, 4), kr_f(c, 5));
}

/* 0x8C07F840 */
static uint32_t how_full(int32_t much) {            /* of 512 */
    int32_t eighths = (much * 9 + 511) / 512;
    if (much * 9 + 511 < 0 && (much * 9 + 511) % 512) eighths--;
    return eighths < 0 ? 0 : eighths > 8 ? 8 : (uint32_t)eighths;
}
void swd_mark_target(kr_ctx *c, uint32_t vehicle, uint32_t view) {
    ENTER(0x8c07f840u);
    FRAME(48);
    uint32_t target = VIEW(struct vehicle, vehicle)->target;
    const struct vehicle *t = VIEW(struct vehicle, target);
    if (!target || !(t->is.flags & CAN_BE_SEEN)) return;
    uint32_t mark = *VIEW(uint32_t, MARK);
    if (MODE != 4 && MODE != 10) {
        uint32_t full = (uint16_t)t->is.full_strength;
        int32_t strength = swd_quotient(c, (int32_t)(8u * (uint16_t)t->is.strength + full - 1u), (int32_t)full);
        swd_set_texture(c, mark, 0, *VIEW(uint16_t, HOW_FULL + 2u * (uint32_t)(8 - strength)));
        int drives = t->is.kind == A_VEHICLE;
        swd_set_texture(c, mark, 1, *VIEW(uint16_t, HOW_FULL + 2u * (drives ? 8u - how_full(t->energy) : 0u)));
        swd_set_texture(c, mark, 2, *VIEW(uint16_t, HOW_FULL + 2u * (drives ? 8u - how_full(t->shield) : 0u)));
    }
    float size = 3.0f > t->is.radius ? t->is.radius : 3.0f;
    show_mark(c, PLACE_IN(&t->is.at), mark, VIEW(matrix, view), size, (float)VIEW(struct vehicle, vehicle)->aim);
}
PORT(8c07f840) { swd_mark_target(c, c->r[4], c->r[5]); }

/* 0x8C07FA20: what this needs from the kits of the arena. In a hunt for droids it is their picture. */
#define DROID_KIT 0x8C2143F8u                       /* uint32_t */
static void take_from_kits(kr_ctx *c) {
    ENTER(0x8c07fa20u);
    FRAME(28);
    uint32_t kit = *VIEW(uint32_t, KITS), model;
    if (MODE == 4 || MODE == 10) {
        uint32_t droids = *VIEW(uint32_t, DROID_KIT);
        uint32_t piece = swd_piece_for(c, droids, *VIEW(uint32_t, OPTIONS) & OPTION_GUNGANS ? 61 : 0, 11);
        *EDIT(uint32_t, DROID) = VIEW(struct kit, droids)->textures + ((uint32_t)(uint16_t)piece_of(droids, piece)->number << 5);
        model = swd_model_of(c, kit, 3);
        *EDIT(uint32_t, MARK) = model;
    } else {
        model = swd_model_of(c, kit, 2);
        *EDIT(uint32_t, MARK) = model;
        swd_textures_of_movement(c, swd_movement_of(c, kit, 2), 0, HOW_FULL, 16);
        for (uint32_t i = 0; i < 3; i++) swd_set_texture(c, model, i, *VIEW(uint16_t, HOW_FULL));
    }
    *EDIT(uint32_t, model + 12u) |= 0x1002u;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(4);
        *EDIT(int16_t, 0x8C21B484u + 256u * i) = 0;
    }
}
PORT(8c07fa20) { take_from_kits(c); }

/* ---- before a match ---------------------------------------------------------------------------------------------------------------- */

/* What one learns of a picture: it can be smaller than its texture has to be. */
struct sizes { uint32_t known; int32_t used_width, used_height, width, height, palette; };

/* 0x8C07E800 */
static uint32_t load_picture(kr_ctx *c, uint32_t file, uint32_t bytes, struct sizes *s) {
    ENTER(0x8c07e800u);
    FRAME(32);
    uint32_t at = IN_FRAME(0);
    const struct picture_in_file *p = VIEW(struct picture_in_file, at);
    swd_pictures_in(c, file, at, (int32_t)bytes);
    *s = (struct sizes){*VIEW(uint32_t, PICTURE_KIND), *VIEW(int32_t, PICTURE_WIDTH), *VIEW(int32_t, PICTURE_HEIGHT),
                        (int32_t)p->width, (int32_t)p->height, (int32_t)p->palette};
    uint32_t texture = swd_next_texture(c);
    ON_STACK(4) swd_load_texture(c, texture, p->pixels, p->kind, p->width, p->height);
    return texture;
}
PORT(8c07e800) { c->r[0] = load_picture(c, c->r[4], c->r[5], EDIT(struct sizes, c->r[6])); }

/* 0x8C07E880 */
static void show_what_is_used(kr_ctx *c, uint32_t shown, const struct sizes *s) {
    ENTER(0x8c07e880u);
    if (s->known) EDIT(struct shown, shown)->size = (spot){(float)s->used_width / (float)s->width, (float)s->used_height / (float)s->height};
}
PORT(8c07e880) { show_what_is_used(c, c->r[4], VIEW(struct sizes, c->r[5])); }

/* 0x8C07E8C0: the pictures come from a table: where each of them begins, and the next one. */
#define ITS_FONT  0x8C0DE574u                       /* "Shared\\HUD.FNT" */
#define ITS_TABLE 0x8C0DE584u                       /* "shared\\HUD.TBL" */
static uint32_t load_from(kr_ctx *c, uint32_t table, uint32_t which, struct sizes *s) {
    const uint32_t *begins = kr_port_view(table + 4u * which, 8);
    return load_picture(c, table + begins[0], begins[1] - begins[0], s);
}
void swd_load_display(kr_ctx *c) {
    ENTER(0x8c07e8c0u);
    FRAME(108);
    take_from_kits(c);
    uint32_t mark = *VIEW(uint32_t, MARK);
    if (mark) swd_never_hidden(c, mark);
    uint32_t made = swd_make_font(c, swd_load(c, ITS_FONT), 35);
    *EDIT(uint32_t, FONT) = made;
    CALL(0x8C055F20u);                              /* does nothing */
    struct font *font = EDIT(struct font, made);
    font->set_red = font->set_green = font->set_blue = 128;

    /* For steering: the farther the stick, the more a bit more of it does. */
    for (int32_t i = -128; i < 128; i++) {
        if (i > -128) SPEND(23);
        *EDIT(float, STEERING_BY_STICK + 4u * (uint32_t)(i + 128)) = (float)(i * i * i / 3072) * (1.0f / 4096.0f);
    }

    struct sizes *s = EDIT(struct sizes, IN_FRAME(0));
    uint32_t table = swd_load_sized(c, ITS_TABLE, IN_FRAME(52)), texture;
    texture = load_from(c, table, 1, s);
    *EDIT(uint32_t, FRAME_TEXTURE) = texture;
    show_what_is_used(c, A_FRAME, s);
    /* Both pictures of bars have 128 colours, and the second one's go behind the first one's. Those in memory are for what
     * changes them: for each view the bars of two players. */
    texture = load_from(c, table, 3, s);
    *EDIT(uint32_t, BARS_TOO) = texture;
    *EDIT(int32_t, ONLY_SO_MANY) = 128;
    *EDIT(int32_t, ONLY_THERE) = s->palette;
    texture = load_from(c, table, 2, s);
    *EDIT(uint32_t, BARS) = texture;
    swd_copy_colours(c, 0, s->palette, 128);
    *EDIT(int32_t, ONLY_SO_MANY) = -1;
    *EDIT(int32_t, ONLY_THERE) = -1;
    int32_t palette = s->palette;
    *EDIT(int32_t, PALETTE_AT) = palette;
    *EDIT(int32_t, ITS_PALETTE) = palette;
    EDIT(struct description, IN_COLOURS)->header.words[3] |= ((uint32_t)palette & ~15u) << 17;
    const uint32_t *colours = kr_port_view(PALETTE_RAM + 4u * (uint32_t)palette, 1024);
    swd_copy_blocks(c, kr_port_edit(PALETTES, 1024), colours, 64);
    swd_copy_blocks(c, kr_port_edit(PALETTES + 1024u, 1024), colours, 64);
    show_what_is_used(c, SOME_BARS, s);

    texture = load_from(c, table, 4, s);
    *EDIT(uint32_t, WEAPON_TEXTURE) = texture;
    show_what_is_used(c, WEAPON, s);
    struct shown *weapons = kr_port_edit(WEAPON, 2 * sizeof(struct shown));
    weapons[0].size.y *= 0.25f;
    weapons[1].size = weapons[0].size;

    texture = load_from(c, table, 5, s);
    *EDIT(uint32_t, POWER_TEXTURE) = texture;
    show_what_is_used(c, POWERS, s);
    struct shown *powers = kr_port_edit(POWERS, 3 * sizeof(struct shown));
    spot size = powers[0].size;
    for (int32_t i = 0; i < 3; i++) {
        if (i) SPEND(21);
        powers[i] = (struct shown){POWER_TEXTURE, 22.0f, 30.0f, {0.0f, (float)i * size.y * (1.0f / 3.0f)}, {size.x, size.y * (1.0f / 3.0f)}};
    }
    swd_free(c, table);
}
PORT(8c07e8c0) { swd_load_display(c); }

/* ---- notes ----------------------------------------------------------------------------------------------------------------------------- */

struct note { uint32_t text; int8_t rank; uint8_t unknown[3]; };
#define NOTES 0x8C0E9028u                           /* struct note[] */
struct shown_note {                                 /* a message (text.h) with more in what that leaves unused */
    int16_t left, typed, x, y;
    uint8_t flags, which, sound, length;
    uint8_t text[244];
};
_Static_assert(sizeof(struct shown_note) == 256, "a note");
#define SHOWN_NOTE(player) (0x8C21B484u + 256u * (uint32_t)(player))
enum { SOUND_TYPES = 18, SOUND_MATTERS = 19 };
enum { NOTE_AT_THE_TOP = 32 };

/* 0x8C07FBC0: one that matters less than what is shown is not. */
void swd_note(kr_ctx *c, uint32_t vehicle, uint32_t which, uint32_t argument) {
    ENTER(0x8c07fbc0u);
    FRAME(288);
    int32_t number = VIEW(struct object, vehicle)->number;
    if (number >= 0 || !(*VIEW(uint32_t, OPTIONS) & OPTION_NOTES)) return;
    uint32_t at = SHOWN_NOTE(~number);
    struct shown_note *n = EDIT(struct shown_note, at);
    const struct note *t = VIEW(struct note, NOTES + 8u * which);
    if (n->left && t->rank < VIEW(struct note, NOTES + 8u * n->which)->rank) return;
    if (!n->left || which != n->which) n->typed = 0;
    int several = *VIEW(uint32_t, VIEW_COUNT) > 1;
    uint32_t text = IN_FRAME(0);
    swd_print(c, text, t->text, 1, &argument);
    ON_STACK(8) {
        swd_break_lines(c, VIEW(struct font, *VIEW(uint32_t, FONT)), text, at + 12u, several ? 280 : 360);
        n->length = (uint8_t)swd_text_length(c, at + 12u);
    }
    n->left = 120;
    n->flags = t->rank ? CENTRED | NO_FADING | 4 : CENTRED | NO_FADING;
    n->which = (uint8_t)which;
    n->x = (int16_t)(*VIEW(int32_t, SCREEN) / 2);
    n->y = several ? 144 : NOTE_AT_THE_TOP;
    if (!n->sound) n->sound = (uint8_t)swd_keep_sound(c);
}
PORT(8c07fbc0) { swd_note(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07FD20 and 0x8C07FB60 */
void swd_end_note(kr_ctx *c, int32_t player) {
    ENTER(0x8c07fd20u);
    FRAME(16);
    struct shown_note *n = EDIT(struct shown_note, SHOWN_NOTE(player));
    swd_stop_sound(c, n->sound);
    n->sound = 0;
    n->left = 0;
}
PORT(8c07fd20) { swd_end_note(c, (int32_t)c->r[4]); }
void swd_end_display(kr_ctx *c) {
    ENTER(0x8c07fb60u);
    FRAME(16);
    swd_free_model(c, *VIEW(uint32_t, MARK));
    swd_free_font(c, *VIEW(uint32_t, FONT));
    for (int32_t i = 0; i < 4; i++) {
        if (i) SPEND(5);
        swd_end_note(c, i);
    }
}
PORT(8c07fb60) { swd_end_display(c); }

/* 0x8C07FD60: a note stays for as long as it took to type it, fades, and makes a noise for each letter. */
void swd_show_note(kr_ctx *c, uint32_t player, int32_t time) {
    ENTER(0x8c07fd60u);
    FRAME(20);
    uint32_t at = SHOWN_NOTE(player);
    struct shown_note *n = EDIT(struct shown_note, at);
    if (!n->left) return;
    int32_t late = n->typed - 4 * n->length - 32;
    uint32_t font = *VIEW(uint32_t, FONT);
    if (late > 0) {
        if (late > 64) {
            n->left = 0;
            late = 64;
        }
        struct font *f = EDIT(struct font, font);
        f->set_red = f->set_green = f->set_blue = (uint8_t)(128 - 2 * late);
    }
    if (swd_margin() || swd_is_own_view()) n->x = (int16_t)(*VIEW(int32_t, SCREEN) / 2);        /* It was counted out for the console's */
    if (swd_is_own_view()) n->y = NOTE_AT_THE_TOP;                      /* picture, and with several views it is lower. */
    swd_show_message(c, at, font, time);
    int32_t letter = n->typed / 4;
    if (!n->sound || !(n->typed & 8) || letter >= n->length || n->text[letter] == ' ') return;
    ON_STACK(4) swd_play_on(c, n->sound, *VIEW(uint32_t, SOUNDS), n->flags & 4 ? SOUND_MATTERS : SOUND_TYPES, 32, 0);
    swd_only_for(n->sound, player);
}
PORT(8c07fd60) { swd_show_note(c, c->r[4], (int32_t)c->r[6]); }

/* ---- numbers that fly off ----------------------------------------------------------------------------------------------------------------- */

#define DIGITS  0x8C0E9120u                         /* uint16_t[10]: pieces of the arena's kit */
#define NO_TURN 0x8C0E8BECu                         /* matrix */

/* 0x8C07FE60: `place` is how far in a tick. */
PORT(8c07fe60) {
    ENTER(0x8c07fe60u);
    FRAME(4);
    uint32_t object = c->r[4], message = c->r[5];
    c->r[0] = 0;
    if (message == TICK) {
        vector *at = swd_at(object);
        const vector *flies = &VIEW(struct object, object)->place;
        at->x += flies->x;
        at->y += flies->y;
        at->z += flies->z;
    } else if (message == REACHED) {
        swd_delete_second(c, object);
        c->r[0] = (uint32_t)-2;
    }
}

/* 0x8C07FF00: an object with a digit for each child */
static uint32_t make_number(kr_ctx *c, int32_t number) {
    ENTER(0x8c07ff00u);
    FRAME(40);
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    int32_t count = 0;
    for (;;) {
        uint32_t digit = swd_make(c, *VIEW(uint32_t, KITS), *VIEW(uint16_t, DIGITS + 2u * (uint32_t)(number % 10)), sizeof(struct object),
                                  WITH_MOVEMENT);
        swd_hang_first(c, object, digit);
        struct object *d = EDIT(struct object, digit);
        swd_copy_blocks(c, &d->at, VIEW(matrix, NO_TURN), 4);
        d->flags |= FACES_US | FACES_US_AS_IT_IS;
        count++;
        number /= 10;
        if (!number) break;
        SPEND(40);
    }
    float x = (float)-count * 0.15625f;
    for (uint32_t digit = VIEW(struct object, object)->child; digit;) {
        struct object *d = EDIT(struct object, digit);
        d->at.m[12] = x;
        x += 0.3125f;
        digit = d->sibling;
        if (digit) SPEND(7);
    }
    EDIT(struct object, object)->flags |= FACES_US | GONE | MOVES | FACES_US_AS_IT_IS;
    return object;
}
PORT(8c07ff00) { c->r[0] = make_number(c, (int32_t)c->r[4]); }

/* 0x8C080000 */
void swd_float_number(kr_ctx *c, int32_t number, uint32_t place, uint32_t flies) {
    ENTER(0x8c080000u);
    FRAME(20);
    uint32_t object = make_number(c, number);
    struct object *o = EDIT(struct object, object);
    o->method = 0x8C07FE60u;
    o->place = *VIEW(vector, place);
    swd_show_second(c, object);
    swd_is_told_now(c, object);
    o->place = *VIEW(vector, flies);
}
PORT(8c080000) { swd_float_number(c, (int32_t)c->r[4], c->r[5], c->r[6]); }
