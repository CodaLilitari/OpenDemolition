/* OpenDemolition's start window, for the downloads that need neither Python nor a compiler.
 *
 * The first time it asks for the player's own disc image. From then on it starts the game at once. To change something,
 * start the copy of it that has "Setup" in its name, or give it --setup. It keeps what it knows as text beside itself:
 *
 *     disc.txt        where the disc image is
 *     settings.txt    what was chosen in the window
 *     options.txt     options that the window does not have; it only writes the first one
 *     controls.txt    keys, mouse and gamepad: a page of the window changes it line by line, and leaves the rest of it alone
 *
 * None of these are in the download, so a newer one can be unpacked over an older one. Other arguments go on to the game,
 * --host 7845 for example. Without a window: --check-disc IMAGE says what an image is, --configure IMAGE sets up as the
 * window would, --bring-over copies the saves of an earlier version, --arguments says what the game is started with,
 * --quality-4k uses a native high-resolution preset for this launch. --picture FILE.png [enhancements | controls | saves] draws the window into a file, --version.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "assets.h"
#include "controls.h"
#include "disc.h"
#include "paint.h"

#include "kr_input.h"

#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

#ifdef _WIN32
#define GAME "OpenDemolition-game.exe"
#define RECOMPILED "OpenDemolition-recompiled.exe"
#define SETUP "OpenDemolition-Setup.exe"
#else
#define GAME "OpenDemolition-game"
#define RECOMPILED "OpenDemolition-recompiled"
#define SETUP "OpenDemolition-Setup"
#endif
#define TITLE "OpenDemolition"
#define RELEASES "https://github.com/CodaLilitari/OpenDemolition/releases/latest"
enum { PATH = 4096 };

/* ---- files beside the program ----------------------------------------------------------------------------- */

static char here[PATH];                             /* its folder, ending in a separator */

static const char *beside(const char *name) {
    static char paths[4][PATH];
    static int next;
    char *path = paths[next = (next + 1) % 4];
    SDL_snprintf(path, PATH, "%s%s", here, name);
    return path;
}

static bool is_there(const char *path, SDL_PathType type) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == type;
}

/* All of it or nothing: a full disk leaves the old file. The new one has a name of its own, because another start window may
 * write here at the same moment. On Windows nobody can rename or replace a file while a program without the right manners
 * looks into it, a virus scanner for one: that gets a second to end. If it fails, SDL_GetError() has the reason. */
static bool write_text(const char *name, const char *text) {
    char fresh[PATH], why[PATH];
    SDL_snprintf(fresh, sizeof fresh, "%s%s.%08x.new", here, name, (unsigned)SDL_GetPerformanceCounter());
    if (SDL_SaveFile(fresh, text, strlen(text)))
        for (int tries = 0; tries < 21; tries++) {
            if (tries) SDL_Delay(50);
            if (SDL_RenamePath(fresh, beside(name))) return true;
        }
    SDL_strlcpy(why, SDL_GetError(), sizeof why);
    SDL_RemovePath(fresh);
    return SDL_SetError("%s", why);
}

static bool is_image(const char *path) {
    size_t n = strlen(path);
    return n > 4 && (!SDL_strcasecmp(path + n - 4, ".chd") || !SDL_strcasecmp(path + n - 4, ".gdi"));
}

/* The image that was chosen before, or "" */
static void read_disc(char *disc) {
    char *text = SDL_LoadFile(beside("disc.txt"), NULL);
    disc[0] = 0;
    if (text) {
        text[strcspn(text, "\r\n")] = 0;
        SDL_strlcpy(disc, text, PATH);
        SDL_free(text);
    }
}

/* ---- what can be chosen ----------------------------------------------------------------------------------- */

enum { STREAM = 1, PRELOAD };                       /* `textures` */
static struct {
    int recompiled, scale, wide, fullscreen, textures, picture, cinematics, msaa, audio, ramp, preload;
    int surface, linear, sharpen;
    char pack[PATH];
} chosen = {.scale = 2};

static const struct { const char *name; int *value; int may_be[9]; } numbers[] = {
    {"recompiled", &chosen.recompiled, {0, 1, -1}},
    {"scale", &chosen.scale, {1, 2, 3, 4, 5, 6, 7, 8, -1}},
    {"widescreen", &chosen.wide, {0, 1, -1}},
    {"fullscreen", &chosen.fullscreen, {0, 1, -1}},
    {"textures", &chosen.textures, {0, STREAM, PRELOAD, -1}},
    {"hd-picture", &chosen.picture, {0, 1, -1}},
    {"hd-cinematics", &chosen.cinematics, {0, 1080, 2160, -1}},
    {"msaa", &chosen.msaa, {0, 2, 4, 8, -1}},
    {"surface-filter", &chosen.surface, {0, 2, 4, 8, 16, -1}},
    {"linear-light", &chosen.linear, {0, 1, -1}},
    {"sharpen", &chosen.sharpen, {0, 10, 20, 40, 60, 80, 100, -1}},
    {"hd-audio", &chosen.audio, {0, 1, -1}},
    {"ramp", &chosen.ramp, {0, 1, -1}},
    {"preload-chd", &chosen.preload, {0, 1, -1}},
};

static void read_settings(void) {
    char *text = SDL_LoadFile(beside("settings.txt"), NULL), *rest = NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        char *value = strstr(line, " = ");
        if (line[0] == '#' || !value) continue;
        *value = 0;
        value += 3;
        if (!strcmp(line, "texture-pack")) SDL_strlcpy(chosen.pack, value, sizeof chosen.pack);
        for (size_t i = 0; i < SDL_arraysize(numbers); i++) {
            if (strcmp(line, numbers[i].name)) continue;
            for (const int *m = numbers[i].may_be; *m >= 0; m++)
                if (*m == SDL_atoi(value) && SDL_isdigit(value[0])) *numbers[i].value = *m;
        }
    }
    if (chosen.linear || chosen.sharpen) chosen.picture = 1;
    SDL_free(text);
}

static bool write_settings(void) {
    static char text[PATH + 1024];
    int n = SDL_snprintf(text, sizeof text, "# What was chosen in " SETUP ". For other options see options.txt.\n");
    for (size_t i = 0; i < SDL_arraysize(numbers); i++)
        n += SDL_snprintf(text + n, sizeof text - (size_t)n, "%s = %d\n", numbers[i].name, *numbers[i].value);
    if (chosen.pack[0]) SDL_snprintf(text + n, sizeof text - (size_t)n, "texture-pack = %s\n", chosen.pack);
    return write_text("settings.txt", text);
}

/* The port is the game in C. The other one is the program from the player's disc, which it translates as it starts. That draws what
 * the console did, so it is never wider. */
static const char *which_game(void) { return chosen.recompiled ? RECOMPILED : GAME; }
static bool is_wide(void) { return chosen.wide && !chosen.recompiled; }

/* The one-launch preset never changes settings.txt. Keep the manual values when switching clients, too. */
static bool quality_once;
struct graphics { int scale, msaa, surface, picture, linear, sharpen, cinematics; };

static struct graphics graphics(void) {
    if (quality_once && !chosen.recompiled) return (struct graphics){8, 4, 16, 1, 1, 20, 2160};
    return (struct graphics){chosen.scale, chosen.msaa, chosen.recompiled ? 0 : chosen.surface, chosen.picture,
                             chosen.recompiled ? 0 : chosen.linear, chosen.recompiled ? 0 : chosen.sharpen, chosen.cinematics};
}

/* The same as arguments for the game. A pack that is gone is left out, and so the game's own textures are seen. */
enum { MOST = 32 };
static int game_arguments(const char **args) {
    struct graphics gfx = graphics();
    static char scale[8], msaa[8], surface[8], sharpen[8];
    int n = 0;
    SDL_snprintf(scale, sizeof scale, "%d", gfx.scale);
    SDL_snprintf(msaa, sizeof msaa, "%d", gfx.msaa);
    args[n++] = "--scale";
    args[n++] = scale;
    if (is_wide()) {
        args[n++] = "--aspect";                     /* of whatever window or screen it has */
        args[n++] = "window";
    }
    if (chosen.fullscreen) args[n++] = "--fullscreen";
    if (chosen.textures && chosen.pack[0] && is_there(chosen.pack, SDL_PATHTYPE_DIRECTORY)) {
        args[n++] = "--textures";
        args[n++] = chosen.pack;
        if (chosen.textures == PRELOAD) args[n++] = "--preload-textures";
    }
    if (gfx.msaa) {
        args[n++] = "--msaa";
        args[n++] = msaa;
    }
    if (gfx.surface) {
        SDL_snprintf(surface, sizeof surface, "%d", gfx.surface);
        args[n++] = "--surface-filter";
        args[n++] = surface;
    }
    if (gfx.picture) args[n++] = "--hd-picture";
    if (gfx.linear) args[n++] = "--linear-light";
    if (gfx.sharpen) {
        SDL_snprintf(sharpen, sizeof sharpen, "%d", gfx.sharpen);
        args[n++] = "--sharpen";
        args[n++] = sharpen;
    }
    if (gfx.cinematics) args[n++] = gfx.cinematics == 2160 ? "--4k-cinematics" : "--hd-cinematics";
    if (chosen.audio) args[n++] = "--hd-audio";
    if (chosen.ramp) {
        args[n++] = "--ramp";
        args[n++] = "2";
    }
    if (chosen.preload) args[n++] = "--preload-chd";
    return n;
}

/* Everything that the game needs beside itself. What is there already belongs to the player. */
static bool prepare(const char *disc) {
    static const char options[] =
        "# Options for the game, any number to a line. A # starts a note. What was chosen in " SETUP "\n"
        "# comes after these and counts for more.\n"
        "--bindings controls.txt\n"
        "--memory saves\n"
        "--states states\n";
    return (is_there(beside("controls.txt"), SDL_PATHTYPE_FILE) || write_text("controls.txt", swd_controls)) &&
           (is_there(beside("options.txt"), SDL_PATHTYPE_FILE) || write_text("options.txt", options)) &&
           SDL_CreateDirectory(beside("saves")) && SDL_CreateDirectory(beside("states")) &&
           (!disc || (write_settings() && write_text("disc.txt", disc)));
}

/* ---- a player that was built on this computer, by Setup.pyw ------------------------------------------------ */

/* A text after "folder": as Python's json writes it, all in ASCII */
static void read_folder(const char *json, char *folder, size_t room) {
    const char *p = strstr(json, "\"folder\": \"");
    char *to = folder, *end = folder + room - 5;
    Uint32 first = 0;                               /* of two that are one letter */
    if (!p) return;
    for (p += strlen("\"folder\": \""); *p && *p != '"' && to < end; p++) {
        Uint32 letter = (Uint8)*p;
        if (*p == '\\') {
            p++;
            if (*p == 'u') {
                char four[5] = "";
                SDL_strlcpy(four, p + 1, sizeof four);
                if (strlen(four) != 4) break;
                letter = (Uint32)SDL_strtoul(four, NULL, 16);
                p += 4;
                if (letter >= 0xD800u && letter < 0xDC00u) {
                    first = letter;
                    continue;
                }
                if (first && letter >= 0xDC00u && letter < 0xE000u) letter = 0x10000u + ((first - 0xD800u) << 10) + (letter - 0xDC00u);
                first = 0;
            } else if (*p == '\\' || *p == '/' || *p == '"') letter = (Uint8)*p;
            else break;
        }
        to = SDL_UCS4ToUTF8(letter, to);
    }
    *to = 0;
}

/* Its folder, if there are saves in it and none here yet */
static bool find_earlier(char *folder) {
    char home[PATH] = "", path[PATH + 32];
    int count = 0;
    SDL_free(SDL_GlobDirectory(beside("saves"), "*.bin", SDL_GLOB_CASEINSENSITIVE, &count));
    if (count) return false;
#ifdef _WIN32
    const char *data = SDL_getenv("LOCALAPPDATA");
    if (data) SDL_snprintf(home, sizeof home, "%s/OpenDemolition", data);
#else
    const char *data = SDL_getenv("XDG_DATA_HOME"), *user = SDL_getenv("HOME");
#ifdef __APPLE__
    if (user) SDL_snprintf(home, sizeof home, "%s/Library/Application Support/OpenDemolition", user);
    (void)data;
#else
    if (data && *data) SDL_snprintf(home, sizeof home, "%s/OpenDemolition", data);
    else if (user) SDL_snprintf(home, sizeof home, "%s/.local/share/OpenDemolition", user);
#endif
#endif
    if (!home[0]) return false;
    SDL_snprintf(folder, PATH, "%s/player", home);
    SDL_snprintf(path, sizeof path, "%s/launcher.json", home);
    char *json = SDL_LoadFile(path, NULL);
    if (json) read_folder(json, folder, PATH);
    SDL_free(json);
    SDL_snprintf(path, sizeof path, "%s/saves/A1.bin", folder);
    return is_there(path, SDL_PATHTYPE_FILE);
}

/* Its saves and its controls. It keeps its own. */
static bool bring_over(const char *folder) {
    char from[PATH + 300], to[PATH + 300];
    int count = 0;
    bool fine = prepare(NULL);
    SDL_snprintf(from, sizeof from, "%s/saves", folder);
    char **names = SDL_GlobDirectory(from, "*.bin", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; names && i < count; i++) {
        SDL_snprintf(from, sizeof from, "%s/saves/%s", folder, names[i]);
        SDL_snprintf(to, sizeof to, "%ssaves/%s", here, names[i]);
        fine = SDL_CopyFile(from, to) && fine;
    }
    SDL_free(names);
    SDL_snprintf(from, sizeof from, "%s/controls.txt", folder);
    if (is_there(from, SDL_PATHTYPE_FILE)) fine = SDL_CopyFile(from, beside("controls.txt")) && fine;
    return fine;
}

/* ---- the game --------------------------------------------------------------------------------------------- */

/* Returns only if it cannot be started. */
static void start_game(int argc, char **argv) {
    const char *args[MOST + 64] = {beside(which_game())};
    int n = 1 + game_arguments(args + 1);
    for (int i = 1; i < argc && n + 1 < (int)SDL_arraysize(args); i++)
        if (strcmp(argv[i], "--setup") && strcmp(argv[i], "--quality-4k")) args[n++] = argv[i];
    args[n] = NULL;
#ifdef _WIN32
    SDL_PropertiesID how = SDL_CreateProperties();
    SDL_SetPointerProperty(how, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetStringProperty(how, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, here);
    SDL_Process *game = SDL_CreateProcessWithProperties(how);
    if (game) {
        SDL_DestroyProcess(game);                   /* It goes on. */
        SDL_Quit();
        exit(0);
    }
#else
    if (is_there(args[0], SDL_PATHTYPE_FILE) && !chdir(here)) {
        SDL_Quit();
        execv(args[0], (char **)args);
    }
#endif
}

/* ---- the disc --------------------------------------------------------------------------------------------- */

/* An image is looked at by a thread, one at a time. The window hears of it by an event. */
static enum { NO_IMAGE, IS_CHECKED_NOW, IS_RIGHT, IS_ANOTHER, IS_NO_DISC } image_is;
static char image[PATH], other_name[200];
static struct { char path[PATH], name[200]; enum disc_is is; } check;
static SDL_Thread *checker;
static Uint32 news;                                 /* the window's own events: */
enum { CHECKED, IMAGE_PICKED, PACK_PICKED, NO_DIALOG };

static void tell_window(int code, const char *path) {
    SDL_Event e = {.user = {.type = news, .code = code, .data1 = path ? SDL_strdup(path) : NULL}};
    SDL_PushEvent(&e);
}

static int SDLCALL look_at_disc(void *unused) {
    (void)unused;
    check.is = check_disc(check.path, check.name, sizeof check.name);
    tell_window(CHECKED, NULL);
    return 0;
}

static void begin_check(void) {
    image_is = IS_CHECKED_NOW;
    if (checker) return;                            /* When that one is done it is the new one's turn. */
    SDL_strlcpy(check.path, image, sizeof check.path);
    checker = SDL_CreateThread(look_at_disc, "disc", NULL);
    if (!checker) image_is = IS_NO_DISC;
}

static void choose_image(const char *path) {
    SDL_strlcpy(image, path, sizeof image);
    begin_check();
}

static void end_check(void) {
    SDL_WaitThread(checker, NULL);
    checker = NULL;
    if (strcmp(check.path, image)) {
        begin_check();
        return;
    }
    SDL_strlcpy(other_name, check.name, sizeof other_name);
    image_is = check.is == THE_RIGHT_DISC ? IS_RIGHT : check.is == ANOTHER_DISC ? IS_ANOTHER : IS_NO_DISC;
}

/* The only image in this folder or in its folder "disc" */
static bool find_image(void) {
    static const char *const kinds[] = {"*.chd", "*.gdi"};
    char found[PATH] = "";
    int total = 0;
    for (int i = 0; i < 4; i++) {
        const char *folder = i < 2 ? "" : "disc/";
        int count = 0;
        char **names = SDL_GlobDirectory(beside(folder), kinds[i % 2], SDL_GLOB_CASEINSENSITIVE, &count);
        if (names && count) SDL_snprintf(found, sizeof found, "%s%s%s", here, folder, names[0]);
        total += names ? count : 0;
        SDL_free(names);
    }
    if (total == 1) choose_image(found);
    return total == 1;
}

/* ---- the window ------------------------------------------------------------------------------------------- */

enum { WIDTH = 864, HEIGHT = 658, LEFT = 40, RIGHT = WIDTH - LEFT, FIRST = 183 };
enum { BACK = 0x13142B, FIELD = 0x0E1024, EDGE = 0x424A72, WHITE = 0xF1F1FF, SOFT = 0xC6CAEF, MUTED = 0xA4AAD4, BRIGHT = 0xB4BEFF,
       GOLD = 0xFFC786, DARK = 0x241B25, WARNS = 0xFFB18E };
enum { NOTHING, IMAGE, SMALLER, LARGER, NARROW, WIDE, WINDOWED, FULLSCREEN, CHANGE, PORT, ORIGINAL, UPDATES, CONTROLS, FOLDER, PLAY,
       PACK, TEXTURES, PICTURE, CINEMATICS, EDGES, SURFACE, LINEAR, SHARPEN, QUALITY, AUDIO, RAMP, KEEP_DISC, ALL_OFF, DONE,
       WITHOUT, COPY,
       USUAL_CONTROLS, CONTROLS_FILE, STEPS = 64, /* two for each setting of the controls, */
       FIELDS = 128 };                              /* and one for each action and device */
enum page { FRONT, ENHANCEMENTS, THE_CONTROLS, EARLIER_SAVES };

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *banner;
static struct { int id; float x, y, w, h; } targets[ACTIONS * DEVICES + 2 * SETTINGS + 3];
static int target_count, focus, hover;
static enum page page;
static bool was_set_up, play_when_checked, has_to_draw;
static char problem[PATH + 200], earlier[PATH];     /* what went wrong; the folder of an earlier version */
static int game_argc;
static char **game_argv;

static void panel(float x, float y, float w, float h, uint32_t fill, uint32_t edge, float cut) {
    for (int i = 0; i < 2; i++) {                   /* the edge, and what is in it */
        float in = (float)i, c = cut - 0.4f * in, x0 = x + in, y0 = y + in, x1 = x + w - in, y1 = y + h - in;
        paint_polygon((const SDL_FPoint[]){{x0 + c, y0}, {x1, y0}, {x1, y1 - c}, {x1 - c, y1}, {x0, y1}, {x0, y0 + c}}, 6, i ? fill : edge);
    }
}

enum looks { USUAL, SELECTED, MAIN };
static void target(int id, float x, float y, float w, float h, enum looks looks) {
    bool hot = id == focus || id == hover;
    uint32_t fill = hot ? 0x343A63 : 0x232747, edge = hot ? BRIGHT : 0x545D8B;
    if (looks == SELECTED) fill = 0x414B80, edge = 0x98A4E5;
    if (looks == MAIN) fill = hot ? 0xFFDC9E : GOLD, edge = 0xFFE1A4;
    if (target_count < (int)SDL_arraysize(targets)) {
        targets[target_count].id = id;
        targets[target_count].x = x;
        targets[target_count].y = y;
        targets[target_count].w = w;
        targets[target_count++].h = h;
    }
    panel(x, y, w, h, fill, edge, 7);
    if (id == focus) paint_line(x + 8, y + h + 3, x + w - 8, y + h + 3, 2, GOLD);
}

static void button(int id, float x, float y, float w, float h, const char *text, float size, enum looks looks) {
    target(id, x, y, w, h, looks);
    paint_text(x + w / 2, y + h / 2, text, size, looks != USUAL || size > 15, looks == MAIN ? DARK : looks == SELECTED ? WHITE : SOFT, PAINT_CENTRE);
}

static void rule(float y, float accent, uint32_t colour) {
    paint_line(LEFT, y, RIGHT, y, 1, EDGE);
    paint_line(LEFT, y, LEFT + accent, y, 2, colour);
}

static void heading(float x, float y, const char *text) { paint_text(x, y, text, 17, true, WHITE, PAINT_LEFT); }

enum icon { A_DISC, A_FOLDER, STARS };
static void folder_icon(float x, float y) {
    const SDL_FPoint p[] = {{14, -7}, {21, -7}, {24, -4}, {34, -4}, {34, 7}, {14, 7}, {14, -7.6f}};
    for (int i = 0; i < 6; i++) paint_line(x + p[i].x, y + p[i].y, x + p[i + 1].x, y + p[i + 1].y, 2, BRIGHT);
    paint_line(x + 14, y - 1, x + 34, y - 1, 1, BRIGHT);
}

static void picker(int id, float y, const char *label, const char *hint, enum icon icon, const char *value, const char *empty,
                   const char *does) {
    heading(LEFT, y, label);
    paint_text(RIGHT, y, hint, 14, false, MUTED, PAINT_RIGHT);
    y += 19;
    float h = 46, mid = y + h / 2, x = LEFT;
    target(id, x, y, RIGHT - LEFT, h, USUAL);
    paint_polygon((const SDL_FPoint[]){{x + 7.5f, y + 1}, {RIGHT - 118, y + 1}, {RIGHT - 118, y + h - 1}, {x + 1, y + h - 1}, {x + 1, y + 7.5f}}, 5, FIELD);
    paint_line(RIGHT - 118, y, RIGHT - 118, y + h, 1, id == focus || id == hover ? BRIGHT : 0x545D8B);
    paint_text(RIGHT - 59, mid, does, 16, true, WHITE, PAINT_CENTRE);
    if (icon == A_DISC) {
        paint_ring(x + 24, mid, 10, 2, BRIGHT);
        paint_ring(x + 24, mid, 3, 2, BRIGHT);
        paint_line(x + 28, mid - 4, x + 30, mid - 6, 2, BRIGHT);
    } else if (icon == A_FOLDER) folder_icon(x, mid);
    else {
        for (int i = 0; i < 2; i++) {
            float at = x + (i ? 32.0f : 21.0f), up = mid + (i ? -5.0f : 1.0f), r = i ? 4.0f : 8.0f;
            for (int k = 0; k < 4; k++) {
                static const float way[5][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}, {0, -1}};
                paint_polygon((const SDL_FPoint[]){{at, up}, {at + r * way[k][0], up + r * way[k][1]},
                                                   {at + r * 0.2f * (way[k][0] + way[k + 1][0]), up + r * 0.2f * (way[k][1] + way[k + 1][1])},
                                                   {at + r * way[k + 1][0], up + r * way[k + 1][1]}}, 3, BRIGHT);
                paint_polygon((const SDL_FPoint[]){{at, up}, {at + r * 0.2f * (way[k][0] + way[k + 1][0]), up + r * 0.2f * (way[k][1] + way[k + 1][1])},
                                                   {at + r * way[k + 1][0], up + r * way[k + 1][1]}}, 3, BRIGHT);
            }
        }
    }
    paint_text_within(x + 46, mid, *value ? value : empty, 15, false, *value ? WHITE : MUTED, RIGHT - LEFT - 184);
}

/* One of two, and which it is */
static void draw_either(int first, float x, float y, float w, float h, const char *const names[2], int is) {
    float half = (w - 6) / 2, mid = y + h / 2;
    for (int i = 0; i < 2; i++, x += half + 6) {
        target(first + i, x, y, half, h, is == i ? SELECTED : USUAL);
        if (is == i) {
            paint_line(x + 9, mid, x + 13, mid + 4, 2, GOLD);
            paint_line(x + 13, mid + 4, x + 20, mid - 5, 2, GOLD);
        }
        paint_text(x + half / 2 + (is == i ? 9 : 0), mid, names[i], 15, is == i, is == i ? WHITE : SOFT, PAINT_CENTRE);
    }
}

static void draw_display(float y) {
    const float w = (RIGHT - LEFT - 40) / 3, h = 46;
    char text[64];
    heading(LEFT, y, "Render scale");
    heading(LEFT + w + 20, y, "Picture");
    heading(LEFT + 2 * (w + 20), y, "Display mode");
    y += 19;
    float mid = y + h / 2;
    panel(LEFT, y, w, h, FIELD, EDGE, 7);
    for (int i = 0; i < 2; i++) {
        float x = i ? LEFT + w - h : LEFT, a = x + h / 2, step = i ? 1 : -1;
        target(i ? LARGER : SMALLER, x, y, h, h, USUAL);
        paint_line(a - 3 * step, mid - 6, a + 3 * step, mid, 2, WHITE);
        paint_line(a + 3 * step, mid, a - 3 * step, mid + 6, 2, WHITE);
    }
    int scale = graphics().scale;
    if (is_wide()) SDL_snprintf(text, sizeof text, "%d\xC3\x97   %d lines", scale, 480 * scale);
    else SDL_snprintf(text, sizeof text, "%d\xC3\x97   %d \xC3\x97 %d", scale, 640 * scale, 480 * scale);
    paint_text(LEFT + w / 2, mid, text, 15, true, WHITE, PAINT_CENTRE);
    draw_either(NARROW, LEFT + w + 20, y, w, h, (const char *const[]){"4:3", "Widescreen"}, is_wide());
    draw_either(WINDOWED, LEFT + 2 * (w + 20), y, w, h, (const char *const[]){"Windowed", "Fullscreen"}, chosen.fullscreen);
}

static const char *file_name(const char *path) {
    const char *name = path;
    for (const char *p = path; *p; p++)
        if ((*p == '/' || *p == '\\') && p[1]) name = p + 1;
    return name;
}

/* What is switched on, in a few words */
static const char *enhancements(void) {
    static char text[200];
    if (quality_once) return "4K this launch   /   8\xC3\x97 scale, 4\xC3\x97 MSAA, 16\xC3\x97 filtering";
    struct graphics gfx = graphics();
    char edges[24], filter[24], detail[24], movies[24];
    SDL_snprintf(edges, sizeof edges, "%d\xC3\x97 MSAA", gfx.msaa);
    SDL_snprintf(filter, sizeof filter, "%d\xC3\x97 filtering", gfx.surface);
    SDL_snprintf(detail, sizeof detail, "sharpen %d%%", gfx.sharpen);
    SDL_snprintf(movies, sizeof movies, "%dp movies", gfx.cinematics);
    const char *const parts[] = {gfx.msaa ? edges : NULL, gfx.surface ? filter : NULL, gfx.linear ? "linear light" : NULL,
                                 gfx.sharpen ? detail : NULL, gfx.picture && !gfx.linear && !gfx.sharpen ? "final picture" : NULL,
                                 gfx.cinematics ? movies : NULL, chosen.audio ? "HD audio" : NULL, chosen.ramp ? "soft levels" : NULL,
                                 chosen.textures ? "texture pack" : NULL, chosen.preload ? "disc in memory" : NULL};
    text[0] = 0;
    for (size_t i = 0; i < SDL_arraysize(parts); i++) {
        if (!parts[i]) continue;
        if (text[0] && paint_text_width(text, 15, false) + paint_text_width(parts[i], 15, false) > RIGHT - LEFT - 260) {
            int more = 0;
            for (; i < SDL_arraysize(parts); i++) more += parts[i] != NULL;
            SDL_snprintf(text + strlen(text), sizeof text - strlen(text), "  +%d more", more);
            break;
        }
        if (text[0]) SDL_strlcat(text, ", ", sizeof text);
        SDL_strlcat(text, parts[i], sizeof text);
    }
    text[0] = (char)SDL_toupper(text[0]);
    return text;
}

static const char *note(uint32_t *colour) {
    static char text[400];
    *colour = MUTED;
    if (problem[0]) {
        *colour = WARNS;
        return problem;
    }
    switch (image_is) {
    case NO_IMAGE: return "Choose your own disc image, a .chd or a .gdi file, or drop it here. It stays on this computer.";
    case IS_CHECKED_NOW: return play_when_checked ? "Checking the disc. The game starts in a moment." : "Checking the disc.";
    case IS_RIGHT:
        if (quality_once) return "4K quality for this launch only. Your usual graphics settings will be there next time.";
        if (chosen.recompiled && (was_set_up || focus == ORIGINAL))
            return "This is the program from your disc, translated for this computer each time it starts. Its picture is 4:3.";
        return was_set_up ? "Ready to play. Keep the disc image where it is."
                                     : "That is the right disc. From now on the game starts at once. To come back here, open " SETUP ".";
    case IS_ANOTHER:
        *colour = WARNS;
        SDL_snprintf(text, sizeof text, "This is %s. The game needs Star Wars: Demolition for the Dreamcast, US V1.001.", other_name);
        return text;
    default:
        *colour = WARNS;
        return "This image cannot be read. Keep all track files of a .gdi beside it.";
    }
}

static void draw_main(void) {
    uint32_t colour;
    paint_text(LEFT + 2, 133, was_set_up ? "P L A Y E R   S E T U P" : "O N E - T I M E   S E T U P", 14, true, 0xE2E3FF, PAINT_LEFT);
    rule(FIRST - 24, 68, GOLD);
    picker(IMAGE, FIRST, "Disc image", "Dreamcast    /    US V1.001", A_DISC, file_name(image), "Choose your .chd or .gdi file", "Browse...");
    draw_display(FIRST + 98);
    picker(CHANGE, FIRST + 196, "Enhancements", "Picture, movies and sound", STARS, enhancements(), "Off: the original picture and sound", "Change...");
    heading(LEFT, 495, "Game");
    draw_either(PORT, LEFT + 67, 479, 290, 32, (const char *const[]){"Native port", "Recompiled"}, chosen.recompiled);
    paint_text(RIGHT - 178, 495, swd_version, 15, false, SOFT, PAINT_RIGHT);
    button(UPDATES, RIGHT - 162, 479, 162, 32, "Look for updates", 15, USUAL);
    rule(533, 44, BRIGHT);
    const char *say = note(&colour);
    paint_text_within(LEFT, 558, say, 14, false, colour, RIGHT - LEFT);
    button(CONTROLS, LEFT, 584, 167, 50, "Controls", 16, USUAL);
    button(FOLDER, LEFT + 179, 584, 167, 50, "Game folder", 16, USUAL);
    target(PLAY, RIGHT - 245, 584, 245, 50, MAIN);
    paint_text(RIGHT - 133, 609, quality_once ? "Play 4K" : "Play", 19, true, DARK, PAINT_CENTRE);
    paint_line(RIGHT - 32, 603, RIGHT - 25, 609, 3, DARK);
    paint_line(RIGHT - 25, 609, RIGHT - 32, 615, 3, DARK);
}

static void draw_enhancements(void) {
    struct graphics gfx = graphics();
    bool gone = chosen.pack[0] && !is_there(chosen.pack, SDL_PATHTYPE_DIRECTORY);
    const struct { int id, value; const char *name, *about; } rows[] = {
        {TEXTURES, chosen.textures, "Use texture pack", gone ? "The folder is gone. You see the game's own." :
            chosen.textures == PRELOAD ? "Load first, up to 2 GiB video memory" : "Off, stream during play or preload"},
        {EDGES, gfx.msaa, "Anti-aliasing", "Smooth polygon edges"},
        {SURFACE, gfx.surface, "Surface filter", "Keep distant ground textures clear at an angle"},
        {PICTURE, gfx.picture, "Final picture", "Smooth edges and fit the window"},
        {LINEAR, gfx.linear, "Linear light", "Preserve brightness when shrinking the picture"},
        {SHARPEN, gfx.sharpen, "Sharpening", "Bring out fine detail in the final picture"},
        {CINEMATICS, gfx.cinematics, "HD cinematics", "Movie filter at 1080p or 2160p"},
        {AUDIO, chosen.audio, "HD audio", "48 kHz stereo with peak protection"},
        {RAMP, chosen.ramp, "Pan and level", "Soften jumps over 2 ms"},
        {KEEP_DISC, chosen.preload, "Preload CHD", "Fewer disc reads, uses up to 1 GiB RAM"},
    };
    paint_text(LEFT + 2, 133, "E N H A N C E M E N T S", 14, true, 0xE2E3FF, PAINT_LEFT);
    rule(FIRST - 24, 68, GOLD);
    picker(PACK, FIRST, "HD texture pack", "Folder of replacement PNGs", A_FOLDER, chosen.pack, "Choose a pack folder", "Browse...");
    float mid = FIRST + 91;
    for (int i = 0; i < (int)SDL_arraysize(rows); i++) {
        if (chosen.recompiled && (rows[i].id == SURFACE || rows[i].id == LINEAR || rows[i].id == SHARPEN)) continue;
        char text[16];
        heading(LEFT, mid, rows[i].name);
        paint_text(LEFT + 183, mid, rows[i].about, 14, false, MUTED, PAINT_LEFT);
        SDL_snprintf(text, sizeof text, "%s", rows[i].value ? "On" : "Off");
        if (rows[i].value && rows[i].id == TEXTURES) SDL_snprintf(text, sizeof text, "%s", rows[i].value == PRELOAD ? "Preload" : "Stream");
        if (rows[i].value && rows[i].id == CINEMATICS) SDL_snprintf(text, sizeof text, "%dp", rows[i].value);
        if (rows[i].value && rows[i].id == SHARPEN) SDL_snprintf(text, sizeof text, "%d%%", rows[i].value);
        if (rows[i].value && (rows[i].id == EDGES || rows[i].id == SURFACE)) SDL_snprintf(text, sizeof text, "%d\xC3\x97", rows[i].value);
        target(rows[i].id, RIGHT - 94, mid - 14, 94, 28, rows[i].value ? SELECTED : USUAL);
        paint_text(RIGHT - 47, mid, text, 15, true, rows[i].value ? GOLD : SOFT, PAINT_CENTRE);
        mid += chosen.recompiled ? 46.5f : 31.5f;
    }
    if (!chosen.recompiled)
        button(QUALITY, (WIDTH - 276) / 2, 584, 276, 50, quality_once ? "4K on  /  Restore my settings" : "Use 4K for one launch", 16, quality_once ? SELECTED : USUAL);
    button(ALL_OFF, LEFT, 584, 167, 50, "Turn all off", 16, USUAL);
    button(DONE, RIGHT - 177, 584, 177, 50, "Done", 18, MAIN);
}

/* ---- the controls ------------------------------------------------------------------------------------------- */

static bool can_be_read;                            /* controls.txt has no mistake. */
static int listening;                               /* the field that gets what is pressed next, or 0 */
static char news_of_it[300];                        /* what the last change did */
static SDL_Gamepad *gamepad;                        /* the one that was used last: its buttons are called what is written on them */

static int action_of(int id) { return (id - FIELDS) / DEVICES; }
static enum device device_of(int id) { return (enum device)((id - FIELDS) % DEVICES); }

/* What somebody finds written on it. `steers`: it is on a line that steers to this side. */
static const char *name_of(const char *word, const char *steers) {
    static const struct { const char *word, *name; } names[] = {
        {"mouse:left", "left button"}, {"mouse:middle", "middle button"}, {"mouse:right", "right button"}, {"mouse:x1", "side button 1"},
        {"mouse:x2", "side button 2"}, {"mouse:wheel-up", "wheel up"}, {"mouse:wheel-down", "wheel down"}, {"pad:back", "back"},
        {"pad:guide", "guide"}, {"pad:start", "start"}, {"pad:left-stick", "left stick in"}, {"pad:right-stick", "right stick in"},
        {"pad:left-shoulder", "left shoulder"}, {"pad:right-shoulder", "right shoulder"}, {"pad:left-trigger", "left trigger"},
        {"pad:right-trigger", "right trigger"}, {"pad:dpad-up", "D-pad up"}, {"pad:dpad-down", "D-pad down"}, {"pad:dpad-left", "D-pad left"},
        {"pad:dpad-right", "D-pad right"}, {"pad:lstick-left", "left stick left"}, {"pad:lstick-right", "left stick right"},
        {"pad:lstick-up", "left stick up"}, {"pad:lstick-down", "left stick down"}, {"pad:rstick-left", "right stick left"},
        {"pad:rstick-right", "right stick right"}, {"pad:rstick-up", "right stick up"}, {"pad:rstick-down", "right stick down"},
    };
    static const char *const faces[] = {"pad:south", "pad:east", "pad:west", "pad:north"};
    static const char *const letters[] = {"A", "B", "X", "Y"}, *const signs[] = {"cross", "circle", "square", "triangle"};
    if (!strncmp(word, "key:", 4)) {                /* as on this keyboard, whose keys may have other places than on the usual one */
        SDL_Scancode code = (SDL_Scancode)kr_input_key_named(word + 4);
        const char *name = code == SDL_SCANCODE_RETURN ? "Enter" : SDL_GetKeyName(SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false));
        return *name ? name : word + 4;
    }
    if (steers && !strncmp(word + 5, "stick-", 6) && !strcmp(word + 11, steers)) return word[4] == 'l' ? "left stick" : "right stick";
    for (int i = 0; i < 4; i++) {
        if (strcmp(word, faces[i])) continue;
        int is = gamepad ? (int)SDL_GetGamepadButtonLabel(gamepad, (SDL_GamepadButton)i) : (int)SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
        int letter = is - (int)SDL_GAMEPAD_BUTTON_LABEL_A, sign = is - (int)SDL_GAMEPAD_BUTTON_LABEL_CROSS;
        return sign >= 0 && sign < 4 ? signs[sign] : letters[letter >= 0 && letter < 4 ? letter : i];
    }
    for (size_t i = 0; i < SDL_arraysize(names); i++)
        if (!strcmp(word, names[i].word)) return names[i].name;
    return word;
}

/* Several words of the file as somebody would say them: "Wheel, middle" for the wheel both ways and the middle button */
static const char *say(const char *words, const char *steers) {
    static char text[300];
    char word[48];
    bool wheel = strstr(words, "mouse:wheel-up") && strstr(words, "mouse:wheel-down");
    text[0] = 0;
    for (const char *p = words; *p; p += strcspn(p, " "), p += strspn(p, " ")) {
        SDL_snprintf(word, sizeof word, "%.*s", (int)strcspn(p, " "), p);
        if (wheel && !strcmp(word, "mouse:wheel-down")) continue;
        const char *name = wheel && !strcmp(word, "mouse:wheel-up") ? "wheel" : name_of(word, steers), *button = strstr(name, " button");
        if (text[0]) SDL_strlcat(text, ", ", sizeof text);
        size_t have = strlen(text);
        SDL_strlcat(text, name, sizeof text);
        if (button && strcspn(words, " ") < strlen(words)) text[have + (size_t)(button - name)] = 0;
    }
    if (text[0] >= 'a' && text[0] <= 'z') text[0] = (char)(text[0] - 'a' + 'A');
    return text;
}

static void stepper(int setting, float x, float y, float w, float h) {
    char text[64];
    float mid = y + h / 2;
    panel(x, y, w, h, FIELD, EDGE, 7);
    for (int i = 0; i < 2; i++) {
        float at = i ? x + w - h : x, a = at + h / 2, step = i ? 1 : -1;
        target(STEPS + 2 * setting + i, at, y, h, h, USUAL);
        paint_line(a - 2.5f * step, mid - 5, a + 2.5f * step, mid, 2, WHITE);
        paint_line(a + 2.5f * step, mid, a - 2.5f * step, mid + 5, 2, WHITE);
    }
    say_setting((enum setting)setting, text, sizeof text);
    paint_text(x + w / 2, mid, text, 14, true, WHITE, PAINT_CENTRE);
}

static void draw_the_controls(void) {
    static const char *const devices[DEVICES] = {"Key", "Another key", "Mouse", "Gamepad"};
    static const char *const waits[DEVICES] = {"Press a key", "Press a key", "Click or turn", "Press a button"};
    static const struct { const char *name; float label, x, w; } settings[SETTINGS] = {
        {"Mouse steering", 0, 118, 112}, {"Vibration", 254, 330, 112}, {"Players here", 466, 560, 224}};
    const float first = LEFT + 276, w = 122, step = (RIGHT - first - w) / (DEVICES - 1);
    paint_text(LEFT + 2, 133, "C O N T R O L S", 14, true, 0xE2E3FF, PAINT_LEFT);
    rule(FIRST - 24, 68, GOLD);
    paint_text(LEFT, 174, "In a match", 13, false, MUTED, PAINT_LEFT);
    paint_text(LEFT + 200, 174, "In the menus", 13, false, MUTED, PAINT_LEFT);
    for (int d = 0; d < DEVICES; d++) paint_text(first + step * (float)d + w / 2, 174, devices[d], 13, false, MUTED, PAINT_CENTRE);
    for (int i = 0; i < ACTIONS; i++) {
        float mid = 197 + 26.2f * (float)i;
        paint_text(LEFT, mid, actions[i].name, 15, true, WHITE, PAINT_LEFT);
        paint_text(LEFT + 200, mid, actions[i].in_menus, 14, false, SOFT, PAINT_LEFT);
        for (int d = 0; d < DEVICES; d++) {
            int id = FIELDS + i * DEVICES + d;
            float x = first + step * (float)d;
            char words[300] = "";
            target(id, x, mid - 11, w, 22, id == listening ? SELECTED : USUAL);
            if (can_be_read) get_binding(i, (enum device)d, words, sizeof words);
            const char *text = id == listening ? waits[d] : say(words, actions[i].stick ? actions[i].button : NULL);
            uint32_t colour = id == listening ? GOLD : SOFT;
            if (!*text && d == THE_MOUSE && actions[i].stick && mouse_steers()) text = "Move it", colour = MUTED;
            float size = 14, wide = paint_text_width(text, size, false);
            if (wide > w - 12) size = SDL_max(12, size * (w - 12) / wide), wide = paint_text_width(text, size, false);
            if (wide > w - 12) paint_text_within(x + 6, mid, text, size, false, colour, w - 12);
            else paint_text(x + w / 2, mid, text, size, id == listening, colour, PAINT_CENTRE);
        }
    }
    for (int i = 0; i < SETTINGS; i++) {
        paint_text(LEFT + settings[i].label, 521, settings[i].name, 15, true, WHITE, PAINT_LEFT);
        stepper(i, LEFT + settings[i].x, 507, settings[i].w, 28);
    }
    if (!can_be_read) {
        paint_text_within(LEFT, 552, why_not(), 14, false, WARNS, RIGHT - LEFT);
        paint_text(LEFT, 570, "Open the file and correct that, or choose Usual controls.", 14, false, WARNS, PAINT_LEFT);
    } else if (problem[0]) paint_text_within(LEFT, 560, problem, 14, false, WARNS, RIGHT - LEFT);
    else paint_text_within(LEFT, 560, news_of_it[0] ? news_of_it : "Choose a field and press what you want there. A right click empties it.",
                           14, false, news_of_it[0] ? SOFT : MUTED, RIGHT - LEFT);
    button(USUAL_CONTROLS, LEFT, 584, 167, 50, "Usual controls", 16, USUAL);
    button(CONTROLS_FILE, LEFT + 179, 584, 167, 50, "Open the file", 16, USUAL);
    button(DONE, RIGHT - 177, 584, 177, 50, "Done", 18, MAIN);
}

static void draw_earlier_saves(void) {
    paint_text(LEFT + 2, 133, "E A R L I E R   S A V E S", 14, true, 0xE2E3FF, PAINT_LEFT);
    rule(FIRST - 24, 68, GOLD);
    heading(LEFT, FIRST, "There are saves of an earlier version on this computer");
    panel(LEFT, FIRST + 19, RIGHT - LEFT, 46, FIELD, EDGE, 7);
    folder_icon(LEFT, FIRST + 42);
    paint_text_within(LEFT + 46, FIRST + 42, earlier, 15, false, WHITE, RIGHT - LEFT - 66);
    paint_text(LEFT, FIRST + 104, "Copy them and its controls to this one? The earlier version keeps its own.", 16, false, SOFT, PAINT_LEFT);
    paint_text(LEFT, FIRST + 132, "Moments kept with F5 stay with the version that made them.", 14, false, MUTED, PAINT_LEFT);
    button(WITHOUT, LEFT, 584, 167, 50, "Start without", 16, USUAL);
    button(COPY, RIGHT - 245, 584, 245, 50, "Copy and play", 18, MAIN);
}

static void draw(void) {
    target_count = 0;
    paint_begin(BACK);
    if (banner) paint_image(banner, 0, 0, WIDTH, 176);
    if (page == ENHANCEMENTS) draw_enhancements();
    else if (page == THE_CONTROLS) draw_the_controls();
    else if (page == EARLIER_SAVES) draw_earlier_saves();
    else draw_main();
    paint_end();
    has_to_draw = false;
}

/* ---- what is done there ------------------------------------------------------------------------------------ */

static void SDLCALL on_image(void *unused, const char *const *files, int filter) {
    (void)unused;
    (void)filter;
    if (!files) tell_window(NO_DIALOG, SDL_GetError());
    else if (files[0]) tell_window(IMAGE_PICKED, files[0]);
}
static void SDLCALL on_pack(void *unused, const char *const *files, int filter) {
    (void)unused;
    (void)filter;
    if (!files) tell_window(NO_DIALOG, SDL_GetError());
    else if (files[0]) tell_window(PACK_PICKED, files[0]);
}

/* With the system's reason, but not the path that may stand before it: there is room for one line. */
static void cannot_write(void) {
    const char *why = SDL_GetError();
    for (const char *p = why; (p = strstr(p, ": ")) != NULL;) why = p += 2;
    int length = (int)strlen(why);
    while (length && strchr(". \r\n", why[length - 1])) length--;
    SDL_snprintf(problem, sizeof problem, "Cannot write here (%.*s). Move this folder to one of your own, with everything in it.", length, why);
}

static void open_beside(const char *name) {
    char url[3 * PATH + 16] = "file://", *to = url + 7;
    if (!prepare(NULL)) {
        cannot_write();
        return;
    }
    const char *path = beside(name);
    if (path[0] != '/') *to++ = '/';                /* C:\Games */
    for (; *path && to < url + sizeof url - 4; path++) {
        unsigned char c = (unsigned char)(*path == '\\' ? '/' : *path);
        if (SDL_isalnum(c) || strchr("/:-_.~", c)) *to++ = (char)c;
        else to += SDL_snprintf(to, 4, "%%%02X", c);
    }
    *to = 0;
    if (!SDL_OpenURL(url)) SDL_snprintf(problem, sizeof problem, "Open it yourself: %s", beside(name));
}

static void show_page(enum page wanted) {
    focus = wanted == EARLIER_SAVES ? COPY : wanted != FRONT ? NOTHING : page == ENHANCEMENTS ? CHANGE : page == THE_CONTROLS ? CONTROLS : NOTHING;
    page = wanted;
    hover = NOTHING;
}

/* The page for the controls, and the same again if somebody has changed the file meanwhile */
static void read_the_controls(void) {
    char *text = prepare(NULL) ? SDL_LoadFile(beside("controls.txt"), NULL) : NULL;
    if (text) can_be_read = read_controls(text);
    else cannot_write();
    if (text && page != THE_CONTROLS) show_page(THE_CONTROLS);
    SDL_free(text);
}

static void keep_the_controls(void) {
    if (!write_text("controls.txt", controls_text())) cannot_write();
}

/* A field gets something else, or nothing. */
static void bind(int id, const char *what) {
    int action = action_of(id);
    char words[80];
    SDL_strlcpy(words, what, sizeof words);         /* It may be Katana's own, which has the next name in it soon. */
    int other = set_binding(action, device_of(id), words);
    listening = 0;
    news_of_it[0] = 0;
    if (other != NO_OTHER) {
        const struct action *o = &actions[other];
        bool both = *o->in_menus && strcmp(o->in_menus, o->name);
        SDL_snprintf(news_of_it, sizeof news_of_it, "%s no longer does this: %s%s%s.", say(words, NULL), o->name, both ? ", in the menus " : "",
                     both ? o->in_menus : "");
    }
    keep_the_controls();
}

static void have_the_usual_controls(void) {
    news_of_it[0] = 0;
    if (!strcmp(controls_text(), swd_controls)) SDL_strlcpy(news_of_it, "These are the usual controls.", sizeof news_of_it);
    else if (!write_text("controls-before.txt", controls_text())) cannot_write();
    else {
        can_be_read = read_controls(swd_controls);
        keep_the_controls();
        SDL_strlcpy(news_of_it, "The usual controls are back. Those that you had are in controls-before.txt.", sizeof news_of_it);
    }
}

/* Somebody has chosen a field, and this is what comes next: true if it was for the field. */
static bool hear(const SDL_Event *e) {
    enum device wanted = device_of(listening);
    const char *what = NULL;
    has_to_draw = true;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) return true;
        if (e->key.scancode == SDL_SCANCODE_ESCAPE) {
            listening = 0;
            return true;
        }
        if (wanted != A_KEY && wanted != ANOTHER_KEY) return true;
        what = kr_input_name(KR_IS_KEY, (int)e->key.scancode);
        if (!what) SDL_snprintf(problem, sizeof problem, "%s is not free: the game's window uses it. Press another key.", SDL_GetKeyName(e->key.key));
        break;
    case SDL_EVENT_KEY_UP: return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (wanted == THE_MOUSE) what = kr_input_name(KR_IS_MOUSE_BUTTON, e->button.button);
        else listening = 0;                         /* somewhere else, which may be another field */
        if (wanted != THE_MOUSE) return false;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (wanted == THE_MOUSE && e->wheel.y != 0.0f) what = "mouse:wheel-up mouse:wheel-down";
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        gamepad = SDL_GetGamepadFromID(e->gbutton.which);
        if (wanted == THE_GAMEPAD) what = kr_input_name(KR_IS_PAD_BUTTON, e->gbutton.button);
        else if (e->gbutton.button == SDL_GAMEPAD_BUTTON_EAST) listening = 0;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        gamepad = SDL_GetGamepadFromID(e->gaxis.which);
        if (wanted == THE_GAMEPAD && (e->gaxis.value > 20000 || e->gaxis.value < -20000))           /* well over half, and not a worn stick */
            what = kr_input_name(KR_IS_PAD_AXIS, e->gaxis.value > 0 ? e->gaxis.axis + 1 : -(e->gaxis.axis + 1));
        break;
    default: return false;
    }
    if (what) {
        problem[0] = 0;
        bind(listening, what);
    }
    return true;
}

/* An answer about the saves of an earlier version is needed only while there is none here. */
static void play(bool answered) {
    if (!answered && find_earlier(earlier)) {
        show_page(EARLIER_SAVES);
        return;
    }
    show_page(FRONT);
    if (!prepare(image)) {
        cannot_write();
        return;
    }
    start_game(game_argc, game_argv);
    SDL_snprintf(problem, sizeof problem, "Cannot start %s. Unpack the whole download again.", which_game());
}

static int after(const int *steps, int now) {
    for (int i = 0;; i++)
        if (steps[i] == now) return steps[i + 1] < 0 ? steps[0] : steps[i + 1];
}

static void act(int id) {
    static const SDL_DialogFileFilter images[] = {{"Dreamcast disc images", "chd;gdi;CHD;GDI"}, {"All files", "*"}};
    problem[0] = 0;
    has_to_draw = true;
    if (id >= STEPS) {                              /* the controls: a setting, or a field */
        news_of_it[0] = 0;
        if (!can_be_read) return;
        if (id >= FIELDS) {
            listening = id;
            SDL_snprintf(news_of_it, sizeof news_of_it, "%s Esc leaves it as it is.",
                         device_of(id) == THE_MOUSE ? "Click with a button of the mouse here, or turn its wheel." :
                         device_of(id) == THE_GAMEPAD ? "Press a button of the gamepad, or push a stick or trigger." : "Press the key that you want.");
        } else {
            step_setting((enum setting)((id - STEPS) / 2), (id - STEPS) % 2 ? 1 : -1);
            keep_the_controls();
        }
        return;
    }
    if (id == SMALLER || id == LARGER || id == ORIGINAL || id == ALL_OFF ||
        id == PICTURE || id == CINEMATICS || id == EDGES || id == SURFACE || id == LINEAR || id == SHARPEN)
        quality_once = false;
    switch (id) {
    case IMAGE: SDL_ShowOpenFileDialog(on_image, NULL, window, images, 2, image[0] ? image : NULL, false); break;
    case SMALLER: chosen.scale = chosen.scale > 1 ? chosen.scale - 1 : 8; break;
    case LARGER: chosen.scale = chosen.scale < 8 ? chosen.scale + 1 : 1; break;
    case NARROW: chosen.wide = 0; break;
    case WIDE:
        if (chosen.recompiled) SDL_snprintf(problem, sizeof problem, "Only the native port has widescreen.");
        else chosen.wide = 1;
        break;
    case PORT: chosen.recompiled = 0; break;
    case ORIGINAL: chosen.recompiled = 1; break;
    case WINDOWED: chosen.fullscreen = 0; break;
    case FULLSCREEN: chosen.fullscreen = 1; break;
    case CHANGE: show_page(ENHANCEMENTS); break;
    case UPDATES:
        if (!SDL_OpenURL(RELEASES)) SDL_snprintf(problem, sizeof problem, "See %s", RELEASES);
        break;
    case CONTROLS:
        news_of_it[0] = 0;
        read_the_controls();
        break;
    case CONTROLS_FILE: open_beside("controls.txt"); break;
    case USUAL_CONTROLS: have_the_usual_controls(); break;
    case FOLDER: open_beside(""); break;
    case PLAY:
        if (image_is == NO_IMAGE) act(IMAGE);
        else if (image_is == IS_CHECKED_NOW) play_when_checked = true;
        else if (image_is == IS_RIGHT) play(false);
        else focus = IMAGE;
        break;
    case WITHOUT: play(true); break;
    case COPY:
        if (bring_over(earlier)) play(true);
        else {
            show_page(FRONT);
            SDL_snprintf(problem, sizeof problem, "Not everything could be copied. The earlier version still has it all.");
        }
        break;
    case PACK: SDL_ShowOpenFolderDialog(on_pack, NULL, window, chosen.pack[0] ? chosen.pack : NULL, false); break;
    case TEXTURES:
        if (!chosen.pack[0]) act(PACK);
        else chosen.textures = after((const int[]){0, STREAM, PRELOAD, -1}, chosen.textures);
        break;
    case QUALITY: quality_once = !chosen.recompiled && !quality_once; break;
    case SURFACE: chosen.surface = after((const int[]){0, 2, 4, 8, 16, -1}, chosen.surface); break;
    case LINEAR:
        chosen.linear = !chosen.linear;
        if (chosen.linear) chosen.picture = 1;
        break;
    case SHARPEN:
        chosen.sharpen = after((const int[]){0, 10, 20, 40, 60, 80, 100, -1}, chosen.sharpen);
        if (chosen.sharpen) chosen.picture = 1;
        break;
    case PICTURE:
        chosen.picture = !chosen.picture;
        if (!chosen.picture) chosen.linear = chosen.sharpen = 0;
        break;
    case CINEMATICS: chosen.cinematics = after((const int[]){0, 1080, 2160, -1}, chosen.cinematics); break;
    case EDGES: chosen.msaa = after((const int[]){0, 2, 4, 8, -1}, chosen.msaa); break;
    case AUDIO: chosen.audio = !chosen.audio; break;
    case RAMP: chosen.ramp = !chosen.ramp; break;
    case KEEP_DISC: chosen.preload = !chosen.preload; break;
    case ALL_OFF:
        chosen.surface = chosen.linear = chosen.sharpen = 0;
        chosen.textures = chosen.picture = chosen.cinematics = chosen.msaa = chosen.audio = chosen.ramp = chosen.preload = 0;
        break;
    case DONE: show_page(FRONT); break;
    default: break;
    }
}

static void move_focus(int step) {
    int at = -1;
    for (int i = 0; i < target_count; i++)
        if (targets[i].id == focus) at = i;
    if (at < 0) at = step > 0 ? -1 : 0;
    focus = targets[(at + step + target_count) % target_count].id;
    has_to_draw = true;
}

/* To what is nearest on that side of what is chosen now: the page for the controls has it in lines and columns. */
static void go_towards(int dx, int dy) {
    float best = 1e9f;
    int at = -1, to = -1;
    for (int i = 0; i < target_count; i++)
        if (targets[i].id == focus) at = i;
    for (int i = 0; at >= 0 && i < target_count; i++) {
        float x = targets[i].x + targets[i].w / 2 - targets[at].x - targets[at].w / 2, y = targets[i].y + targets[i].h / 2 - targets[at].y - targets[at].h / 2;
        float along = x * (float)dx + y * (float)dy, across = SDL_fabsf(x * (float)dy) + SDL_fabsf(y * (float)dx);
        float far_away = along + (dx ? 20 : 2) * across;            /* Sideways it stays in its line. */
        if (along > 4 && far_away < best) best = far_away, to = i;
    }
    if (to < 0) move_focus(dx + dy);
    else focus = targets[to].id;
    has_to_draw = true;
}

static void up_or_down(int step) {
    if (page == THE_CONTROLS) go_towards(0, step);
    else move_focus(step);
}

/* Left and right change what has two sides, and go on to the next thing otherwise. */
static void sideways(int step) {
    if (focus >= FIELDS) go_towards(step, 0);
    else if (focus >= STEPS) act(focus = (focus & ~1) + (step > 0));
    else if (focus == SMALLER || focus == LARGER) act(step < 0 ? SMALLER : LARGER);
    else if (focus == NARROW || focus == WIDE) act(focus = step < 0 ? NARROW : WIDE);
    else if (focus == WINDOWED || focus == FULLSCREEN) act(focus = step < 0 ? WINDOWED : FULLSCREEN);
    else if (focus == PORT || focus == ORIGINAL) act(focus = step < 0 ? PORT : ORIGINAL);
    else move_focus(step);
}

/* False: the window is closed. */
static bool leave(void) {
    if (page == FRONT) return false;
    act(DONE);
    return true;
}

/* What Enter does when nothing else is chosen */
static int main_thing(void) { return page == ENHANCEMENTS || page == THE_CONTROLS ? DONE : page == EARLIER_SAVES ? COPY : PLAY; }

static void empty_field(int id) {
    problem[0] = 0;
    if (id >= FIELDS && can_be_read) bind(focus = id, "");
    has_to_draw = true;
}

static int target_at(float x, float y) {
    float scale = (float)WIDTH;
    int w = 1;
    SDL_GetWindowSize(window, &w, NULL);
    x *= scale / (float)w;
    y *= scale / (float)w;
    for (int i = 0; i < target_count; i++)
        if (x >= targets[i].x && x <= targets[i].x + targets[i].w && y >= targets[i].y && y <= targets[i].y + targets[i].h) return targets[i].id;
    return NOTHING;
}

static bool open_paint(void) {
    int w = 0, h = 0;
    paint_close();
    has_to_draw = true;
    return SDL_GetRenderOutputSize(renderer, &w, &h) && paint_open(renderer, WIDTH, HEIGHT, (float)w / WIDTH);
}

static bool on_event(const SDL_Event *e) {
    if (e->type == news) {
        char *path = e->user.data1;
        has_to_draw = true;
        switch (e->user.code) {
        case CHECKED:
            end_check();
            if (image_is == IS_CHECKED_NOW) break;
            if (image_is == IS_RIGHT && (focus == NOTHING || focus == IMAGE)) focus = PLAY;
            if (play_when_checked && image_is == IS_RIGHT) play(false);
            play_when_checked = false;
            break;
        case IMAGE_PICKED: choose_image(path); break;
        case PACK_PICKED:
            SDL_strlcpy(chosen.pack, path, sizeof chosen.pack);
            if (!chosen.textures) chosen.textures = STREAM;
            break;
        case NO_DIALOG: SDL_snprintf(problem, sizeof problem, "Cannot open a file dialog here. Drop the image onto this window instead."); break;
        default: break;
        }
        SDL_free(path);
        return true;
    }
    if (listening && hear(e)) return true;
    switch (e->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: return false;
    case SDL_EVENT_WINDOW_EXPOSED: has_to_draw = true; break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: return open_paint();
    case SDL_EVENT_DROP_FILE:
        problem[0] = 0;
        listening = 0;
        if (is_image(e->drop.data)) {
            page = FRONT;
            show_page(FRONT);
            choose_image(e->drop.data);
        } else if (is_there(e->drop.data, SDL_PATHTYPE_DIRECTORY)) {
            tell_window(PACK_PICKED, e->drop.data);
            show_page(ENHANCEMENTS);
        } else SDL_snprintf(problem, sizeof problem, "That is no disc image. It needs a .chd or a .gdi file.");
        has_to_draw = true;
        break;
    case SDL_EVENT_MOUSE_MOTION: {
        int id = target_at(e->motion.x, e->motion.y);
        if (id != hover) has_to_draw = true;
        hover = id;
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        hover = NOTHING;
        has_to_draw = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT) {
            int id = target_at(e->button.x, e->button.y);
            if (id) act(focus = id);
        } else if (e->button.button == SDL_BUTTON_RIGHT) empty_field(target_at(e->button.x, e->button.y));
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:             /* The file may have been open somewhere else. */
        if (page == THE_CONTROLS) read_the_controls();
        has_to_draw = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_ESCAPE: return leave();
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
            if (!e->key.repeat) act(focus ? focus : main_thing());
            break;
        case SDLK_TAB: move_focus(e->key.mod & SDL_KMOD_SHIFT ? -1 : 1); break;
        case SDLK_UP: up_or_down(-1); break;
        case SDLK_DOWN: up_or_down(1); break;
        case SDLK_LEFT: sideways(-1); break;
        case SDLK_RIGHT: sideways(1); break;
        case SDLK_DELETE: case SDLK_BACKSPACE: empty_field(focus); break;
        default: break;
        }
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        gamepad = SDL_OpenGamepad(e->gdevice.which);
        has_to_draw = true;
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        SDL_CloseGamepad(SDL_GetGamepadFromID(e->gdevice.which));
        gamepad = NULL;
        has_to_draw = true;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        gamepad = SDL_GetGamepadFromID(e->gbutton.which);
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: act(focus ? focus : main_thing()); break;
        case SDL_GAMEPAD_BUTTON_EAST: return leave();
        case SDL_GAMEPAD_BUTTON_START: act(main_thing()); break;
        case SDL_GAMEPAD_BUTTON_WEST: empty_field(focus); break;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: up_or_down(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: up_or_down(1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: sideways(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: sideways(1); break;
        default: break;
        }
        break;
    default: break;
    }
    return true;
}

static SDL_Texture *load_banner(void) {
    SDL_Surface *s = SDL_LoadPNG_IO(SDL_IOFromConstMem(swd_banner, swd_banner_bytes), true);
    SDL_Texture *t = s ? SDL_CreateTextureFromSurface(renderer, s) : NULL;
    SDL_DestroySurface(s);
    return t;
}

static int show_window(void) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    if (!SDL_Init(SDL_INIT_VIDEO) || !(news = SDL_RegisterEvents(1))) {
        fprintf(stderr, TITLE ": %s\n", SDL_GetError());
        return 1;
    }
    SDL_InitSubSystem(SDL_INIT_GAMEPAD);            /* It works without. */
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    SDL_Rect room = {0, 0, 0, 0};
    if (!(scale >= 1.0f && scale <= 4.0f)) scale = 1.0f;
#ifdef __APPLE__
    scale = 1.0f;                                   /* A window is as large as it says there, and has more pixels. */
#endif
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room) && room.h > 200 && room.w > 200)
        scale = SDL_min(scale, SDL_min((float)room.w / WIDTH, (float)(room.h - 40) / HEIGHT));
    window = SDL_CreateWindow(TITLE "  |  Setup", (int)(WIDTH * scale), (int)(HEIGHT * scale), SDL_WINDOW_HIGH_PIXEL_DENSITY);
    renderer = window ? SDL_CreateRenderer(window, NULL) : NULL;
    if (window && !renderer) renderer = SDL_CreateRenderer(window, "software");
    if (!renderer || !open_paint()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, SDL_GetError(), window);
        return 1;
    }
    banner = load_banner();
    if (image[0] && image_is == NO_IMAGE) begin_check();
    else if (!image[0]) find_image();
    SDL_Cursor *arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT), *hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    for (bool open = true; open;) {
        if (has_to_draw) {
            draw();
            SDL_SetCursor(hover ? hand : arrow);
        }
        SDL_Event e;
        if (SDL_WaitEvent(&e))
            do open = on_event(&e);
            while (open && SDL_PollEvent(&e));
    }
    if (checker) SDL_WaitThread(checker, NULL);
    paint_close();
    SDL_Quit();
    return 0;
}

/* ---- without a window ------------------------------------------------------------------------------------- */

static int say_disc(const char *path) {
    char name[200];
    enum disc_is is = check_disc(path, name, sizeof name);
    printf("%s\n", is == THE_RIGHT_DISC ? "the right disc" : is == ANOTHER_DISC ? name : "not a disc image that can be read");
    return (int)is;
}

static int configure(const char *path) {
    int is = say_disc(path);
    if (is || prepare(path)) return is;
    fprintf(stderr, TITLE ": cannot write to %s: %s\n", here, SDL_GetError());
    return 3;
}

static int bring_over_now(void) {
    static char folder[PATH];
    if (!find_earlier(folder)) {
        printf("nothing to bring over\n");
        return 1;
    }
    printf("%s\n", folder);
    return bring_over(folder) ? 0 : 3;
}

static int say_arguments(void) {
    const char *args[MOST];
    int n = game_arguments(args);
    for (int i = 0; i < n; i++) printf("%s\n", args[i]);
    return 0;
}

static int save_picture(const char *path, const char *which) {
    SDL_Surface *s = SDL_CreateSurface(WIDTH, HEIGHT, SDL_PIXELFORMAT_ARGB8888);
    renderer = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    if (!renderer || !paint_open(renderer, WIDTH, HEIGHT, 1.0f)) {
        fprintf(stderr, TITLE ": %s\n", SDL_GetError());
        return 1;
    }
    banner = load_banner();
    if (image[0]) {
        char name[200];
        enum disc_is is = check_disc(image, name, sizeof name);
        SDL_strlcpy(other_name, name, sizeof other_name);
        image_is = is == THE_RIGHT_DISC ? IS_RIGHT : is == ANOTHER_DISC ? IS_ANOTHER : IS_NO_DISC;
    }
    if (which && !strcmp(which, "enhancements")) page = ENHANCEMENTS;
    if (which && !strcmp(which, "controls")) {
        char *text = SDL_LoadFile(beside("controls.txt"), NULL);
        can_be_read = read_controls(text ? text : swd_controls);
        SDL_free(text);
        page = THE_CONTROLS;
    }
    if (which && !strcmp(which, "saves")) {
        page = EARLIER_SAVES;
        focus = COPY;
        if (!find_earlier(earlier)) SDL_strlcpy(earlier, "...", sizeof earlier);
    }
    draw();
    return SDL_SavePNG(s, path) ? 0 : 1;
}

int main(int argc, char **argv) {
    const char *folder = SDL_GetBasePath(), *program = argc ? file_name(argv[0]) : "";
    bool setup = SDL_strcasestr(program, "setup") != NULL;
    SDL_strlcpy(here, folder ? folder : "", sizeof here);
    read_settings();
    read_disc(image);
    was_set_up = image[0] != 0;
    if (argc > 1 && !strcmp(argv[1], "--version")) return printf("%s\n", swd_version) < 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--quality-4k")) {
            quality_once = true;
            chosen.recompiled = 0;
        }
    }
    if (argc > 1 && !strcmp(argv[1], "--arguments")) return say_arguments();
    if (argc > 1 && !strcmp(argv[1], "--bring-over")) return bring_over_now();
    if (argc > 2 && !strcmp(argv[1], "--check-disc")) return say_disc(argv[2]);
    if (argc > 2 && !strcmp(argv[1], "--configure")) return configure(argv[2]);
    if (argc > 2 && !strcmp(argv[1], "--picture")) return save_picture(argv[2], argc > 3 ? argv[3] : NULL);
    for (int i = 1; i < argc; i++) setup |= !strcmp(argv[i], "--setup");
    if (argc == 2 && is_image(argv[1])) {           /* an image that was dropped on the program */
        SDL_strlcpy(image, argv[1], sizeof image);
        setup = true;
        argc = 1;
    }
    game_argc = argc;
    game_argv = argv;
    if (!setup && image[0] && (is_there(image, SDL_PATHTYPE_FILE) || is_there(image, SDL_PATHTYPE_DIRECTORY)) && prepare(NULL)) {
        start_game(argc, argv);
        SDL_snprintf(problem, sizeof problem, "Cannot start %s. Unpack the whole download again.", which_game());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, problem, NULL);
        return 1;
    }
    return show_window();
}
