/* OpenDemolition's port: what lights up, bursts, burns and flies about.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "vehicles.h"

#include "kr/kr_state.h"

#include <math.h>
#include <string.h>

/* ---- flashes --------------------------------------------------------------------------------------------------------- */

#define ADDED_LIGHT 0x8C1E87E4u                     /* uint32_t: a colour that is added to the whole picture */
struct flash {                                      /* an object that has nothing but this where others have a place */
    uint32_t method, flags;
    uint8_t unused[0x48];
    uint8_t colour[3], fast;
    uint32_t unused_too;
    float time;                                     /* from 128, when it is the brightest, to 256 */
};

/* 0x8C08EC40: its method */
PORT(8c08ec40) {
    ENTER(0x8c08ec40u);
    FRAME(28);
    uint32_t flash = c->r[4], message = c->r[5], ticks = c->r[6];
    c->r[0] = 0;
    if (message != TICK || !ticks) return;
    struct flash *f = EDIT(struct flash, flash);
    int32_t from_middle = whole(f->time - 128.0f), bright = 128 - (from_middle < 0 ? -from_middle : from_middle);
    uint8_t *light = kr_port_edit(ADDED_LIGHT, 4);
    uint32_t sum = 0;
    for (int i = 0; i < 3; i++) {
        int32_t much = bright * f->colour[i] / 128 + light[i];
        sum |= (uint32_t)(much < 255 ? much : 255) << 8 * i;
    }
    *EDIT(uint32_t, ADDED_LIGHT) = sum;
    f->time = (float)(int32_t)(f->fast * ticks) + f->time;
    if (256.0f > f->time) return;
    swd_delete_anywhere(c, flash);
    c->r[0] = (uint32_t)-1;
}

/* With several views the game does without them, as one player's would light up all. Whoever plays with others online has a view of his
 * own (own_view.h), so what there would be is kept here for that. It is not in the game's memory, but goes back with the game. */
enum { FLASHES_KEPT = 8 };
struct kept_flash { uint32_t how, from; float time; uint8_t seen_by; };         /* from which frame on, and a bit for each player */
static struct { struct kept_flash of[FLASHES_KEPT]; uint32_t next; } kept;
__attribute__((constructor)) static void goes_back(void) {
    kr_state_block("swd-flashes-alone", &kept, sizeof kept, KR_STATE_HOST | KR_STATE_REWIND_ONLY);
}
void swd_no_flashes(void) { memset(&kept, 0, sizeof kept); }

/* Who has it in sight now, as swd_visible would say if he was alone */
static uint32_t who_sees(const vector *p) {
    uint32_t who = 0;
    for (uint32_t i = 0; i < 4; i++) {
        const float *m = VIEW(matrix, VIEW_MATRICES + 64u * i)->m;
        float x = m[0] * p->x + m[4] * p->y + m[8] * p->z + m[12], y = m[1] * p->x + m[5] * p->y + m[9] * p->z + m[13],
              z = m[2] * p->x + m[6] * p->y + m[10] * p->z + m[14];
        if (*VIEW(uint32_t, PLAYERS + 4u * i) && fabsf(x) < z * (320.0f * FAR_AWAY) && -y < z * (240.0f * FAR_AWAY)) who |= 1u << i;
    }
    return who;
}
static void keep_flash(uint32_t seen_by, uint32_t how, float time) {
    if (seen_by) kept.of[kept.next++ % FLASHES_KEPT] = (struct kept_flash){how, *VIEW(uint32_t, FRAMES) + 1u, time, (uint8_t)seen_by};
}
void swd_flash_alone(uint32_t player) {
    uint32_t light = 0;
    for (const struct kept_flash *f = kept.of; f < kept.of + FLASHES_KEPT; f++) {
        int32_t ticks = (int32_t)(*VIEW(uint32_t, FRAMES) - f->from);
        float time = f->time + (float)(f->how >> 24) * (float)ticks;
        if (!(f->seen_by >> player & 1u) || ticks < 0 || time >= 256.0f) continue;
        int32_t from_middle = whole(time - 128.0f), bright = 128 - (from_middle < 0 ? -from_middle : from_middle);
        for (unsigned part = 0; part < 24; part += 8) {
            uint32_t much = (light >> part & 255u) + (uint32_t)bright * (f->how >> part & 255u) / 128u;
            light = (light & ~(255u << part)) | (much < 255 ? much : 255u) << part;
        }
    }
    *EDIT(uint32_t, ADDED_LIGHT) = light;
}

/* 0x8C08ED80 */
void swd_light_up(kr_ctx *c, uint32_t how) {
    ENTER(0x8c08ed80u);
    FRAME(12);
    if (*VIEW(uint32_t, VIEW_COUNT)) {
        keep_flash(15u, how, 128.0f);
        return;
    }
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    struct flash *f = EDIT(struct flash, object);
    f->flags = IS_TOLD | GONE;
    *(uint32_t *)(void *)f->colour = how;
    f->time = 128.0f;
    f->method = 0x8C08EC40u;
    swd_enter_lists(c, object);
}
PORT(8c08ed80) { swd_light_up(c, c->r[4]); }

/* 0x8C08EE40: it asks whether something of a certain size can be seen there, but nobody ever says which size: it is what
 * fr4 happens to hold, nearly always next to nothing, sometimes a place or an angle, and then it lights up whatever one
 * looks at. Here it is nothing. */
void swd_flash(kr_ctx *c, uint32_t place, uint32_t how) {
    ENTER(0x8c08ee40u);
    FRAME(8);
    float size = UNSET(4, 0.0f);
    if (*VIEW(uint32_t, VIEW_COUNT)) keep_flash(who_sees(VIEW(vector, place)), how, 128.0f);
    else if (swd_visible(c, VIEW(vector, place), size)) swd_light_up(c, how);
}
PORT(8c08ee40) { swd_flash(c, c->r[4], c->r[5]); }

/* 0x8C08EDE0: this one also when its place cannot be seen */
void swd_light_up_once(kr_ctx *c, uint32_t vehicle, uint32_t how) {
    ENTER(0x8c08ede0u);
    FRAME(12);
    if (*VIEW(uint32_t, VIEW_COUNT)) {
        int32_t number = vehicle ? VIEW(struct object, vehicle)->number : 0;
        keep_flash(number < 0 ? 1u << ~number : 15u, how, 0.0f);
        return;
    }
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    struct flash *f = EDIT(struct flash, object);
    f->flags = IS_TOLD | GONE;
    *(uint32_t *)(void *)f->colour = how;
    f->time = 0.0f;
    f->method = 0x8C08EC40u;
    swd_enter_lists(c, object);
}
PORT(8c08ede0) { swd_light_up_once(c, 0, c->r[4]); }

/* ---- pieces that move once ------------------------------------------------------------------------------------------------- */

/* 0x8C08D6C0 */
static int32_t light(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c08d6c0u);
    FRAME(4);
    if (message != REACHED) return 0;
    if (VIEW(struct object, object)->before) swd_delete_part(c, object);
    else swd_delete_anywhere(c, object);
    return -2;
}
PORT(8c08d6c0) { c->r[0] = (uint32_t)light(c, c->r[4], c->r[5]); }

/* 0x8C08E7E0 */
static int32_t splash(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c08e7e0u);
    FRAME(4);
    if (message != REACHED) return 0;
    swd_delete_at(c, VIEW(struct object, object)->others[0]);
    return -2;
}
PORT(8c08e7e0) { c->r[0] = (uint32_t)splash(c, c->r[4], c->r[5]); }

/* A picture that always faces us, with all of its parts */
static void face_us(kr_ctx *c, struct object *o, uint32_t flags) {
    o->kind = 7;
    o->flags = FACES_US | GONE | flags;
    for (uint32_t part = o->child; part;) {
        struct object *p = EDIT(struct object, part);
        p->flags = FACES_US;
        part = p->sibling;
        if (part) SPEND(4);
    }
}

/* 0x8C08E740: one that hangs on something */
void swd_light_on(kr_ctx *c, uint32_t parent, const vector *place, uint32_t which) {
    ENTER(0x8c08e740u);
    FRAME(16);
    uint32_t object = swd_make(c, *VIEW(uint32_t, KITS), which & 0xFFFFu, sizeof(struct object), WITH_MOVEMENT);
    struct object *o = EDIT(struct object, object);
    o->method = A_LIGHT;
    swd_no_turn(c, &o->at);
    *swd_at(object) = *place;
    face_us(c, o, 0);
    swd_moves_now(c, object);
    swd_hang_first(c, parent, object);
}
PORT(8c08e740) { swd_light_on(c, c->r[4], VIEW(vector, c->r[5]), c->r[6]); }

/* Enters it into the list of what is drawn after everything else, and notes where it is there. */
static void show_second(kr_ctx *c, uint32_t object) {
    swd_put_in_place(c, object);
    swd_take_radius(c, object);
    struct object *o = EDIT(struct object, object);
    o->others[0] = swd_add(c, SECOND, object);
    if (o->flags & MOVES) o->others[1] = swd_add(c, MOVING, object);
}
void swd_show_second(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08fc80u);
    FRAME(16);
    show_second(c, object);
}
PORT(8c08fc80) { swd_show_second(c, c->r[4]); }

/* 0x8C08E800 and 0x8C08E8C0 */
static uint32_t splash_at(kr_ctx *c, uint32_t place, uint32_t kit, uint32_t which) {
    uint32_t object = swd_make(c, kit, which & 0xFFFFu, sizeof(struct object), WITH_MOVEMENT);
    struct object *o = EDIT(struct object, object);
    o->place = *VIEW(vector, place);
    o->method = A_SPLASH;
    face_us(c, o, MOVES);
    show_second(c, object);
    return object;
}
uint32_t swd_effect(kr_ctx *c, uint32_t place, uint32_t which) {
    ENTER(0x8c08e800u);
    FRAME(16);
    return splash_at(c, place, *VIEW(uint32_t, KITS), which);
}
uint32_t swd_effect_of(kr_ctx *c, uint32_t place, uint32_t kit, uint32_t which) {
    ENTER(0x8c08e8c0u);
    FRAME(16);
    return splash_at(c, place, kit, which);
}
PORT(8c08e800) { c->r[0] = swd_effect(c, c->r[4], c->r[5]); }
PORT(8c08e8c0) { swd_effect_of(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08E980 and 0x8C08E9E0: of another size, which is where its matrix has nothing else */
static void resize(kr_ctx *c, uint32_t object, float size) {
    struct object *o = EDIT(struct object, object);
    vector by = {size, size, size};
    swd_stretched(c, &o->at, &by, &o->at);
    o->at.m[15] = size;
}
PORT(8c08e980) {
    ENTER(0x8c08e980u);
    FRAME(28);
    float size = kr_f(c, 4);
    resize(c, swd_effect(c, c->r[4], c->r[5]), size);
}
void swd_effect_as_large(kr_ctx *c, uint32_t place, uint32_t which, uint32_t bounds) {
    ENTER(0x8c08e9e0u);
    FRAME(28);
    uint32_t object = swd_effect(c, place, which), own = VIEW(struct object, object)->bounds;
    if (!bounds || VIEW(struct bounds, bounds)->kind != BOX || !own || VIEW(struct bounds, own)->kind != BOX) return;
    const struct box *a = &VIEW(struct bounds, bounds)->is.box, *b = &VIEW(struct bounds, own)->is.box;
    float size = (a->high.x - a->low.x) / (b->high.x - b->low.x);
    resize(c, object, 32767.0f > size ? size : 32767.0f);
}
PORT(8c08e9e0) { swd_effect_as_large(c, c->r[4], c->r[5], c->r[6]); }

/* ---- a burst that hurts -------------------------------------------------------------------------------------------------------- */

/* 0x8C08EA80: it throws a vehicle away, and is a little weaker after everything that it touches. */
static int32_t hurts(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c08ea80u);
    FRAME(48);
    struct object *o = EDIT(struct object, object);
    if (message == REACHED) {
        swd_delete_anywhere(c, object);
        return -2;
    }
    if (message != TOUCHES) return 0;
    uint32_t other = VIEW(struct contact, argument)->other;
    const struct object *v = VIEW(struct object, other);
    if (v->kind == A_VEHICLE) {
        vector way;
        swd_direction_to(c, &way, PLACE_IN(&o->at), PLACE_IN(&v->at));
        vector push = {way.x * 0.005859375f, way.y * 0.0029296875f, way.z * 0.005859375f};
        swd_push_in_world(c, other, &push, PLACE_IN(&o->at));
        if (v->number < 0) swd_rumble_softly(c, ~v->number, 255, A_VEHICLE, 128);
    }
    if (o->strength) o->strength--;
    return 0;
}
PORT(8c08ea80) { c->r[0] = (uint32_t)hurts(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08EB80: as it takes one less every time, it begins with so much that all of it is `strength`. */
uint32_t swd_burst(kr_ctx *c, uint32_t place, uint32_t which, uint32_t strength) {
    ENTER(0x8c08eb80u);
    FRAME(16);
    uint32_t object = swd_make(c, *VIEW(uint32_t, KITS), which & 0xFFFFu, sizeof(struct object), WITH_MOVEMENT);
    struct object *o = EDIT(struct object, object);
    o->kind = A_SHOT;
    o->flags |= STAYS | NOT_WITH_TREE | MOVES | (strength ? 0 : GONE);
    o->place = *VIEW(vector, place);
    o->method = 0x8C08EA80u;
    o->strength = (int16_t)whole(0.5f * (swd_root(c, (float)(int32_t)(8u * strength + 1u)) - 1.0f));
    swd_enter(c, object);
    o->radius = VIEW(struct bounds, o->bounds)->is.box.high.x;
    return object;
}
PORT(8c08eb80) { c->r[0] = swd_burst(c, c->r[4], c->r[5], c->r[6]); }

/* ---- fragments, sparks and rings ------------------------------------------------------------------------------------------------- */

struct flying {                                     /* what hangs on one of these */
    struct object is;
    vector turns;
    uint32_t unknown_b4;
    vector flies;
    int32_t left;                                   /* ticks: only fragments have it */
    uint32_t unknown_c8[2];
};
_Static_assert(sizeof(struct flying) == 208 && offsetof(struct flying, left) == 0xC4, "something that flies");
static void add(vector *to, const vector *v) {
    to->x += v->x;
    to->y += v->y;
    to->z += v->z;
}

/* 0x8C08EEA0 and 0x8C08EFA0 */
PORT(8c08eea0) {
    ENTER(0x8c08eea0u);
    FRAME(32);
    uint32_t object = c->r[4], fragment = VIEW(struct object, object)->child;
    if (c->r[5] == TICK) {
        if (!fragment) swd_delete_anywhere(c, object);
        while (fragment) {
            struct flying *f = EDIT(struct flying, fragment);
            uint32_t next = f->is.sibling;
            if (--f->left) {
                add(&f->is.place, &f->flies);
                add(&f->is.angles, &f->turns);
                swd_put_in_place(c, fragment);
                f->flies.y += 0.00244140625f;
            } else {
                swd_take_off(c, fragment);
                swd_free_objects(c, fragment);
            }
            fragment = next;
            if (fragment) SPEND(71);
        }
    }
    c->r[0] = 0;
}
void swd_fragments(kr_ctx *c, uint32_t from, uint32_t which) {
    ENTER(0x8c08efa0u);
    FRAME(48);
    uint32_t object = swd_make_empty(c, 204), kit = *VIEW(uint32_t, KITS);
    struct object *o = EDIT(struct object, object);
    o->flags |= IS_TOLD | GONE;
    o->place = *PLACE_IN(VIEW(matrix, from));
    o->method = 0x8C08EEA0u;
    o->radius = 1.0f;
    swd_put_in_place(c, object);
    for (uint32_t piece = piece_of(kit, which)->child; piece != NONE;) {
        uint32_t fragment = swd_make(c, kit, piece, sizeof(struct flying), 0);
        struct flying *f = EDIT(struct flying, fragment);
        swd_turn(c, VIEW(matrix, from), &f->is.place, &f->flies);
        f->flies.x *= 0.25f;
        f->flies.y *= 0.25f;
        f->flies.z *= 0.25f;
        f->turns.x = (float)(swd_random(c) & 31);
        f->turns.y = (float)(swd_random(c) & 31);
        f->turns.z = (float)(swd_random(c) & 31);
        f->is.place = (vector){0.0f, 0.0f, 0.0f};
        swd_put_in_place(c, fragment);
        f->left = swd_random(c) * 30 / 32768 + 30;
        swd_hang_last(c, object, fragment);
        piece = piece_of(kit, piece)->next;
        if (piece != NONE) SPEND(94);
    }
    swd_enter(c, object);
}
PORT(8c08efa0) { swd_fragments(c, c->r[4], c->r[5]); }

/* 0x8C08F140, 0x8C08F200 and 0x8C08F3C0: sparks. `what`: they fall. */
PORT(8c08f140) {
    ENTER(0x8c08f140u);
    FRAME(4);
    uint32_t object = c->r[4], message = c->r[5];
    c->r[0] = 0;
    if (message == TICK) {
        int falls = VIEW(struct object, object)->what != 0;
        for (uint32_t spark = VIEW(struct object, object)->child; spark;) {
            struct flying *s = EDIT(struct flying, spark);
            add(swd_at(spark), &s->flies);
            if (falls) s->flies.y += 0.0008544921875f;
            spark = s->is.sibling;
            if (spark) SPEND(28);
        }
    } else if (message == REACHED) {
        swd_delete_anywhere(c, object);
        c->r[0] = (uint32_t)-2;
    }
}
static float either_way(kr_ctx *c, float most) { return (float)swd_random(c) * (most + most) * 0.000030517578125f - most; }
void swd_sparks_of(kr_ctx *c, uint32_t from, uint32_t direction, uint32_t kit, uint32_t which, int32_t count, uint32_t falls) {
    ENTER(0x8c08f200u);
    FRAME(56);
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    struct object *o = EDIT(struct object, object);
    o->what = (uint8_t)falls;
    o->piece = (uint16_t)which;
    o->kind = 4;
    o->flags = IS_TOLD | GONE | MOVES;
    o->place = *PLACE_IN(VIEW(matrix, from));
    o->method = 0x8C08F140u;
    const vector *most = VIEW(vector, direction);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(108);
        uint32_t spark = swd_make(c, kit, o->piece, 196, WITH_MOVEMENT);
        struct flying *s = EDIT(struct flying, spark);
        s->flies.x = either_way(c, most->x);
        s->flies.y = either_way(c, most->y);
        if (falls) {
            s->flies.z = (float)swd_random(c) * most->z * 0.000030517578125f + most->z * 0.5f;
            swd_turn(c, VIEW(matrix, from), &s->flies, &s->flies);
        } else {
            s->flies.z = either_way(c, most->z);
        }
        swd_no_turn(c, &s->is.at);
        s->is.flags = FACES_US;
        swd_hang_last(c, object, spark);
    }
    swd_enter(c, object);
}
void swd_sparks(kr_ctx *c, uint32_t from, uint32_t direction, uint32_t which, int32_t count, uint32_t falls) {
    ENTER(0x8c08f3c0u);
    FRAME(12);
    swd_sparks_of(c, from, direction, *VIEW(uint32_t, KITS), which, count, falls);
}
PORT(8c08f200) {
    uint32_t last = IN_FRAME(0);
    swd_sparks_of(c, c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(int32_t, last), *VIEW(uint32_t, last + 4u));
}
PORT(8c08f3c0) { swd_sparks(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7], *VIEW(uint32_t, c->r[15])); }

/* 0x8C08F400 and 0x8C08F560: twelve of a piece leave a place in a circle, slower and slower (strength). */
PORT(8c08f400) {
    ENTER(0x8c08f400u);
    FRAME(40);
    uint32_t object = c->r[4], message = c->r[5];
    struct object *o = EDIT(struct object, object);
    int32_t answer = 0;
    if (message == TICK) {
        uint32_t speed = (uint16_t)o->strength;
        for (uint32_t one = o->child; one;) {
            float *m = EDIT(struct object, one)->at.m;
            m[12] = m[8] * (float)speed + m[12];
            m[13] = m[9] * (float)speed + m[13];
            m[14] = m[10] * (float)speed + m[14];
            one = VIEW(struct object, one)->sibling;
            if (one) SPEND(24);
        }
        o->strength = (int16_t)(speed * 31u >> 5);
    } else if (message == REACHED) {
        swd_delete_anywhere(c, object);
        answer = -2;
    } else if (message == BEGIN) {
        for (int i = 0; i < 12; i++) {
            if (i) SPEND(38);
            uint32_t one = swd_make(c, *VIEW(uint32_t, KITS), o->piece, sizeof(struct object), WITH_MOVEMENT);
            struct object *n = EDIT(struct object, one);
            n->place = (vector){0.0f, 0.0f, 0.0f};
            n->angles = (vector){5461.0f, (float)(i * 0x1555), 0.0f};
            swd_put_in_place(c, one);
            swd_hang_last(c, object, one);
        }
    }
    c->r[0] = (uint32_t)answer;
}
PORT(8c08f560) {
    ENTER(0x8c08f560u);
    FRAME(16);
    uint32_t place = c->r[4], normal = c->r[5], which = c->r[6], object = swd_make_empty(c, sizeof(struct object));
    struct object *o = EDIT(struct object, object);
    o->method = 0x8C08F400u;
    o->piece = (uint16_t)which;
    o->kind = 4;
    o->flags = IS_TOLD | GONE | MOVES;
    o->place = *VIEW(vector, place);
    o->strength = 1;
    swd_enter(c, object);
    swd_stand(c, &o->at, VIEW(vector, normal));
}

/* 0x8C08F5E0 and 0x8C08F680: a trail. Its `what` is so many ticks. */
PORT(8c08f5e0) {
    ENTER(0x8c08f5e0u);
    FRAME(16);
    uint32_t object = c->r[4];
    if (c->r[5] == TIME_IS_UP) {
        const struct object *o = VIEW(struct object, object);
        uint32_t parent = swd_parent(c, object);
        uint32_t puff = swd_make(c, o->kit, o->piece, sizeof(struct object), WITH_MOVEMENT);
        struct object *p = EDIT(struct object, puff);
        p->method = A_LIGHT;
        swd_place(c, &VIEW(struct object, parent)->at, PLACE_IN(&o->at), &p->place);
        p->flags |= FACES_US | GONE | MOVES | FACES_US_AS_IT_IS;
        p->angles.z = (float)swd_random(c);
        swd_enter(c, puff);
        swd_set_timer(c, object, (uint32_t)(int32_t)(int8_t)o->what);
    }
    c->r[0] = 0;
}
uint32_t swd_trail(kr_ctx *c, uint32_t kit, uint32_t which, uint32_t ticks) {
    ENTER(0x8c08f680u);
    FRAME(16);
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    struct object *o = EDIT(struct object, object);
    o->kit = kit;
    o->piece = (uint16_t)which;
    o->what = (uint8_t)ticks;
    o->method = 0x8C08F5E0u;
    swd_set_timer(c, object, 0);
    return object;
}
PORT(8c08f680) { c->r[0] = swd_trail(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the ground shakes ---------------------------------------------------------------------------------------------------------------- */

/* 0x8C08F700: a ring of waves that goes outwards over 24 by 24 cells, and is really in the map */
#define WIDE 24
struct waves {
    struct object is;
    int32_t ticks;                                  /* up to 256; below 0 it has not begun */
    int16_t now[WIDE][WIDE], before[WIDE][WIDE];    /* how much deeper the ground is, for x and z */
    uint8_t distance[WIDE][WIDE];                   /* from the middle, in tenths */
};
_Static_assert(sizeof(struct waves) == 3052 && offsetof(struct waves, before) == 0x52C, "waves");
static void deeper(int32_t x, int32_t z, int32_t by) {
    uint32_t *cell = EDIT(uint32_t, cell_at(x, z));
    *cell = (*cell & ~(uint32_t)HEIGHT) | (((*cell & HEIGHT) + (uint32_t)by) & HEIGHT);
}
static int32_t wave_at(int32_t distance, int32_t front) {
    int32_t near = 128 - distance, high = near * (3 * near), turn = (distance - front) * 2048;
    if (turn > 0xFFFF || turn < -0xFFFF) return 0;
    return whole((float)((high < 0 ? high + 3 : high) >> 2) * kr_turn_sine((uint32_t)whole((float)turn)) * 0.00390625f);
}
static int32_t waves_tick(kr_ctx *c, uint32_t object, struct waves *w, uint32_t ticks) {
    int32_t x = whole(w->is.place.x) - WIDE / 2, z = whole(w->is.place.z) - WIDE / 2;
    if (ticks && w->ticks >= 0) {
        int32_t front = w->ticks / 2 + 48;
        for (int32_t i = 0; i < WIDE; i++) {
            if (i) SPEND(137);
            for (int32_t k = 0; k < WIDE; k++) {
                if (k) SPEND(123);
                int16_t height = (int16_t)wave_at(w->distance[i][k], front);
                w->now[i][k] = height;
                if (height != w->before[i][k]) deeper(x + i, z + k, height - w->before[i][k]);
            }
        }
        swd_copy_blocks(c, w->before, w->now, sizeof(w->now) / 16u);
    }
    if (++w->ticks != 257) return 0;
    for (int32_t i = 0; i < WIDE; i++) {
        if (i) SPEND(70);
        for (int32_t k = 0; k < WIDE; k++) {
            if (k) SPEND(57);
            if (w->before[i][k]) deeper(x + i, z + k, -w->before[i][k]);
        }
    }
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c08f700) {
    ENTER(0x8c08f700u);
    FRAME(52);
    uint32_t object = c->r[4], argument = c->r[6];
    struct waves *w = EDIT(struct waves, object);
    int32_t answer = 0;
    switch (c->r[5]) {
    case TICK:
        answer = waves_tick(c, object, w, argument);
        break;
    case BEGIN:
        for (int32_t i = -WIDE / 2; i < WIDE / 2; i++) {
            if (i > -WIDE / 2) SPEND(35);
            for (int32_t k = -WIDE / 2; k < WIDE / 2; k++) {
                if (k > -WIDE / 2) SPEND(17);
                w->distance[i + WIDE / 2][k + WIDE / 2] = (uint8_t)whole(swd_root(c, (float)((k * k + i * i) * 100)));
            }
        }
        w->is.flags |= GONE;
        break;
    case TIME_IS_UP:
        swd_is_told_now(c, object);
        break;
    case HOW_LARGE:
        answer = sizeof(struct waves);
        break;
    }
    c->r[0] = (uint32_t)answer;
}

/* 0x8C08FA40: in so many ticks */
void swd_shake(kr_ctx *c, uint32_t place, uint32_t ticks) {
    ENTER(0x8c08fa40u);
    FRAME(16);
    uint32_t object = swd_make_with_method(c, 0x8C08F700u, 0, NONE, 0);
    EDIT(struct object, object)->place = *VIEW(vector, place);
    if (ticks) swd_set_timer(c, object, ticks);
    else EDIT(struct object, object)->flags |= IS_TOLD;
    swd_enter(c, object);
}
PORT(8c08fa40) { swd_shake(c, c->r[4], c->r[5]); }

/* 0x8C08FFC0: something that only flies, until its movement ends */
PORT(8c08ffc0) {
    ENTER(0x8c08ffc0u);
    FRAME(4);
    uint32_t object = c->r[4], message = c->r[5];
    c->r[0] = 0;
    if (message == TICK) {
        add(swd_at(object), &VIEW(struct flying, object)->flies);
    } else if (message == REACHED) {
        swd_delete_second(c, object);
        c->r[0] = (uint32_t)-1;
    }
}

/* ---- smoke ------------------------------------------------------------------------------------------------------------------------------ */

#define ON_SOMETHING_THAT_TURNS 0x2000000u          /* flag: it rises in the world, not where its parent points */

/* 0x8C08FF40: a puff */
PORT(8c08ff40) {
    ENTER(0x8c08ff40u);
    FRAME(8);
    uint32_t object = c->r[4];
    if (c->r[5] != REACHED) {
        c->r[0] = 0;
        return;
    }
    swd_take_off(c, object);
    swd_free_objects(c, object);
    c->r[0] = (uint32_t)-1;
}

/* 0x8C090420 */
static int32_t smokes(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c090420u);
    FRAME(32);
    struct smoke *s = EDIT(struct smoke, object);
    if (message == TIME_IS_UP) s->waits = -1;
    if (message != TICK) return 0;
    if (s->is.flags & ON_SOMETHING_THAT_TURNS) {
        uint32_t there = swd_in_world(c, swd_parent(c, object));
        swd_transpose(c, VIEW(matrix, there), &s->is.at);
    }
    if (s->waits-- == 0) {
        uint32_t turn = (uint32_t)whole((float)(uint16_t)swd_random(c));
        uint32_t puff = swd_make(c, s->kit, s->which, sizeof(struct flying), WITH_MOVEMENT);
        struct flying *p = EDIT(struct flying, puff);
        p->is.flags |= FACES_US | FACES_US_AS_IT_IS;
        p->flies.x = s->wide * kr_turn_sine(turn);
        p->flies.z = s->wide * kr_turn_sine(turn + 0x4000u);
        p->flies.y = (float)swd_random(c) * s->up * 0.000030517578125f + s->up;
        *swd_at(puff) = (vector){0.0f, 0.0f, 0.0f};
        p->is.method = 0x8C08FF40u;
        swd_no_turn(c, &p->is.at);
        swd_hang_last(c, object, puff);
        s->waits = s->each;
    }
    if (s->is.child) {
        for (uint32_t puff = s->is.child; puff;) {
            add(swd_at(puff), &VIEW(struct flying, puff)->flies);
            puff = VIEW(struct object, puff)->sibling;
            if (puff) SPEND(21);
        }
        return 0;
    }
    if (s->is.before) {
        swd_take_off(c, object);
        swd_delete(c, object);
    } else {
        swd_delete_anywhere(c, object);
    }
    return -1;
}
PORT(8c090420) { c->r[0] = (uint32_t)smokes(c, c->r[4], c->r[5]); }

/* 0x8C090640 */
uint32_t swd_smoke(kr_ctx *c, uint32_t kit, uint32_t which, uint32_t place) {
    ENTER(0x8c090640u);
    FRAME(20);
    uint32_t object = swd_make_empty(c, sizeof(struct smoke));
    struct smoke *s = EDIT(struct smoke, object);
    s->is.flags = GONE;
    s->is.place = *VIEW(vector, place);
    s->is.method = 0x8C090420u;
    s->is.radius = 1.0f;
    swd_put_in_place(c, object);
    s->kit = kit;
    s->which = (uint16_t)which;
    s->each = 4;
    s->wide = 0.0078125f;
    s->up = -0.0234375f;
    s->unknown_b4[0] = 0;
    return object;
}
PORT(8c090640) { c->r[0] = swd_smoke(c, c->r[4], c->r[5], c->r[6]); }
