/* The mouse in the menus, Esc and names from the keyboard (port/pointer.c), without a window and without the game: something that is used like its pages stands in for
 * those, reads its buttons as rarely as the game does and shows what they did as late as online.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "../port/pointer.c"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int kr_aside;
uint64_t kr_cycles;
static int online;
int kr_overlay_is_online(void) { return online; }
static int (*free_now)(void);
static uint16_t (*pressed_by)(const kr_pointer *p);
void kr_overlay_register_pointer(int (*is)(void), uint16_t (*what)(const kr_pointer *p)) { free_now = is, pressed_by = what; }
static int (*escape_by)(uint16_t *buttons);
void kr_overlay_register_escape(int (*what)(uint16_t *buttons)) { escape_by = what; }
static int (*writes_now)(unsigned port);
static void (*writes)(unsigned port, uint32_t character);
void kr_overlay_register_writing(int (*is)(unsigned port), void (*what)(unsigned port, uint32_t character)) { writes_now = is, writes = what; }

/* ---- a page with lines ----------------------------------------------------------------------------------------- */

enum { MOST_LATE = 16 };
static struct { int row, rows, skips, late, reads_every, flickers, only_clicked, value, chosen, back, starts, presses, ups, downs; } page;
static uint32_t on_its_way[MOST_LATE + 1], held_before;
static kr_pointer mouse;
static long now;

static void show(void) {
    swd_can_point_at((struct spot){.x = 10, .y = 420, .width = 60, .height = 40, .button = BUTTON_B});
    for (int i = 0; i < page.rows && !(page.flickers && now % 9 < 6); i++)
        swd_can_point_at((struct spot){.x = 100, .y = 100 + 30 * i, .width = 400, .height = 30, .down = i - page.row, .button = BUTTON_A,
                                         .only_clicked = page.only_clicked});
    swd_spots_are_up();
}
static int line_at(int row) { return 100 + 30 * row + 15; }
static void press(uint32_t held) {
    uint32_t new = held & ~held_before;
    held_before = held;
    if (new) page.presses++;
    if (new & BUTTON_UP) page.ups++;
    if (new & BUTTON_DOWN) page.downs++;
    int step = !!(new & BUTTON_DOWN) - !!(new & BUTTON_UP);
    if (step && page.rows) {
        page.row = (page.row + step + page.rows) % page.rows;
        if (page.row == page.skips) page.row = (page.row + step + page.rows) % page.rows;
    }
    page.value += !!(new & BUTTON_RIGHT) - !!(new & BUTTON_LEFT);
    if (new & BUTTON_A) page.chosen = page.row + 1;
    if (new & BUTTON_B) page.back++;
    if (new & BUTTON_START) page.starts++;
}
static int bare;                                    /* The page says nothing by itself. */
static void read_once(void) {                       /* one reading of the controllers, and what is shown after it */
    uint32_t held = pressed_by(&mouse);
    mouse.moved = 0;
    mouse.pressed = 0;
    mouse.notches = 0;
    memmove(on_its_way + 1, on_its_way, sizeof on_its_way - sizeof *on_its_way);
    on_its_way[0] = held;
    if (++now % page.reads_every == 0) press(on_its_way[page.late]);
    if (bare) swd_spots_are_up();
    else show();
}
static void wait_for(int readings) { while (readings-- > 0) read_once(); }
static void move_to(float x, float y) { mouse.x = x, mouse.y = y, mouse.moved = 1; }
static void click(void) {                           /* as short as one can */
    mouse.pressed = mouse.held = KR_POINTER_LEFT;
    read_once();
    mouse.held = 0;
}
static void begin_with(int rows, int late) {
    memset(&page, 0, sizeof page);
    memset(&mouse, 0, sizeof mouse);
    memset(on_its_way, 0, sizeof on_its_way);
    memset(&does, 0, sizeof does);
    memset(&seen, 0, sizeof seen);
    memset(&drawn, 0, sizeof drawn);
    held_before = 0;
    page.rows = rows;
    page.skips = -1;
    page.late = late;
    page.reads_every = 2;
    online = late > 2;
    bare = !rows;
    if (bare) return;
    show();
    show();
}

static void lines(void) {
    for (int late = 0; late <= MOST_LATE; late++)
        for (int every = 1; every <= 2; every++)
            for (int from = 0; from < 6; from++)
                for (int to = 0; to < 6; to++) {
                    begin_with(6, late);
                    page.reads_every = every;
                    page.row = from;
                    show();
                    move_to(300, (float)line_at(to));
                    wait_for(6 * (MOST_LATE + 6));
                    assert(page.row == to && page.presses == abs(to - from) && !page.chosen);           /* straight there, and no more */
                    click();
                    wait_for(MOST_LATE + 6);
                    assert(page.chosen == to + 1 && page.presses == abs(to - from) + 1);

                    begin_with(6, late);            /* the same without waiting until it is there */
                    page.reads_every = every;
                    page.row = from;
                    show();
                    move_to(300, (float)line_at(to));
                    click();
                    wait_for(7 * (MOST_LATE + 6));
                    assert(page.chosen == to + 1 && page.row == to && page.presses == abs(to - from) + 1);
                }
}
/* Once it is there somebody may go on with the keys. It does not go back until it is moved. */
static void lets_go(void) {
    begin_with(6, 2);
    move_to(300, (float)line_at(4));
    wait_for(100);
    page.row = 1;
    wait_for(200);
    assert(page.row == 1 && page.presses == 4);
    move_to(301, (float)line_at(4));
    wait_for(100);
    assert(page.row == 4 && page.presses == 7);
}
static void changes_its_mind(void) {
    begin_with(6, 4);
    move_to(300, (float)line_at(5));
    wait_for(15);
    assert(page.row > 0 && page.row < 5);
    move_to(300, (float)line_at(0));
    wait_for(150);
    assert(page.row == 0 && !page.chosen);
    move_to(300, 20);                               /* where there is nothing */
    wait_for(100);
    click();
    wait_for(100);
    assert(page.row == 0 && !page.chosen && !page.starts && page.ups == page.downs);
}
/* A page that opens is not in every picture at first. */
static void flickers(void) {
    for (int to = 0; to < 6; to++) {
        begin_with(6, 3);
        page.flickers = 1;
        move_to(300, (float)line_at(to));
        wait_for(200);
        assert(page.row == to && page.presses == to);
        for (int i = 0; i < 9; i++) {
            page.chosen = 0;
            wait_for(1 + DEAF_FOR);
            click();
            wait_for(20);
            assert(page.chosen == to + 1);
        }
    }
    begin_with(6, 0);                               /* When it closes, what it had is soon gone. */
    bare = 1;
    for (int i = 0; i < 20; i++) {
        swd_can_point_at((struct spot){.x = 10, .y = 420, .width = 60, .height = 40, .button = BUTTON_B});
        swd_spots_are_up();
        assert(seen.count == (i < FLICKERS_FOR ? 7 : 1));
    }
    begin_with(6, 0);                               /* Another one has other things, and is there at once. */
    swd_can_point_at((struct spot){.x = 11, .y = 420, .width = 60, .height = 40, .button = BUTTON_B});
    swd_spots_are_up();
    assert(seen.count == 1);
    begin_with(6, 0);
    swd_can_point_at((struct spot){.x = 10, .y = 420, .width = 60, .height = 40, .button = BUTTON_B});
    swd_mouse_steers();
    swd_spots_are_up();
    assert(seen.count == 1 && !free_now());
}
static void only_clicked(void) {
    begin_with(6, 3);
    page.only_clicked = 1;
    show();
    move_to(300, (float)line_at(4));
    wait_for(100);
    assert(!page.presses);
    click();
    wait_for(100);
    assert(page.row == 4 && page.chosen == 5 && page.presses == 5);
}
static void clicks_twice(void) {
    begin_with(6, 0);
    move_to(300, (float)line_at(0));
    click();
    wait_for(5);
    click();
    wait_for(20);
    assert(page.presses == 1);
    click();
    wait_for(60);
    assert(page.presses == 2);
}
/* Where a line cannot be reached it does not go on for ever, but it tries again when it is moved. */
static void gives_up(void) {
    begin_with(6, 0);
    page.skips = 3;
    move_to(300, (float)line_at(3));
    wait_for(1000);
    int so_far = page.presses;
    assert(so_far <= MOST_STEPS && so_far > 2 && !page.chosen);
    wait_for(1000);
    assert(page.presses == so_far);
    move_to(300, (float)line_at(5));
    wait_for(100);
    assert(page.row == 5);
}
static void buttons(void) {
    begin_with(0, 0);                               /* A picture that says nothing of itself: Start goes on. */
    assert(free_now());
    move_to(300, 200);
    wait_for(50);
    assert(!page.presses);
    click();
    wait_for(20);
    assert(page.starts == 1 && page.presses == 1);
    mouse.pressed = KR_POINTER_RIGHT;
    int held = 0;
    for (int i = 0; i < 20; i++) {
        read_once();
        held += on_its_way[0] == BUTTON_B;
    }
    assert(page.back == 1 && page.presses == 2 && held == 2);
    mouse.pressed = KR_POINTER_MIDDLE;
    wait_for(20);
    assert(page.presses == 2);
}
static void wheel(void) {
    begin_with(6, 0);
    mouse.notches = -2;
    wait_for(30);
    assert(page.row == 2 && page.downs == 2);
    mouse.notches = 1;
    wait_for(30);
    assert(page.row == 1);
    mouse.notches = -1000;
    wait_for(300);
    assert(page.downs == 2 + MOST_NOTCHES);
    for (int what = WHEEL_TURNS_PICTURES; what <= WHEEL_TURNS_A_NUMBER; what++) {
        begin_with(0, 0);
        for (int i = 0; i < 40; i++) {
            swd_wheel_turns(what);
            swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 10, .height = 10});
            if (i == 1) mouse.notches = 3;
            read_once();
        }
        assert(page.value == (what == WHEEL_TURNS_PICTURES ? -3 : 3));
    }
}
static void who(void) {
    begin_with(6, 5);                               /* Online the second one's mouse chooses only what he clicks. */
    mouse.port = 1;
    move_to(300, (float)line_at(3));
    wait_for(200);
    assert(!page.presses);
    click();
    wait_for(200);
    assert(page.chosen == 4);
    online = 0;                                     /* On one computer everybody's does. */
    move_to(300, (float)line_at(1));
    wait_for(200);
    assert(page.row == 1);

    begin_with(0, 0);                               /* What is only the second one's */
    move_to(5, 5);
    for (int i = 0; i < 80; i++) {
        mouse.port = (unsigned)i / 20u;
        if (i % 20 == 5) mouse.pressed = KR_POINTER_LEFT;
        swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 10, .height = 10, .button = BUTTON_RIGHT, .player = 2});
        read_once();
        assert(page.value == (i >= 28 || (i >= 25 && page.value)));
    }
    assert(page.value == 1 && page.presses == 1);
}
static void held_for_long(void) {
    begin_with(0, 0);
    swd_can_bet(1);
    swd_spots_are_up();
    assert(seen.count == 4 && seen.wheel == WHEEL_TURNS_A_NUMBER);
    int right = 0;
    move_to(300, 200);
    mouse.pressed = mouse.held = KR_POINTER_LEFT;
    for (int i = 0; i < 100; i++) {
        right += pressed_by(&mouse) == BUTTON_RIGHT;
        mouse.pressed = 0;
        mouse.moved = 0;
        swd_can_bet(1);
        swd_spots_are_up();
    }
    assert(right == 100);                           /* without a gap */
    mouse.held = 0;
    for (int i = 0; i < 100; i++) right += pressed_by(&mouse) != 0;
    assert(right <= 101);
    move_to(100, 200);                              /* short ones */
    int left = 0;
    mouse.pressed = mouse.held = KR_POINTER_LEFT;   /* It was still down at the first reading. */
    for (int i = 0; i < 100; i++) {
        left += pressed_by(&mouse) == BUTTON_LEFT;
        mouse.pressed = mouse.held = 0;
    }
    assert(left == PRESSED_FOR);
    mouse.pressed = KR_POINTER_LEFT;
    left = 0;
    for (int i = 0; i < 100; i++) {
        left += pressed_by(&mouse) == BUTTON_LEFT;
        mouse.pressed = 0;
    }
    assert(left == PRESSED_FOR);
    move_to(400, 200);                              /* the other player's column */
    mouse.pressed = mouse.held = KR_POINTER_LEFT;
    for (int i = 0; i < 100; i++) assert(!pressed_by(&mouse)), mouse.pressed = 0;
}
static uint16_t what_is_at(float x, float y) {
    memset(&does, 0, sizeof does);
    mouse = (kr_pointer){.x = x, .y = y, .pressed = KR_POINTER_LEFT};
    return pressed_by(&mouse);
}
static void places(void) {
    begin_with(0, 0);
    swd_can_go_sideways(0, 60, 640, 340, 0);
    swd_can_point_at_pairs((struct spot){.x = 100, .y = 200, .width = 50, .height = 20, .button = BUTTON_B});
    swd_spots_are_up();
    assert(what_is_at(0, 60) == BUTTON_LEFT && what_is_at(191, 399) == BUTTON_LEFT && what_is_at(192, 60) == BUTTON_A);
    assert(what_is_at(447, 200) == BUTTON_A && what_is_at(448, 200) == BUTTON_RIGHT && what_is_at(639.9f, 200) == BUTTON_RIGHT);
    assert(what_is_at(-200, 200) == BUTTON_LEFT && what_is_at(900, 200) == BUTTON_RIGHT);               /* beside the picture of a wide window */
    assert(!what_is_at(300, 59) && !what_is_at(199, 410) && what_is_at(200, 410) == BUTTON_B && what_is_at(299, 439) == BUTTON_B);
    assert(!what_is_at(300, 410) && !what_is_at(250, 440));
    swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 10, .height = 10, .button = BUTTON_X});    /* the later one of two */
    swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 10, .height = 10, .button = BUTTON_Y});
    swd_click_does(BUTTON_B);
    swd_spots_are_up();
    assert(what_is_at(5, 5) == BUTTON_Y && what_is_at(50, 50) == BUTTON_B);
    swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 10, .height = 10, .button = BUTTON_X});
    swd_forget_spots();
    for (int i = 0; i < 3 * MOST_SPOTS; i++)        /* No more than there is room for */
        swd_can_point_at((struct spot){.x = i, .y = 0, .width = 1, .height = 10, .button = BUTTON_A});
    swd_spots_are_up();
    assert(seen.count == MOST_SPOTS && !what_is_at((float)MOST_SPOTS, 5));
}
static void pictures(void) {
    begin_with(0, 0);
    swd_mouse_steers();
    swd_spots_are_up();
    assert(!free_now());
    swd_spots_are_up();                             /* the other half of a split screen */
    assert(!free_now());
    swd_mouse_steers();
    swd_spots_are_up();
    assert(!free_now());
    swd_spots_are_up();
    swd_spots_are_up();                             /* The match is over. */
    assert(free_now());

    swd_click_does(BUTTON_A);
    swd_can_point_at((struct spot){.x = 9, .y = 9, .width = 9, .height = 9, .button = BUTTON_B});
    kr_aside = 1;                                   /* What is drawn aside for a wide window is no picture of its own. */
    swd_forget_spots();
    swd_click_does(BUTTON_B);
    kr_aside = 0;
    swd_spots_are_up();
    assert(seen.count == 1 && seen.click == BUTTON_A);
    kr_aside = 1;
    swd_mouse_steers();
    swd_forget_spots();
    swd_wheel_turns(WHEEL_TURNS_PICTURES);
    swd_click_does(BUTTON_B);
    swd_can_point_at((struct spot){.x = 0, .y = 0, .width = 640, .height = 480, .button = BUTTON_X});
    for (int i = 0; i < 5; i++) swd_spots_are_up();
    kr_aside = 0;
    assert(free_now() && what_is_at(100, 100) == BUTTON_A);
    swd_click_does(BUTTON_A);
    swd_spots_are_up();
    assert(!seen.count && !seen.wheel && !seen.steers && seen.click == BUTTON_A);
}

/* What Esc presses in this picture, or -1 if it ends the game */
static int escape_presses(void) {
    uint16_t buttons = 0xAAAA;
    kr_cycles += 2u * KR_CPU_HZ;
    return escape_by(&buttons) ? buttons : -1;
}
static void escapes(void) {
    static const struct spot SOMETHING = {.x = 0, .y = 0, .width = 640, .height = 480, .button = BUTTON_A};
    begin_with(0, 0);
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_START);       /* a film, say */
    swd_mouse_steers();
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_START);
    swd_can_point_at(SOMETHING);
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_B);
    swd_click_does(BUTTON_A);
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_B);
    swd_can_point_at(SOMETHING);
    swd_escape_does(BUTTON_Y);
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_Y);
    mouse = (kr_pointer){.x = 100, .y = 100, .pressed = KR_POINTER_RIGHT};
    assert(pressed_by(&mouse) == BUTTON_B);         /* The right button still goes back, */
    wait_for(20);
    swd_can_point_at(SOMETHING);
    swd_escape_does(DOES_NOTHING);
    swd_spots_are_up();
    assert(escape_presses() == 0);
    mouse.pressed = KR_POINTER_RIGHT;
    for (int i = 0; i < 20; i++) assert(!pressed_by(&mouse)), mouse.pressed = 0;                        /* but not here, where B would say yes. */

    swd_escape_does(ENDS_THE_GAME);
    swd_spots_are_up();
    assert(free_now() && escape_presses() == -1);
    uint16_t buttons = 1;
    kr_cycles += KR_CPU_HZ / 2;
    assert(escape_by(&buttons) && !buttons);        /* one too many of somebody who goes back quickly */
    kr_cycles += KR_CPU_HZ / 2;
    assert(escape_by(&buttons) && !buttons);
    kr_cycles += KR_CPU_HZ;
    assert(!escape_by(&buttons));
    swd_escape_does(BUTTON_Y);
    kr_aside = 1;
    swd_escape_does(ENDS_THE_GAME);
    kr_aside = 0;
    swd_spots_are_up();
    assert(escape_presses() == BUTTON_Y);
}

static void ask_for_name(uint32_t player) {
    swd_can_point_at((struct spot){.x = 10, .y = 420, .width = 60, .height = 40, .button = BUTTON_B});
    if (player < 5) swd_can_write(player);
    swd_spots_are_up();
}
static void write_all(unsigned port, const char *what) {
    for (; *what; what++) writes(port, (unsigned char)*what);
}
static void names(void) {
    begin_with(0, 0);
    uint8_t name[9] = "        ";
    int32_t at = 1;
    ask_for_name(5);
    for (unsigned port = 0; port < 4; port++) assert(!writes_now(port));
    ask_for_name(2);
    assert(!writes_now(0) && writes_now(1) && !writes_now(2));
    online = 1;
    assert(!writes_now(1));
    online = 0;
    assert(!swd_take_letters(2, name, 8, &at, ' ', 'A') && at == 1);
    write_all(1, "red![7Z");
    assert(!swd_take_letters(1, name, 8, &at, ' ', 'A') && !swd_take_letters(3, name, 8, &at, ' ', 'A'));                       /* It is his. */
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "REDZ    ") && at == 5);
    assert(!swd_take_letters(2, name, 8, &at, ' ', 'A') && at == 5);        /* once */
    write_all(1, "\b\b a");
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "RE A    ") && at == 5);
    write_all(1, "bcdefg");                         /* No more than there is room for; the last place takes the last one. */
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "RE ABCDG") && at == 8);
    write_all(1, "\b");
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "RE ABCD ") && at == 8);
    write_all(1, "\b");
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "RE ABC  ") && at == 7);
    for (int i = 0; i < 7; i++) write_all(1, "\b");
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "        ") && at == 1);
    write_all(1, "\b\b");
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "        ") && at == 1 && name[8] == 0);
    write_all(1, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab");                 /* faster than anybody looks */
    assert(swd_take_letters(2, name, 8, &at, ' ', 'A') && !strcmp((char *)name, "AAAAAAAA") && at == 8);

    uint8_t code[10] = {0};                         /* a passcode: anybody's, from 1 for A, 0 where there is nothing */
    at = 1;
    ask_for_name(0);
    assert(writes_now(0) && writes_now(3));
    write_all(3, "a z");
    assert(swd_take_letters(0, code, 10, &at, 0, 1) && at == 4 && code[0] == 1 && code[1] == 0 && code[2] == 26);
    write_all(3, "x");
    ask_for_name(5);                                /* What nobody has taken is not for the next page. */
    for (int i = 0; i < 2 + FLICKERS_FOR; i++) ask_for_name(5);
    ask_for_name(0);
    assert(!swd_take_letters(0, code, 10, &at, 0, 1));
    kr_aside = 1;
    swd_can_write(3);
    kr_aside = 0;
    ask_for_name(1);
    assert(writes_now(0) && !writes_now(2));
}

int main(void) {
    assert(free_now && pressed_by && escape_by && writes_now && writes);
    uint16_t none;                                  /* The first one of all counts, whenever that is. */
    swd_escape_does(ENDS_THE_GAME);
    swd_spots_are_up();
    kr_cycles = 1000;
    assert(!escape_by(&none));
    escapes();
    names();
    lines();
    lets_go();
    changes_its_mind();
    flickers();
    only_clicked();
    clicks_twice();
    gives_up();
    buttons();
    wheel();
    who();
    held_for_long();
    places();
    pictures();
    puts("the mouse in the menus: good");
    return 0;
}
