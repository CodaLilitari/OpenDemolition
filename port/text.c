/* OpenDemolition's port: text.
 *
 * A font is a texture with its letters and a file that says for each where it is, how large, and how
 * far it is to the next. A letter is a sprite of the tile accelerator: a rectangle with one colour for
 * all, which is in the header before it. So a text is sent among what can be seen through, and always
 * on top of what was sent before. Bytes from 1 to 20 in a text are not letters but do something.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "frame.h"
#include "match.h"
#include "text.h"

enum { LEFT = 0, RIGHT = 1, MIDDLE = 2 };           /* align: what of a line is at its place */

enum {
    COLOUR = 1,                                     /* and three bytes */
    FORWARD, DOWN,                                  /* and how many pixels */
    ACROSS,                                         /* a line, and how long */
    BACK_HALF, BACK,                                /* by the width of what follows */
    TO_X, TO_Y,                                     /* and how far from the beginning */
    TAB, NEW_LINE, LINE_UP,
    BEGIN_LINES_HERE, BEGIN_LINES_THERE,            /* and there is where the text began */
    LINE_WIDTH,                                     /* and it, in two bytes */
    ALIGN_LEFT, ALIGN_RIGHT, ALIGN_MIDDLE,
    TAB_WIDTH,                                      /* and it */
    BEGIN_LINE,
    UPRIGHT                                         /* a line, and how many lines of text long */
};
#define BYTES_AFTER   0x8C0E557Cu                   /* uint8_t[32]: how many of the bytes behind each of these belong to it */

#define FACE          OF_FONTS                      /* struct description: for fonts of no known kind, and for lines */
#define IN_FRONT      5120.0f

static uint8_t byte_at(uint32_t at) { return *VIEW(uint8_t, at); }
static const struct letter *letter_of(const struct font *f, uint32_t byte) {
    const struct font_file *file = VIEW(struct font_file, f->file);
    return VIEW(struct letter, f->file + offsetof(struct font_file, letter) + 5u * (byte - file->first));
}

/* ---- how wide it is ----------------------------------------------------------------------------------------- */

/* The last letter counts up to where it really ends. */
static uint32_t width_of(const struct font *f, uint32_t advanced, const struct letter *last) {
    if (last) advanced = advanced - last->advance + (uint32_t)last->bearing + last->width;
    return f->flags & IN_PAIRS ? advanced >> 1 : advanced;
}

/* 0x8C056100: of what comes before anything but letters and colours */
uint32_t swd_width_ahead(kr_ctx *c, const struct font *f, uint32_t text) {
    ENTER(0x8c056100u);
    if (!text) return 0;
    uint8_t first = VIEW(struct font_file, f->file)->first;
    const struct letter *last = NULL;
    uint32_t advanced = 0;
    for (uint8_t byte = byte_at(text++); byte;) {
        if (byte >= first) {
            last = letter_of(f, byte);
            advanced += last->advance;
        } else {
            if (byte != COLOUR) break;
            text += 3u;
        }
        if ((byte = byte_at(text++)) != 0) SPEND(23);
    }
    return width_of(f, advanced, last);
}
PORT(8c056100) { c->r[0] = swd_width_ahead(c, VIEW(struct font, c->r[4]), c->r[5]); }

/* 0x8C056020: of the whole first line */
uint32_t swd_line_width(kr_ctx *c, const struct font *f, uint32_t text) {
    ENTER(0x8c056020u);
    if (!text) return 0;
    uint8_t first = VIEW(struct font_file, f->file)->first;
    const struct letter *last = NULL;
    uint32_t advanced = 0;
    for (uint8_t byte = byte_at(text++); byte;) {
        if (byte >= first) {
            last = letter_of(f, byte);
            advanced += last->advance;
        } else {
            if (byte == NEW_LINE) break;
            text += byte_at(BYTES_AFTER + byte);
        }
        if ((byte = byte_at(text++)) != 0) SPEND(25);
    }
    return width_of(f, advanced, last);
}
PORT(8c056020) { c->r[0] = swd_line_width(c, VIEW(struct font, c->r[4]), c->r[5]); }

int32_t swd_last_line_width(const struct font *f, uint32_t text, int32_t *behind) {
    uint8_t first = VIEW(struct font_file, f->file)->first;
    int32_t all = 0, after = 0;
    int has_comma = 0;
    for (uint8_t byte; (byte = byte_at(text)) != 0; text++) {
        if (byte == NEW_LINE) {
            all = after = has_comma = 0;
        } else if (byte < first) {
            text += byte_at(BYTES_AFTER + byte);
        } else {
            int32_t advance = letter_of(f, byte)->advance;
            all += advance;
            after += advance;
            if (byte == ',') after = 0, has_comma = 1;
        }
    }
    int pairs = (f->flags & IN_PAIRS) != 0;
    *behind = has_comma ? after >> pairs : 0;
    return all >> pairs;
}

/* 0x8C0561A0: breaks a text into lines of a width. Returns how many it became. */
uint32_t swd_break_lines(kr_ctx *c, const struct font *f, uint32_t text, uint32_t result, int32_t width) {
    ENTER(0x8c0561a0u);
    if (f->flags & IN_PAIRS) width += width;
    uint32_t lines = 1, space = 0, after_space = 0;
    int32_t x = 0;
    for (uint8_t byte = byte_at(text++); byte;) {
        if (byte < 32) {
            *EDIT(uint8_t, result++) = byte;
            if (byte == NEW_LINE) {
                lines++;
                x = 0;
            } else {
                for (uint8_t left = byte_at(BYTES_AFTER + byte), first = left; left; left--) {
                    if (left != first) SPEND(8);
                    *EDIT(uint8_t, result++) = byte_at(text++);
                }
            }
        } else {
            if (byte == ' ') {
                space = result;
                after_space = text;
            }
            x += letter_of(f, byte)->advance;
            if (x > width) {                        /* It breaks at the last space, or right here if there was none. */
                text--;
                if (space) {
                    text = after_space;
                    result = space;
                    space = 0;
                }
                lines++;
                for (uint8_t next; (next = byte_at(text)) != 0; text++) {
                    SPEND(7);
                    if (next != ' ') break;
                }
                byte = NEW_LINE;
                x = 0;
            }
            *EDIT(uint8_t, result++) = byte;
        }
        if ((byte = byte_at(text++)) != 0) SPEND(89);
    }
    *EDIT(uint8_t, result) = 0;
    return lines;
}
PORT(8c0561a0) { c->r[0] = swd_break_lines(c, VIEW(struct font, c->r[4]), c->r[5], c->r[6], (int32_t)c->r[7]); }

/* ---- letters and lines ---------------------------------------------------------------------------------------- */

/* 0x8C0562A0: two floats as the upper halves of their bits, which is enough for a place on a texture */
static uint32_t halves(kr_ctx *c, float u, float v) {
    ENTER(0x8c0562a0u);
    return (kr_f_bits(u) & 0xFFFF0000u) | kr_f_bits(v) >> 16;
}
PORT(8c0562a0) { c->r[0] = halves(c, kr_f(c, 4), kr_f(c, 5)); }

/* A sprite: its corners from the upper left on clockwise, and the places of three of them on the texture. It fills
 * both store queues, but not always the first one first. */
struct sprite { uint32_t control; vector a, b; float c_x; };
struct sprite_rest { float c_y, c_depth, d_x, d_y; uint32_t unused, a, b, c; };
#define A_PIXEL_LESS 0.4f                           /* is left out to the right and below */

/* 0x8C0562C0: a letter's sprite but for its first word. One that lies above the top is not made, so that what the
 * queues had before is sent once more. */
struct patch { float u, v, width, height; };        /* of a texture, from 0 to 255 */
static void make_letter(kr_ctx *c, uint32_t queue, struct patch p, float x, float y, float width, float height) {
    ENTER(0x8c0562c0u);
    FRAME(28);
    p = (struct patch){p.u * 0.003921569f, p.v * 0.003921569f, p.width * 0.003921569f, p.height * 0.003921569f};
    float top = *VIEW(float, TEXT_TOP);
    if (top > 0.0f && top > y) {
        if (top > y + height) return;
        float hidden = (top - y) / height;
        y = top;
        height *= 1.0f - hidden;
        p.v = hidden * p.height + p.v;
        p.height *= 1.0f - hidden;
    }
    float right = x + width - A_PIXEL_LESS, bottom = y + height - A_PIXEL_LESS;
    float depth = *VIEW(float, NEXT_ON_TOP) + IN_FRONT;
    struct sprite *s = QUEUE(struct sprite, queue);
    s->a = (vector){x, y, depth};
    s->b = (vector){right, y, depth};
    s->c_x = right;
    *QUEUE(struct sprite_rest, queue + 32u) = (struct sprite_rest){
        .c_y = bottom, .c_depth = depth, .d_x = x, .d_y = bottom,
        .a = halves(c, p.u, p.v), .b = halves(c, p.u + p.width, p.v), .c = halves(c, p.u + p.width, p.v + p.height),
    };
}
PORT(8c0562c0) {
    struct patch p = {(float)(int32_t)c->r[5], (float)(int32_t)c->r[6], (float)(int32_t)c->r[7],
                      (float)*VIEW(int32_t, c->r[15])};
    make_letter(c, c->r[4], p, kr_f(c, 4), kr_f(c, 5), kr_f(c, 6), kr_f(c, 7));
}

/* A line, one pixel thick. Returns the next queue. */
static uint32_t send_rule(kr_ctx *c, uint32_t queue, uint32_t colour, float x, float y, float right, float bottom) {
    memcpy(QUEUE(struct vertex, queue), VIEW(struct vertex, HEADER_OF(PLAIN_LIGHT)), 32);
    SEND(queue);
    queue += 32u;
    for (int i = 0; i < 4; i++, queue += 32u) {
        struct vertex *v = QUEUE(struct vertex, queue);
        v->control = i == 3 ? LAST_VERTEX : VERTEX;
        v->x = i & 1 ? right : x;
        v->y = i & 2 ? bottom : y;
        v->depth = *VIEW(float, NEXT_ON_TOP) + IN_FRONT;
        v->colour = colour;
        SEND(queue);
    }
    return queue;
}
/* 0x8C056500 */
static uint32_t send_across(kr_ctx *c, uint32_t queue, uint32_t colour, float x, float y, float length) {
    ENTER(0x8c056500u);
    return send_rule(c, queue, colour, x, y, length + x, 1.0f + y);
}
PORT(8c056500) {
    uint32_t *queue = EDIT(uint32_t, c->r[5]);
    *queue = send_across(c, *queue, c->r[4], kr_f(c, 4), kr_f(c, 5), kr_f(c, 6));
}
/* 0x8C0565E0 */
static uint32_t send_upright(kr_ctx *c, uint32_t queue, uint32_t colour, float x, float y, float length) {
    ENTER(0x8c0565e0u);
    return send_rule(c, queue, colour, x, y, 1.0f + x, length + y);
}
PORT(8c0565e0) {
    uint32_t *queue = EDIT(uint32_t, c->r[5]);
    *queue = send_upright(c, *queue, c->r[4], kr_f(c, 4), kr_f(c, 5), kr_f(c, 6));
}

/* ---- a text ------------------------------------------------------------------------------------------------------ */

struct pen {
    int32_t x, y;
    int32_t left, line_width;                       /* where lines begin, and how long they are if they are not aligned left */
    int32_t tab;
    uint8_t align;
};

/* To the beginning of a line that `rest` is */
static void begin_line(kr_ctx *c, const struct font *f, struct pen *p, uint32_t rest) {
    if (p->align == LEFT) {
        p->x = p->left;
    } else if (p->align == RIGHT) {
        int32_t width = (int32_t)swd_width_ahead(c, f, rest);
        p->x = p->left + p->line_width - (f->flags & IN_PAIRS ? width + width : width);
    } else if (p->align == MIDDLE) {
        float free = (float)(p->line_width - (int32_t)swd_width_ahead(c, f, rest));
        p->x = whole(f->flags & IN_PAIRS ? (float)p->left + free : free * 0.5f + (float)p->left);
    }
}

/* The colour that the game has set, as a sprite's header has it */
static float part(uint8_t set) {
    float part = (float)set * 0.003921569f;
    return part + part > 1.0f ? 1.0f : part + part;
}
static void take_colour(struct font *f, argb *face, int alpha_too) {
    if (alpha_too) face->a = part(f->set_alpha);
    face->r = part(f->set_red);
    face->g = part(f->set_green);
    face->b = part(f->set_blue);
    f->alpha = (uint8_t)whole(face->a * 255.5f);
    f->red = (uint8_t)whole(face->r * 255.5f);
    f->green = (uint8_t)whole(face->g * 255.5f);
    f->blue = (uint8_t)whole(face->b * 255.5f);
}

static uint32_t send_font_header(kr_ctx *c, uint32_t queue, const struct font *f, const struct header *header) {
    struct font *to = QUEUE(struct font, queue);
    memcpy(to, f, 32);
    to->header = *header;
    SEND(queue);
    return queue + 32u;
}

/* 0x8C056760: with places in pixels */
static void draw_text(kr_ctx *c, uint32_t font, uint32_t text, int32_t x, int32_t y) {
    ENTER(0x8c056760u);
    FRAME(124);
    struct font *f = EDIT(struct font, font);
    const struct font_file *file = VIEW(struct font_file, f->file);
    int in_pairs = f->flags & IN_PAIRS;
    struct pen p = {.x = x, .y = y, .left = x, .tab = in_pairs ? f->tab + f->tab : f->tab, .align = f->align};

    uint32_t kind = f->kind & ~1u, description = kind == 0x42 ? OF_FONTS + 3 * 192u : kind == 0 ? OF_FONTS + 192u :
                    kind == 0x22 || kind == 0x62 ? OF_FONTS + 2 * 192u : FACE;
    struct description *d = EDIT(struct description, description);
    begin_line(c, f, &p, text);
    d->set = 0x80000u;
    d->palette = *VIEW(int32_t, GREYS) >> 4;
    d->texture = font + offsetof(struct font, texture);
    take_colour(f, &d->face, 1);
    swd_describe(c, description);
    d->header.words[3] |= 0x01E00000u;
    if (IN_MENUS) d->header.words[1] = (d->header.words[1] & 0x1FFFFFFFu) | 0xC0000000u;

    uint32_t queue = swd_open_queue(c, LATE);
    struct font *opening = QUEUE(struct font, queue);
    memset(opening, 0xFF, 32);
    opening->header = d->header;
    memcpy(&opening->blue, &f->blue, 4);
    SEND(queue);
    queue += 32u;

    for (uint32_t byte = byte_at(text++); byte;) {
        if (byte >= file->first && (byte = (uint8_t)(byte - file->first)) < file->letters) {
            const struct letter *l = &file->letter[byte];
            int halved = (uint32_t)(int32_t)f->width > 256u;                    /* a place on a texture has 256 steps */
            struct patch patch = {l->u, l->v, (float)(halved ? l->width >> 1 : l->width),
                                  (float)(halved ? file->height >> 1 : file->height)};
            QUEUE(struct sprite, queue)->control = LAST_VERTEX;
            make_letter(c, queue, patch, (float)(l->bearing + p.x), (float)p.y, l->width, file->height);
            SEND(queue);
            SEND(queue + 32u);
            queue += 64u;
            p.x += l->advance;
        } else switch (byte) {
        case COLOUR:
            f->set_red = byte_at(text);
            f->set_green = byte_at(text + 1u);
            f->set_blue = byte_at(text + 2u);
            take_colour(f, &d->face, 0);
            queue = send_font_header(c, queue, f, &d->header);
            text += 3u;
            break;
        case FORWARD:
            p.x += byte_at(text++) << (in_pairs ? 1 : 0);
            break;
        case DOWN:
            p.y += byte_at(text++) << (in_pairs ? 1 : 0);
            break;
        case ACROSS:
        case UPRIGHT: {
            uint32_t colour = swd_pack(c, &VIEW(struct description, FACE)->face);       /* of the last text of no known kind */
            uint8_t length = byte_at(text++);
            queue = byte == ACROSS ? send_across(c, queue, colour, (float)p.x, (float)p.y, (float)(length + length))
                                   : send_upright(c, queue, colour, (float)p.x, (float)p.y, (float)(length * file->line));
            queue = send_font_header(c, queue, f, &f->header);
            break;
        }
        case BACK_HALF: {
            float width = (float)(int32_t)swd_width_ahead(c, f, text);
            p.x = whole((float)p.x - (in_pairs ? width : 0.5f * width));
            break;
        }
        case BACK: {
            int32_t width = (int32_t)swd_width_ahead(c, f, text);
            p.x -= in_pairs ? width + width : width;
            break;
        }
        case TO_X:
            p.x = p.left + (byte_at(text++) << (in_pairs ? 1 : 0));
            break;
        case TO_Y:
            p.y = y + (byte_at(text++) << (in_pairs ? 1 : 0));
            break;
        case TAB:                                   /* The next one is counted from here, */
            p.x = swd_quotient(c, p.x - p.left + p.tab, p.tab) * p.tab + p.left;
            p.left = p.x;                           /* because lines begin here now, as the next but one has it. */
            break;
        case NEW_LINE:
            p.y += file->line;
            begin_line(c, f, &p, text);
            break;
        case LINE_UP:
            p.y -= file->line;
            break;
        case BEGIN_LINES_HERE:
            p.left = p.x;
            break;
        case BEGIN_LINES_THERE:
            SPEND(135);
            p.left = p.x = x;
            break;
        case LINE_WIDTH:
            p.line_width = byte_at(text) | byte_at(text + 1u) << 8;
            text += 2u;
            break;
        case ALIGN_LEFT:
            p.align = LEFT;
            break;
        case ALIGN_RIGHT:
        case ALIGN_MIDDLE:
            p.align = byte == ALIGN_RIGHT ? RIGHT : MIDDLE;
            begin_line(c, f, &p, text);
            break;
        case TAB_WIDTH:
            p.tab = byte_at(text++);
            break;
        case BEGIN_LINE:
            begin_line(c, f, &p, text);
            break;
        default:
            kr_trapa(c, 0u, 0x8C057120u);
        }
        if ((byte = byte_at(text++)) != 0) SPEND(857);
    }
    if (swd_keep(c, *VIEW(uint32_t, LATE), queue, *VIEW(float, NEXT_ON_TOP) + IN_FRONT)) swd_close_queue(LATE, queue);
    *EDIT(float, NEXT_ON_TOP) += 0.1f;
}
PORT(8c056760) { draw_text(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* 0x8C057600 and 0x8C057660: with places as the font counts them */
void swd_draw_text_at(kr_ctx *c, uint32_t font, uint32_t text, int32_t x, int32_t y) {
    ENTER(0x8c057600u);
    FRAME(4);
    if (VIEW(struct font, font)->flags & IN_PAIRS) {
        x += x;
        y += y;
    }
    draw_text(c, font, text, x, y);
}
PORT(8c057600) { swd_draw_text_at(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }
PORT(8c057660) { swd_draw_text_at(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* 0x8C057380: in a player's window, if there is one */
void swd_draw_text_in_window(kr_ctx *c, uint32_t font, uint32_t text, int32_t x, int32_t y) {
    ENTER(0x8c057380u);
    FRAME(4);
    if (VIEW(struct font, font)->flags & IN_PAIRS) {
        x += x;
        y += y;
    }
    if (IN_MENUS) {
        const spot *corner = &VIEW(struct window, WINDOW)->corner;
        x = whole((float)x + corner->x);
        y = whole((float)y + corner->y);
    }
    draw_text(c, font, text, x, y);
}
PORT(8c057380) { swd_draw_text_in_window(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]); }

/* 0x8C0573E0: in a box, aligned in both directions, with a shadow if it is wanted */
enum { IN_BOX_BOTTOM = 4, IN_BOX_MIDDLE = 8, SHADOW = 64 };     /* and how far away it is in the next two times four bits */
void swd_draw_text_in_box(kr_ctx *c, uint32_t font, uint32_t text, const int16_t *box, uint32_t how) {
    ENTER(0x8c0573e0u);
    FRAME(32);
    struct font *f = EDIT(struct font, font);
    int32_t x = box[0], y = box[1];
    if ((how & 3u) == RIGHT) x += box[2] - (int32_t)swd_line_width(c, f, text);
    if ((how & 3u) == MIDDLE) x += (box[2] - (int32_t)swd_line_width(c, f, text)) / 2;
    uint8_t height = VIEW(struct font_file, f->file)->height;
    int32_t free = box[3] - (f->flags & IN_PAIRS ? height >> 1 : height);
    if ((how & 12u) == IN_BOX_BOTTOM) y += free;
    if ((how & 12u) == IN_BOX_MIDDLE) y += free / 2;
    if (how & SHADOW) {
        uint8_t colour[4];
        memcpy(colour, &f->set_red, 4);
        f->set_red = f->set_green = f->set_blue = 0;
        swd_draw_text_in_window(c, font, text, (int32_t)(how >> 8 & 15u) + x, (int32_t)(how >> 12 & 15u) + y);
        memcpy(&f->set_red, colour, 4);
        *EDIT(float, NEXT_ON_TOP) += 2.0f;
    }
    swd_draw_text_in_window(c, font, text, x, y);
}
PORT(8c0573e0) { swd_draw_text_in_box(c, c->r[4], c->r[5], kr_port_view(c->r[6], 8), c->r[7]); }
/* 0x8C0576A0 only passes this on. The native Online menu stands in front of this one, and writes a line of its own when the main
 * menu calls it (native/swd_online.c, page_main.c). */
void swd_write(kr_ctx *c, uint32_t font, uint32_t text, const int16_t *box, uint32_t how) {
    ENTER(0x8c0576a0u);
    FRAME(4);
    swd_draw_text_in_box(c, font, text, box, how);
}
PORT(8c0576a0) { swd_write(c, c->r[4], c->r[5], kr_port_view(c->r[6], 8), c->r[7]); }

/* 0x8C055D40 */
void swd_set_opacity(kr_ctx *c, uint32_t font, uint32_t alpha) {
    ENTER(0x8c055d40u);
    EDIT(struct font, font)->set_alpha = (uint8_t)alpha;
}
PORT(8c055d40) { swd_set_opacity(c, c->r[4], c->r[5]); }

/* ---- fonts ---------------------------------------------------------------------------------------------------------- */

/* 0x8C055DE0: a font from a file, which stays in memory */
uint32_t swd_make_font(kr_ctx *c, uint32_t file, uint32_t kind) {
    ENTER(0x8c055de0u);
    FRAME(40);
    uint32_t font = swd_allocate(c, sizeof(struct font)), chunk = file + VIEW(struct font_file, file)->texture;
    struct font *f = EDIT(struct font, font);
    f->file = file;
    f->width = *VIEW(int16_t, chunk + 12u);
    f->height = *VIEW(int16_t, chunk + 14u);
    f->set_red = f->set_green = f->set_blue = 128;
    f->set_alpha = 255;
    f->tab = 64;
    f->align = LEFT;
    f->flags = 0;
    f->kind = kind;
    swd_first_picture_in(c, chunk, IN_FRAME(0));
    struct picture_in_file p = *VIEW(struct picture_in_file, IN_FRAME(0));
    uint32_t texture = font + (uint32_t)offsetof(struct font, texture);
    ON_STACK(4) swd_load_texture(c, texture, p.pixels, p.kind, p.width, p.height);
    struct description *face = EDIT(struct description, FACE);
    face->set = 0x80000u;                           /* only the palette and the texture */
    face->palette = *VIEW(int32_t, GREYS) >> 4;
    face->texture = texture;
    swd_describe(c, FACE);
    face->header.words[3] |= 0x1E00000u;            /* the last of all palettes */
    swd_make_header(c, STRIPS, FACE);
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(7);
        *EDIT(uint32_t, font + 4u * i) = *VIEW(uint32_t, VIEW(struct strips, STRIPS)->header + 4u * i);
    }
    return font;
}
PORT(8c055de0) { c->r[0] = swd_make_font(c, c->r[4], c->r[5]); }

/* 0x8C055EE0 and 0x8C055F00: without its file, and with it */
void swd_free_font_only(kr_ctx *c, uint32_t font) {
    ENTER(0x8c055ee0u);
    FRAME(8);
    swd_free_texture(c, font + (uint32_t)offsetof(struct font, texture));
    swd_free(c, font);
}
void swd_free_font(kr_ctx *c, uint32_t font) {
    ENTER(0x8c055f00u);
    FRAME(8);
    swd_free(c, VIEW(struct font, font)->file);
    swd_free_font_only(c, font);
}
PORT(8c055ee0) { swd_free_font_only(c, c->r[4]); }
PORT(8c055f00) { swd_free_font(c, c->r[4]); }

/* 0x8C055D60 */
void swd_double_font(kr_ctx *c, uint32_t font) {
    ENTER(0x8c055d60u);
    struct font *f = EDIT(struct font, font);
    struct font_file *file = EDIT(struct font_file, f->file);
    file->height = (uint8_t)(file->height * 2);
    file->line = (uint8_t)(file->line * 2);
    f->width = (int16_t)(f->width * 2);
    f->height = (int16_t)(f->height * 2);
    for (uint32_t i = 0; i < file->letters; i++) {
        if (i) SPEND(19);
        struct letter *l = EDIT(struct letter, f->file + (uint32_t)offsetof(struct font_file, letter) + 5u * i);
        l->bearing = (int8_t)(l->bearing * 2);
        l->advance = (uint8_t)(l->advance * 2);
        l->width = (uint8_t)(l->width * 2);
    }
}
PORT(8c055d60) { swd_double_font(c, c->r[4]); }

/* ---- a message that is typed letter by letter ------------------------------------------------------------------ */

#define TEXT offsetof(struct message, text)

/* 0x8C0576C0 */
void swd_begin_message(kr_ctx *c, uint32_t at, uint32_t text, int32_t x, int32_t y, uint32_t flags) {
    ENTER(0x8c0576c0u);
    FRAME(20);
    swd_copy_text(c, at + TEXT, text);
    struct message *m = EDIT(struct message, at);
    m->typed = 0;
    m->left = 512;
    m->x = (int16_t)x;
    m->y = (int16_t)y;
    m->flags = (uint8_t)flags;
}
PORT(8c0576c0) { swd_begin_message(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], *VIEW(uint32_t, c->r[15])); }

/* 0x8C057700: shows it as far as it is typed, with a blinking cursor. Returns 0 once it is over. */
uint32_t swd_show_message(kr_ctx *c, uint32_t at, uint32_t font, int32_t time) {
    ENTER(0x8c057700u);
    FRAME(60);
    struct message *m = EDIT(struct message, at);
    if (!m->left) return 0;
    const spot *corner = &VIEW(struct window, WINDOW)->corner;
    int32_t x = whole(m->flags & ON_SCREEN ? (float)m->x : corner->x + (float)m->x);
    int32_t y = whole(m->flags & ON_SCREEN ? (float)m->y : corner->y + (float)m->y);
    uint32_t cursor = at + TEXT + (uint32_t)(int32_t)(int16_t)(m->typed / 4), line = at + TEXT;
    uint8_t hidden[2] = {byte_at(cursor), byte_at(cursor + 1u)};
    struct font *f = EDIT(struct font, font);
    if (!(m->flags & NO_FADING)) {
        int32_t left = m->left;
        m->left = (int16_t)(left - time > 0 ? left - time : 0);
        f->set_red = f->set_green = f->set_blue = 255;
        f->set_alpha = (uint8_t)(128 > left + left ? left + left : 128);
    }
    uint8_t sign = m->typed & 2 ? '_' : 0;
    while (m->flags & CENTRED) {
        uint32_t end = swd_find_byte(c, line, NEW_LINE);
        if (!end) break;
        int32_t middle = x - (int32_t)swd_width_ahead(c, f, line) / 2;
        *EDIT(uint8_t, end) = 0;
        int last = (int32_t)(end - cursor) > 0;
        if (last) {
            *EDIT(uint8_t, cursor) = sign;
            *EDIT(uint8_t, cursor + 1u) = 0;
        }
        swd_draw_text_at(c, font, line, middle, y);
        *EDIT(uint8_t, end) = NEW_LINE;
        if (last) goto shown;
        line = end + 1u;
        y += VIEW(struct font_file, f->file)->line;
        SPEND(47);
    }
    if (m->flags & CENTRED) x -= (int32_t)swd_width_ahead(c, f, line) / 2;
    *EDIT(uint8_t, cursor) = sign;
    *EDIT(uint8_t, cursor + 1u) = 0;
    swd_draw_text_at(c, font, line, x, y);
shown:
    *EDIT(uint8_t, cursor) = hidden[0];
    *EDIT(uint8_t, cursor + 1u) = hidden[1];
    m->typed = (int16_t)(972 > m->typed + time ? m->typed + time : 972);
    return 1;
}
PORT(8c057700) { c->r[0] = swd_show_message(c, c->r[4], c->r[5], (int32_t)c->r[7]); }
