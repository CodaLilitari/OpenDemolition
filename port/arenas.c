/* OpenDemolition's port: what the things of more than one arena have in common.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"

void swd_hide_marks(kr_ctx *c, uint32_t object, unsigned each) {
    for (uint32_t part = VIEW(struct object, object)->child; part;) {
        struct object *p = EDIT(struct object, part);
        if (p->number) p->kind = A_WEAPON;
        part = p->sibling;
        if (part) SPEND(each);
    }
}

int32_t swd_stays_there(kr_ctx *c, uint32_t part) {
    swd_place_between(c, part, (float)*VIEW(int16_t, CLOCK));
    return -1;
}

/* ---- from one place of the arena to another --------------------------------------------------------------------------------- */

enum { GOES_IN, IS_AWAY, COMES_OUT, IS_OUT };
#define AWAY_FLAGS (FROZEN | ON_ITS_WAY)

void swd_turn_towards(kr_ctx *c, struct object *vehicle, const matrix *to) {
    matrix m;
    swd_turn_seen_from(c, &vehicle->at, to, &m);
    swd_turn_a_little(c, &vehicle->at, -m.m[9] * 0.03125f, (m.m[8] - m.m[2]) * 0.03125f, m.m[1] * 0.03125f);
}

void swd_sound_of_passage(kr_ctx *c, uint32_t vehicle) {
    swd_play(c, *VIEW(uint32_t, SOUNDS), 25, 0, place_address(vehicle));
}

void swd_take_in(kr_ctx *c, uint32_t passage, uint32_t vehicle, uint32_t method) {
    struct object *p = EDIT(struct object, passage), *v = EDIT(struct object, vehicle);
    swd_set_volume(c, v->sound, 0.0f);
    p->method = method;
    p->what = GOES_IN;
    p->others[0] = vehicle;
    v->flags = (v->flags & ~(uint32_t)UNSEEN) | AWAY_FLAGS | GONE;
    swd_is_told_now(c, passage);
}

uint32_t swd_way_out(kr_ctx *c, uint32_t exit, uint32_t mark) { return exit ? swd_mark_on(c, exit, mark) : 0; }

void swd_comes_out_at(kr_ctx *c, uint32_t vehicle, uint32_t exit, uint32_t piece) {
    matrix m;
    swd_piece_in_world(c, &m, exit, piece);
    swd_stands_at(vehicle, exit, piece, &m);
}
void swd_stands_at(uint32_t vehicle, uint32_t exit, uint32_t piece, const matrix *m) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->is.place = (vector){m->m[12], m->m[13] - v->hover, m->m[14]};
    v->is.angles = VIEW(struct piece, piece)->angles;
    v->is.angles.y += VIEW(struct object, exit)->angles.y;
}

uint32_t swd_holder(kr_ctx *c, uint32_t gate) {
    uint32_t parent = swd_parent(c, gate);
    return parent ? parent : gate;
}
vector swd_way_in(kr_ctx *c, uint32_t gate, uint32_t holder) {
    matrix m;
    swd_piece_in_world(c, &m, gate, swd_mark_on(c, holder, THE_WAY_IN));
    return *PLACE_IN(&m);
}

void swd_stands_along(kr_ctx *c, matrix *m, const vector *to) {
    static const vector down = {0.0f, 1.0f, 0.0f};
    vector side, up;
    m->m[8] = to->x, m->m[9] = to->y, m->m[10] = to->z;
    swd_cross(c, &side, &down, to);
    m->m[0] = side.x, m->m[1] = side.y, m->m[2] = side.z;
    swd_cross(c, &up, to, &side);
    m->m[4] = up.x, m->m[5] = up.y, m->m[6] = up.z;
}

void swd_goes_into(kr_ctx *c, uint32_t passage, const vector *in, int32_t example) {
    struct object *p = EDIT(struct object, passage);
    struct vehicle *v = EDIT(struct vehicle, p->others[0]);
    vector to;
    swd_direction_to(c, &to, PLACE_IN(&v->is.at), in);
    v->speed = (vector){to.x * 0.11641665f, to.y * 0.11641665f, to.z * 0.11641665f};
    const float *ahead = &v->is.at.m[8];
    if (0.0f > to.z * ahead[2] + (to.x * ahead[0] + to.y * ahead[1])) to = (vector){-to.x, -to.y, -to.z};     /* backwards */
    swd_stands_along(c, &p->at, &to);
    v->spin = (vector){0.0f, 0.0f, 0.0f};
    swd_camera_shall_fly(c, passage, example);
}

void swd_camera_shall_fly(kr_ctx *c, uint32_t passage, int32_t example) {
    struct object *p = EDIT(struct object, passage);
    uint32_t its = VIEW(struct vehicle, p->others[0])->camera;
    if (!its || !example) return;
    struct camera *camera = EDIT(struct camera, its);
    camera->is.flags |= FLIES_BY | IS_BEHIND;
    camera->flies = (vector){0.0f, 0.0f, 0.0f};
    p->others[1] = swd_numbered(c, EXAMPLES, example, 0);
}

void swd_passes(kr_ctx *c, uint32_t passage) {
    swd_set_timer(c, passage, 64);
    swd_is_not_told(c, VIEW(struct object, passage)->others[0]);
}

void swd_camera_is_back(kr_ctx *c, uint32_t camera) {
    if (!camera) return;
    EDIT(struct object, camera)->flags &= ~(uint32_t)FLIES_BY;
    swd_camera_jumps(c, camera);
}
void swd_is_free_again(kr_ctx *c, uint32_t vehicle) {
    struct object *v = EDIT(struct object, vehicle);
    v->what = 0;
    v->flags &= ~(AWAY_FLAGS | (uint32_t)GONE);
    swd_is_told_now(c, vehicle);
}
int32_t swd_pass(kr_ctx *c, const struct passes *p, uint32_t passage, uint32_t message) {
    ENTER(p->method);
    struct object *o = EDIT(struct object, passage);
    uint32_t vehicle = o->others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (message == TICK) {
        if (o->what == GOES_IN) swd_turn_towards(c, &v->is, &o->at);
        vector *at = swd_at(vehicle);
        at->x += v->speed.x;
        at->y += v->speed.y;
        at->z += v->speed.z;
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    switch (o->what++) {
    case GOES_IN:
        swd_put_in_place(c, vehicle);
        if (v->camera && o->others[1]) {
            struct object *there = EDIT(struct object, o->others[1]);
            there->what = 90;
            there->strength = 256;
            swd_fly_to(c, v->camera, o->others[1], p->flight, !p->looks_back);
        }
        v->is.flags |= UNSEEN;
        swd_is_not_told(c, passage);
        swd_set_timer(c, passage, (uint32_t)p->unseen);
        return 0;
    case IS_AWAY: {
        v->is.flags &= ~(uint32_t)UNSEEN;
        const float *ahead = &v->is.at.m[8];
        v->speed = (vector){ahead[0] * p->speed, ahead[1] * p->speed, ahead[2] * p->speed};
        swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 26, 0, place_address(vehicle)), p->volume);
        swd_is_told_now(c, passage);
        swd_set_timer(c, passage, (uint32_t)p->comes_out);
        return 0;
    }
    case COMES_OUT:
        if (!p->then) swd_camera_is_back(c, v->camera);
        if (p->stops_turning) v->spin = (vector){0.0f, 0.0f, 0.0f};
        swd_is_free_again(c, vehicle);
        if (p->then) {
            swd_set_timer(c, passage, (uint32_t)p->then);
            return 0;
        }
        swd_delete(c, passage);
        return -1;
    case IS_OUT:
        if (!p->then) break;
        swd_camera_is_back(c, v->camera);
        swd_delete(c, passage);
        return -1;
    }
    if (p->then) SPEND(19);
    return 0;
}

static void go_to_the_other(kr_ctx *c, uint32_t gate, uint32_t vehicle, const struct passes *p, int32_t first, int32_t example) {
    int32_t other = (VIEW(struct object, gate)->number - first) ^ 1;
    uint32_t passage = swd_make_empty(c, sizeof(struct passage)), holder = swd_holder(c, gate);
    swd_take_in(c, passage, vehicle, p->method);
    uint32_t exit = swd_numbered_in_tree(c, other + first), out = swd_way_out(c, exit, THE_WAY_OUT);
    if (out) {
        swd_sound_of_passage(c, vehicle);
        swd_comes_out_at(c, vehicle, exit, out);
        vector in = swd_way_in(c, gate, holder);
        swd_goes_into(c, passage, &in, other + example);
        struct object *e = EDIT(struct object, exit);
        if (e->what == 0) {
            e->what = 1;
            swd_set_timer(c, exit, 98);
        }
    }
    swd_passes(c, passage);
}
void swd_two_gates(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument, const struct passes *p, int32_t first,
                   int32_t example, int only_itself) {
    if (message == BEGIN) {
        swd_hide_marks(c, gate, 11);
    } else if (message == HURT) {
        swd_hurt(c, gate, argument);
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) {
            if (other->kind == A_SHOT) swd_hurt(c, t->part, (uint16_t)other->strength);
        } else if (other->kind == A_VEHICLE && !(other->flags & FROZEN) && (!only_itself || t->other_part == t->other)) {
            go_to_the_other(c, gate, t->other, p, first, example);
        }
    }
}

/* ---- stations ----------------------------------------------------------------------------------------------------------------------- */

#define FULL 15u
void swd_show_left(kr_ctx *c, struct station *s, uint32_t lamps, unsigned same) {
    uint16_t left = (uint16_t)s->left, full = (uint16_t)s->full;
    uint32_t shown = !left ? 0 : left == full ? FULL : (uint32_t)swd_quotient(c, left * 14, full) + 1u;
    if (shown == (uint16_t)s->shown) {
        if (same) SPEND(same);
        return;
    }
    s->shown = (int16_t)shown;
    swd_begin_movement(c, lamps, shown);
}

void swd_end_station(kr_ctx *c, uint32_t station) {
    struct object *s = EDIT(struct object, station);
    s->what = 2;
    swd_is_not_told(c, station);
    swd_stop_sound(c, s->sound);
    s->sound = 0;
}

void swd_hide_signs(kr_ctx *c, uint32_t station, int16_t other, int with_place, unsigned each) {
    struct object *s = EDIT(struct object, station);
    for (uint32_t part = s->child; part;) {
        struct object *p = EDIT(struct object, part);
        if (p->number == other) {
            p->flags |= UNSEEN | GONE;
        } else if (p->number) {
            p->kind = A_WEAPON;
            if (with_place) s->place = *VIEW(vector, swd_place_in_world(c, part));
        }
        part = p->sibling;
        if (part) SPEND(each);
    }
}
void swd_look_full(kr_ctx *c, uint32_t station) {
    struct station *s = EDIT(struct station, station);
    s->shown = FULL;
    swd_begin_movement(c, station, FULL);
    s->is.flags |= MOVES;
}

int32_t swd_usual_station(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument, uint32_t energy, uint32_t straight,
                          struct station_costs costs) {
    switch (message) {
    case TICK:
        swd_run_station(c, station, energy, straight);
        break;
    case TOUCHES: {
        const struct contact *contact = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, contact->other);
        if (swd_touch_station(c, station, contact, energy)) SPEND(costs.used);
        else if (other->kind != A_SHOT) SPEND(costs.other);
        else swd_hurt(c, station, (uint16_t)other->strength);
        break;
    }
    case REACHED:
        swd_show_left(c, EDIT(struct station, station), station, costs.same);
        break;
    case HOW_LARGE:
        return sizeof(struct station);
    case HURT:
        swd_hurt(c, station, argument);
        break;
    case WRECKED:
        if (argument) {
            SPEND(costs.burst);
        } else {
            swd_end_station(c, station);
            swd_close_station(c, station, energy);
        }
        break;
    }
    return 0;
}

/* ---- what vehicles drive into ------------------------------------------------------------------------------------------------------- */

uint32_t swd_first_time_in(kr_ctx *c, uint32_t list, const matrix *place, uint32_t vehicle) {
    const vector *speed = &VIEW(struct vehicle, vehicle)->speed;
    uint32_t node = swd_add(c, list, vehicle);
    EDIT(struct node, node)->time = 0.0f > speed->x * place->m[8] + speed->z * place->m[10] ? FROM_BEHIND : 0;
    return node;
}
void swd_push_along(kr_ctx *c, const matrix *place, uint32_t vehicle, uint32_t node, float by) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const float *ahead = &place->m[8];
    uint32_t *flags = &EDIT(struct node, node)->time;
    *flags |= STILL_THERE;
    if (*flags & FROM_BEHIND) {
        v->speed.x -= ahead[0] * by;
        v->speed.y -= ahead[1] * by;
        v->speed.z -= ahead[2] * by;
    } else {
        v->speed.x = ahead[0] * by + v->speed.x;
        v->speed.y = ahead[1] * by + v->speed.y;
        v->speed.z = ahead[2] * by + v->speed.z;
    }
    matrix m;
    swd_turn_seen_from(c, &v->is.at, place, &m);
    float turn = m.m[8] - m.m[2];
    if (0.0f > m.m[10]) turn = -turn;
    if (fabsf(turn) > 0.0078125f) v->spin.y += turn > 0.0f ? 0.00390625f : -0.00390625f;
}
void swd_forget_who_left(kr_ctx *c, uint32_t object, uint32_t list) {
    EACH_NODE(node, list, 14) {
        uint32_t *flags = &EDIT(struct node, node)->time;
        if (*flags & STILL_THERE) {
            *flags &= ~(uint32_t)STILL_THERE;
        } else {
            ENTER(0x8c079ba0u);
            swd_give_back(node);
        }
    }
    if (VIEW(struct list, list)->last != list) swd_set_timer(c, object, 30);
}

void swd_weapon_is_taken(uint32_t weapon, uint32_t is_there_again, uint32_t lies_there) {
    uint32_t which = VIEW(struct object, weapon)->what - (uint32_t)FIRST_DROPPED;
    if (which < DROPPED_KINDS) *EDIT(int8_t, lies_there + which) = is_there_again ? 0 : 2;
}
int swd_all_lie_there(uint32_t lies_there) {
    const int8_t *t = kr_port_view(lies_there, DROPPED_KINDS);
    return t[0] && t[1] && t[2];
}
uint32_t swd_next_to_drop(kr_ctx *c, uint32_t which, uint32_t lies_there, unsigned each) {
    const int8_t *t = kr_port_view(lies_there, DROPPED_KINDS);
    if (!t[which]) return which;
    for (;;) {
        which = which < DROPPED_KINDS - 1 ? which + 1 : 0;
        if (!t[which]) return which;
        SPEND(each);
    }
}

#define GLOWS 128u                                  /* a flag of models */
void swd_is_untouchable(kr_ctx *c, uint32_t vehicle) {
    swd_change_models(c, vehicle, GLOWS, 0, 24);
    EDIT(struct vehicle, vehicle)->state |= NEVER_HURT;
}
void swd_is_touchable_again(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->power != CLOAKED) swd_change_models(c, vehicle, 0, GLOWS, 0);
    if (!(*VIEW(uint32_t, OPTIONS) & OPTION_NEVER_HURT) || v->is.number >= 0) v->state &= ~NEVER_HURT;
}

/* ---- animals ------------------------------------------------------------------------------------------------------------------------- */

void swd_begin_animal(kr_ctx *c, uint32_t animal, int32_t route, unsigned each) {
    struct animal *a = EDIT(struct animal, animal);
    swd_begin_movement(c, animal, 0);
    a->goes.curve = swd_curve_of(c, route);
    a->goes.curve = swd_curve_near(c, a->goes.curve, &a->is.place, each);
    a->speed = 1.0f;
    a->goes.so_far = 0;
    swd_next_stretch(c, a->goes.curve, &a->goes.x, &a->goes.so_far, &a->goes.left);
    vector *at = swd_at(animal);
    *at = VIEW(struct curve_end, VIEW(struct curve, a->goes.curve)->from)->place;
    a->is.place = *at;
}
void swd_animal_hurries(struct animal *a) {
    float most = a->is.what == FLEES ? 5.0f : 1.0f;
    float speed = a->speed + (a->is.what == FLEES ? a->faster : 0.016666668f);
    a->speed = most > speed ? speed : most;
}
void swd_animal_slows(struct animal *a) {
    a->speed += a->faster;
    if (a->speed > 1.0f) return;
    a->speed = 1.0f;
    a->is.what = ROAMS;
}
void swd_animal_goes(kr_ctx *c, uint32_t animal, struct animal *a, const float *height, unsigned each) {
    a->time = (a->is.what == CHARGES ? 1.0f : a->speed) + a->time;
    swd_move_on(c, animal, a->time);
    float steps = a->rest + a->speed;
    int32_t count = whole(steps);
    a->rest = steps - (float)count;
    for (; count > 0; count--) {
        swd_travel(c, &a->goes);
        if (count > 1) SPEND(each);
    }
    vector ahead = {a->goes.x.by, 0.0f, a->goes.z.by}, up, *at = swd_at(animal);
    at->x = a->goes.x.at;
    at->z = a->goes.z.at;
    at->y = height ? *height : swd_height_at(c, at->x, at->z);
    swd_smooth_slope_at(c, &up, at->x, at->z);
    swd_direction(c, &ahead, &ahead);
    swd_unit_of(c, &up, &up);
    swd_stand_facing(c, &a->is.at, &ahead, &up);
}

/* ---- guns ---------------------------------------------------------------------------------------------------------------------------- */

void swd_fire_from(kr_ctx *c, const struct gun_fires *g, uint32_t gun, uint32_t barrel, uint32_t mark, const matrix *m) {
    uint32_t light = swd_make(c, THE_KIT, g->light, sizeof(struct object), WITH_MOVEMENT);
    uint32_t shot = swd_make(c, THE_KIT, g->shot, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, shot);
    uint32_t piece = swd_mark_on(c, barrel, mark);
    matrix muzzle;
    swd_matrix_of(c, &muzzle, piece);
    swd_combine(c, m, &muzzle, &s->is.at);
    s->owner = gun;
    s->is.number = VIEW(struct object, swd_parent(c, gun))->number;
    s->is.kind = A_SHOT;
    s->is.what = 3;
    s->is.place = *PLACE_IN(&s->is.at);
    s->is.flags = STAYS | IS_TOLD | MOVES;
    s->is.strength = g->strength;
    s->is.method = GUN_SHOT;
    if (light) {
        struct object *l = EDIT(struct object, light);
        swd_no_turn(c, &l->at);
        *swd_at(light) = VIEW(struct piece, piece)->place;
        swd_hang_last(c, barrel, light);
        if (g->flags_of_light >= 0) l->flags = (uint32_t)g->flags_of_light;
        l->method = A_LIGHT;
        swd_moves_now(c, light);
    }
    s->flies = (vector){s->is.at.m[8] * 0.5f, s->is.at.m[9] * 0.5f - g->down, s->is.at.m[10] * 0.5f};
    s->left = 90;
    swd_enter_lists(c, shot);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 40, 10, own_place_address(shot));
}

void swd_begin_gun(kr_ctx *c, uint32_t object, uint32_t method) {
    for (uint32_t part = VIEW(struct object, object)->child; part; part = VIEW(struct object, part)->sibling) {
        struct object *p = EDIT(struct object, part);
        if (p->number == 1) {
            p->method = method;
            swd_set_timer(c, part, 8);
            return;
        }
        if (p->sibling) SPEND(8);
    }
}

/* ---- and more ------------------------------------------------------------------------------------------------------------------------- */

void swd_usual_arena(kr_ctx *c, uint32_t arena, uint32_t message) {
    if (message == BEGIN || message == TIME_IS_UP) {
        swd_direct(c);
        swd_set_timer(c, arena, 240);
    } else if (message == DESTROYED) {
        swd_nothing(c);
    }
}

int32_t swd_usual_wall(kr_ctx *c, uint32_t wall, uint32_t message, uint32_t argument) {
    if (message != WRECKED) return swd_usual_target(c, wall, message, argument);
    uint32_t area = argument ? swd_area_numbered(c, VIEW(struct object, wall)->number) : 0;
    if (area) swd_set_ways(c, VIEW(struct area, AREA_AT(area)), OPEN_WAY);
    return 0;
}

int32_t swd_usual_target(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    if (message == TOUCHES) swd_hurt_by_shot(c, VIEW(struct contact, argument));
    else if (message == HURT) swd_hurt(c, object, argument);
    return 0;
}

int32_t swd_flies_on(kr_ctx *c, uint32_t object, uint32_t message, uint32_t ends_with) {
    if (message == TICK) {
        const vector *by = &VIEW(struct object, object)->place;
        vector *at = swd_at(object);
        at->x += by->x;
        at->y += by->y;
        at->z += by->z;
    } else if (message == ends_with) {
        swd_delete_anywhere(c, object);
        return -1;
    }
    return 0;
}

uint32_t swd_nearest_vehicle(kr_ctx *c, const vector *from, float least, unsigned each) {
    uint32_t nearest = 0;
    EACH_NODE(node, ALL, each) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind != A_VEHICLE || !o->strength || !(o->flags & CAN_BE_SEEN)) continue;
        float away = fabsf(from->x - o->place.x) + fabsf(from->z - o->place.z);
        if (least > away) nearest = THING_AT(node), least = away;
    }
    return nearest;
}

/* ---- left over --------------------------------------------------------------------------------------------------------------------- */

/* For objects with the names Box001, test01 and Teapot01, which no arena has: they turn. The game's makers must have tried
 * something out with them. */
static void turns(kr_ctx *c, float by) {
    uint32_t object = c->r[4], message = c->r[5];
    if (message == TICK) {
        EDIT(struct object, object)->angles.y += by;
        if (c->r[6]) swd_put_in_place(c, object);
    } else if (message == BEGIN) {
        swd_is_told_now(c, object);
    }
    c->r[0] = 0;
}
PORT(8c0bc1e0) { ENTER(0x8c0bc1e0u); FRAME(4); turns(c, 65.0f); }
PORT(8c0bc240) { ENTER(0x8c0bc240u); FRAME(4); turns(c, 21.0f); }
PORT(8c0bc2a0) { ENTER(0x8c0bc2a0u); FRAME(4); turns(c, 65.0f); }
