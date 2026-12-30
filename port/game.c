/* OpenDemolition's port: the game from the menus to a match and back.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "controllers.h"
#include "disc.h"
#include "effects.h"
#include "frame.h"
#include "loading.h"
#include "match.h"
#include "menus.h"
#include "objects.h"
#include "pointer.h"
#include "saves.h"
#include "screen.h"
#include "sound.h"
#include "start.h"
#include "terrain.h"
#include "text.h"
#ifdef KR_STANDALONE
#include "kr/kr_native.h"
#endif

#define GAME_FRAME 276u
#define SAVED_PROMPT 0x8C050EF6u
#define SAVED_MATCH 0x8C05108Eu
#define STACK_TOP 0x8CFFFFFCu

/* ---- textures that every match has ----------------------------------------------------------------------------------------------- */

/* Each is a struct texture in Kamui's list, or 0, */
#define SHINE_TEXTURE  0x8C1B60C0u                  /* on whatever shines or glows, */
#define CORNER_TEXTURE 0x8C1B7030u                  /* at the corners of a view, */
#define FILLER_TEXTURE 0x8C1E87CCu                  /* in the fourth view if there are three players, */
#define WHITE_TEXTURE  0x8C1B6FF0u                  /* and one that is all white */
#define WATER_TEXTURE  0x8C1B6260u
/* and these are the names of the first three: texts */
#define SHINE_NAME     0x8C0E4B28u
#define CORNER_NAME    0x8C0E4B2Cu
#define FILLER_NAME    0x8C0E4B30u

/* It needs 156 bytes of the caller's FRAME. */
static void load_picture(kr_ctx *c, uint32_t where, uint32_t name) {
    if (*VIEW(uint32_t, where)) return;
    uint32_t room = IN_FRAME(0), size = room + 152u, file = swd_load_sized(c, *VIEW(uint32_t, name), size);
    if (!file) return;
    swd_pictures_in(c, file, room, *VIEW(int32_t, size));
    struct picture_in_file p = *VIEW(struct picture_in_file, room);
    uint32_t texture = swd_next_texture(c);
    *EDIT(uint32_t, where) = texture;
    ON_STACK(4) swd_load_texture(c, texture, p.pixels, p.kind, p.width, p.height);
    swd_free(c, file);
}

static void make_white(kr_ctx *c) {
    if (*VIEW(uint32_t, WHITE_TEXTURE)) return;
    enum { SIDE = 8, FIVE_BITS_EACH = 0x100, WHITE = 0x7FFF };
    uint32_t texture = swd_next_texture(c), pixels = IN_FRAME(24);
    *EDIT(uint32_t, WHITE_TEXTURE) = texture;
    for (uint32_t i = 0; i < SIDE * SIDE; i++) {
        if (i) SPEND(6);
        *EDIT(uint16_t, pixels + 2u * i) = WHITE;
    }
    ON_STACK(4) swd_load_texture(c, texture, pixels, FIVE_BITS_EACH, SIDE, SIDE);
    EDIT(struct description, PLAIN_FIRST)->texture = texture;
    swd_describe(c, PLAIN_FIRST);
}

/* ---- before a match -------------------------------------------------------------------------------------------------------------- */

#define ARENA_FILES 0x8C0E54E8u                     /* uint32_t[]: their names */
#define TAKES_PART  0x8C21443Eu                     /* int8_t[8]: if a vehicle does that is not one of the first */
#define FONT_LOADED 0x8C1B8664u                     /* uint32_t: MAIN_FONT, while there is one */
#define MESSAGES    0x8C1B6AECu                     /* struct message[3], with 256 bytes for each */
#define DETAIL      0x8C0E8C44u                     /* uint8_t: how far one sees small things */
#define FIRST_LIGHTS 0x8C1B8668u                    /* vector[4]: where the light comes from (graphics.c) */

/* What the game has on its own disc, by where these names are in it */
#define SOUNDS_FILE  0x8C0DA6D8u                    /* what all vehicles share */
#define COMMON_FILE  0x8C0DA6ECu                    /* kits: things of all arenas, then the vehicles */
#define FONT_FILE    0x8C0DA710u
#define LOADING_DEMO 0x8C0DA700u                    /* a text */

/* 0x8C04E400 */
static void load_arena(kr_ctx *c, uint32_t file, uint32_t text, uint32_t recorded) {
    ENTER(0x8c04e400u);
    FRAME(4);
    *EDIT(uint32_t, 0x8C1F8040u) = 0;               /* the colours of the picture behind it, */
    *EDIT(uint32_t, 0x8C1F7780u) = 0;
    int tournament = MODE == 0 || MODE == 8;
    swd_load_arena(c, file, tournament ? 0 : text, tournament ? 0 : recorded);
}
PORT(8c04e400) { load_arena(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0506C0: loads all of it */
static void prepare(kr_ctx *c, uint32_t arena) {
    ENTER(0x8c0506c0u);
    FRAME(192);
    uint32_t vehicles = 0, others = MODE == 0 || MODE == 8 || MODE == 3 ? 8 : MODE > 10 ? 4 : 2;
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(18);
        int8_t which = *VIEW(int8_t, VEHICLE_OF + i);
        if (which >= 0 && (i < others || *VIEW(int8_t, TAKES_PART + i))) vehicles |= 1u << which;
    }
    *EDIT(uint32_t, 0x8C0EBBECu) = 0;               /* 1 when all is there; nobody looks */
    *EDIT(uint32_t, 0x8C1E878Cu) = 0;
    *EDIT(uint32_t, NEARLY_OVER) = 0;
    for (uint32_t i = 0; i < 4; i++) {
        if (i) SPEND(8);
        vector *from = EDIT(vector, FIRST_LIGHTS + 12u * i);
        swd_unit(c, from, from);
    }
    uint32_t sounds = swd_load_sounds(c, SOUNDS_FILE);
    *EDIT(uint32_t, SOUNDS) = sounds;
    swd_begin_objects(c);
    enum { ALWAYS_THERE = 1, FIRST_VEHICLE = 1, FOR_A_HUNT = 0x4000 };
    swd_load_kits(c, COMMON_FILE, KITS, (MODE == 4 || MODE == 10 ? FOR_A_HUNT : 0u) | vehicles << FIRST_VEHICLE | ALWAYS_THERE);
    ENTER(0x8c079860u);                             /* does nothing (nothing.c) */
    swd_note_texture_memory(c);
    swd_clear_map(c);
    swd_load_display(c);
    for (uint32_t i = 0; i < 3; i++) EDIT(struct message, MESSAGES + 256u * i)->left = 0;

    uint32_t views = MODE > 10 ? 3u : MODE > 5 ? *VIEW(uint32_t, SCREEN_SPLIT) + 1u : 0u;
    *EDIT(uint32_t, VIEW_COUNT) = views;
    *EDIT(uint8_t, DETAIL) = views ? 128 : 192;
    swd_no_flashes();
    swd_end_to_load(c, 0);
    swd_make_greys(c);
    load_picture(c, SHINE_TEXTURE, SHINE_NAME);
    for (uint32_t i = 0; i < 3; i++) swd_set_glow(c, i, *VIEW(uint32_t, SHINE_TEXTURE));
    int recorded = *VIEW(uint32_t, RECORDED) != 0;
    load_arena(c, arena, MODE == A_DEMO || recorded ? LOADING_DEMO : 0, recorded ? ~0u : 0u);
    load_picture(c, CORNER_TEXTURE, CORNER_NAME);
    if (MODE > 10) load_picture(c, FILLER_TEXTURE, FILLER_NAME);
    swd_describe_all(c);
    for (uint32_t i = 0; i < 3; i++) swd_describe_glow(c, i);
    make_white(c);

    uint32_t *font = EDIT(uint32_t, FONT_LOADED);
    if (*font) {
        swd_free_font(c, *font);
        *font = 0;
    }
    uint32_t file = swd_load_sized(c, FONT_FILE, IN_FRAME(152));
    if (file) {
        uint32_t made = swd_make_font(c, file, 35);
        *font = made;
        *EDIT(uint32_t, MAIN_FONT) = made;
    }
    swd_note_texture_memory(c);
    swd_note_memory(c);
    *EDIT(uint32_t, FRAMES) = 0;
    swd_move_all(c, 0);
    *EDIT(uint32_t, BLANKS) = 0;
    *EDIT(uint32_t, 0x8C0EBBECu) = 1;
}
PORT(8c0506c0) { prepare(c, c->r[4]); }

/* "Press A to start", over the last picture of the way there */
#define PRESS_A     0x8C0DA71Cu                     /* a text, */
#define PRESS_A_BOX 0x8C0E5380u                     /* its box: int16_t[4], */
#define PRESS_A_BAR 0x8C0E5388u                     /* and what is black behind it: struct rectangle */
static void show_prompt(kr_ctx *c) {
    swd_draw_only(c, 0, 414, 639, 479);
    swd_begin_scene(c);
    swd_choose_tree(c, 0);
    swd_begin_pass(c);
    swd_cut_to_window(c, 43);
    ON_STACK(4) {
        swd_fill_rectangle(c, PLAIN_MATERIAL, VIEW(struct rectangle, PRESS_A_BAR), 0xFF000000u);
        swd_draw_text_in_box(c, *VIEW(uint32_t, MAIN_FONT), PRESS_A, kr_port_view(PRESS_A_BOX, 8), 10);
        swd_end_pass(c);
        swd_begin_pass(c);
        swd_next_frame(c);
        swd_send_tree(c, 0);
        swd_end_pass(c);
        swd_empty_trees(c);
        swd_click_does(BUTTON_A);
        swd_draw_picture(c, 0);
    }
}

static void wait_for_players(kr_ctx *c) {
    for (;;) {
        c->r[10] = 2;                               /* as the original has them here */
        c->r[11] = FIRST_PORT;
        c->r[12] = PLAYERS_HOLD;
        c->r[14] = 0;
        CAN_SAVE(SAVED_PROMPT);
        swd_look_at_controllers(c);
        CALL(0x8C0299D4u);                          /* the disc library has something to do as well */
        uint32_t held = 0;
        for (uint32_t i = 0; i < 3; i++) {          /* The fourth player cannot. */
            if (i) SPEND(135);
            uint32_t port = i ? i : *VIEW(uint32_t, FIRST_PORT);
            if (*VIEW(uint32_t, PLAYERS + 4u * i)) held |= *VIEW(uint32_t, PLAYERS_HOLD + 4u * port);
        }
        swd_next_frame(c);
        if (held & PRESSED(BUTTON_A)) break;
        SPEND(153);
    }
}

/* ---- one after the other ---------------------------------------------------------------------------------------------------------- */

#define TOURNAMENT    0x8C20C190u                   /* int8_t[]: the arena of each of four rounds, then who else takes part: one in */
                                                    /* the first round, two in the second and so on */

/* All black, then the menus, unless the same match comes once more. Returns 0 if the game is to end. */
static int go_through_menus(kr_ctx *c, int resume) {
    if (resume) {
        c->r[0] = swd_resume_menus(c);
        c->pr = 0x8C050C78u;
        goto after_menus;
    }
    *EDIT(uint32_t, PAUSED) = 0;
    swd_show_logo_on_units(c);
    swd_note_texture_memory(c);
    matrix from;
    swd_no_turn(c, &from);
    swd_set_place(c, &from, &(vector){0, 0, -0.125f});
    swd_look_from(c, &from, 512);
    swd_make_greys(c);
    memset(kr_port_edit(COLOUR_BEHIND, 3), 0, 3);
    swd_describe_all(c);
    swd_set_border(c, 0);
    ON_STACK(4) {
        swd_clear_map(c);
        struct description *letters = EDIT(struct description, OF_FONTS);
        letters->set = 1u << 7;                     /* only the next one (descriptions.c) */
        letters->blend_target = INVERSE_ALPHA;
        swd_describe(c, OF_FONTS);
        swd_note_texture_memory(c);
        swd_set_views(c, 0);
        CALL(0x8C0C4E74u);                          /* Kamui: neither fog nor palettes are to change with the next picture */
        CALL(0x8C0C3A18u);
        swd_note_memory(c);
        swd_let_stay(c, 1);
    }
    if (*VIEW(int8_t, COMES_NEXT) != SAME_MATCH_AGAIN) {
        swd_note_texture_memory(c);
        swd_note_memory(c);
        c->r[13] = 0x8C0C3C38u;                     /* as the original has them */
        c->r[14] = 0;
        CALL_FROM(0x8C06A7C0u, 0x8C050C78u);
after_menus:;
        uint32_t goes_on = c->r[0];
        swd_note_texture_memory(c);
        swd_note_memory(c);
        if (!goes_on) return 0;
    } else if (MODE == 3 || MODE == 9) {            /* once more, but in the next arena */
        int8_t *arena = EDIT(int8_t, ARENA_NUMBER);
        *arena = (int8_t)((*arena + 1) % 8);
    }
    if (MODE == 0 || MODE == 8) {
        int32_t round = *VIEW(int8_t, ROUND);
        *EDIT(int8_t, ARENA_NUMBER) = *VIEW(int8_t, TOURNAMENT + (uint32_t)round);
        uint32_t others = TOURNAMENT + 4u + (uint32_t)(round * (round + 1) / 2);
        for (int32_t i = 0; i <= round; i++) {
            if (i) SPEND(5);
            *EDIT(int8_t, VEHICLE_OF + 2u + (uint32_t)i) = *VIEW(int8_t, others + (uint32_t)i);
        }
    }
    return 1;
}

static void play_match(kr_ctx *c) {
    if ((int32_t)*VIEW(uint32_t, PAUSED) >= 0) {
        for (;;) {
            c->r[8] = MATCH_OVER;                   /* as the original has them here */
            c->r[9] = 0x8C05D2E0u;
            c->r[10] = 0x8C04EE40u;
            c->r[11] = 0x8C02B746u;
            c->r[14] = 0;
            CAN_SAVE(SAVED_MATCH);
            CALL_FROM(0x8C02B746u, 0x8C051092u);    /* The library asks the controllers for their next reading. */
            c->pr = 0x8C051096u;                    /* where the original calls these two from */
            swd_play_frame(c);
            c->pr = 0x8C05109Au;
            swd_go_on_speaking(c);
            uint32_t *over = EDIT(uint32_t, MATCH_OVER);
            if (*over) {
                *over = 0;
                break;
            }
            if ((int32_t)*VIEW(uint32_t, PAUSED) < 0) break;
            SPEND(16);
        }
    }
    while (!swd_has_spoken(c)) {
        swd_next_frame(c);
        swd_go_on_speaking(c);
        SPEND(13);
    }
    swd_stop_speaking(c);
}

static void leave_arena(kr_ctx *c) {
    swd_blacken_palettes(c);
    swd_use_palettes(c);
    static const uint8_t black[12];
    swd_fill_behind(c, black);
    swd_let_stay(c, 1);
    for (int i = 0; i < 3; i++) swd_next_frame(c);
    swd_end_objects(c);
    swd_end_display(c);
    swd_end_roads(c);
    swd_silence(c);
    swd_free_sounds(c, *VIEW(uint32_t, SOUNDS));
    *EDIT(uint32_t, SOUNDS) = 0;
    for (int i = 0; i < 2; i++) swd_next_frame(c);
    uint32_t *font = EDIT(uint32_t, FONT_LOADED);
    if (*font) {
        swd_free_font(c, *font);
        *font = 0;
    }
    swd_free_blocks(c);
    swd_forget_textures(c);
    static const uint32_t textures[] = {WHITE_TEXTURE, SHINE_TEXTURE, FILLER_TEXTURE, CORNER_TEXTURE, WATER_TEXTURE};
    for (size_t i = 0; i < sizeof textures / sizeof *textures; i++) *EDIT(uint32_t, textures[i]) = 0;
    swd_next_frame(c);
    swd_begin_to_load(c);
    swd_note_memory(c);
    swd_stop_music(c);
    swd_note_memory(c);
}

/* The game can be saved while it is in here: in the menus, while the players are waited for, and between two frames of a match.
 * The reference build can go on in the original. In the native player the same three places are explicit C checkpoints.
 * At the end of the 276 bytes are the caller's registers and where it goes on. */
static void keep_callers(kr_ctx *c) {
    uint32_t *at = kr_port_edit(IN_FRAME(236), 40);
    *at++ = c->pr;
    *at++ = c->fr[12];
    *at++ = c->macl;
    for (int i = 14; i >= 8; i--) *at++ = c->r[i];
}

/* 0x8C050B80 */
static void run_from(kr_ctx *c, uint32_t checkpoint) {
    if (!checkpoint) ENTER(0x8c050b80u);
    FRAME(GAME_FRAME);
    if (checkpoint == SAVED_MATCH) goto match;
    if (checkpoint == SAVED_PROMPT) goto prompt;
    if (!checkpoint) keep_callers(c);
    while (go_through_menus(c, checkpoint == SAVED_PAGE)) {
        checkpoint = 0;
        swd_note_memory(c);
        swd_let_stay(c, 1);
        swd_note_texture_memory(c);
        prepare(c, *VIEW(uint32_t, ARENA_FILES + 4u * (uint32_t)*VIEW(int8_t, ARENA_NUMBER)));
        swd_let_stay(c, swd_blanks_in_match(MODE > 10 || *VIEW(uint32_t, VIEW_COUNT) == 1));
        if (!*VIEW(uint32_t, RECORDED)) swd_play_song(c, (uint32_t)(*VIEW(int8_t, ARENA_NUMBER) + 1), *VIEW(int8_t, SONG_AFTER));
        swd_set_views(c, 0);
        swd_set_corner(c, 0, 0);
        if (MODE != A_DEMO) {
            show_prompt(c);
prompt:
            wait_for_players(c);
        }

        *EDIT(uint32_t, BLANKS) = 0;
        if (MODE > 5) {
            for (uint32_t i = 0; i < 4; i++) {      /* Until a player has a vehicle it hears nothing: everything is far below it. */
                if (i) SPEND(14);
                uint32_t from = VIEW_MATRICES + (uint32_t)sizeof(matrix) * i;
                swd_fill(c, from, 0, sizeof(matrix));
                EDIT(matrix, from)->m[12] = 65536.0f;
            }
        }
        swd_draw_only(c, 0, 0, 639, 479);
        swd_set_views(c, *VIEW(uint32_t, VIEW_COUNT));
        swd_jump(c);
match:
        play_match(c);
        leave_arena(c);
        SPEND(790);
    }
}
void swd_run(kr_ctx *c) { run_from(c, 0); }
PORT(8c050b80) { swd_run(c); }

#ifdef KR_STANDALONE
/* There is no C stack in a file. Only accept a named loop with the exact
 * saved frame layout, then rebuild those frames without rerunning setup. */
int kr_native_can_resume(const kr_ctx *saved) {
    uint32_t sp = STACK_TOP - GAME_FRAME;
    if (saved->resume == SAVED_PAGE)
        return saved->r[15] == sp - MENU_FRAME - PAGE_FRAME && kr_is_ram(saved->r[14]);
    return (saved->resume == SAVED_PROMPT || saved->resume == SAVED_MATCH) && saved->r[15] == sp;
}

void kr_native_resume(kr_ctx *c, uint32_t checkpoint) {
    c->r[15] = STACK_TOP;
    kr_port_enter(c, 0x8C04EA60u);
    run_from(c, checkpoint);
    swd_end_libraries(c);
    kr_port_depth--;
    c->r[0] = 0;
}
#endif

/* 0x8C04EA60: the game */
#define TIMES_STARTED 0x8C0E4B00u                   /* uint32_t */
#define PROGRAM_END   0x8C040840u                   /* uint32_t: the first byte that the program does not use */
PORT(8c04ea60) {
    ENTER(0x8c04ea60u);
    ON_STACK(12) CALL(0x8C0D9180u);                          /* the compiler's own start: there is nothing to it */
    uint32_t *times = EDIT(uint32_t, TIMES_STARTED);
    if (!*times) {
        for (uint32_t at = 0x8C0EC960u; at < 0x8C332320u; at += 4u) {
            if (at > 0x8C0EC960u) SPEND(4);
            *EDIT(uint32_t, at) = 0;                /* all variables that have no value of their own yet */
        }
    }
    ++*times;
    c->r[15] = ((*VIEW(uint32_t, PROGRAM_END) & 0xE0000000u) | 0x0D000000u) - 4u;       /* The stack begins at the end of memory. */
    swd_start(c);
    c->r[8] = 0x8C04DC60u;                          /* as the original has them here */
    c->r[9] = 0x8C050B80u;
    c->pr = 0x8C04EAB6u;
    swd_run(c);
    swd_end_libraries(c);
    c->r[0] = 0;
}
