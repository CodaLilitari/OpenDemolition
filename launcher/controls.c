/* The player's controls in the start window (controls.h). Every change goes into the text of the file and is read back from there, so
 * what the window shows is what the game will do, and lines that it has no field for stay as they are.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "controls.h"

#include "kr_input.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const struct action actions[ACTIONS] = {
    {"Accelerate", "Up", "up", NULL},
    {"Brake", "Down", "down", NULL},
    {"Steer left", "Left", "left", "stick-left"},
    {"Steer right", "Right", "right", "stick-right"},
    {"Fire the laser", "", "right-trigger", NULL},
    {"Fire the weapon picked up", "", "left-trigger", NULL},
    {"Choose a target", "Back", "b", NULL},
    {"Look behind", "", "y", NULL},
    {"Pause", "Accept", "start", NULL},
    {"Accelerate too", "Accept", "a", NULL},
    {"Brake too", "Replay", "x", NULL},
    {"Run fast", "Run fast", "fast", NULL},
};

enum { LINE = 256 };                                /* A line of the file has up to eight names, none longer than 20 letters. */
static char *text;

bool read_controls(const char *file) {
    char *copy = malloc(strlen(file) + 1);
    if (!copy) return false;
    strcpy(copy, file);
    free(text);
    text = copy;
    kr_input_reset();                               /* The file is read over the bindings that are there without one. */
    return kr_input_parse(text, "controls.txt") != 0;
}
const char *why_not(void) { return kr_input_problem(); }
const char *controls_text(void) { return text; }

/* ---- the words of a line -------------------------------------------------------------------------------------- */

static void add_word(char *to, size_t room, const char *word, size_t length) {
    size_t have = strlen(to);
    if (length) snprintf(to + have, room - have, "%s%.*s", have ? " " : "", (int)length, word);
}

static bool has_word(const char *line, const char *word, size_t length) {
    for (const char *p = line; *p; p += strcspn(p, " "), p += strspn(p, " "))
        if (strcspn(p, " ") == length && !strncmp(p, word, length)) return true;
    return false;
}

static bool is_stick(const char *word) { return !strncmp(word, "pad:lstick-", 11) || !strncmp(word, "pad:rstick-", 11); }

/* Which field a word belongs into. `keys`: how many there were before it */
static enum device field_of(const char *word, int *keys) {
    if (!strncmp(word, "key:", 4)) return (*keys)++ ? ANOTHER_KEY : A_KEY;
    return strncmp(word, "mouse:", 6) ? THE_GAMEPAD : THE_MOUSE;
}

/* The words of a line that are in this field, or in another one */
static void pick(const char *button, enum device device, bool in_it, char *to, size_t room) {
    char line[LINE];
    int keys = 0;
    snprintf(line, sizeof line, "%s", kr_input_value(button));
    for (const char *p = line; *p; p += strcspn(p, " "), p += strspn(p, " "))
        if ((field_of(p, &keys) == device) == in_it) add_word(to, room, p, strcspn(p, " "));
}

void get_binding(int action, enum device device, char *to, size_t room) {
    to[0] = 0;
    pick(actions[action].button, device, true, to, room);
    if (actions[action].stick && device == THE_GAMEPAD) pick(actions[action].stick, device, true, to, room);
}

/* ---- changes --------------------------------------------------------------------------------------------------- */

static void set_line(const char *name, const char *value) {
    char *changed = kr_input_change(text, name, value);
    if (!changed) return;
    free(text);
    text = changed;
}

/* The line without those of its words that are in `what`; returns whether there were any. */
static bool take_away(const char *button, const char *what) {
    char line[LINE], left[LINE] = "";
    bool had = false;
    snprintf(line, sizeof line, "%s", kr_input_value(button));
    for (const char *p = line; *p; p += strcspn(p, " "), p += strspn(p, " ")) {
        if (has_word(what, p, strcspn(p, " "))) had = true;
        else add_word(left, sizeof left, p, strcspn(p, " "));
    }
    if (had) set_line(button, left);
    return had;
}

static void read_again(void) {
    kr_input_reset();
    kr_input_parse(text, "controls.txt");
}

int set_binding(int action, enum device device, const char *what) {
    const struct action *a = &actions[action];
    int other = NO_OTHER;
    for (int i = 0; i < ACTIONS; i++) {
        bool had = i != action && take_away(actions[i].button, what);
        if (i != action && actions[i].stick) had |= take_away(actions[i].stick, what);
        if (had) other = i;
    }
    /* A field of its own again may have it already: Up, W and then W for the second key. */
    char line[LINE] = "", rest[LINE] = "";
    bool to_stick = a->stick && is_stick(what), nothing = !*what;
    if (!to_stick) {
        pick(a->button, device, false, rest, sizeof rest);
        for (int part = 0; part < 2; part++)            /* The first key stands before the others. */
            for (const char *p = part == (device != A_KEY) ? what : rest; *p; p += strcspn(p, " "), p += strspn(p, " "))
                if (!has_word(line, p, strcspn(p, " "))) add_word(line, sizeof line, p, strcspn(p, " "));
        set_line(a->button, line);
    }
    if (a->stick && device == THE_GAMEPAD && (to_stick || nothing)) set_line(a->stick, what);
    read_again();
    return other;
}

/* ---- what has a few values --------------------------------------------------------------------------------------- */

/* How far the mouse has to go for one frame of turning as quickly as the game can, from the slowest on. The fifth is the usual one. */
static const char *const counts[] = {"73", "59", "47", "38", "30", "24", "19", "15", "12", "10"};
enum { SPEEDS = sizeof counts / sizeof counts[0] };

/* Who plays here. With "auto" the keyboard is the first player, and each gamepad one of the others. */
static const struct { const char *name, *players, *pads; } seats[] = {
    {"One", "1", "auto"},
    {"2: keyboard, gamepad", "2", "auto"}, {"2: two gamepads", "2", "A B"},
    {"3: keyboard, 2 gamepads", "3", "auto"}, {"3: three gamepads", "3", "A B C"},
    {"4: keyboard, 3 gamepads", "4", "auto"}, {"4: four gamepads", "4", "A B C D"},
};

static int is_value(const char *name, const char *value) { return !strcmp(kr_input_value(name), value); }

/* Which of its values a setting has, and how many there are; -1 for something that only the file can say. */
static int value_of(enum setting setting, int *count) {
    if (setting == MOUSE_STEERING) {
        *count = SPEEDS + 1;
        if (is_value("mouse-steer", "off")) return 0;
        if (is_value("mouse-steer", "wheel")) return -1;
        int nearest = 0;
        double now = log(atof(kr_input_value("mouse-turn")));
        for (int i = 1; i < SPEEDS; i++)
            if (fabs(log(atof(counts[i])) - now) < fabs(log(atof(counts[nearest])) - now)) nearest = i;
        return nearest + 1;
    }
    if (setting == VIBRATION) {
        *count = 5;
        return (int)(atof(kr_input_value("pad-vibration")) * 4 + 0.5);
    }
    *count = sizeof seats / sizeof seats[0];
    for (int i = 0; is_value("keyboard", "A") && i < *count; i++)
        if (is_value("players", seats[i].players) && (is_value("pads", seats[i].pads) || (!i && is_value("pads", "A")))) return i;
    return -1;
}

void say_setting(enum setting setting, char *to, size_t room) {
    int count, is = value_of(setting, &count);
    if (is < 0) snprintf(to, room, "%s", setting == MOUSE_STEERING ? "Wheel" : "As in the file");
    else if (setting == SEATS) snprintf(to, room, "%s", seats[is].name);
    else if (!is) snprintf(to, room, "Off");
    else snprintf(to, room, setting == VIBRATION ? "%d %%" : "%d", setting == VIBRATION ? is * 25 : is);
}

bool mouse_steers(void) { return !is_value("mouse-steer", "off"); }

void step_setting(enum setting setting, int step) {
    static const char *const strengths[] = {"0", "0.25", "0.5", "0.75", "1"};
    int count, is = value_of(setting, &count);
    is = is < 0 ? 0 : (is + step + count) % count;
    if (setting == MOUSE_STEERING) {
        set_line("mouse-steer", is ? "turn" : "off");
        if (is) set_line("mouse-turn", counts[is - 1]);
    } else if (setting == VIBRATION) {
        set_line("pad-vibration", strengths[is]);
    } else {
        set_line("players", seats[is].players);
        set_line("keyboard", "A");
        set_line("pads", seats[is].pads);
    }
    read_again();
}
