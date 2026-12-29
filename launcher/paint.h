/* What the start window is drawn with: shapes and text on an SDL renderer, in units that a window shows larger or smaller.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_PAINT_H
#define SWD_PAINT_H

#include <SDL3/SDL.h>

#include <stdbool.h>
#include <stdint.h>

/* Colours are 0xRRGGBB. */
enum paint_align { PAINT_LEFT, PAINT_CENTRE, PAINT_RIGHT };

/* `pixels`: how many of them a unit has. False if there is no memory or no texture that large. */
bool paint_open(SDL_Renderer *renderer, float width, float height, float pixels);
void paint_close(void);

/* A picture is made anew each time. Shapes come out below all text, whatever the order. */
void paint_begin(uint32_t background);
void paint_end(void);

void paint_polygon(const SDL_FPoint *corners, int count, uint32_t colour);      /* convex */
void paint_line(float x0, float y0, float x1, float y1, float width, uint32_t colour);
void paint_ring(float x, float y, float radius, float width, uint32_t colour);
void paint_image(SDL_Texture *image, float x, float y, float width, float height);

/* Text, UTF-8, in letters `size` units high; `y` is the middle of the line. */
void paint_text(float x, float y, const char *text, float size, bool bold, uint32_t colour, enum paint_align align);
float paint_text_width(const char *text, float size, bool bold);
/* The same, with the middle of the text left out if it is wider than `room`: the end of a file's name says what it is. */
void paint_text_within(float x, float y, const char *text, float size, bool bold, uint32_t colour, float room);

#endif
