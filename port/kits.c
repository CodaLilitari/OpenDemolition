/* OpenDemolition's port: kits, as they come from a file: models, pieces and textures in one block, with a distance in place of
 * each address.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "models.h"
#include "objects.h"
#include "sound.h"

/* Three tables, each with how many there are and how far from here it is. The last has one more, where the last one ends. */
struct content { int32_t shape_count; uint32_t shapes; int32_t piece_count; uint32_t pieces; int32_t file_count; uint32_t files; };

/* ---- distances that become addresses ------------------------------------------------------------------------------------ */

static void add_unless_0(uint32_t *distance, uint32_t to) {
    if (*distance) *distance += to;
}
static void add_to_table(kr_ctx *c, uint32_t table, int32_t count, unsigned cycles) {
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(cycles);
        *EDIT(uint32_t, table + 4u * (uint32_t)i) += table;
    }
}

/* A shape's parts, points and so on: distances from the shape. Its lamps are a list. */
static void unpack_shape(kr_ctx *c, uint32_t shape) {
    struct shape *s = EDIT(struct shape, shape);
    s->parts += shape;
    for (uint32_t i = 0; (int32_t)i < (int32_t)s->part_count; i++) {
        if (i) SPEND(42);
        uint32_t *at = EDIT(uint32_t, s->parts + 4u * i);
        *at += shape;
        struct part *p = EDIT(struct part, *at);
        p->strips += shape;
        add_unless_0(&p->unknown[1], shape);
        add_unless_0(&p->unknown[2], shape);
        add_unless_0(&p->places, shape);
        add_unless_0(&p->unknown_too, shape);
    }
    s->points += shape;
    add_unless_0(&s->normals, shape);
    add_unless_0(&s->lights, shape);
    add_unless_0(&s->unknown_too[1], shape);
    add_unless_0(&s->unknown_too[2], shape);
    s->materials += shape;
    if (s->lamps) {
        s->lamps += shape;
        for (uint32_t lamp = s->lamps; *VIEW(uint32_t, lamp);) {
            uint32_t *next = EDIT(uint32_t, lamp);
            *next += shape;
            lamp = *next;
            if (*VIEW(uint32_t, lamp)) SPEND(8);
        }
    }
    if (!(s->flags & OWN_LIGHT)) return;
    for (uint32_t i = 0; (int32_t)i < (int32_t)s->point_count; i++) {
        if (i) SPEND(27);
        argb *light = EDIT(argb, s->lights + 16u * i);
        *light = (argb){light->a * 255.5f, light->r * 255.5f, light->g * 255.5f, light->b * 255.5f};
    }
    for (uint32_t i = 0; (int32_t)i < (int32_t)s->part_count; i++) {
        if (i) SPEND(11);
        EDIT(struct material, s->materials + 96u * i)->flags &= ~(uint32_t)UNLIT;
    }
}

/* ---- materials --------------------------------------------------------------------------------------------------------------- */

enum { FLIPPED = 0xC, NOT_REPEATED = 0x30 };        /* two more flags of a material: how its texture goes on past its edges */

static struct header describe(kr_ctx *c, uint32_t description, uint32_t texture, uint32_t flags) {
    struct description *d = EDIT(struct description, description);
    d->texture = texture;
    d->set = 0x3000u;                               /* only the next two */
    d->flip = flags & FLIPPED ? 3u : 0u;
    d->clamp = flags & (FLIPPED | NOT_REPEATED) ? 0u : 3u;
    swd_describe(c, description);
    return d->header;
}

/* One is described for each part of a shape. */
static void unpack_material(kr_ctx *c, struct material *m, uint32_t textures) {
    uint32_t flags = m->flags, description;
    if (flags & SHINY) {
        swd_describe(c, SHINY_MATERIAL);
        m->header = VIEW(struct description, SHINY_MATERIAL)->header;
    } else if (!(flags & TEXTURED)) {
        SPEND(18);
        m->header = VIEW(struct description, PLAIN_MATERIAL)->header;
    } else {
        if (!(flags & THROUGH)) {
            description = flags & MIXED ? MIXED_MATERIAL : TEXTURED_MATERIAL;
        } else if (flags & (BLENDED | ADDED)) {
            description = flags & BLENDED ? BLENDED_MATERIAL : ADDED_MATERIAL;
            m->colour = (argb){flags & BLENDED ? m->strength : 1.0f, m->strength, m->strength, m->strength};
        } else {
            description = THROUGH_MATERIAL;
            m->colour.a = 0.5f;
        }
        m->header = describe(c, description, textures + 32u * (flags & TEXTURE_MOVES ? m->texture : m->moving), flags);
    }
    if (m->texture_too) m->header_too = describe(c, SECOND_TEXTURE, textures + 32u * m->texture_too, flags);
    else memset(&m->header_too, 0xFF, sizeof m->header_too);
}

/* ---- all of it ------------------------------------------------------------------------------------------------------------------- */

/* 0x8C05D580: a kit of it. Its movements and sounds come from other chunks. */
uint32_t swd_unpack_kit(kr_ctx *c, uint32_t content, uint32_t movements) {
    ENTER(0x8c05d580u);
    FRAME(3132);
    uint32_t kit = swd_allocate(c, sizeof(struct kit));
    struct content *t = EDIT(struct content, content);
    t->shapes += content;
    *EDIT(struct kit, kit) = (struct kit){.pieces = content, .movements = movements, .shapes = t->shapes,
                                          .textures = VIEW(struct kit, kit)->textures};
    for (int32_t i = 0; i < t->shape_count; i++) {
        if (i) SPEND(164);
        uint32_t *at = EDIT(uint32_t, t->shapes + 4u * (uint32_t)i);
        *at += t->shapes;
        unpack_shape(c, *at);
    }
    t->pieces += content;
    add_to_table(c, t->pieces, t->piece_count, 9);
    t->files += content;
    add_to_table(c, t->files, t->file_count + 1, 10);

    uint32_t pictures = IN_FRAME(0);                   /* struct picture_in_file[128] */
    for (uint32_t i = 0; (int32_t)i < t->file_count; i++) {
        SPEND(66);
        const uint32_t *file = kr_port_view(t->files + 4u * i, 8);
        uint32_t count = swd_pictures_in(c, file[0], pictures, (int32_t)(file[1] - file[0]));
        for (uint32_t n = 0; (int32_t)n < (int32_t)count; n++) {
            if (n) SPEND(35);
            const struct picture_in_file *p = VIEW(struct picture_in_file, pictures + (uint32_t)sizeof(struct picture_in_file) * n);
            uint32_t texture = swd_next_texture(c);
            if (!i && !n) EDIT(struct kit, kit)->textures = texture;            /* The others follow it. */
            ON_STACK(4) swd_load_texture(c, texture, p->pixels, p->kind, p->width, p->height);
        }
    }

    for (uint32_t i = 0; (int32_t)i < t->shape_count; i++) {
        if (i) SPEND(299);
        const struct shape *s = VIEW(struct shape, *VIEW(uint32_t, t->shapes + 4u * i));
        for (uint32_t n = 0; (int32_t)n < (int32_t)s->part_count; n++) {
            if (n) SPEND(277);
            unpack_material(c, EDIT(struct material, s->materials + 96u * n), VIEW(struct kit, kit)->textures);
        }
    }
    return kit;
}
PORT(8c05d580) { c->r[0] = swd_unpack_kit(c, c->r[4], c->r[5]); }

/* 0x8C05DD60 */
#define NOT_ITS_OWN 1u                              /* `unknown` of a kit: what it consists of belongs to somebody else */
void swd_free_kit(kr_ctx *c, uint32_t kit) {
    ENTER(0x8c05dd60u);
    FRAME(16);
    const struct kit *k = VIEW(struct kit, kit);
    if (k->pieces && k->shapes != VIEW(struct content, k->pieces)->shapes) swd_free(c, k->shapes);
    if (!(k->unknown & NOT_ITS_OWN)) {
        if (k->pieces) swd_free(c, k->pieces);
        if (k->movements) swd_free(c, k->movements);
        if (k->sounds) swd_free_sounds(c, k->sounds);
    }
    swd_free(c, kit);
}
PORT(8c05dd60) { swd_free_kit(c, c->r[4]); }
