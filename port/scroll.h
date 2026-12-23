/* OpenDemolition's port: a long text that moves up the screen (scroll.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_SCROLL_H
#define SWD_SCROLL_H

#include "kr/kr_port.h"

#include <stddef.h>

struct scroll {
    uint32_t font;
    int16_t x, y, width, height;                    /* where one can see it */
    uint32_t text;                                  /* a copy with lines */
    uint32_t first;                                 /* the first of them that can be seen, or 0 once all have gone, */
    int32_t down;                                   /* and how far below the top that is */
    int32_t indented;                               /* this one is, by the font's tab */
    uint8_t red, green, blue, is_coloured;
};
_Static_assert(sizeof(struct scroll) == 32 && offsetof(struct scroll, red) == 28, "a text that moves");
/* So many bytes of a text, which begins below. Paragraphs end with 13. */
void swd_begin_scroll(kr_ctx *c, uint32_t at, uint32_t font, const int16_t *box, uint32_t text, uint32_t length);
void swd_scroll_again(kr_ctx *c, uint32_t at);      /* from its beginning */
void swd_end_scroll(kr_ctx *c, uint32_t at);
void swd_draw_scroll(kr_ctx *c, uint32_t at);       /* The caller moves it: `down`. */
void swd_draw_scroll_in_front(kr_ctx *c, uint32_t at);                  /* of everything else */

#endif
