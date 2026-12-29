/* OpenDemolition's port: films, in place of a library that came with the console.
 *
 * Katana takes a film from the disc apart (kr_film.h). What is here shows its pictures, on a rectangle with a texture, and plays its
 * sound: two voices go round in the end of the chip's memory, which is filled again before they get there. The game's own loop for a
 * film (movies.c) calls this for each picture that it draws, and all of it is done in those calls.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"
#include "disc.h"
#include "frame.h"
#include "movies.h"

#include "kr/kr_disc.h"
#include "kr/kr_film.h"
#include "kr/kr_files.h"
#include "kr/kr_mixer.h"
#include "kr/kr_voice.h"

/* A film does not offer CAN_SAVE, but online play can still go back in the middle of one, even across its end.
 * Only the decoder is kept here. Its file and both positions belong to the checkpoint. */
static struct kr_disc_file source;
static kr_film *film;                               /* or NULL */

/* What else there is to know is where the library kept its own. */
#define FILM     0x8C33A660u                        /* struct film: there is one at a time */
#define TEXTURES 0x8C388828u                        /* struct texture[2], which take turns */
#define ROUTINES 0x8C0441B4u                        /* where movies.c finds the addresses of five of those below */
struct film {
    uint32_t routines;                              /* ROUTINES */
    uint32_t state;
    uint32_t turns;                                 /* how often the game's loop has gone round */
    uint32_t began;                                 /* at which blank, when the first picture was sent and the sound began */
    uint32_t shown;                                 /* how many pictures there have been, */
    uint32_t was_last;                              /* and whether there are no more */
    uint32_t filled;                                /* how many samples have been put into the ring */
    struct film_place { float x, y, width, height; } place;                     /* on the screen */
    float depth;
    struct kr_disc_file file;
};
enum { IS_CLOSED, PLAYS = 2, IS_OVER, HAS_FAILED };
enum { FIRST_TURN = 5 };                            /* So long the library took until it had read enough. */

/* The film itself, opened again if the game has gone back to one that was closed since. One that is over is still drawn:
 * the game asks how it is after each picture, so it hears of the end one picture later. */
static int ready(struct film *f) {
    if (f->state != PLAYS && f->state != IS_OVER) return 0;
    if (film && f->file.lba == source.lba && f->file.bytes == source.bytes) return 1;
    kr_film_close(film);
    source = f->file;
    film = source.bytes ? kr_film_open(kr_disc_read_file, &source) : NULL;
    if (!film) f->state = HAS_FAILED;
    return film != NULL;
}

/* ---- sound -------------------------------------------------------------------------------------------------------------------- */

enum { LEFT = KR_VOICES - 2, RIGHT = KR_VOICES - 1 };                           /* The game never plays so many sounds that it needs these. */
enum { ROUND = 8192, NOT_YET_HEARD = 64 };          /* samples: in a ring, and what stays as it is before the voice */
static uint32_t ring_of(unsigned voice) { return KR_SOUND_MEMORY - (KR_VOICES - voice) * 2u * ROUND; }

static uint32_t heard(void) {                       /* samples */
    struct kr_voice_now now;
    kr_voice_look(LEFT, &now);
    return now.loops * ROUND + now.position;
}

static void fill_ring(struct film *f) {
    uint32_t until = (f->filled ? heard() : 0) + ROUND - NOT_YET_HEARD;
    while (f->filled < until) {
        int16_t left[256] = {0}, right[256] = {0};
        uint32_t at = f->filled % ROUND, count = until - f->filled;
        if (count > 256) count = 256;
        if (count > ROUND - at) count = ROUND - at;
        kr_film_sound_at(film, f->filled, left, right, count);  /* and silence after the last one */
        memcpy(kr_voice_edit(ring_of(LEFT) + 2u * at, 2u * count), left, 2u * count);
        memcpy(kr_voice_edit(ring_of(RIGHT) + 2u * at, 2u * count), right, 2u * count);
        f->filled += count;
    }
}

static void start_sound(struct film *f) {
    int octave;
    unsigned fraction;
    kr_voice_pitch_of(kr_film_about(film)->rate, &octave, &fraction);
    fill_ring(f);
    for (unsigned voice = LEFT; voice <= RIGHT; voice++) {
        kr_voice_open(voice, ring_of(voice), 2u * ROUND, KR_MIXER_PCM16, octave, fraction);
        kr_voice_side(voice, voice == LEFT ? 31 : 0);
        kr_voice_start(voice, 1, 0, 0);
    }
}
static void end_sound(void) {
    for (unsigned voice = LEFT; voice <= RIGHT; voice++) {
        kr_voice_stop(voice);
        kr_voice_close(voice);
    }
}

/* 0x8C01237E: how loud, from -959, which is silent, to 0, evenly for the ear. The table is the sound library's (console_sound.c). */
#define QUIETER 0x8C0EBDECu                         /* uint8_t[256] */
PORT(8c01237e) {
    int32_t volume = (int32_t)c->r[5];
    int32_t loud = volume <= -959 ? 0 : volume >= 0 ? 255 : 255 - (128 - 255 * volume) / 959;
    for (unsigned voice = LEFT; voice <= RIGHT; voice++) kr_voice_level(voice, *VIEW(uint8_t, QUIETER + (uint32_t)loud));
}

/* ---- pictures --------------------------------------------------------------------------------------------------------------------- */

enum { SIDE = 512, LINE = 320, COLOURS = 0xB03 };   /* of a texture, whose lines are shorter; and its kind: a brightness for each pixel, and
                                                     * a colour for two */
static void make_textures(kr_ctx *c) {
    swd_texture_rows(LINE);
    for (uint32_t i = 0; i < 2; i++) {
        c->r[4] = TEXTURES + 32u * i;
        c->r[5] = c->r[6] = SIDE;
        c->r[7] = COLOURS;
        CALL(0x8C0C1FA0u);
    }
}
static void free_textures(kr_ctx *c) {
    for (uint32_t i = 0; i < 2; i++) {
        c->r[4] = TEXTURES + 32u * i;
        CALL(0x8C0C39E0u);
    }
}
static uint32_t texture_of(uint32_t picture) { return VIEW(struct texture, TEXTURES + 32u * (picture % 2u))->address; }

static void put_into_texture(const struct kr_film_picture *p, uint32_t at) {
    uint32_t line[LINE / 2];
    unsigned pairs = (p->width < LINE ? p->width : LINE) / 2u, height = p->height < SIDE ? p->height : SIDE;
    for (unsigned y = 0; y < height; y++, at += 2u * LINE) {
        const uint8_t *light = p->y + y * p->stride, *blue = p->cb + y / 2u * p->chroma_stride, *red = p->cr + y / 2u * p->chroma_stride;
        for (unsigned x = 0; x < pairs; x++)
            line[x] = blue[x] | (uint32_t)light[2u * x] << 8 | (uint32_t)red[x] << 16 | (uint32_t)light[2u * x + 1u] << 24;
        kr_vram_put(at, line, pairs);
    }
}

static const struct kr_film_picture *look_ahead(struct film *f) {
    if (f->was_last) return NULL;
    const struct kr_film_picture *next = kr_film_picture_at(film, f->shown);
    if (!next) f->was_last = 1;
    return next;
}

/* The picture that is due now, if it is another one than before. Its time has to have begun a while ago: at 30 pictures a second the first
 * one is shown for three blanks, and every other for two. But that there is none any more is known as soon as its time would begin. */
static void show_next(struct film *f) {
    const struct kr_film_about *about = kr_film_about(film);
    uint64_t time = (uint64_t)(swd_count_blanks() - f->began) * about->pictures, each = 60u * about->seconds;
    for (uint64_t due = time ? (time - 1u) / each : 0; f->shown <= due;) {
        const struct kr_film_picture *next = look_ahead(f);
        if (!next) break;
        put_into_texture(next, texture_of(f->shown++));
    }
    if (f->shown <= time / each) look_ahead(f);
}

/* One way across the rectangle: where it is on the screen, and which of the texture's pixels are there. A film of half the screen's
 * size is shown twice as large, but for the outermost half pixel, and any other fills the screen. */
struct side { float at, size, from, pixels; };
static struct side side_of(unsigned pixels, float screen, float margin) {
    if (2u * pixels != (unsigned)screen) return (struct side){0, screen, 0, (float)pixels};
    return (struct side){margin, 2.0f * (float)(pixels - 1u), 0.25f, (float)(pixels - 1u)};
}

#define HEADER ((struct header){{0x808C010Eu, 0x80000000u, 0x2091A4F6u, 0x1E000000u}})             /* solid, always in front, no fog */
#define DARKER 0xFFE0E0E0u                          /* The library makes them a little darker, */
#define GREYER 0xFF060606u                          /* and black a little lighter. */
static void draw(kr_ctx *c, const struct film *f) {
    const struct kr_film_about *about = kr_film_about(film);
    struct side x = side_of(about->width, 640.0f, 0.0f), y = side_of(about->height, 480.0f, 1.0f);
    if (f->place.width > 0) {
        x.at = f->place.x;
        x.size = f->place.width;
        y.at = f->place.y;
        y.size = f->place.height;
    }
    struct header header = HEADER;
    header.words[3] |= texture_of(f->shown - 1u) >> 3;
    uint32_t place = place_in(SOLID), queue = swd_send_header(c, swd_open_queue(c, place), &header);
    for (unsigned corner = 0; corner < 4; corner++, queue += 32u) {
        float across = corner & 1u ? 1.0f : 0.0f, down = corner & 2u ? 1.0f : 0.0f;
        *QUEUE(struct vertex, queue) = (struct vertex){
            corner == 3 ? LAST_VERTEX : VERTEX, x.at + across * x.size, y.at + down * y.size, 1.0f / f->depth,
            {.at = {x.from / SIDE + across * (x.pixels / SIDE), y.from / SIDE + down * (y.pixels / SIDE)}}, DARKER, GREYER};
        SEND(queue);
    }
    swd_close_queue(place, queue);
}

/* ---- a film ---------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C012A7E: how much memory it wants. The library did want it. */
enum { FOR_EIGHT = 0x340920, FOR_EACH_MORE = 320 * 480 * 3 / 2 };               /* pictures read ahead: the fifth word says how many */
PORT(8c012a7e) { c->r[0] = FOR_EIGHT + (VIEW(uint32_t, c->r[4])[4] - 8u) * FOR_EACH_MORE; }

/* 0x8C010B50 */
PORT(8c010b50) {
    *EDIT(struct film, FILM) = (struct film){.routines = ROUTINES, .state = PLAYS, .depth = 1.0f};
    make_textures(c);
    c->r[0] = FILM;
}

/* 0x8C011068: a file in the folder that the game has gone to */
PORT(8c011068) {
    uint32_t file = swd_find_file(c, c->r[5], 0);
    struct film *f = EDIT(struct film, FILM);
    if (file && kr_files_place(c, file, &f->file)) ready(f);
    else f->state = HAS_FAILED;
    if (file) swd_close_file(c, file);
}

/* 0x8C012208, 0x8C012254 and 0x8C01233C: where it is shown, how large, or below 0 if it is to be as large as it is, and how near */
PORT(8c012208) {
    struct film *f = EDIT(struct film, FILM);
    f->place.x = kr_f(c, 4);
    f->place.y = kr_f(c, 5);
}
PORT(8c012254) {
    struct film *f = EDIT(struct film, FILM);
    f->place.width = kr_f(c, 4);
    f->place.height = kr_f(c, 5);
}
PORT(8c01233c) { EDIT(struct film, FILM)->depth = kr_f(c, 4); }

/* What the loop calls in each turn. 0x8C011F80: before its own picture is begun. The library had a task of its own, which did not give
 * the CPU back before the second blank in the first turn, and before the next one in the second. */
static void wait_for_blanks(kr_ctx *c, uint32_t count) {
    for (uint32_t first = *VIEW(uint32_t, BLANKS); *VIEW(uint32_t, BLANKS) - first < count;) WAIT(8);
}
PORT(8c011f80) {
    struct film *f = EDIT(struct film, FILM);
    if (!ready(f)) return;
    if (++f->turns < 3) wait_for_blanks(c, 3u - f->turns);
}
/* 0x8C01015C: while it is made. When the library had seen how large the film is, it made the textures again. */
PORT(8c01015c) {
    struct film *f = EDIT(struct film, FILM);
    if (!ready(f)) return;
    if (f->turns == 1) {
        free_textures(c);
        make_textures(c);
    }
    if (!kr_film_about(film)->channels) return;
    if (f->turns == FIRST_TURN) start_sound(f);
    else if (f->turns > FIRST_TURN) fill_ring(f);
}
/* 0x8C011FDC: into it */
PORT(8c011fdc) {
    struct film *f = EDIT(struct film, FILM);
    if (!ready(f) || f->turns < FIRST_TURN) return;
    if (f->turns == FIRST_TURN) f->began = swd_count_blanks();
    show_next(f);
    draw(c, f);
}

/* 0x8C01129A: how it is. The library counted sound in sixteen samples at a time and wanted more than all of it to be heard, and the game
 * was told with the next picture. */
static int all_heard(void) {
    const struct kr_film_about *about = kr_film_about(film);
    return !about->channels || heard() > (about->samples & ~15u);
}
PORT(8c01129a) {
    struct film *f = EDIT(struct film, FILM);
    c->r[0] = f->state;
    if (f->was_last && ready(f) && all_heard()) f->state = IS_OVER;
}

/* 0x8C011258 and 0x8C010EF2: silence, and the end of it */
PORT(8c011258) {
    (void)c;
    end_sound();
}
PORT(8c010ef2) {
    end_sound();
    free_textures(c);
    kr_film_close(film);
    film = NULL;
    EDIT(struct film, FILM)->state = IS_CLOSED;
}

/* ---- the library ---------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C012874: when the game starts. 0x8C01259A and 0x8C01272A: before and after a film. 0x8C0107FA: which strips to use for drawing.
 * 0x8C010162: whom to tell that something is wrong */
PORT(8c012874) { (void)c; }
PORT(8c01259a) { (void)c; }
PORT(8c01272a) { (void)c; }
PORT(8c0107fa) { (void)c; }
PORT(8c010162) { (void)c; }
