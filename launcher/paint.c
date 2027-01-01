/* See paint.h. Shapes are drawn twice as large and made smaller, which smooths their edges. Text is drawn by
 * stb_truetype from Roboto, both of which are in the program (tools/swd_package.py puts them there).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "paint.h"
#include "assets.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

enum { SMOOTH = 2, LINES = 96, LETTERS = 512 };

static SDL_Renderer *to;
static SDL_Texture *shapes;
static float wide, high, unit;                      /* the window in units, and pixels in one */
static stbtt_fontinfo fonts[2];

/* Lines of text that were drawn lately, white, as textures: the same ones come again in each picture. */
static struct line {
    char *text;
    float size;
    bool bold;
    SDL_Texture *image;
    int width, height;
    unsigned used;                                  /* the picture that it was in last */
} lines[LINES];
static struct { struct line *line; float x, y; uint32_t colour; } texts[LINES];
static int text_count;
static unsigned picture;

bool paint_open(SDL_Renderer *renderer, float width, float height, float pixels) {
    to = renderer;
    wide = width;
    high = height;
    unit = pixels;
    if (!stbtt_InitFont(&fonts[0], swd_font_regular, 0) || !stbtt_InitFont(&fonts[1], swd_font_bold, 0)) return false;
    shapes = SDL_CreateTexture(to, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, (int)ceilf(wide * unit) * SMOOTH,
                               (int)ceilf(high * unit) * SMOOTH);
    if (!shapes) return false;
    SDL_SetTextureScaleMode(shapes, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(shapes, SDL_BLENDMODE_NONE);
    return true;
}

static void forget(struct line *l) {
    if (l->image) SDL_DestroyTexture(l->image);
    SDL_free(l->text);
    *l = (struct line){0};
}

void paint_close(void) {
    for (int i = 0; i < LINES; i++) forget(&lines[i]);
    if (shapes) SDL_DestroyTexture(shapes);
    shapes = NULL;
    text_count = 0;
}

void paint_begin(uint32_t background) {
    picture++;
    text_count = 0;
    SDL_SetRenderTarget(to, shapes);
    SDL_SetRenderDrawColor(to, (Uint8)(background >> 16), (Uint8)(background >> 8), (Uint8)background, 255);
    SDL_RenderClear(to);
}

void paint_end(void) {
    SDL_SetRenderTarget(to, NULL);
    SDL_RenderTexture(to, shapes, NULL, NULL);
    for (int i = 0; i < text_count; i++) {
        struct line *l = texts[i].line;
        uint32_t colour = texts[i].colour;
        SDL_FRect at = {texts[i].x, texts[i].y, (float)l->width, (float)l->height};
        SDL_SetTextureColorMod(l->image, (Uint8)(colour >> 16), (Uint8)(colour >> 8), (Uint8)colour);
        SDL_RenderTexture(to, l->image, NULL, &at);
    }
    SDL_RenderPresent(to);
}

/* ---- shapes ----------------------------------------------------------------------------------------------- */

void paint_polygon(const SDL_FPoint *corners, int count, uint32_t colour) {
    SDL_Vertex v[16];
    int order[42], n = 0;
    SDL_FColor c = {(float)(colour >> 16 & 255u) / 255.0f, (float)(colour >> 8 & 255u) / 255.0f, (float)(colour & 255u) / 255.0f, 1.0f};
    if (count < 3 || count > 16) return;
    for (int i = 0; i < count; i++)
        v[i] = (SDL_Vertex){.position = {corners[i].x * unit * SMOOTH, corners[i].y * unit * SMOOTH}, .color = c};
    for (int i = 2; i < count; i++) {
        order[n++] = 0;
        order[n++] = i - 1;
        order[n++] = i;
    }
    SDL_RenderGeometry(to, NULL, v, count, order, n);
}

void paint_line(float x0, float y0, float x1, float y1, float width, uint32_t colour) {
    float dx = x1 - x0, dy = y1 - y0, length = sqrtf(dx * dx + dy * dy);
    if (length <= 0.0f) return;
    dx *= width / (2.0f * length);
    dy *= width / (2.0f * length);
    paint_polygon((const SDL_FPoint[]){{x0 - dy, y0 + dx}, {x0 + dy, y0 - dx}, {x1 + dy, y1 - dx}, {x1 - dy, y1 + dx}}, 4, colour);
}

void paint_ring(float x, float y, float radius, float width, uint32_t colour) {
    enum { STEPS = 40 };
    float inner = radius - width * 0.5f, outer = radius + width * 0.5f;
    for (int i = 0; i < STEPS; i++) {
        float a = (float)i * (6.2831853f / STEPS), b = (float)(i + 1) * (6.2831853f / STEPS);
        paint_polygon((const SDL_FPoint[]){{x + inner * cosf(a), y + inner * sinf(a)}, {x + outer * cosf(a), y + outer * sinf(a)},
                                           {x + outer * cosf(b), y + outer * sinf(b)}, {x + inner * cosf(b), y + inner * sinf(b)}}, 4, colour);
    }
}

void paint_image(SDL_Texture *image, float x, float y, float width, float height) {
    SDL_FRect at = {x * unit * SMOOTH, y * unit * SMOOTH, width * unit * SMOOTH, height * unit * SMOOTH};
    SDL_RenderTexture(to, image, NULL, &at);
}

/* ---- text ------------------------------------------------------------------------------------------------- */

/* The letters of a text as numbers, without what would end a line */
static int letters_of(const char *text, Uint32 *letters) {
    int n = 0;
    for (Uint32 c; n < LETTERS && (c = SDL_StepUTF8(&text, NULL)) != 0;)
        letters[n++] = c < 32u ? ' ' : c;
    return n;
}

static float width_of(const stbtt_fontinfo *font, const Uint32 *letters, int count) {
    int width = 0, advance, side;
    for (int i = 0; i < count; i++) {
        stbtt_GetCodepointHMetrics(font, (int)letters[i], &advance, &side);
        width += advance + (i + 1 < count ? stbtt_GetCodepointKernAdvance(font, (int)letters[i], (int)letters[i + 1]) : 0);
    }
    return (float)width;
}

float paint_text_width(const char *text, float size, bool bold) {
    Uint32 letters[LETTERS];
    return width_of(&fonts[bold], letters, letters_of(text, letters)) * stbtt_ScaleForMappingEmToPixels(&fonts[bold], size);
}

/* A line of text as a picture: how much of each pixel is covered. */
static bool draw_line(struct line *l) {
    const stbtt_fontinfo *font = &fonts[l->bold];
    Uint32 letters[LETTERS];
    int count = letters_of(l->text, letters), up, down, gap;
    float scale = stbtt_ScaleForMappingEmToPixels(font, l->size * unit), x = 1.0f;
    stbtt_GetFontVMetrics(font, &up, &down, &gap);
    int base = (int)ceilf((float)up * scale);
    l->width = (int)ceilf(width_of(font, letters, count) * scale) + 3;
    l->height = base + (int)ceilf((float)-down * scale) + 1;
    uint8_t *covered = calloc((size_t)l->width, (size_t)l->height), *one = NULL;
    size_t room = 0;
    for (int i = 0; covered && i < count; i++) {
        int glyph = stbtt_FindGlyphIndex(font, (int)letters[i]), advance, side, x0, y0, x1, y1;
        float whole = floorf(x), part = x - whole;
        stbtt_GetGlyphHMetrics(font, glyph, &advance, &side);
        stbtt_GetGlyphBitmapBoxSubpixel(font, glyph, scale, scale, part, 0.0f, &x0, &y0, &x1, &y1);
        int w = x1 - x0, h = y1 - y0;
        if (w > 0 && h > 0) {
            if ((size_t)w * (size_t)h > room) {
                free(one);
                room = (size_t)w * (size_t)h;
                one = malloc(room);
                if (!one) break;
            }
            stbtt_MakeGlyphBitmapSubpixel(font, one, w, h, w, scale, scale, part, 0.0f, glyph);
            for (int row = 0; row < h; row++)
                for (int column = 0; column < w; column++) {
                    int at_x = (int)whole + x0 + column, at_y = base + y0 + row;
                    if (at_x < 0 || at_x >= l->width || at_y < 0 || at_y >= l->height) continue;
                    uint8_t *to_pixel = &covered[at_y * l->width + at_x], from = one[row * w + column];
                    *to_pixel = (uint8_t)SDL_max(*to_pixel, from);
                }
        }
        x += (float)advance * scale;
        if (i + 1 < count) x += (float)stbtt_GetCodepointKernAdvance(font, (int)letters[i], (int)letters[i + 1]) * scale;
    }
    free(one);
    SDL_Surface *s = covered ? SDL_CreateSurface(l->width, l->height, SDL_PIXELFORMAT_ARGB8888) : NULL;
    if (s) {
        for (int row = 0; row < l->height; row++) {
            Uint32 *pixels = (Uint32 *)((Uint8 *)s->pixels + row * s->pitch);
            for (int column = 0; column < l->width; column++)
                pixels[column] = (Uint32)covered[row * l->width + column] << 24 | 0xFFFFFFu;
        }
        l->image = SDL_CreateTextureFromSurface(to, s);
        SDL_DestroySurface(s);
    }
    free(covered);
    if (l->image) SDL_SetTextureBlendMode(l->image, SDL_BLENDMODE_BLEND);
    return l->image != NULL;
}

static struct line *line_of(const char *text, float size, bool bold) {
    struct line *oldest = NULL;
    for (int i = 0; i < LINES; i++) {
        struct line *l = &lines[i];
        if (l->text && l->size == size && l->bold == bold && !strcmp(l->text, text)) {
            l->used = picture;
            return l;
        }
        if (l->used != picture && (!oldest || l->used < oldest->used)) oldest = l;
    }
    if (!oldest) return NULL;
    forget(oldest);
    *oldest = (struct line){.text = SDL_strdup(text), .size = size, .bold = bold, .used = picture};
    if (oldest->text && draw_line(oldest)) return oldest;
    forget(oldest);
    return NULL;
}

void paint_text(float x, float y, const char *text, float size, bool bold, uint32_t colour, enum paint_align align) {
    struct line *l = *text && text_count < LINES ? line_of(text, size, bold) : NULL;
    if (!l) return;
    float left = x * unit - 1.0f, width = (float)(l->width - 3);
    if (align == PAINT_CENTRE) left -= width * 0.5f;
    if (align == PAINT_RIGHT) left -= width;
    texts[text_count].line = l;
    texts[text_count].x = roundf(left);
    texts[text_count].y = roundf(y * unit - (float)l->height * 0.5f);
    texts[text_count++].colour = colour;
}

static char *put_utf8(char *to_text, Uint32 letter) { return SDL_UCS4ToUTF8(letter, to_text); }

void paint_text_within(float x, float y, const char *text, float size, bool bold, uint32_t colour, float room) {
    const stbtt_fontinfo *font = &fonts[bold];
    float scale = stbtt_ScaleForMappingEmToPixels(font, size);
    Uint32 letters[LETTERS], shorter[LETTERS + 1];
    int count = letters_of(text, letters), n = count;
    memcpy(shorter, letters, (size_t)count * sizeof *letters);
    for (int keep = count - 1; keep > 0 && width_of(font, shorter, n) * scale > room; keep--) {
        int tail = SDL_max(1, keep / 3), head = keep - tail;
        memcpy(shorter, letters, (size_t)head * sizeof *letters);
        shorter[head] = 0x2026u;                    /* an ellipsis */
        memcpy(shorter + head + 1, letters + count - tail, (size_t)tail * sizeof *letters);
        n = keep + 1;
    }
    char out[4 * (LETTERS + 1) + 1], *end = out;
    for (int i = 0; i < n; i++) end = put_utf8(end, shorter[i]);
    *end = 0;
    paint_text(x, y, out, size, bold, colour, PAINT_LEFT);
}
