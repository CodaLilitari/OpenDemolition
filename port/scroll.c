/* OpenDemolition's port: a long text that moves up the screen, as those who made the game do at its end.
 *
 * Its paragraphs end with 13. In them stands \Cxyz for a colour, a digit of sixteen for red, green and blue, \Axy.. for a
 * letter that cannot be typed, \W and a number for how wide the lines are from there on. It is broken into lines before.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "scroll.h"
#include "text.h"

enum { COLOUR = 1, TAB = 9, NEW_LINE = 10, PARAGRAPH = 13 };                    /* bytes in the finished text: three more follow a colour */
static uint8_t byte_at(uint32_t at) { return *VIEW(uint8_t, at); }
static void put(uint32_t *to, uint32_t byte) { *EDIT(uint8_t, (*to)++) = (uint8_t)byte; }

/* ---- lines ------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C060360: a digit of sixteen as half a byte. No part of a colour can be 0, as that would end the text. */
static uint32_t brightness(kr_ctx *c, uint32_t digit) {
    ENTER(0x8c060360u);
    int32_t letter = (int8_t)digit;
    uint32_t much = letter > '9' ? ((letter & 15u) + 9u) * 17u >> 1 : (uint32_t)((letter - '0') * 17 / 2);
    return much ? much : 1;
}
PORT(8c060360) { c->r[0] = brightness(c, c->r[4]); }

#define LETTER_KINDS 0x8C0E4955u                    /* uint8_t[], by a letter's number: the C library's */
static int is_digit(uint32_t at) { return *VIEW(uint8_t, LETTER_KINDS + (uint32_t)*VIEW(int8_t, at)) & 4; }

/* 0x8C0603A0 */
static void lay_out(kr_ctx *c, uint32_t font, int32_t width, uint32_t text, uint32_t to) {
    ENTER(0x8c0603a0u);
    FRAME(36);
    const struct font *f = VIEW(struct font, font);
    for (;;) {
        uint32_t end = swd_find_byte(c, text, PARAGRAPH), length = end ? end - text : swd_text_length(c, text);
        uint32_t part = swd_allocate(c, length + 1u), from = part, done = part;
        swd_copy(c, part, text, length);
        *EDIT(uint8_t, part + length) = 0;
        text += length;
        int is_coloured = 0;
        while (byte_at(from)) {
            uint8_t code = byte_at(from) == '\\' ? byte_at(from + 1u) : 0;
            if (code == 'W') {
                from += 2u;
                width = swd_number_in(c, from);
                if (is_digit(from)) {
                    from++;
                    while (is_digit(from)) {
                        SPEND(6);
                        from++;
                    }
                }
            } else if (code == 'A' || code == 'C') {
                if (code == 'A') {                  /* The game goes on with a colour after it. */
                    put(&done, byte_at(from + 2u) - 33u);
                    from += 3u;
                }
                is_coloured = 1;
                put(&done, COLOUR);
                from += 2u;
                for (int i = 0; i < 3; i++) put(&done, brightness(c, byte_at(from++)));
            } else {
                put(&done, byte_at(from++));
            }
            if (byte_at(from)) SPEND(119);
        }
        *EDIT(uint8_t, done) = 0;
        swd_break_lines(c, f, part, to, byte_at(part) == TAB ? width - f->tab : width);
        swd_free(c, part);
        to += swd_text_length(c, to);
        if (is_coloured) {
            put(&to, COLOUR);
            put(&to, f->set_red);
            put(&to, f->set_green);
            put(&to, f->set_blue);
        }
        put(&to, byte_at(text));
        if (!byte_at(text++)) return;
        SPEND(201);
    }
}
PORT(8c0603a0) { lay_out(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]); }

/* ---- the text that moves ---------------------------------------------------------------------------------------------------------- */

/* 0x8C0605A0 */
void swd_begin_scroll(kr_ctx *c, uint32_t at, uint32_t font, const int16_t *box, uint32_t text, uint32_t length) {
    ENTER(0x8c0605a0u);
    FRAME(28);
    struct scroll *s = EDIT(struct scroll, at);
    uint8_t *end = EDIT(uint8_t, text + length), kept = *end;
    *end = 0;
    s->font = font;
    s->x = box[0];
    s->y = box[1];
    s->width = box[2];
    s->height = box[3];
    s->first = s->text = swd_allocate(c, (uint32_t)(3 * (int32_t)length / 2));
    s->indented = 0;
    s->down = box[3];
    lay_out(c, font, box[2], text, s->text);
    *end = kept;
}
PORT(8c0605a0) { swd_begin_scroll(c, c->r[4], c->r[5], kr_port_view(c->r[6], 8), c->r[7], *VIEW(uint32_t, c->r[15])); }

/* 0x8C060640 */
void swd_scroll_again(kr_ctx *c, uint32_t at) {
    ENTER(0x8c060640u);
    struct scroll *s = EDIT(struct scroll, at);
    s->indented = 0;
    s->first = s->text;
    s->down = s->y + s->height;
}
PORT(8c060640) { swd_scroll_again(c, c->r[4]); }

/* 0x8C060660 */
void swd_end_scroll(kr_ctx *c, uint32_t at) {
    ENTER(0x8c060660u);
    FRAME(4);
    swd_free(c, VIEW(struct scroll, at)->text);
}
PORT(8c060660) { swd_end_scroll(c, c->r[4]); }

/* 0x8C060680. When a line has gone out at the top, the next one is the first. */
void swd_draw_scroll(kr_ctx *c, uint32_t at) {
    ENTER(0x8c060680u);
    FRAME(52);
    struct scroll *s = EDIT(struct scroll, at);
    struct font *f = EDIT(struct font, s->font);
    int32_t line = swd_line_height(f);
    *EDIT(float, TEXT_TOP) = 58.0f;
    if (s->first) {
        if (s->down < -line) {
            if (byte_at(s->first) == TAB) s->indented = f->tab;
            uint32_t end = swd_find_byte(c, s->first, NEW_LINE);
            if (end) {
                if (byte_at(end - 1u) == PARAGRAPH) s->indented = s->is_coloured = 0;
                end++;
            }
            s->first = end;
            s->down += line;
            if (kr_read8(c, end) == COLOUR) {       /* also at 0, when that was the last line */
                s->is_coloured = COLOUR;
                s->red = kr_read8(c, end + 1u);
                s->green = kr_read8(c, end + 2u);
                s->blue = kr_read8(c, end + 3u);
            }
        }
        if (s->is_coloured) {
            f->set_red = s->red;
            f->set_green = s->green;
            f->set_blue = s->blue;
        }
        uint32_t first = s->first, end = first;
        for (int32_t y = s->down; end && y < s->height + line; y += line) {
            end = swd_find_byte(c, end, NEW_LINE);
            if (end) {
                end++;
                SPEND(17);
            }
        }
        uint8_t kept = 0;
        if (end) {
            kept = byte_at(end);
            *EDIT(uint8_t, end) = 0;
        }
        if (first) {
            if (s->indented) *EDIT(uint8_t, --first) = TAB;         /* instead of the end of the line before */
            swd_draw_text_at(c, s->font, first, s->x, s->y + s->down);
            if (s->indented) *EDIT(uint8_t, first) = NEW_LINE;
        }
        if (end) *EDIT(uint8_t, end) = kept;
    }
    *EDIT(float, TEXT_TOP) = 0.0f;
}
PORT(8c060680) { swd_draw_scroll(c, c->r[4]); }
void swd_draw_scroll_in_front(kr_ctx *c, uint32_t at) {
    float before = *VIEW(float, NEXT_ON_TOP);
    *EDIT(float, NEXT_ON_TOP) = -4950.0f;
    swd_draw_scroll(c, at);
    *EDIT(float, NEXT_ON_TOP) = before;
}
