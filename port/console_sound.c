/* OpenDemolition's port: sound, in place of two libraries that came with the console.
 *
 * With one of them the game loads kits of samples into the sound chip's memory and plays them. It gave each a voice of the
 * chip's 64 and told a driver what to do with it, a program for the chip's own CPU, through the other. Katana has voices
 * that do the same (kr_voice.h), so there is neither a driver any more nor a chip.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "console.h"
#include "disc.h"
#include "sound.h"

#include "kr/kr_mixer.h"
#include "kr/kr_voice.h"

#include <stddef.h>

#define CHIP_MEMORY 0xA0800000u                     /* as the game knows it: KR_SOUND_MEMORY bytes, */
#define FIRST_FREE  0x30040u                        /* of which the driver had these to itself */
enum { ALIGNMENT = 32, BLOCKS = 100, HIGHEST_RATE = 0x1139C4 };

/* What is kept is where the libraries kept theirs. */
#define KEPT 0x8C1B44E8u
struct kept {
    uint32_t blocks, bytes_left;
    struct block { uint32_t at, bytes; } block[BLOCKS];                         /* of the chip's memory, one after the other */
    struct user { uint32_t is, who, when_over; } user[KR_VOICES];               /* of each voice */
    uint32_t may_ask;                               /* the disc: once a frame */
};
_Static_assert(sizeof(struct kept) <= 0x8C1B60C0u - KEPT, "room for it");
enum { NOBODY, A_SOUND, A_STREAM };
enum { ENDS_BEFORE = 10 };                          /* samples: when a sound is said to be over */
static struct kept *edit_kept(void) { return EDIT(struct kept, KEPT); }

/* ---- the chip's memory --------------------------------------------------------------------------------------------- */

/* 0x8C0D43EC: so many bytes, whose address goes to `where`. Behind each block there were four more, to see if anybody writes
 * too far. 0x8C0D4684: only the last one can be given back. */
PORT(8c0d43ec) {
    uint32_t where = c->r[4], bytes = c->r[5];
    struct kept *k = edit_kept();
    uint32_t wanted = ((bytes + 3u) & ~3u) + 4u;
    c->r[0] = 0;
    if (!bytes || bytes + 4u + 2u * ALIGNMENT - 2u > k->bytes_left || k->blocks == BLOCKS) return;
    uint32_t at = k->blocks ? k->block[k->blocks - 1u].at + k->block[k->blocks - 1u].bytes : CHIP_MEMORY + FIRST_FREE;
    uint32_t gap = (0u - at) % ALIGNMENT;
    k->block[k->blocks++] = (struct block){at + gap, wanted + gap};
    k->bytes_left -= wanted + gap;
    *EDIT(uint32_t, where) = at + gap;
    c->r[0] = 1;
}
PORT(8c0d4684) {
    uint32_t at = c->r[4];
    struct kept *k = edit_kept();
    c->r[0] = 0;
    if (!at || !k->blocks || k->block[k->blocks - 1u].at != at) return;
    k->bytes_left += k->block[--k->blocks].bytes;
    c->r[0] = 1;
}

static uint32_t copy_to_chip(uint32_t to, uint32_t from, uint32_t bytes) {
    void *there = (to | from | bytes) & 3u ? NULL : kr_voice_edit(to, bytes);
    if (!there) return 0;
    memcpy(there, kr_port_view(from, bytes), bytes);
    return 1;
}
PORT(8c0d330c) { c->r[0] = copy_to_chip(c->r[4], c->r[5], c->r[6]); }

/* ---- what a voice can do --------------------------------------------------------------------------------------------- */

/* How much quieter than possible, in the chip's steps, for how loud something shall be, 0 to 255: evenly for the ear. The
 * table is the library's own. At its start a sound is as loud as if there were none. */
#define QUIETER 0x8C0EBDECu                         /* uint8_t[256] */
static void set_level(uint32_t voice, uint32_t loud) { kr_voice_level(voice, *VIEW(uint8_t, QUIETER + loud)); }
static uint32_t loud_of(uint32_t volume) { return 2u * volume + 1u; }           /* 0 to 127 */

static void set_rate(uint32_t voice, uint32_t rate) {
    int octave;
    unsigned fraction;
    kr_voice_pitch_of(rate, &octave, &fraction);
    kr_voice_pitch(voice, octave, fraction);
}

/* Returns whether that is possible: the chip counts samples in 16 bits. */
static uint32_t open_voice(uint32_t voice, uint32_t at, uint32_t bytes, uint32_t format, uint32_t rate) {
    uint32_t samples = format == KR_MIXER_PCM16 ? bytes / 2u : format == KR_MIXER_PCM8 ? bytes : bytes * 2u;
    if (voice >= KR_VOICES || !at || !bytes || format > KR_MIXER_ADPCM_STREAM || samples > 0xFFFFu || rate > HIGHEST_RATE) return 0;
    int octave;
    unsigned fraction;
    kr_voice_pitch_of(rate, &octave, &fraction);
    kr_voice_open(voice, at, bytes, format, octave, fraction);
    return samples;
}

/* ---- sounds ------------------------------------------------------------------------------------------------------------ */

/* A kit, as its file has it */
struct sample {
    uint32_t is, at, bytes;                         /* 1; from the beginning of the kit */
    uint32_t rate, loops, bits;
    uint32_t more[5];
};
struct kit { uint32_t count; struct sample samples[]; };
_Static_assert(sizeof(struct sample) == 44, "a sample in a kit");

/* 0x8C0D5524: what a kit says of one of its samples */
PORT(8c0d5524) {
    uint32_t kit = c->r[4], which = c->r[5];
    struct port *p = EDIT(struct port, c->r[6]);
    *p = (struct port){0};
    c->r[0] = 0;
    const struct kit *k = kit ? kr_voice_view(kit, sizeof *k) : NULL;
    if (!k || which >= k->count) return;
    const struct sample *s = &k->samples[which];
    if (s->is != 1 || (s->bits != 16 && s->bits != 8 && s->bits != 4)) return;
    p->format = s->bits == 16 ? KR_MIXER_PCM16 : s->bits == 8 ? KR_MIXER_PCM8 : s->loops ? KR_MIXER_ADPCM_STREAM : KR_MIXER_ADPCM;
    p->rate = s->rate;
    p->volume = 127;
    p->side = 63;
    p->loops = s->loops == 1 ? LOOPS : 0;
    p->bytes = s->bytes;
    p->voice = NO_VOICE;
    p->at = kit + s->at;
    c->r[0] = 1;
}

/* 0x8C0D56EA and 0x8C0D5786 */
PORT(8c0d56ea) { *EDIT(uint32_t, c->r[5]) = VIEW(struct port, c->r[4])->rate; }
PORT(8c0d5786) { *EDIT(uint32_t, c->r[5]) = VIEW(struct port, c->r[4])->voice; }

/* The first voice that nobody has, or NO_VOICE */
static uint32_t take_voice(uint32_t is, uint32_t who) {
    struct kept *k = edit_kept();
    for (uint32_t i = 0; i < KR_VOICES; i++) {
        if (k->user[i].is) continue;
        k->user[i] = (struct user){is, who, 0};
        return i;
    }
    return NO_VOICE;
}
static void give_voice_back(uint32_t voice) { edit_kept()->user[voice] = (struct user){0}; }

/* 0x8C0D56B4: returns whether there was one. 0x8C0D5954: what is called when the sound is over */
PORT(8c0d56b4) {
    uint32_t voice = take_voice(A_SOUND, c->r[4]);
    if (voice != NO_VOICE) EDIT(struct port, c->r[4])->voice = voice;
    c->r[0] = voice != NO_VOICE;
}
PORT(8c0d5954) {
    struct port *p = EDIT(struct port, c->r[4]);
    if (p->is_open || p->voice == NO_VOICE) return;
    edit_kept()->user[p->voice].when_over = p->when_over = c->r[5];
}

/* 0x8C0D57F0, 0x8C0D5876 and 0x8C0D58C8: at once, if it has a voice */
PORT(8c0d57f0) {
    if (c->r[5] <= HIGHEST_RATE) set_rate(VIEW(struct port, c->r[4])->voice, c->r[5]);
}
PORT(8c0d5876) {
    struct port *p = EDIT(struct port, c->r[4]);
    p->volume = c->r[5] > 127 ? 127 : c->r[5];
    if (p->is_open) set_level(p->voice, loud_of(p->volume));
}
PORT(8c0d58c8) {
    struct port *p = EDIT(struct port, c->r[4]);
    p->side = c->r[5] > 127 ? 127 : c->r[5];
    if (p->is_open) kr_voice_side(p->voice, p->side >> 2);
}

/* 0x8C0D5BC0: returns whether it plays. If not, its voice is free again. */
PORT(8c0d5bc0) {
    struct port *p = EDIT(struct port, c->r[4]);
    c->r[0] = 0;
    if (p->voice == NO_VOICE) return;
    uint32_t samples = p->at ? open_voice(p->voice, p->at, p->bytes, p->format, p->rate) : 0;
    if (!samples) {
        give_voice_back(p->voice);
        p->voice = NO_VOICE;
        return;
    }
    kr_voice_level(p->voice, 255u - loud_of(p->volume));
    kr_voice_side(p->voice, p->side >> 2);
    kr_voice_start(p->voice, p->loops != 0, 0, p->loops ? samples : 0);
    if (!p->loops) kr_voice_mark(p->voice, samples - ENDS_BEFORE);
    p->is_open = 1;
    c->r[0] = 1;
}

/* Its voice is free, and whoever wants to know that it is over is told. */
static void end_sound(kr_ctx *c, struct port *p) {
    uint32_t voice = p->voice, when_over = edit_kept()->user[voice].when_over;
    kr_voice_stop(voice);
    kr_voice_close(voice);
    give_voice_back(voice);
    p->is_open = 0;
    p->voice = NO_VOICE;
    if (!when_over) return;
    c->r[4] = voice;
    CALL(when_over);
}

/* 0x8C0D59C4: returns whether it played. 0x8C0D5482: ends it, or gives a voice back that it does not play with yet. */
static uint32_t stop_sound(kr_ctx *c, uint32_t at) {
    struct port *p = EDIT(struct port, at);
    if (!p->is_open || p->voice == NO_VOICE) return 0;
    end_sound(c, p);
    return 1;
}
PORT(8c0d59c4) { c->r[0] = stop_sound(c, c->r[4]); }
PORT(8c0d5482) {
    struct port *p = EDIT(struct port, c->r[4]);
    if (p->voice == NO_VOICE) return;
    if (p->is_open) {
        stop_sound(c, c->r[4]);
        return;
    }
    give_voice_back(p->voice);
    p->voice = NO_VOICE;
}

/* ---- what is read from the disc while it plays ----------------------------------------------------------------------------- */

/* A file of these begins with a sector that says what it is, and the rest is pieces of 2,048 bytes. Two of them are in the
 * chip's memory, where a voice goes round and round. Whenever it comes to the other one, the one before is filled again from a
 * buffer in main memory, and a piece is read from the disc into that. All of this goes step by step, one each frame. */
struct stream {
    uint32_t next;                                  /* the step, or what has become of it */
    uint32_t file;                                  /* the disc library's, or 0 */
    uint32_t first_sector;                          /* room for it */
    uint32_t buffer, buffer_bytes;                  /* in main memory, */
    uint32_t chip, piece;                           /* and in the chip's: twice so many bytes */
    uint32_t read_to, fill_from;                    /* both go round in the buffer */
    uint32_t sectors_left;
    uint32_t begun, pieces;                         /* how many the voice has begun, of how many */
    uint32_t in_second;                             /* it is in the second of the two */
    uint32_t to_fill, to_read, reads;               /* what there is to do */
    uint32_t format, rate, voice, volume;
    char name[84];
};
_Static_assert(sizeof(struct stream) <= 1024, "the game has room for that much");
enum {
    NOTHING, OPENS, READS_FIRST, WAITS_FOR_FIRST, LOOKS_AT_IT, READS, WAITS, TAKES_VOICE, FILLS, STARTS, PLAYS, IS_OVER, HAS_FAILED
};
struct about {                                      /* what the first sector says, as far as it matters: */
    uint32_t tracks, rate, bits, piece, pieces, bytes, voices;                  /* all have one track, for one voice */
};

/* The disc library is asked once a frame at the most. */
enum { NOT_YET, HAS_COME, WILL_NOT_COME };
static int has_come(kr_ctx *c, uint32_t file) {
    struct kept *k = edit_kept();
    if (!k->may_ask) return NOT_YET;
    k->may_ask = 0;
    CALL(0x8C02994Cu);                              /* how the drive is */
    if (c->r[0]) return NOT_YET;
    int32_t state = swd_disc_state(c, file);
    return state == NOT_BUSY || state == IS_DONE ? HAS_COME : state == IS_READING ? NOT_YET : WILL_NOT_COME;
}
static int begin_to_read(kr_ctx *c, uint32_t file, uint32_t to, uint32_t bytes) {
    struct kept *k = edit_kept();
    if (!k->may_ask || swd_begin_to_read(c, file, bytes / 2048u, to) != (int32_t)(bytes / 2048u)) return 0;
    k->may_ask = 0;
    return 1;
}
static void close_when_done(kr_ctx *c, uint32_t file) {
    while (has_come(c, file) == NOT_YET) WAIT(8);
    swd_close_file(c, file);
}

static uint32_t further(const struct stream *s, uint32_t at) {
    at += s->piece;
    return at < s->buffer + s->buffer_bytes ? at : s->buffer;
}

/* At first the whole buffer, then piece by piece */
static int read_more(kr_ctx *c, struct stream *s, int at_first) {
    uint32_t sectors = (at_first ? s->buffer_bytes : s->piece) / 2048u;
    if (!s->sectors_left) {
        s->to_fill = 0;
        return 1;
    }
    if (sectors > s->sectors_left) sectors = s->sectors_left;
    if (!begin_to_read(c, s->file, s->read_to, 2048u * sectors)) return 0;
    s->sectors_left -= sectors;
    if (!at_first) s->read_to = further(s, s->read_to);
    s->to_read = 0;
    s->reads = 1;
    return 1;
}
static void fill_piece(struct stream *s, uint32_t second) {
    copy_to_chip(s->chip + (second ? s->piece : 0), s->fill_from, s->piece);
    s->fill_from = further(s, s->fill_from);
    s->to_fill = 0;
    s->to_read = 1;
}

/* Returns whether it can be played. */
static int look_at_first(struct stream *s) {
    const struct about *a = VIEW(struct about, s->first_sector);
    if (a->tracks != 1 || a->voices != 1 || a->piece != s->piece || (a->bits != 16 && a->bits != 8 && a->bits != 4)) return 0;
    s->format = a->bits == 16 ? KR_MIXER_PCM16 : a->bits == 8 ? KR_MIXER_PCM8 : KR_MIXER_ADPCM_STREAM;
    s->rate = a->rate;
    s->pieces = a->pieces;
    s->begun = 1;
    s->sectors_left = a->pieces * a->piece / 2048u;
    return 1;
}

static uint32_t samples_in(const struct stream *s, uint32_t bytes) {
    return s->format == KR_MIXER_PCM16 ? bytes / 2u : s->format == KR_MIXER_PCM8 ? bytes : 2u * bytes;
}
static void start_stream(struct stream *s) {
    open_voice(s->voice, s->chip, 2u * s->piece, s->format, s->rate);
    set_level(s->voice, loud_of(s->volume));
    kr_voice_side(s->voice, 63 >> 2);
    kr_voice_start_again(s->voice, 1);
    kr_voice_mark(s->voice, samples_in(s, s->piece));
}

/* The voice has come to the end of a piece. */
static void begin_piece(struct stream *s) {
    s->in_second ^= 1u;
    kr_voice_mark(s->voice, samples_in(s, s->piece * (s->in_second + 1u)));
    s->to_fill = 1;
    s->begun++;
}

/* The next step. Returns 0 if there was nothing to do, or if it could not be done. */
static uint32_t go_on(kr_ctx *c, uint32_t at) {
    struct stream *s = EDIT(struct stream, at);
    int come;
    switch (s->next) {
    case NOTHING: case IS_OVER:
        return 1;
    case OPENS:
        s->file = swd_find_file(c, at + (uint32_t)offsetof(struct stream, name), 0);
        if (!s->file) return 0;
        break;
    case READS_FIRST:
        if (!begin_to_read(c, s->file, s->first_sector, 2048)) return 0;
        break;
    case WAITS_FOR_FIRST: case WAITS:
        come = has_come(c, s->file);
        if (come == WILL_NOT_COME) s->next = HAS_FAILED;
        if (come != HAS_COME) return come == NOT_YET;
        s->reads = 0;
        break;
    case LOOKS_AT_IT:
        if (!look_at_first(s)) return 0;
        break;
    case READS:
        if (!read_more(c, s, 1)) return 0;
        break;
    case TAKES_VOICE:
        s->voice = take_voice(A_STREAM, at);
        if (s->voice == NO_VOICE) return 0;
        break;
    case FILLS:
        fill_piece(s, 0);
        fill_piece(s, 1);
        break;
    case STARTS:
        start_stream(s);
        break;
    case PLAYS:
        if (s->begun >= s->pieces) {
            s->next = IS_OVER;
        } else if (s->to_fill) {
            fill_piece(s, !s->in_second);
        } else if (s->to_read) {
            return read_more(c, s, 0);
        } else if (s->reads) {
            come = has_come(c, s->file);
            if (come == WILL_NOT_COME) s->next = HAS_FAILED;
            if (come == HAS_COME) s->reads = 0;
            return come != WILL_NOT_COME;
        } else {
            return 0;
        }
        return 1;
    default:
        return 0;
    }
    s->next++;
    return 1;
}
PORT(8c0d6818) { c->r[0] = go_on(c, c->r[4]); }

/* 0x8C0D6490: a file. 0x8C0D637A: the two buffers. 0x8C0D62B4: room for the first sector. 0x8C0D62EC: it shall begin. */
PORT(8c0d6490) {
    uint32_t at = c->r[4], name = c->r[5];
    c->r[0] = 0;
    if (swd_text_length(c, name) > 80) return;
    *EDIT(struct stream, at) = (struct stream){.voice = NO_VOICE, .volume = 127};
    swd_copy_text(c, at + (uint32_t)offsetof(struct stream, name), name);
    c->r[0] = 1;
}
PORT(8c0d637a) {
    struct stream *s = EDIT(struct stream, c->r[4]);
    s->buffer = s->read_to = s->fill_from = c->r[5];
    s->buffer_bytes = c->r[6];
    s->chip = c->r[7];
    s->piece = *VIEW(uint32_t, c->r[15]) / 2u;
    c->r[0] = !((s->buffer | s->chip) % 32u) && !((s->buffer_bytes | s->piece) % 2048u);
}
PORT(8c0d62b4) {
    EDIT(struct stream, c->r[4])->first_sector = c->r[5];
    c->r[0] = !(c->r[5] % 32u);
}
PORT(8c0d62ec) {
    EDIT(struct stream, c->r[4])->next = OPENS;
    c->r[0] = 1;
}

/* 0x8C0D5FF0: how loud, 0 to 127. 0x8C0D61E6: whether it is over, or has not begun */
PORT(8c0d5ff0) {
    struct stream *s = EDIT(struct stream, c->r[4]);
    s->volume = c->r[5] > 127 ? 127 : c->r[5];
    if (s->voice != NO_VOICE) set_level(s->voice, loud_of(s->volume));
}
PORT(8c0d61e6) {
    uint32_t next = VIEW(struct stream, c->r[4])->next;
    *EDIT(uint32_t, c->r[5]) = next == NOTHING || next == IS_OVER;
    c->r[0] = 1;
}

/* 0x8C0D6534: silence. 0x8C0D5F28 would give voices back that it has not used. 0x8C0D61B4: the file is closed. */
PORT(8c0d6534) {
    struct stream *s = EDIT(struct stream, c->r[4]);
    if (s->voice == NO_VOICE) return;
    kr_voice_stop(s->voice);
    kr_voice_close(s->voice);
    give_voice_back(s->voice);
    s->voice = NO_VOICE;
    s->next = NOTHING;
}
PORT(8c0d5f28) { (void)c; }
PORT(8c0d61b4) {
    struct stream *s = EDIT(struct stream, c->r[4]);
    if (s->file) close_when_done(c, s->file);
    s->file = 0;
}

/* ---- once a frame --------------------------------------------------------------------------------------------------------- */

/* 0x8C0D4042: a voice has come to where somebody waits for it. A sound is over then. */
PORT(8c0d4042) {
    struct kept *k = edit_kept();
    k->may_ask = 1;
    for (int voice; (voice = kr_voice_come()) >= 0;) {
        const struct user *user = &k->user[voice];
        if (user->is == A_SOUND) end_sound(c, EDIT(struct port, user->who));
        else if (user->is == A_STREAM) begin_piece(EDIT(struct stream, user->who));
    }
}

/* 0x8C0C2720: the picture before is done, which the game waits for each frame. The library for pictures is still the console's
 * own, so this comes after what it does. */
PORT(8c0c2720) {
    f_8c0c2720(c);
    CALL(0x8C0D4042u);
}

/* ---- its beginning -------------------------------------------------------------------------------------------------------------- */

/* The game reads the driver from the disc, has it installed and then starts both libraries. None of that is needed any more, but
 * the picture before it stays as long as it did. */
PORT(8c0d0734) { swd_on_event(c, EACH_BLANK, 0x8C0D4042u, LAST_OF_ALL + 1, 0); }
PORT(8c0d3db0) { c->r[0] = 1; }
PORT(8c0d340e) { (void)c; }
PORT(8c0d34d4) { c->r[0] = 1; }

/* 0x8C0D0A1C: how many bytes a file has, which go to `to`. 0x8C0D0B1E: reads one, and waits for it. Both return whether it is there. */
PORT(8c0d0a1c) {
    uint32_t to = c->r[5], file = swd_find_file(c, c->r[4], 0);
    if (file) {
        swd_file_bytes(c, file, to);
        swd_close_file(c, file);
    }
    c->r[0] = file != 0;
}
PORT(8c0d0b1e) {
    uint32_t to = c->r[5], bytes = c->r[6], file = swd_find_file(c, c->r[4], 0);
    if (file) {
        c->r[4] = file;
        c->r[5] = bytes / 2048u;
        c->r[6] = to;
        CALL(0x8C02914Eu);
        close_when_done(c, file);
    }
    c->r[0] = file != 0;
}
PORT(8c0d3a02) { c->r[0] = 1; }

/* 0x8C0D2F44 and 0x8C0D4300: where the libraries would say what was wrong */
PORT(8c0d2f44) { c->r[0] = 0x8C1B42CCu; }
PORT(8c0d4300) { c->r[0] = 0x8C1B43E4u; }

/* 0x8C0D5198: from here on there are sounds. 0x8C0D2964: their loudness is evenly for the ear (set_level). */
PORT(8c0d5198) {
    uint32_t may_ask = VIEW(struct kept, KEPT)->may_ask;
    *edit_kept() = (struct kept){.bytes_left = KR_SOUND_MEMORY - FIRST_FREE, .may_ask = may_ask};
    c->r[0] = 1;
}
PORT(8c0d2964) { (void)c; }

/* 0x8C0D28AC and 0x8C0D2828: from where the disc's two channels of music are heard, and how loud they are, 0 to 127 */
PORT(8c0d28ac) { kr_voice_disc_side(c->r[4], c->r[5]); }
PORT(8c0d2828) { kr_voice_disc_level(c->r[4], c->r[5]); }

/* ---- what the library for films asks for ------------------------------------------------------------------------------------------- */

/* It plays its sound itself: it goes round and round in a piece of the chip's memory too, and looks where its voices are. */
PORT(8c0d0ce6) {
    *EDIT(uint32_t, c->r[5]) = kr_voice_position(c->r[4]);
    c->r[0] = 1;
}
PORT(8c0d1206) {
    kr_voice_loop(c->r[4], (uint16_t)c->r[5], (uint16_t)c->r[6]);
    c->r[0] = 1;
}
PORT(8c0d1988) { c->r[0] = open_voice(c->r[4], c->r[5], c->r[6], c->r[7], *VIEW(uint32_t, c->r[15])) != 0; }
PORT(8c0d1af2) {
    set_rate(c->r[4], c->r[5]);
    c->r[0] = 1;
}
PORT(8c0d1dfc) {
    kr_voice_close(c->r[4]);
    c->r[0] = 1;
}
PORT(8c0d1f86) {
    set_level(c->r[4], c->r[5] > 255 ? 255 : c->r[5]);
    c->r[0] = 1;
}
PORT(8c0d202c) {
    kr_voice_side(c->r[4], c->r[5] > 31 ? 31 : c->r[5]);
    c->r[0] = 1;
}

/* Several at once: a bit for each, those from 32 on in the first word */
PORT(8c0d179c) {
    uint32_t voice = c->r[4];
    *EDIT(uint32_t, voice > 31 ? c->r[5] : c->r[6]) |= 1u << (voice & 31u);
    c->r[0] = 1;
}
static void for_each(uint32_t high, uint32_t low, void (*what)(unsigned voice)) {
    for (unsigned voice = 0; voice < KR_VOICES; voice++) {
        if ((voice > 31 ? high : low) >> (voice & 31u) & 1u) what(voice);
    }
}
static void play_round(unsigned voice) { kr_voice_start_again(voice, 1); }
static void play_once(unsigned voice) { kr_voice_start_again(voice, 0); }
PORT(8c0d17ea) {
    uint32_t loops = c->r[4], high = c->r[5], low = c->r[6];
    for_each(high, low, kr_voice_stop);
    for_each(high, low, loops ? play_round : play_once);
    c->r[0] = (high | low) != 0;
}
PORT(8c0d18f0) {
    for_each(c->r[4], c->r[5], kr_voice_stop);
    c->r[0] = (c->r[4] | c->r[5]) != 0;
}

/* Into the chip's memory, or out of it */
struct transfer { uint32_t to, from, bytes, out_of_it, state; };
enum { IS_THERE = 802, IS_NOT = 804 };
static uint32_t copy_from_chip(uint32_t to, uint32_t from, uint32_t bytes) {
    const void *there = (to | from | bytes) & 3u ? NULL : kr_voice_view(from, bytes);
    if (!there) return 0;
    memcpy(kr_port_edit(to, bytes), there, bytes);
    return 1;
}
PORT(8c0d315c) { c->r[0] = copy_from_chip(c->r[4], c->r[5], c->r[6]); }
PORT(8c0d3e2c) {
    struct transfer *t = EDIT(struct transfer, c->r[4]);
    c->r[0] = t->out_of_it ? copy_from_chip(t->to, t->from, t->bytes) : copy_to_chip(t->to, t->from, t->bytes);
    t->state = c->r[0] ? IS_THERE : IS_NOT;
}
PORT(8c0d3e1a) {                                    /* whether that goes on by itself */
    *EDIT(uint32_t, c->r[4]) = 0;
    c->r[0] = 1;
}
PORT(8c0d39d8) { (void)c; }                         /* waits a little */
