/* OpenDemolition's port: drawing a view of the arena with everything in it.
 *
 * A thing that hangs on another is drawn with it, from a matrix that is worked out on the way down. From
 * far away many have a simpler model, or a picture that always faces the camera. Creatures have a skin:
 * one model whose points follow several bones, which are objects that hang on it. And some things have
 * a shadow, a flat model that lies on whatever is under them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "objects.h"
#include "own_view.h"
#include "terrain.h"

#include <math.h>

/* What scene.c needs to know of a model and its shape (models.c) */
struct model { uint32_t shape, unknown[2], flags, unknown_too, points; };
enum { SKIN = 0x20, BONE = 0x40, PASSED_ON = 0x100 };       /* flags of a model; the last one goes on to what hangs on it */
struct shape {
    uint32_t unknown[3];
    uint32_t own_points;                            /* of a bone or a skin, */
    uint32_t point_count, unknown_too[3];
    uint32_t points, weights, order;                /* how many points it has with those of other bones, them, and theirs */
};
struct weighted { vector place; union { uint32_t which; float weight; } bone; };

#define NO_TURN       0x8C0E8BECu                   /* matrix */
#define FACING_US     0x8C20BFB4u                   /* matrix: the turn of something upright that faces the camera */
#define FAR_OFF       64.0f

static int has_model(uint32_t object) { return VIEW(struct object, object)->model != 0; }
static struct model *model_of(uint32_t object) { return EDIT(struct model, VIEW(struct object, object)->model); }

/* Something flat that is to face the camera: either as it is, or upright. */
static void face_camera(kr_ctx *c, const struct object *o, matrix *m, uint32_t as_it_is) {
    if (o->flags & FACES_US_AS_IT_IS) swd_copy_turn(c, m, as_it_is ? VIEW(matrix, as_it_is) : &o->at, 5, 14);
    else if (as_it_is && o->at.m[15] == 0.0f) swd_copy_turn(c, m, VIEW(matrix, FACING_US), 5, 14);
    else swd_keep_upright(c, m);
}

static void draw_model_of(kr_ctx *c, uint32_t object, matrix *m) {
    swd_draw_thing(c, VIEW(struct object, object)->model, m);
    uint32_t child = VIEW(struct object, object)->child;
    if (model_of(object)->flags & PASSED_ON && child && has_model(child)) model_of(child)->flags |= PASSED_ON;
}

/* ---- skins -------------------------------------------------------------------------------------------------------- */

static void draw_beside(kr_ctx *c, uint32_t object, const matrix *parent);

/* 0x8C074440: puts the points of a bone, of those beside it and of what hangs on them where they are now. A bone also
 * pulls at points of others. What is not a bone is drawn. Returns where the points of the next bone go. */
static uint32_t pull(kr_ctx *c, uint32_t object, const matrix *parent, uint32_t points, const matrix *view) {
    ENTER(0x8c074440u);
    FRAME(152);
    int drawn = 0;
    for (;;) {
        matrix m;
        swd_combine(c, parent, &VIEW(struct object, object)->at, &m);
        if (has_model(object) && model_of(object)->flags & BONE) {
            const struct shape *s = VIEW(struct shape, model_of(object)->shape);
            int32_t count = (int32_t)s->points;
            for (int32_t i = 0; i < count; i++) {
                if (i) SPEND(34);
                const struct weighted *from = VIEW(struct weighted, s->weights + 16u * (uint32_t)i);
                struct weighted *to = EDIT(struct weighted, points + 16u * (uint32_t)i);
                to->place = swd_moved(&m, &from->place);
                to->bone = from->bone;
            }
            for (int32_t i = count < 0 ? 0 : count, first = i; i < (int32_t)s->own_points; i++) {
                if (i != first) SPEND(56);
                const struct weighted *from = VIEW(struct weighted, s->weights + 16u * (uint32_t)i);
                struct weighted *to = EDIT(struct weighted, points + 16u * from->bone.which);
                vector here = swd_moved(&m, &from->place);
                float weight = to->bone.weight, rest = 1.0f - weight;
                to->place.x = to->place.x * weight + here.x * rest;
                to->place.y = to->place.y * weight + here.y * rest;
                to->place.z = to->place.z * weight + here.z * rest;
            }
            points += 16u * (uint32_t)count;
            uint32_t child = VIEW(struct object, object)->child;
            if (child) points = pull(c, child, &m, points, view);
        } else if (!drawn) {
            swd_combine(c, view, parent, &m);
            draw_beside(c, object, &m);
            drawn = 1;
        }
        object = VIEW(struct object, object)->sibling;
        if (!object) return points;
        SPEND(222);
    }
}
PORT(8c074440) { c->r[0] = pull(c, c->r[4], VIEW(matrix, c->r[5]), c->r[6], VIEW(matrix, c->r[7])); }

/* 0x8C074660: a skin's points from its bones. The original also returns where its weights are, for a routine that does
 * nothing with them any more (0x8C074720). */
static uint32_t make_skin(kr_ctx *c, uint32_t object, const matrix *m) {
    ENTER(0x8c074660u);
    FRAME(24);
    const struct model *model = model_of(object);
    const struct shape *s = VIEW(struct shape, model->shape);
    uint32_t weights = s->weights, points = swd_allocate(c, s->points << 4);
    swd_copy(c, points, weights, s->own_points << 4);
    pull(c, VIEW(struct object, object)->child, VIEW(matrix, NO_TURN), points + (s->own_points << 4), m);
    for (int32_t i = 0; i < (int32_t)s->point_count; i++) {
        if (i) SPEND(17);
        uint32_t which = *VIEW(uint32_t, s->order + 4u * (uint32_t)i);
        *EDIT(vector, model->points + 12u * (uint32_t)i) = *VIEW(vector, points + 16u * which);
    }
    swd_free(c, points);
    return weights;
}
PORT(8c074660) { c->r[0] = make_skin(c, c->r[4], VIEW(matrix, c->r[5])); }

static void draw_skin(kr_ctx *c, uint32_t object, matrix *m) {
    make_skin(c, object, m);
    swd_draw_thing(c, VIEW(struct object, object)->model, m);
    ENTER(0x8c074720u);
}

/* ---- shadows -------------------------------------------------------------------------------------------------------- */

struct shadow { uint32_t model; matrix at; float width, length; };
#define FLAT 8u                                     /* flag of a shadow's model: it only leans, and never turns */

/* 0x8C08D0A0: puts it on whatever is under the object */
void swd_place_shadow(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08d0a0u);
    FRAME(196);
    struct shadow *s = EDIT(struct shadow, VIEW(struct object, object)->shadow);
    const matrix *m = VIEW(matrix, swd_in_world(c, object));
    uint32_t kind = swd_ground_of_cell_at(c, m->m[12], m->m[14]);
    float ground = *VIEW(int16_t, kind + 30u) & 4 ? NO_GROUND : swd_height_at(c, m->m[12], m->m[14]), height = 0.0f;
    s->at.m[12] = m->m[12];
    s->at.m[14] = m->m[14];
    uint32_t topmost = swd_topmost(c, object);
    vector up;
    for (int i = 0; i < 2 && height == 0.0f; i++) {
        uint32_t under = VIEW(struct object, topmost)->others[i];
        if (!under) break;
        height = swd_height_on(c, under, PLACE_IN(m), &up, ground);
    }
    s->at.m[13] = height;
    if (height == 0.0f) {
        s->at.m[13] = ground;
        swd_smooth_slope_at(c, &up, m->m[12], m->m[14]);
    }
    float width = s->width;
    if (VIEW(struct model, s->model)->flags & FLAT) {
        s->at.m[0] = s->at.m[10] = width;
        s->at.m[2] = s->at.m[4] = s->at.m[5] = s->at.m[6] = s->at.m[8] = 0.0f;
        s->at.m[1] = -up.x * width / up.y;
        s->at.m[9] = -up.z * width / up.y;
        return;
    }
    float lean_x = up.y == 0.0f ? 16.0f * -up.x : -up.x / up.y, lean_z = up.y == 0.0f ? 16.0f * -up.z : -up.z / up.y;
    matrix lean = {{1.0f, lean_x, 0, 0, 0, 0, 0, 0, 0, lean_z, 1.0f, 0, 0, 0, 0, 0}}, turned = {{0}};
    vector size = {m->m[5] > 0.0f ? width : -width, 0.0f, s->length};
    swd_stretched(c, m, &size, &turned);
    swd_turn_both(c, &lean, &turned, &s->at);
}
PORT(8c08d0a0) { swd_place_shadow(c, c->r[4]); }

/* 0x8C08D2C0: not where it would be under water */
static void draw_shadow(kr_ctx *c, uint32_t shadow) {
    ENTER(0x8c08d2c0u);
    FRAME(72);
    const struct shadow *s = VIEW(struct shadow, shadow);
    if (!(s->at.m[14] > *VIEW(float, LIQUID_END)) && !(*VIEW(float, LIQUID) > s->at.m[13])) return;
    matrix m;
    swd_combine(c, VIEW(matrix, VIEW_MATRIX), &s->at, &m);
    swd_draw_thing(c, s->model, &m);
}
PORT(8c08d2c0) { draw_shadow(c, c->r[4]); }

/* 0x8C08D020, 0x8C08D320 and 0x8C08D060: makes one of a model, gives it to an object, and gives it back */
static uint32_t make_shadow(kr_ctx *c, uint32_t model, float width, float length) {
    ENTER(0x8c08d020u);
    FRAME(16);
    uint32_t shadow = swd_allocate(c, sizeof(struct shadow));
    struct shadow *s = EDIT(struct shadow, shadow);
    s->model = model;
    s->width = width;
    s->length = length;
    return shadow;
}
PORT(8c08d020) { c->r[0] = make_shadow(c, c->r[4], kr_f(c, 4), kr_f(c, 5)); }
static void give_shadow(kr_ctx *c, uint32_t object, uint32_t model) {
    ENTER(0x8c08d320u);
    FRAME(8);
    EDIT(struct object, object)->shadow = make_shadow(c, model, 1.0f, 1.0f);
}
PORT(8c08d320) { give_shadow(c, c->r[4], c->r[5]); }
void swd_free_shadow(kr_ctx *c, uint32_t shadow) {
    ENTER(0x8c08d060u);
    FRAME(8);
    if (!shadow) return;
    swd_free_model(c, VIEW(struct shadow, shadow)->model);
    swd_free(c, shadow);
}
PORT(8c08d060) { swd_free_shadow(c, c->r[4]); }

/* 0x8C08D340: as large as its boxes reach to the east and the north, or as itself if it has no bounds */
static void give_shadow_of_size(kr_ctx *c, uint32_t object, uint32_t model) {
    ENTER(0x8c08d340u);
    FRAME(64);
    struct object *o = EDIT(struct object, object);
    float width = o->radius, length = o->radius;
    int first = 1;
    for (uint32_t bounds = o->bounds; bounds && VIEW(struct bounds, bounds)->kind;) {
        const struct bounds *b = VIEW(struct bounds, bounds);
        if (b->kind == BOX) {
            if (first || b->is.box.high.x > width) width = b->is.box.high.x;
            if (first || b->is.box.high.z > length) length = b->is.box.high.z;
            first = 0;
            bounds += 28u;
        } else {
            bounds += 4u + 20u * b->how;
        }
        if (VIEW(struct bounds, bounds)->kind) SPEND(109);
    }
    o->shadow = make_shadow(c, model, width, length);
}
PORT(8c08d340) { give_shadow_of_size(c, c->r[4], c->r[5]); }

/* 0x8C08D4A0, 0x8C08D4E0 and 0x8C08D520 */
void swd_give_shadow(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08d4a0u);
    FRAME(8);
    give_shadow_of_size(c, object, swd_model_of(c, *VIEW(uint32_t, KITS), 0));
}
void swd_give_flat_shadow(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08d4e0u);
    FRAME(8);
    uint32_t model = swd_model_of(c, *VIEW(uint32_t, KITS), 1);
    EDIT(struct model, model)->flags |= FLAT;
    give_shadow_of_size(c, object, model);
}
int swd_give_own_shadow(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08d520u);
    FRAME(12);
    const struct object *o = VIEW(struct object, object);
    uint32_t piece = swd_piece_for(c, o->kit, o->piece, IS_SHADOW);
    if (!piece) return 0;
    give_shadow(c, object, swd_model_of(c, o->kit, piece));
    return 1;
}
PORT(8c08d4a0) { swd_give_shadow(c, c->r[4]); }
PORT(8c08d4e0) { swd_give_flat_shadow(c, c->r[4]); }
PORT(8c08d520) { c->r[0] = (uint32_t)swd_give_own_shadow(c, c->r[4]); }

/* ---- objects -------------------------------------------------------------------------------------------------------- */

/* 0x8C074740: an object that hangs on another, and those beside it */
static void draw_beside(kr_ctx *c, uint32_t object, const matrix *parent) {
    ENTER(0x8c074740u);
    FRAME(164);
    for (;;) {
        const struct object *o = VIEW(struct object, object);
        if (!(o->flags & UNSEEN)) {
            matrix m;
            swd_combine(c, parent, &o->at, &m);
            if (o->flags & FACES_US) face_camera(c, o, &m, 0);
            uint32_t flags = o->model ? model_of(object)->flags : 0;
            if (flags & SKIN) {
                draw_skin(c, object, &m);
            } else if (!(flags & BONE)) {
                if (o->model) draw_model_of(c, object, &m);
                if (o->flags & HAS_SHADOW) {
                    if (!(o->flags & STAYS)) swd_place_shadow(c, object);
                    draw_shadow(c, o->shadow);
                }
                if (o->child) draw_beside(c, o->child, &m);
            }
        }
        object = o->sibling;
        if (!object) return;
        SPEND(127);
    }
}
PORT(8c074740) { draw_beside(c, c->r[4], VIEW(matrix, c->r[5])); }

/* 0x8C0748A0: from far away. `m` is where it is before the camera. */
static void draw_far(kr_ctx *c, uint32_t object, matrix *m) {
    ENTER(0x8c0748a0u);
    FRAME(92);
    const struct object *o = VIEW(struct object, object);
    if (o->far_model) {
        if (o->flags & (FACES_US | FAR_FACES_US)) face_camera(c, o, m, NO_TURN);
        swd_draw_thing(c, o->far_model, m);
    }
    for (uint32_t child = o->child; child;) {
        const struct object *k = VIEW(struct object, child);
        if (!(k->flags & UNSEEN) && (k->far_model || k->far_from != 0.0f)) {
            matrix there;
            swd_combine(c, m, &k->at, &there);
            there.m[15] = m->m[15] == 0.0f && k->at.m[15] == 0.0f ? 0.0f : 1.0f;
            draw_far(c, child, &there);
        }
        child = k->sibling;
        if (child) SPEND(39);
    }
}
PORT(8c0748a0) { draw_far(c, c->r[4], EDIT(matrix, c->r[5])); }

/* 0x8C0749E0: one that hangs on nothing. A match for one keeps the better models for half as far again (DETAIL in game.c). */
#define MORE_WITH_ONE 1.5f
static void draw_object(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0749e0u);
    FRAME(160);
    const struct object *o = VIEW(struct object, object);
    if (o->flags & UNSEEN || !swd_visible(c, PLACE_IN(&o->at), o->radius)) return;
    matrix m;
    swd_combine(c, VIEW(matrix, VIEW_MATRIX), &o->at, &m);
    if (!(o->radius + FAR_OFF > m.m[14])) return;
    if (o->flags & LIT_BY_GROUND) {
        uint32_t colour = swd_shade(swd_shade_at(c, o->at.m[12], o->at.m[14]) & 255u)->colour;
        swd_light_always(c, colour >> 16 & 255u, colour >> 8 & 255u, colour & 255u);
    } else {
        swd_light_always(c, 64, 64, 64);
    }
    if (o->far_from != 0.0f && m.m[14] > o->far_from * (swd_is_own_view() ? MORE_WITH_ONE : 1.0f)) {
        draw_far(c, object, &m);
    } else {
        matrix facing, *own = &m;                   /* what hangs on it does not turn with it, unless it only turns upright */
        if (o->flags & FACES_US) {
            if (o->flags & FACES_US_AS_IT_IS) {
                swd_copy_turn(c, &m, &o->at, 6, 15);
            } else if (o->at.m[15] != 0.0f) {
                swd_keep_upright(c, &m);
            } else {
                facing = m;
                swd_copy_turn(c, &facing, VIEW(matrix, FACING_US), 6, 15);
                own = &facing;
            }
        }
        if (o->model && model_of(object)->flags & SKIN) {
            draw_skin(c, object, own);
        } else {
            if (o->model) draw_model_of(c, object, own);
            if (o->child) draw_beside(c, o->child, &m);
        }
    }
    if (!(o->flags & HAS_SHADOW)) return;
    if (!(o->flags & STAYS)) swd_place_shadow(c, object);
    if (!(o->at.m[13] > VIEW(struct shadow, o->shadow)->at.m[13])) draw_shadow(c, o->shadow);
}
PORT(8c0749e0) { draw_object(c, c->r[4]); }

/* 0x8C077F60 and 0x8C078180 */
void swd_draw_all(kr_ctx *c, uint32_t list) {
    ENTER(0x8c077f60u);
    FRAME(12);
    EACH_NODE(node, list, 6) draw_object(c, THING_AT(node));
}
void swd_draw_tree(kr_ctx *c, uint32_t tree, const float *x, const float *z) {
    ENTER(0x8c078180u);
    FRAME(36);
    const struct tree *t = VIEW(struct tree, tree);
    if (t->kind == LEAF) {
        swd_draw_all(c, LEAF_LIST(tree));
    } else if (t->kind == DIVIDES_X || t->kind == DIVIDES_Z) {
        const float *between = t->kind == DIVIDES_X ? x : z;
        float at = (float)t->at;
        if (at > between[0]) swd_draw_tree(c, t->low, x, z);
        if (between[1] > at) swd_draw_tree(c, t->high, x, z);
    } else if (t->kind == JOINS) {
        swd_draw_tree(c, t->low, x, z);
        swd_draw_tree(c, t->high, x, z);
    }
}
PORT(8c077f60) { swd_draw_all(c, c->r[4]); }
PORT(8c078180) {
    float x[2] = {kr_f(c, 4), kr_f(c, 5)}, z[2] = {kr_f(c, 6), kr_f(c, 7)};
    swd_draw_tree(c, c->r[4], x, z);
}

/* ---- the view ------------------------------------------------------------------------------------------------------ */

#define LEFT_OUT     0x8C0E8C60u                    /* uint32_t: which layers are not drawn */
enum { NO_TREE = 1, NO_SECOND = 2, NO_GROUND_ = 4, NO_SKY = 8, NO_ROADS = 16, NO_OBJECTS = 32 };
#define TIME_TAKEN   0x8C214244u
#define VIEW_WIDTH   0x8C20C038u                    /* int32_t */
#define VIEW_AWAY    0x8C20C0C0u                    /* int32_t: how many pixels away the picture is */

/* 0x8C0786E0: what of the tree can be before the camera: the part of the map between the eye and two places as far away
 * as anything is drawn, at the left and at the right end of the picture */
static float least(float a, float b) { return b > a ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static void draw_tree_in_view(kr_ctx *c) {
    ENTER(0x8c0786e0u);
    FRAME(64);
    uint32_t tree = *VIEW(uint32_t, TREE);
    if (!tree) return;
    int32_t width = *VIEW(int32_t, VIEW_WIDTH), away = *VIEW(int32_t, VIEW_AWAY);
    const matrix *camera = VIEW(matrix, CAMERA);
    vector left = {(float)-width * 0.5f / (float)away, 0.0f, 1.0f}, right = {(float)width * 0.5f / (float)away, 0.0f, 1.0f};
    swd_turn(c, camera, &left, &left);
    swd_turn(c, camera, &right, &right);
    float from_x = least(left.x, right.x), to_x = most(left.x, right.x);
    float from_z = least(left.z, right.z), to_z = most(left.z, right.z);
    float x[2] = {FAR_OFF * (0.0f > from_x ? from_x : 0.0f) + camera->m[12], FAR_OFF * (to_x > 0.0f ? to_x : 0.0f) + camera->m[12]};
    float z[2] = {FAR_OFF * (0.0f > from_z ? from_z : 0.0f) + camera->m[14], FAR_OFF * (to_z > 0.0f ? to_z : 0.0f) + camera->m[14]};
    swd_draw_tree(c, tree, x, z);
}
PORT(8c0786e0) { draw_tree_in_view(c); }

/* 0x8C079DC0: a moon, or whatever else hangs in the sky. Where it is only depends on where the camera looks. */
static void draw_in_sky(kr_ctx *c, uint32_t object) {
    ENTER(0x8c079dc0u);
    FRAME(12);
    struct object *o = EDIT(struct object, object);
    vector place;
    swd_turn(c, VIEW(matrix, VIEW_MATRIX), &o->angles, &place);
    o->at.m[12] = place.x * 63.5f;
    o->at.m[13] = place.y * 63.5f;
    o->at.m[14] = place.z * 63.5f;
    swd_draw_thing(c, o->model, &o->at);
}
PORT(8c079dc0) { draw_in_sky(c, c->r[4]); }

/* 0x8C078800 */
void swd_draw_scene(kr_ctx *c) {
    ENTER(0x8c078800u);
    FRAME(20);
    *EDIT(uint32_t, TIME_TAKEN) = swd_timer(c);
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_SKY)) swd_draw_sky(c);
    c->r[4] = *VIEW(uint32_t, 0x8C21439Cu);
    c->r[5] = 16;
    c->r[6] = 0;
    CALL(*VIEW(uint32_t, ANNOUNCE));
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_GROUND_)) swd_draw_ground(c);
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_ROADS)) swd_draw_roads(c);
    *EDIT(uint32_t, 0x8C21DF84u) = 0;
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_OBJECTS)) swd_draw_all(c, ALL);
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_SECOND)) swd_draw_all(c, SECOND);
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_TREE)) draw_tree_in_view(c);
    uint32_t before = *VIEW(uint32_t, TIME_TAKEN);
    *EDIT(uint32_t, TIME_TAKEN) = swd_timer_between(c, before, swd_timer(c));
    uint32_t in_sky = *VIEW(uint32_t, IN_SKY);
    if (!(*VIEW(uint32_t, LEFT_OUT) & NO_OBJECTS) && in_sky) draw_in_sky(c, in_sky);
}
PORT(8c078800) { swd_draw_scene(c); }

/* 0x8C079CC0: the sun, or what an arena has instead: something large, always in the same direction and hardly nearer than anything
 * can be seen. Its angles say which direction. */
#define SUN 0x8C2143A0u                             /* vector: where the light comes from */
PORT(8c079cc0) {
    ENTER(0x8c079cc0u);
    FRAME(16);
    uint32_t object = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *o = EDIT(struct object, object);
    c->r[0] = 0;
    if (message == TICK && !argument) {
        const float *view = VIEW(matrix, VIEW_MATRIX)->m;
        o->at.m[12] = o->angles.x * 63.5f - view[12];
        o->at.m[13] = o->angles.y * 63.5f - view[13];
        o->at.m[14] = o->angles.z * 63.5f - view[14];
    } else if (message == BEGIN) {
        *EDIT(uint32_t, o->model + 12u) |= 2u;
        o->angles = *VIEW(vector, SUN);
        swd_unit_of(c, &o->angles, &o->angles);
        swd_no_turn(c, &o->at);
        swd_stretch(c, &o->at, VIEW(vector, 0x8C0DE564u));              /* sixteen times */
        *EDIT(float, MODEL_RADIUS(o->model)) *= 16.0f;
        *EDIT(uint32_t, IN_SKY) = object;
        c->r[0] = (uint32_t)-1;
    }
}
