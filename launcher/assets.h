/* What is built into the start window. tools/swd_package.py writes it, from play/, data/ and fonts/.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_ASSETS_H
#define SWD_ASSETS_H

#include <stddef.h>
#include <stdint.h>

extern const char swd_version[];                    /* VERSION.txt: "v0.5.1" */
extern const unsigned char swd_font_regular[], swd_font_bold[];
extern const unsigned char swd_banner[];            /* a PNG */
extern const size_t swd_banner_bytes;
extern const char swd_controls[];                   /* play/controls.txt */
extern const uint32_t swd_boot_bytes;               /* the game's boot file, by which the disc is known */
extern const uint8_t swd_boot_sha256[32];

#endif
