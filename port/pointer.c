/* OpenDemolition's port: the mouse in the menus. pointer.h has the idea.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "pointer.h"
#include "controllers.h"

#include "kr/kr_overlay.h"
#include "kr/kr_state.h"

#include <string.h>

/* What a picture has: the one that is being drawn, and the one that is seen. */
enum { MOST_SPOTS = 40 };
static struct picture_spots {
    struct spot of[MOST_SPOTS];
    int count;
    uint32_t click, escape;
    int wheel, steers;
    uint32_t writes;                                /* a bit for each player who can */
} drawn, seen;
static int since;                                   /* pictures since then that had less, or nothing: a split screen has two for a frame, */
enum { FLICKERS_FOR = 8 };                          /* and a page that opens is not in all of them at first */

void swd_can_point_at(struct spot spot) {
    if (!kr_aside && drawn.count < MOST_SPOTS) drawn.of[drawn.count++] = spot;
}
void swd_can_point_at_pairs(struct spot spot) {
    spot.x *= 2;
    spot.y *= 2;
    spot.width *= 2;
    spot.height *= 2;
    swd_can_point_at(spot);
}
void swd_forget_spots(void) {
    if (!kr_aside) drawn.count = 0;
}
void swd_can_go_sideways(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t player) {
    int32_t side = width * 3 / 10;
    swd_can_point_at((struct spot){.x = x, .y = y, .width = side, .height = height, .button = BUTTON_LEFT, .player = player});
    swd_can_point_at((struct spot){.x = x + side, .y = y, .width = width - 2 * side, .height = height, .button = BUTTON_A, .player = player});
    swd_can_point_at((struct spot){.x = x + width - side, .y = y, .width = side, .height = height, .button = BUTTON_RIGHT, .player = player});
    swd_wheel_turns(WHEEL_TURNS_PICTURES);
}
void swd_can_bet(int two) {
    enum { FIRST = 64, APART = 272, TO_NUMBER = 207, FROM_NUMBER = 62, TOP = 176, HIGH = 130 };                 /* where the columns are */
    for (int32_t i = 0; i <= two; i++) {
        struct spot at = {.x = FIRST + APART * i, .y = TOP, .width = TO_NUMBER, .height = HIGH, .button = BUTTON_LEFT, .player = (uint32_t)i + 1u, .stays = 1};
        swd_can_point_at(at);
        at.x += TO_NUMBER;
        at.width = FROM_NUMBER;
        at.button = BUTTON_RIGHT;
        swd_can_point_at(at);
    }
    swd_wheel_turns(WHEEL_TURNS_A_NUMBER);
}
void swd_click_does(uint32_t button) {
    if (!kr_aside) drawn.click = button;
}
void swd_wheel_turns(int what) {
    if (!kr_aside) drawn.wheel = what;
}
void swd_mouse_steers(void) {
    if (!kr_aside) drawn.steers = 1;
}
void swd_escape_does(uint32_t what) {
    if (!kr_aside) drawn.escape = what;
}
void swd_can_write(uint32_t player) {
    if (!kr_aside) drawn.writes |= player ? 1u << (player - 1u) : 15u;
}

static struct { uint8_t letters[16]; int count; unsigned port; } written;       /* since the page has looked last */

static int is_part_of_seen(void) {
    if (!drawn.count || drawn.count >= seen.count || drawn.steers) return 0;
    for (int i = 0, k = 0; i < drawn.count; i++, k++) {
        while (k < seen.count && memcmp(&seen.of[k], &drawn.of[i], sizeof seen.of[k])) k++;
        if (k == seen.count) return 0;
    }
    return 1;
}
void swd_spots_are_up(void) {
    if (kr_aside) return;
    if (drawn.count || drawn.click || drawn.escape || drawn.steers) {
        if (!is_part_of_seen() || ++since > FLICKERS_FOR) seen = drawn, since = 0;
    } else if (++since > 1) memset(&seen, 0, sizeof seen);
    memset(&drawn, 0, sizeof drawn);
    if (!seen.writes) written.count = 0;
}

/* ---- what the arrow does --------------------------------------------------------------------------------------- */

/* A press lasts for two readings, and so does what is between two of them, as the game looks for buttons that were not held before. After
 * one that goes a step it waits until something else is chosen in the picture, since online that takes a while. */
enum { PRESSED_FOR = 2, NOT_FOR = 2, WAITS_FOR = 40, MOST_NOTCHES = 8, DEAF_FOR = 15, MOST_STEPS = 40 };
static struct {
    uint32_t press;                                 /* what is held now, */
    int pressed, not_pressed;                       /* and for how many more readings, and then not */
    int waits;                                      /* for so many more readings, */
    uint32_t chosen;                                /* or until this is not what is chosen any longer */
    int follows, clicked;                           /* It is on its way to what is pointed at, and will press that, */
    int steps;                                      /* after so many so far. It gives up when it does not get there. */
    int backs, notches;                             /* still to do */
    int deaf;                                       /* The second click of two is not for what the first one has opened. */
} does;

static uint32_t begin(uint32_t press) {
    does.press = press;
    does.pressed = PRESSED_FOR - 1;
    does.not_pressed = NOT_FOR;
    return press;
}

/* From how far away everything is one can tell when something else is chosen. */
static uint32_t what_is_chosen(void) {
    uint32_t sum = (uint32_t)seen.count;
    for (int i = 0; i < seen.count; i++) sum = (sum * 31u + (uint32_t)seen.of[i].right) * 31u + (uint32_t)seen.of[i].down;
    return sum;
}

static const struct spot *pointed_at(const kr_pointer *p) {
    float x = p->x < 0 ? 0 : p->x > 639 ? 639 : p->x;                            /* What is beside the picture belongs to its edge. */
    for (int i = seen.count; i-- > 0;) {
        const struct spot *s = &seen.of[i];
        if (s->player && s->player != p->port + 1u) continue;
        if (x >= (float)s->x && x < (float)(s->x + s->width) && p->y >= (float)s->y && p->y < (float)(s->y + s->height)) return s;
    }
    return NULL;
}

static uint16_t look(const kr_pointer *p) {
    const struct spot *s = pointed_at(p);
    /* Online everybody's buttons count in most menus. So the others have to click, and do not choose by moving past something. */
    if (p->moved && (!kr_overlay_is_online() || !p->port)) does.follows = 1, does.steps = 0;
    if (p->pressed & KR_POINTER_LEFT && !does.deaf) does.clicked = 1, does.steps = 0;
    if (p->pressed & KR_POINTER_RIGHT && seen.escape != DOES_NOTHING) does.backs++;
    does.notches += p->notches;
    if (does.notches > MOST_NOTCHES) does.notches = MOST_NOTCHES;
    if (does.notches < -MOST_NOTCHES) does.notches = -MOST_NOTCHES;

    if (does.deaf) does.deaf--;
    if (does.pressed) {
        does.pressed--;
        return (uint16_t)does.press;
    }
    if (does.not_pressed) {
        does.not_pressed--;
        return 0;
    }
    if (does.backs) {
        does.backs--;
        does.follows = does.clicked = does.waits = 0;
        return (uint16_t)begin(BUTTON_B);
    }
    if (does.waits && does.chosen == what_is_chosen()) {
        does.waits--;
        return 0;
    }
    does.waits = 0;
    if (does.notches) {
        static const uint16_t buttons[][2] = {{BUTTON_DOWN, BUTTON_UP}, {BUTTON_RIGHT, BUTTON_LEFT}, {BUTTON_LEFT, BUTTON_RIGHT}};
        int up = does.notches > 0;
        does.notches += up ? -1 : 1;
        does.follows = 0;
        return (uint16_t)begin(buttons[seen.wheel][up]);
    }
    if (!s) {
        int clicked = does.clicked;
        uint32_t what = seen.click ? seen.click : seen.count ? 0 : BUTTON_START;                    /* Start goes on wherever nothing else is said. */
        does.follows = does.clicked = 0;
        return clicked && what ? (uint16_t)begin(what) : 0;
    }
    if (((does.follows && !s->only_clicked) || does.clicked) && (s->right || s->down)) {
        if (++does.steps > MOST_STEPS) {
            does.follows = does.clicked = 0;
            return 0;
        }
        does.waits = WAITS_FOR;
        does.chosen = what_is_chosen();
        return (uint16_t)begin(s->down ? s->down < 0 ? BUTTON_UP : BUTTON_DOWN : s->right < 0 ? BUTTON_LEFT : BUTTON_RIGHT);
    }
    does.follows = 0;
    if (s->stays && p->held & KR_POINTER_LEFT) {    /* and for one reading more, since the game does not look at each of them */
        does.clicked = 0;
        does.press = s->button;
        does.pressed = 1;
        return (uint16_t)s->button;
    }
    if (!does.clicked) return 0;
    does.clicked = 0;
    if (s->button == BUTTON_A) does.deaf = DEAF_FOR;
    return s->button ? (uint16_t)begin(s->button) : 0;
}

static int is_free(void) { return !seen.steers; }

/* Whoever goes back page after page with Esc shall not end the game with one too many. */
static int escape(uint16_t *buttons) {
    static uint64_t last;
    uint64_t before = last;
    last = kr_cycles;
    uint32_t what = seen.escape ? seen.escape : seen.count || seen.click ? BUTTON_B : BUTTON_START;
    *buttons = (uint16_t)what;
    return what != ENDS_THE_GAME || (before && kr_cycles - before < KR_CPU_HZ);
}

/* ---- names ------------------------------------------------------------------------------------------------------- */

/* The letters do not go through a controller, so nobody else would know of them online. */
static int wants_letters(unsigned port) { return seen.writes >> port & 1u && !kr_overlay_is_online(); }

enum { TAKES_BACK = 8 };
static void write_letter(unsigned port, uint32_t character) {
    if (character >= 'a' && character <= 'z') character -= 'a' - 'A';
    if (!((character >= 'A' && character <= 'Z') || character == ' ' || character == TAKES_BACK)) return;           /* The game has no others. */
    if (written.count == sizeof written.letters) return;
    written.letters[written.count++] = (uint8_t)character;
    written.port = port;
}
int swd_take_letters(uint32_t player, uint8_t *name, int32_t length, int32_t *at, uint8_t blank, uint8_t a) {
    if (!written.count || (player && player != written.port + 1u)) return 0;
    for (int i = 0; i < written.count; i++) {
        uint8_t letter = written.letters[i];
        if (letter == TAKES_BACK) {                 /* what is there, or else what comes before */
            if (name[*at - 1] == blank && *at > 1) --*at;
            name[*at - 1] = blank;
        } else {
            name[*at - 1] = letter == ' ' ? blank : (uint8_t)(letter - 'A' + a);
            if (*at < length) ++*at;
        }
    }
    written.count = 0;
    return 1;
}

__attribute__((constructor)) static void offer(void) {
    kr_overlay_register_pointer(is_free, look);
    kr_overlay_register_escape(escape);
    kr_overlay_register_writing(wants_letters, write_letter);
}
