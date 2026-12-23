/* OpenDemolition's port: files on the disc.
 *
 * A file is read whole, or opened and read piece by piece through a buffer of 16 sectors. The library that came with the
 * console reads by itself. The game asks it over and over whether it is done, and something else goes on in between
 * (swd_meanwhile). That takes many frames. Interrupts and the library's own task run on top of what is here, and how long
 * they take depends on where the stack is: hence every FRAME.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "disc.h"

#define SECTOR_BITS 11u

/* Folders that have been looked into, each with what the library knows of it */
#define FOLDER_COUNT 0x8C0EB2DCu                    /* uint32_t */
#define FOLDERS      0x8C0F6148u                    /* struct folder[] */
struct folder { uint8_t name[128]; uint32_t contents; uint8_t room[5648]; };
#define FOLDER_ROOM  (offsetof(struct folder, room))
_Static_assert(sizeof(struct folder) == 0x1694, "a folder");

/* The file that is read piece by piece */
#define PLACE        0x8C0EB2C0u                    /* uint32_t: how far it has been read, in bytes */
#define OPEN_FILE    0x8C0EB2C4u                    /* uint32_t: the library's, or 0 */
#define BUFFER       0x8C0EB2C8u                    /* uint32_t: 16 sectors, or 0 */
#define SECTORS_LEFT 0x8C2EFDE0u                    /* int32_t */
#define BUFFER_BYTES 0x8000

/* 0x8C0BC480: what goes on while the game waits, if there is nothing yet, or nothing any more */
void swd_set_meanwhile(kr_ctx *c, uint32_t routine) {
    ENTER(0x8c0bc480u);
    uint32_t *now = EDIT(uint32_t, MEANWHILE);
    if (!*now || !routine) *now = routine;
}
PORT(8c0bc480) { swd_set_meanwhile(c, c->r[4]); }

/* It goes on, if there is something; returns whether */
static int go_on(kr_ctx *c) {
    uint32_t routine = *VIEW(uint32_t, MEANWHILE);
    if (routine) CALL(routine);
    return routine != 0;
}

/* 0x8C0BC4C0 */
void swd_meanwhile(kr_ctx *c) {
    ENTER(0x8c0bc4c0u);
    FRAME(4);
    if (!go_on(c)) swd_next_frame(c);
}
PORT(8c0bc4c0) { swd_meanwhile(c); }

/* ---- the library that came with the console ------------------------------------------------------------------------ */

int32_t swd_disc_state(kr_ctx *c, uint32_t file) {
    c->r[4] = file;
    CALL(0x8C0295D4u);
    return (int32_t)c->r[0];
}
uint32_t swd_drive(kr_ctx *c) {
    CALL(0x8C029962u);
    return c->r[0];
}

static uint32_t find_file(kr_ctx *c, uint32_t name, uint32_t folder) {
    c->r[4] = name;
    c->r[5] = folder;
    CALL(0x8C029906u);
    return c->r[0];
}
static void close_file(kr_ctx *c, uint32_t file) {
    c->r[4] = file;
    CALL(0x8C029024u);
}
static void how_many_sectors(kr_ctx *c, uint32_t file, uint32_t to) {
    c->r[4] = file;
    c->r[5] = to;
    CALL(0x8C029076u);
}
/* Begins to read so many sectors; below 0 if it cannot */
static int32_t begin_to_read(kr_ctx *c, uint32_t file, uint32_t sectors, uint32_t to) {
    c->r[4] = file;
    c->r[5] = sectors;
    c->r[6] = to;
    CALL(0x8C0292B4u);
    return (int32_t)c->r[0];
}

/* ---- names ------------------------------------------------------------------------------------------------------------ */

static void copy_text(kr_ctx *c, uint32_t to, uint32_t from) {
    c->r[4] = to;
    c->r[5] = from;
    CALL(0x8C0CD518u);
}
static int is_same_text(kr_ctx *c, uint32_t a, uint32_t b) {
    c->r[4] = a;
    c->r[5] = b;
    CALL(0x8C0CD504u);
    return !c->r[0];
}
static void in_capitals(kr_ctx *c, uint32_t text) {
    if (!*VIEW(uint8_t, text)) return;
    for (;; text++) {
        c->r[4] = (uint32_t)*VIEW(int8_t, text);
        CALL(0x8C0CD8F0u);
        *EDIT(uint8_t, text) = (uint8_t)c->r[0];
        if (!*VIEW(uint8_t, text + 1u)) return;
        SPEND(7);
    }
}

/* 0x8C0BC500: takes a path apart, both parts in capitals. Without a folder that part is empty. */
void swd_take_apart(kr_ctx *c, uint32_t path, uint32_t folder, uint32_t name) {
    ENTER(0x8c0bc500u);
    FRAME(20);
    uint32_t end = path + swd_text_length(c, path) - 1u;
    while (end > path && *VIEW(uint8_t, end) != '\\') {
        end--;
        if (end > path) SPEND(6);
    }
    if (end > path) {
        copy_text(c, name, end + 1u);
        c->r[4] = folder;
        c->r[5] = path;
        c->r[6] = end - path;
        CALL(0x8C0CD57Cu);
        *EDIT(uint8_t, folder + (end - path)) = 0;
        in_capitals(c, folder);
    } else {
        copy_text(c, name, path);
        *EDIT(uint8_t, folder) = 0;
    }
    in_capitals(c, name);
}
PORT(8c0bc500) { swd_take_apart(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BC5C0: what the library knows of a folder. The first time it reads that from the disc. */
static uint32_t look_into(kr_ctx *c, uint32_t name) {
    ENTER(0x8c0bc5c0u);
    FRAME(28);
    uint32_t folder = FOLDERS;
    for (; folder < FOLDERS + *VIEW(uint32_t, FOLDER_COUNT) * (uint32_t)sizeof(struct folder); folder += sizeof(struct folder)) {
        SPEND(18);
        if (is_same_text(c, name, folder)) return VIEW(struct folder, folder)->contents;
    }
    ++*EDIT(uint32_t, FOLDER_COUNT);
    copy_text(c, folder, name);
    c->r[4] = folder + FOLDER_ROOM;
    c->r[5] = 128;                                  /* files */
    CALL(0x8C029000u);
    EDIT(struct folder, folder)->contents = c->r[0];
    c->r[4] = name;
    c->r[5] = c->r[0];
    CALL(0x8C0298AEu);
    return VIEW(struct folder, folder)->contents;
}
PORT(8c0bc5c0) { c->r[0] = look_into(c, c->r[4]); }

/* 0x8C0BC660: the same, or 0 for no folder at all */
uint32_t swd_folder_of(kr_ctx *c, uint32_t name) {
    ENTER(0x8c0bc660u);
    FRAME(4);
    return *VIEW(uint8_t, name) ? look_into(c, name) : 0;
}
PORT(8c0bc660) { c->r[0] = swd_folder_of(c, c->r[4]); }

void swd_go_to_folder(kr_ctx *c, uint32_t name) {
    uint32_t folder = swd_folder_of(c, name);
    if (!folder) return;
    c->r[4] = folder;
    CALL(0x8C0298DAu);
}

/* ---- a whole file --------------------------------------------------------------------------------------------------------- */

/* 0x8C0BC6A0 */
uint32_t swd_load_sized(kr_ctx *c, uint32_t path, uint32_t size) {
    ENTER(0x8c0bc6a0u);
    FRAME(200);
    uint32_t name = IN_FRAME(0), folder = name + 32u, own_size = name + 160u, sectors = name + 164u;
    if (!size) size = own_size;
    swd_meanwhile(c);
    swd_stop_music(c);
    for (unsigned i = 0; i < 3; i++) swd_meanwhile(c);
    swd_take_apart(c, path, folder, name);
    uint32_t file = find_file(c, name, swd_folder_of(c, folder));
    if (!file) return 0;
    how_many_sectors(c, file, sectors);
    c->r[4] = file;
    c->r[5] = size;
    CALL(0x8C02905Cu);                              /* its size in bytes */
    swd_meanwhile(c);
    uint32_t memory = swd_allocate(c, *VIEW(uint32_t, sectors) << SECTOR_BITS);
    if (!memory) {
        swd_note_memory(c);
        kr_trapa(c, 0, 0x8C0BC732u);
    }
    if (begin_to_read(c, file, *VIEW(uint32_t, sectors), memory) >= 0) {
        go_on(c);
        for (;;) {
            int32_t state = swd_disc_state(c, file);
            if (state == NOT_BUSY || state == IS_DONE) break;
            if (go_on(c)) SPEND(14);
            else SPEND(10);
        }
    }
    go_on(c);
    close_file(c, file);
    swd_meanwhile(c);
    return memory;
}
PORT(8c0bc6a0) { c->r[0] = swd_load_sized(c, c->r[4], c->r[5]); }

/* 0x8C0BC840 */
uint32_t swd_load(kr_ctx *c, uint32_t path) {
    ENTER(0x8c0bc840u);
    FRAME(8);
    return swd_load_sized(c, path, IN_FRAME(0));
}
PORT(8c0bc840) { c->r[0] = swd_load(c, c->r[4]); }

/* ---- one piece after the other ------------------------------------------------------------------------------------------- */

/* 0x8C0BCAA0 */
void swd_open(kr_ctx *c, uint32_t path) {
    ENTER(0x8c0bcaa0u);
    FRAME(176);
    uint32_t name = IN_FRAME(0), folder = name + 32u;
    swd_meanwhile(c);
    swd_stop_music(c);
    swd_meanwhile(c);
    swd_meanwhile(c);
    swd_take_apart(c, path, folder, name);
    uint32_t known = swd_folder_of(c, folder);
    *EDIT(uint32_t, PLACE) = 0;
    uint32_t file = find_file(c, name, known);
    *EDIT(uint32_t, OPEN_FILE) = file;
    if (!file) {
        kr_trapa(c, 0, 0x8C0BCB20u);
        return;
    }
    how_many_sectors(c, file, SECTORS_LEFT);
    swd_meanwhile(c);
    uint32_t *buffer = EDIT(uint32_t, BUFFER);
    if (*buffer) {
        swd_free(c, *buffer);
        *buffer = 0;
    }
    *buffer = swd_allocate(c, BUFFER_BYTES);
}
PORT(8c0bcaa0) { swd_open(c, c->r[4]); }

/* 0x8C0BCB80 */
void swd_close(kr_ctx *c) {
    ENTER(0x8c0bcb80u);
    FRAME(12);
    uint32_t *buffer = EDIT(uint32_t, BUFFER), *file = EDIT(uint32_t, OPEN_FILE);
    *EDIT(uint32_t, PLACE) = 0;
    if (*buffer) {
        swd_free(c, *buffer);
        *buffer = 0;
    }
    if (*file) {
        close_file(c, *file);
        *file = 0;
    }
}
PORT(8c0bcb80) { swd_close(c); }

/* Fills the buffer again */
static void next_sectors(kr_ctx *c, int32_t sectors) {
    go_on(c);
    begin_to_read(c, *VIEW(uint32_t, OPEN_FILE), (uint32_t)sectors, *VIEW(uint32_t, BUFFER));
    *EDIT(int32_t, SECTORS_LEFT) -= sectors;
    while (swd_disc_state(c, *VIEW(uint32_t, OPEN_FILE)) != IS_DONE) {
        if (go_on(c)) SPEND(12);
        else SPEND(8);
    }
}

/* 0x8C0BCCA0 */
void swd_read(kr_ctx *c, uint32_t to, uint32_t bytes) {
    ENTER(0x8c0bcca0u);
    FRAME(36);
    int32_t left = (int32_t)bytes;
    uint32_t *place = EDIT(uint32_t, PLACE);
    go_on(c);
    uint32_t in_buffer = *place % BUFFER_BYTES;
    if (in_buffer) {                                /* what is left there from the last time */
        int32_t some = (int32_t)(-*place % BUFFER_BYTES);
        if (some > left) some = left;
        swd_copy(c, to, *VIEW(uint32_t, BUFFER) + in_buffer, (uint32_t)some);
        *place += (uint32_t)some;
        to += (uint32_t)some;
        left -= some;
    }
    int32_t whole = left / BUFFER_BYTES;
    for (int32_t i = 0; i < whole; i++) {
        if (i) SPEND(45);
        next_sectors(c, 16);
        swd_copy(c, to, *VIEW(uint32_t, BUFFER), BUFFER_BYTES);
        to += BUFFER_BYTES;
    }
    *place += (uint32_t)(whole * BUFFER_BYTES);
    left -= whole * BUFFER_BYTES;
    if (!left) return;
    int32_t sectors = *VIEW(int32_t, SECTORS_LEFT);
    next_sectors(c, sectors > 15 ? 16 : sectors);
    swd_copy(c, to, *VIEW(uint32_t, BUFFER), (uint32_t)left);
    *place += (uint32_t)left;
}
PORT(8c0bcca0) { swd_read(c, c->r[4], c->r[5]); }
