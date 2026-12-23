/* OpenDemolition's port: what the game takes from the C library that it was linked with: texts, bytes, and two functions of numbers.
 *
 * All of these work on the game's memory and do what C says, except that the remainder and the logarithm are only as exact as the
 * library's: the game works out sizes and places with them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define ERROR_NUMBER 0x8C1B40E8u                    /* errno */
enum { TOO_LARGE = 1100, NOT_A_NUMBER = 1101 };

static uint8_t byte_at(uint32_t text) { return *VIEW(uint8_t, text); }
static void put(uint32_t at, uint8_t byte) { *EDIT(uint8_t, at) = byte; }

/* ---- texts ------------------------------------------------------------------------------------------------------------------ */

uint32_t swd_text_length(kr_ctx *c, uint32_t text) {
    ENTER(0x8c0cd52cu);
    uint32_t length = 0;
    for (; byte_at(text + length); length++) SPEND(4);
    return length;
}
PORT(8c0cd52c) { c->r[0] = swd_text_length(c, c->r[4]); }

uint32_t swd_find_byte(kr_ctx *c, uint32_t text, uint8_t byte) {
    ENTER(0x8c0cd4e8u);
    for (;; text++) {
        uint8_t here = byte_at(text);
        if (here == byte) return text;
        SPEND(8);
        if (!here) return 0;
    }
}
PORT(8c0cd4e8) { c->r[0] = swd_find_byte(c, c->r[4], (uint8_t)c->r[5]); }

uint32_t swd_find_last_byte(kr_ctx *c, uint32_t text, uint8_t byte) {
    ENTER(0x8c0cd5ecu);
    for (uint32_t at = text + swd_text_length(c, text) + 1u; at-- > text;)
        if (byte_at(at) == byte) return at;
    return 0;
}
PORT(8c0cd5ec) { c->r[0] = swd_find_last_byte(c, c->r[4], (uint8_t)c->r[5]); }

void swd_copy_text(kr_ctx *c, uint32_t to, uint32_t from) {
    ENTER(0x8c0cd518u);
    uint8_t byte;
    do put(to++, byte = byte_at(from++));
    while (byte);
}
PORT(8c0cd518) {
    uint32_t to = c->r[4];
    swd_copy_text(c, to, c->r[5]);
    c->r[0] = to;
}

/* What is left of the room is filled with zeros. A text that is as long as that has no end there. */
void swd_copy_some_text(kr_ctx *c, uint32_t to, uint32_t from, uint32_t room) {
    ENTER(0x8c0cd57cu);
    int ended = 0;
    for (uint32_t i = 0; i < room; i++) {
        ended = ended || !byte_at(from + i);
        put(to + i, ended ? 0 : byte_at(from + i));
    }
}
PORT(8c0cd57c) {
    uint32_t to = c->r[4];
    swd_copy_some_text(c, to, c->r[5], c->r[6]);
    c->r[0] = to;
}

void swd_append(kr_ctx *c, uint32_t text, uint32_t more) {
    ENTER(0x8c0cd4c8u);
    while (byte_at(text)) text++;
    uint8_t byte;
    do put(text++, byte = byte_at(more++));
    while (byte);
}
PORT(8c0cd4c8) {
    uint32_t text = c->r[4];
    swd_append(c, text, c->r[5]);
    c->r[0] = text;
}

/* Below 0 if the first one comes before the other, above 0 if it comes after it */
static int32_t compare(uint32_t a, uint32_t b, uint32_t most, int are_texts) {
    for (uint32_t i = 0; i < most; i++) {
        int32_t difference = byte_at(a + i) - byte_at(b + i);
        if (difference || (are_texts && !byte_at(a + i))) return difference;
    }
    return 0;
}
static int32_t compare_texts(kr_ctx *c, uint32_t a, uint32_t b) {
    ENTER(0x8c0cd504u);
    return compare(a, b, UINT32_MAX, 1);
}
static int32_t compare_some_text(kr_ctx *c, uint32_t a, uint32_t b, uint32_t most) {
    ENTER(0x8c0cd53cu);
    return compare(a, b, most, 1);
}
static int32_t compare_bytes(kr_ctx *c, uint32_t a, uint32_t b, uint32_t bytes) {
    ENTER(0x8c0cd2e0u);
    return compare(a, b, bytes, 0);
}
int swd_same_text(kr_ctx *c, uint32_t a, uint32_t b) { return !compare_texts(c, a, b); }
int swd_same_beginning(kr_ctx *c, uint32_t a, uint32_t b, uint32_t most) { return !compare_some_text(c, a, b, most); }
int swd_same_bytes(kr_ctx *c, uint32_t a, uint32_t b, uint32_t bytes) { return !compare_bytes(c, a, b, bytes); }
PORT(8c0cd504) { c->r[0] = (uint32_t)compare_texts(c, c->r[4], c->r[5]); }
PORT(8c0cd53c) { c->r[0] = (uint32_t)compare_some_text(c, c->r[4], c->r[5], c->r[6]); }
PORT(8c0cd2e0) { c->r[0] = (uint32_t)compare_bytes(c, c->r[4], c->r[5], c->r[6]); }

uint8_t swd_capital(kr_ctx *c, uint8_t letter) {
    ENTER(0x8c0cd8f0u);
    return letter >= 'a' && letter <= 'z' ? (uint8_t)(letter - 32) : letter;
}
PORT(8c0cd8f0) {
    uint32_t letter = c->r[4];
    c->r[0] = letter < 128 ? swd_capital(c, (uint8_t)letter) : letter;
}

/* ---- numbers in texts --------------------------------------------------------------------------------------------------------- */

int32_t swd_number_in(kr_ctx *c, uint32_t text) {
    ENTER(0x8c0cd080u);
    while (byte_at(text) == ' ' || (byte_at(text) >= '\t' && byte_at(text) <= '\r')) text++;
    int below = byte_at(text) == '-';
    if (below || byte_at(text) == '+') text++;
    int64_t number = 0, most = below ? 0x80000000ll : 0x7FFFFFFFll;
    for (uint8_t digit; (digit = (uint8_t)(byte_at(text) - '0')) < 10; text++) {
        number = number * 10 + digit;
        if (number > most) {
            *EDIT(int32_t, ERROR_NUMBER) = TOO_LARGE;
            number = most;
            break;
        }
    }
    return (int32_t)(below ? -number : number);
}
PORT(8c0cd080) { c->r[0] = (uint32_t)swd_number_in(c, c->r[4]); }

/* What the game has in its formats: %i and %d, both also like %02i, %s, %c and %% */
static uint32_t put_number(uint32_t to, int32_t number, char fill, int width) {
    char digits[16];
    int length = snprintf(digits, sizeof digits, "%" PRIu32, number < 0 ? 0u - (uint32_t)number : (uint32_t)number), below = number < 0;
    if (below && fill == '0') put(to++, '-');
    for (int i = length + below; i < width; i++) put(to++, (uint8_t)fill);
    if (below && fill != '0') put(to++, '-');
    for (int i = 0; i < length; i++) put(to++, (uint8_t)digits[i]);
    return to;
}
static uint32_t print(uint32_t to, uint32_t format, const uint32_t *argument) {
    uint32_t begins = to;
    for (uint8_t byte; (byte = byte_at(format++)) != 0;) {
        if (byte != '%') {
            put(to++, byte);
            continue;
        }
        char fill = ' ';
        int width = 0;
        if (byte_at(format) == '0') fill = '0', format++;
        while (byte_at(format) >= '0' && byte_at(format) <= '9') width = width * 10 + byte_at(format++) - '0';
        switch (byte = byte_at(format++)) {
        case 'i':
        case 'd': to = put_number(to, (int32_t)*argument++, fill, width); break;
        case 'c': put(to++, (uint8_t)*argument++); break;
        case 's':
            for (uint32_t text = *argument++; byte_at(text); text++) put(to++, byte_at(text));
            break;
        case '%': put(to++, '%'); break;
        default:
            fprintf(stderr, "the port cannot print %%%c, at %08" PRIx32 "\n", byte, format - 1u);
            abort();
        }
    }
    put(to, 0);
    return to - begins;
}
void swd_print(kr_ctx *c, uint32_t to, uint32_t format, uint32_t count, const uint32_t *arguments) {
    (void)count;
    ENTER(0x8c0cd480u);
    print(to, format, arguments);
}
PORT(8c0cd480) {                                    /* everything but the first argument is on the stack */
    uint32_t arguments[16];
    memcpy(arguments, kr_port_view(c->r[15] + 4u, sizeof arguments), sizeof arguments);
    ENTER(0x8c0cd480u);
    c->r[0] = print(c->r[4], *VIEW(uint32_t, c->r[15]), arguments);
}

/* ---- two functions --------------------------------------------------------------------------------------------------------------- */

static float noted(float result) {
    if (!isfinite(result)) *EDIT(int32_t, ERROR_NUMBER) = isnan(result) ? NOT_A_NUMBER : TOO_LARGE;
    return result;
}

/* What is left of `a` after as many whole `b` as fit into it, with the sign of `a`. The quotient is a float, so this is off for
 * large ones. */
float swd_remainder(kr_ctx *c, float a, float b) {
    ENTER(0x8c0cd17cu);
    if (!isfinite(a) || isnan(b) || b == 0.0f) return noted(NAN);
    if (isinf(b)) return a;
    float whole_part = fabsf(a) / fabsf(b);
    if (8388608.0f > whole_part) whole_part = truncf(whole_part);
    return copysignf(fabsf(a) - whole_part * fabsf(b), a);
}
PORT(8c0cd17c) { kr_setf(c, 0, swd_remainder(c, kr_f(c, 4), kr_f(c, 5))); }

/* The natural logarithm, by its series around the root of 2 */
static float series(float x) {
    if (isnan(x) || x < 0.0f) return NAN;
    if (x == 0.0f) return -INFINITY;
    if (isinf(x)) return x;
    if (x == 1.0f) return 0.0f;
    static const float parts[] = {0.153877392411232f, 0.18181757628917694f, 0.2222222238779068f, 0.2857142984867096f, 0.4000000059604645f,
                                  0.6666666865348816f, 2.0f};
    const float root = 1.4142135381698608f;
    uint32_t bits = kr_f_bits(x);
    int32_t doublings = (int32_t)(bits >> 23 & 255u) - 127;
    float rest = kr_bits_f((bits & 0x7FFFFFu) | 0x3F800000u), r = (rest - root) / (rest + root), square = r * r, sum = 0.13237528502941132f;
    for (unsigned i = 0; i < sizeof parts / sizeof *parts; i++) sum = square * sum + parts[i];
    return ((float)doublings + 0.5f) * 0.6931471824645996f + r * sum;
}
float swd_logarithm(kr_ctx *c, float x) {
    ENTER(0x8c0cd1ccu);
    return noted(series(x));
}
PORT(8c0cd1cc) { kr_setf(c, 0, swd_logarithm(c, kr_f(c, 4))); }
PORT(8c0cd21c) {                                    /* the same once more */
    ENTER(0x8c0cd21cu);
    kr_setf(c, 0, noted(series(kr_f(c, 4))));
}
