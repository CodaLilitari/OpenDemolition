/* What the start window's page for the controls does with the file (launcher/controls.c), without a window.
 * argv: play/controls.txt
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "../launcher/controls.c"

#include <assert.h>

enum { FORWARD, BACK, LEFT, RIGHT, LASER, WEAPON, TARGET, BEHIND, PAUSE, YES, AGAIN, FAST };

static char usual[16384];

static const char *in(int action, enum device device) {
    static char field[4][LINE];
    static int next;
    char *to = field[next = (next + 1) % 4];
    get_binding(action, device, to, LINE);
    return to;
}
static int is(int action, enum device device, const char *what) { return !strcmp(in(action, device), what); }
static const char *said(enum setting setting) {
    static char to[64];
    say_setting(setting, to, sizeof to);
    return to;
}

/* How many lines the file has that the usual one has not */
static int new_lines(void) {
    int count = 0;
    for (const char *p = controls_text(); *p;) {
        size_t n = strcspn(p, "\n");
        const char *q = usual;
        while (*q && (strcspn(q, "\n") != n || strncmp(p, q, n))) q += strcspn(q, "\n"), q += *q == '\n';
        count += !*q;
        p += n + (p[n] == '\n');
    }
    return count;
}

static void fields(void) {
    assert(read_controls(usual) && !new_lines());
    assert(is(FORWARD, A_KEY, "key:W") && is(FORWARD, ANOTHER_KEY, "key:Up") && is(FORWARD, THE_MOUSE, "") && is(FORWARD, THE_GAMEPAD, "pad:dpad-up"));
    assert(is(LEFT, THE_GAMEPAD, "pad:dpad-left pad:lstick-left") && is(RIGHT, THE_GAMEPAD, "pad:dpad-right pad:lstick-right"));
    assert(is(LASER, THE_MOUSE, "mouse:left") && is(LASER, A_KEY, "key:LCtrl") && is(LASER, ANOTHER_KEY, "key:E"));
    assert(is(TARGET, THE_MOUSE, "mouse:wheel-up mouse:wheel-down mouse:middle") && is(TARGET, THE_GAMEPAD, "pad:east"));
    assert(is(PAUSE, A_KEY, "key:Enter") && is(PAUSE, ANOTHER_KEY, "") && is(FAST, A_KEY, "key:Tab") && is(FAST, THE_GAMEPAD, ""));

    assert(set_binding(FORWARD, A_KEY, "key:T") == NO_OTHER);
    assert(is(FORWARD, A_KEY, "key:T") && is(FORWARD, ANOTHER_KEY, "key:Up") && is(FORWARD, THE_GAMEPAD, "pad:dpad-up") && new_lines() == 1);
    assert(set_binding(FORWARD, ANOTHER_KEY, "key:Space") == YES);                              /* which had it until now */
    assert(is(FORWARD, A_KEY, "key:T") && is(FORWARD, ANOTHER_KEY, "key:Space") && is(YES, A_KEY, "key:J") && is(YES, THE_GAMEPAD, "pad:south"));
    assert(new_lines() == 2);
    assert(set_binding(FORWARD, A_KEY, "key:Space") == NO_OTHER);                               /* its own other key */
    assert(is(FORWARD, A_KEY, "key:Space") && is(FORWARD, ANOTHER_KEY, ""));
    assert(set_binding(FORWARD, ANOTHER_KEY, "key:Space") == NO_OTHER && is(FORWARD, A_KEY, "key:Space") && is(FORWARD, ANOTHER_KEY, ""));
    assert(set_binding(FORWARD, A_KEY, "") == NO_OTHER && is(FORWARD, A_KEY, "") && is(FORWARD, THE_GAMEPAD, "pad:dpad-up"));
    assert(set_binding(FORWARD, ANOTHER_KEY, "key:W") == NO_OTHER && is(FORWARD, A_KEY, "key:W"));                /* The only one is the first. */

    assert(set_binding(BEHIND, THE_MOUSE, "mouse:wheel-up mouse:wheel-down") == TARGET);
    assert(is(TARGET, THE_MOUSE, "mouse:middle") && is(BEHIND, THE_MOUSE, "mouse:wheel-up mouse:wheel-down") && is(BEHIND, A_KEY, "key:R"));
    assert(set_binding(TARGET, THE_MOUSE, "") == NO_OTHER && is(TARGET, THE_MOUSE, "") && is(TARGET, ANOTHER_KEY, "key:K"));

    assert(read_controls("a = key:1 key:2 key:3 key:4\n"));                                     /* more keys than fields */
    assert(is(YES, A_KEY, "key:1") && is(YES, ANOTHER_KEY, "key:2 key:3 key:4"));
    assert(set_binding(YES, A_KEY, "key:3") == NO_OTHER && is(YES, A_KEY, "key:3") && is(YES, ANOTHER_KEY, "key:2 key:4"));
    assert(set_binding(YES, ANOTHER_KEY, "key:9") == NO_OTHER && !strcmp(controls_text(), "a = key:3 key:9\n"));
}

static void sticks(void) {
    assert(read_controls(usual));
    assert(set_binding(LEFT, THE_GAMEPAD, "pad:rstick-left") == NO_OTHER);                      /* a stick beside the button */
    assert(is(LEFT, THE_GAMEPAD, "pad:dpad-left pad:rstick-left") && is(LEFT, A_KEY, "key:A") && new_lines() == 1);
    assert(set_binding(LEFT, THE_GAMEPAD, "pad:left-shoulder") == NO_OTHER);                    /* and a button beside the stick */
    assert(is(LEFT, THE_GAMEPAD, "pad:left-shoulder pad:rstick-left"));
    assert(set_binding(LEFT, THE_GAMEPAD, "pad:lstick-right") == RIGHT);
    assert(is(RIGHT, THE_GAMEPAD, "pad:dpad-right") && is(LEFT, THE_GAMEPAD, "pad:left-shoulder pad:lstick-right"));
    assert(set_binding(LEFT, THE_GAMEPAD, "pad:left-trigger") == WEAPON && is(WEAPON, THE_GAMEPAD, ""));
    assert(set_binding(LEFT, THE_GAMEPAD, "") == NO_OTHER && is(LEFT, THE_GAMEPAD, "") && is(LEFT, ANOTHER_KEY, "key:Left"));
    assert(set_binding(LASER, THE_GAMEPAD, "pad:rstick-up") == NO_OTHER && is(LASER, THE_GAMEPAD, "pad:rstick-up"));
}

static void settings(void) {
    assert(read_controls(usual) && !strcmp(said(MOUSE_STEERING), "5") && !strcmp(said(VIBRATION), "100 %") && !strcmp(said(SEATS), "One"));
    step_setting(MOUSE_STEERING, 1);
    assert(!strcmp(said(MOUSE_STEERING), "6") && !strcmp(kr_input_value("mouse-turn"), "24") && new_lines() == 1);
    for (int i = 0; i < 6; i++) step_setting(MOUSE_STEERING, -1);
    assert(!strcmp(said(MOUSE_STEERING), "Off") && !strcmp(kr_input_value("mouse-steer"), "off"));
    step_setting(MOUSE_STEERING, -1);
    assert(!strcmp(said(MOUSE_STEERING), "10") && !strcmp(kr_input_value("mouse-steer"), "turn") && !strcmp(kr_input_value("mouse-turn"), "10"));
    step_setting(MOUSE_STEERING, 1);
    assert(!strcmp(said(MOUSE_STEERING), "Off"));
    step_setting(VIBRATION, 1);
    assert(!strcmp(said(VIBRATION), "Off") && kr_input_pad_vibration() == 0.0f);
    step_setting(VIBRATION, 1);
    assert(!strcmp(said(VIBRATION), "25 %") && kr_input_pad_vibration() == 0.25f);
    static const struct { const char *name; int players, first, second; } wanted[] = {          /* who the first two gamepads are */
        {"2: keyboard, gamepad", 2, 1, 1}, {"2: two gamepads", 2, 0, 1}, {"3: keyboard, 2 gamepads", 3, 1, 2}, {"3: three gamepads", 3, 0, 1},
        {"4: keyboard, 3 gamepads", 4, 1, 2}, {"4: four gamepads", 4, 0, 1}, {"One", 1, 0, 0}, {"2: keyboard, gamepad", 2, 1, 1}};
    for (size_t i = 0; i < sizeof wanted / sizeof wanted[0]; i++) {
        step_setting(SEATS, 1);
        assert(!strcmp(said(SEATS), wanted[i].name) && kr_input_players() == wanted[i].players && !kr_input_keyboard_port());
        assert(kr_input_pad_port(0) == wanted[i].first && kr_input_pad_port(1) == wanted[i].second);
    }
    step_setting(SEATS, -1);
    step_setting(SEATS, -1);
    assert(!strcmp(said(SEATS), "4: four gamepads"));

    assert(read_controls("mouse-steer = wheel\nplayers = 2\nkeyboard = B\npads = A\nmouse-turn = 26\n"));                /* what only the file can say */
    assert(!strcmp(said(MOUSE_STEERING), "Wheel") && !strcmp(said(SEATS), "As in the file"));
    step_setting(SEATS, 1);
    step_setting(MOUSE_STEERING, 1);
    assert(!strcmp(said(MOUSE_STEERING), "Off") && !strcmp(said(SEATS), "One"));
    assert(read_controls("mouse-steer = turn\nmouse-turn = 26\n") && !strcmp(said(MOUSE_STEERING), "6"));                /* the nearest */
    assert(read_controls("mouse-steer = turn\nmouse-turn = 0.01\n") && !strcmp(said(MOUSE_STEERING), "10"));
    assert(read_controls("mouse-steer = turn\nmouse-turn = 10000\n") && !strcmp(said(MOUSE_STEERING), "1"));
}

static void mistakes(void) {
    puts("one mistake:");
    assert(!read_controls("a = key:J\n\nup = key:Upwards\n"));
    assert(!strcmp(why_not(), "controls.txt:3: no key, mouse button or pad control is called \"key:Upwards\""));
    assert(read_controls(""));                      /* an empty file is the built-in bindings */
    assert(is(FORWARD, A_KEY, "key:Up") && is(LASER, THE_MOUSE, ""));
    assert(set_binding(LASER, THE_MOUSE, "mouse:left") == NO_OTHER && strstr(controls_text(), "right-trigger = "));
}

/* Whatever is pressed: the file can be read, the field has it, and no two actions have the same. */
static void many(void) {
    static const char *const of[DEVICES][6] = {
        {"key:A", "key:W", "key:Space", "key:Up", "key:F8", ""}, {"key:A", "key:W", "key:Space", "key:Up", "key:F8", ""},
        {"mouse:left", "mouse:right", "mouse:wheel-up mouse:wheel-down", "mouse:middle", "mouse:x1", ""},
        {"pad:south", "pad:lstick-left", "pad:right-trigger", "pad:rstick-right", "pad:dpad-up", ""}};
    uint32_t random = 1;
    assert(read_controls(usual));
    for (int i = 0; i < 4000; i++) {
        random = random * 1664525u + 1013904223u;
        int action = (int)(random >> 8) % ACTIONS, device = (int)(random >> 16) % DEVICES;
        const char *what = of[device][(random >> 24) % 6u];
        if ((random >> 28) == 5) step_setting((enum setting)((random >> 24) % SETTINGS), random & 0x80000u ? 1 : -1);
        int other = set_binding(action, (enum device)device, what);
        assert(other != action);
        const char *has = in(action, device == ANOTHER_KEY && !*in(action, ANOTHER_KEY) ? A_KEY : (enum device)device);
        for (const char *p = what; *p; p += strcspn(p, " "), p += strspn(p, " ")) assert(has_word(has, p, strcspn(p, " ")));
        assert(*what || device == A_KEY || !*has || (device == ANOTHER_KEY && !*in(action, ANOTHER_KEY)));
        for (int a = 0; a < ACTIONS; a++)
            for (int d = 0; d < DEVICES; d++) {
                char field[LINE];
                snprintf(field, sizeof field, "%s", in(a, (enum device)d));
                for (const char *p = field; *p; p += strcspn(p, " "), p += strspn(p, " "))
                    for (int b = a + 1; b < ACTIONS; b++)
                        for (int e = 0; e < DEVICES; e++) assert(!has_word(in(b, (enum device)e), p, strcspn(p, " ")));
            }
    }
    kr_input_reset();
    assert(kr_input_parse(controls_text(), "after all that"));
    assert(strstr(controls_text(), "# A gamepad shakes when your vehicle is hit") && strlen(controls_text()) < 16000);
}

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    assert(f);
    size_t n = fread(usual, 1, sizeof usual - 1, f);
    fclose(f);
    assert(n > 1000);
    fields();
    sticks();
    settings();
    mistakes();
    many();
    puts("the page for the controls: passed");
    return 0;
}
