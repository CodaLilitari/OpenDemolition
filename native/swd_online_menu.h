/* Online menu controls for the US V1.001 front end.
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_ONLINE_MENU_H
#define SWD_ONLINE_MENU_H

#include "kr/kr_overlay.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum page { MAIN, ONLINE, HOST_GAME, JOIN_GAME };
enum field { HOST, JOIN, BACK, ADDRESS, PLAYERS, PORT, DELAY, ROLLBACK, START };

/* The usual settings. With rollback a frame waits for no one: up to ROLLBACK_FRAMES of the
 * other player's input are guessed and played again if the guess was wrong, so a short
 * delay is enough. Without it the delay alone has to cover the line. */
enum { ROLLBACK_FRAMES = 8, ROLLBACK_DELAY = 2, LOCKSTEP_DELAY = 4 };
enum { FEWEST = 2, MOST = 4 };                          /* players, the host among them */

typedef struct {
    enum page page;
    int row;
    char address[16], port[6];
    unsigned players, delay;
    int rollback;
    int replace, editing, digit, rejected;
    char digits[16];
    const char *error;
    int sound;
} swd_menu;

static enum field item(const swd_menu *m) {
    static const enum field pages[][6] = {
        [ONLINE]    = {HOST, JOIN, BACK},
        [HOST_GAME] = {PLAYERS, PORT, DELAY, ROLLBACK, START, BACK},
        [JOIN_GAME] = {ADDRESS, PORT, ROLLBACK, START, BACK}
    };
    return pages[m->page][m->row];
}

static int rows_of(const swd_menu *m) { return m->page == ONLINE ? 3 : m->page == HOST_GAME ? 6 : 5; }

/* Where a row stands on its page, in pairs of pixels. The last two of a game's settings are a little apart. */
static int row_top(const swd_menu *m, int row) {
    if (m->page == ONLINE) return 58 + 20 * row;
    return m->page == HOST_GAME ? 42 + 14 * row + (row >= 4 ? 6 : 0) : 46 + 16 * row + (row >= 3 ? 6 : 0);
}

static int row_of(const swd_menu *m, enum page page, enum field field) {
    swd_menu at = *m;
    at.page = page;
    for (at.row = 0; item(&at) != field; ++at.row) {}
    return at.row;
}

static void focus(swd_menu *m, enum page page, int row) {
    m->page = page;
    m->row = row;
    m->editing = 0;
    m->replace = 1;
    m->rejected = 0;
    m->error = NULL;
}

/* An accepted entry leads to the next one that must be filled in, or to the action. The
 * optional rows are reached with up and down. */
static void accepted(swd_menu *m) {
    focus(m, m->page, row_of(m, m->page, item(m) == ADDRESS ? PORT : START));
}

/* The usual delay follows the choice. One the player has set stays. */
static void switch_rollback(swd_menu *m) {
    int usual = m->delay == (m->rollback ? ROLLBACK_DELAY : LOCKSTEP_DELAY);
    m->rollback = !m->rollback;
    if (usual) m->delay = m->rollback ? ROLLBACK_DELAY : LOCKSTEP_DELAY;
}

/* Always hand the resolver four decimal octets. In particular, 010 from
 * the controller editor means ten, even with a resolver that accepts octal. */
static int ipv4(const char *s, char *out, int padded) {
    unsigned part[4];
    for (int i = 0; i < 4; ++i) {
        unsigned value = 0, count = 0;
        while (*s >= '0' && *s <= '9') {
            value = value * 10 + (unsigned)(*s++ - '0');
            if (++count > 3 || value > 255) return 0;
        }
        if (!count || *s != (i < 3 ? '.' : '\0')) return 0;
        ++s;
        part[i] = value;
    }
    if (!part[0] || part[0] >= 224) return 0;
    if (out) snprintf(out, 16, padded ? "%03u.%03u.%03u.%03u" : "%u.%u.%u.%u",
                      part[0], part[1], part[2], part[3]);
    return 1;
}

static unsigned port_number(const char *s) {
    unsigned n = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return 0;
        n = n * 10 + (unsigned)(*s - '0');
        if (n > 65535) return 0;
    }
    return n;
}

static void edit_digits(swd_menu *m) {
    if (item(m) == ADDRESS) {
        if (!ipv4(m->address, m->digits, 1)) memcpy(m->digits, "192.168.001.001", sizeof m->digits);
    } else {
        snprintf(m->digits, sizeof m->digits, "%05u", port_number(m->port));
    }
    m->editing = 1;
    m->digit = 0;
    m->rejected = 0;
    m->error = NULL;
}

static void digit_key(swd_menu *m, unsigned key) {
    if (key == KR_OVK_BACK) {
        m->editing = 0;
        m->error = NULL;
        return;
    }
    if (key == KR_OVK_CONFIRM) {
        if (item(m) == ADDRESS) {
            if (!ipv4(m->digits, m->address, 0)) { m->error = "CHECK IP ADDRESS"; return; }
        } else {
            unsigned n = port_number(m->digits);
            if (!n || n > 65535) { m->error = "PORT 1 TO 65535"; return; }
            snprintf(m->port, sizeof m->port, "%u", n);
        }
        accepted(m);
        return;
    }
    m->error = NULL;
    if (key == KR_OVK_LEFT || key == KR_OVK_RIGHT) {
        int n = (int)strlen(m->digits);
        do m->digit = (m->digit + n + (key == KR_OVK_RIGHT ? 1 : -1)) % n;
        while (m->digits[m->digit] == '.');
    } else if (key == KR_OVK_UP || key == KR_OVK_DOWN) {
        char *p = m->digits + m->digit;
        *p = (char)('0' + (*p - '0' + (key == KR_OVK_UP ? 1 : 9)) % 10);
    }
}

static void type_number(swd_menu *m, const char *text) {
    for (; *text && !m->rejected; ++text) {
        int addr = item(m) == ADDRESS;
        char *s = addr ? m->address : m->port;
        size_t max = addr ? sizeof m->address - 1 : sizeof m->port - 1;
        /* The host's waiting page has them together, ADDRESS:PORT, and so has whoever is sent that. */
        if (addr && *text == ':' && !m->replace && ipv4(s, NULL, 0)) {
            focus(m, m->page, row_of(m, m->page, PORT));
            m->port[0] = '\0';                      /* A colon promises a new port. Do not borrow one from an earlier game. */
            continue;
        }
        if (m->replace) s[0] = '\0';
        m->replace = m->editing = 0;
        m->error = NULL;
        size_t len = strlen(s);
        /* Never connect to a silently truncated port or an address made
         * by merging IP and port digits. Drop the entire invalid entry. */
        if (len >= max || (!(*text >= '0' && *text <= '9') && !(addr && *text == '.'))) {
            s[0] = '\0';
            m->rejected = 1;
            m->error = addr ? "IP ONLY   DELETE TO CLEAR" : "PORT 1 TO 65535   DELETE";
            return;
        }
        s[len] = *text;
        s[len+1] = '\0';
    }
}

/* Ctrl+V. An address goes where it belongs, whatever row is chosen, and what comes next is chosen then. */
static void paste(swd_menu *m, const char *text) {
    if (m->page == JOIN_GAME && strchr(text, '.')) focus(m, JOIN_GAME, 0);
    if (item(m) != ADDRESS && item(m) != PORT) return;
    focus(m, m->page, m->row);
    type_number(m, text);
    if (!m->rejected && (item(m) == ADDRESS ? ipv4(m->address, NULL, 0) : (int)port_number(m->port))) accepted(m);
    else if (!m->error) m->error = item(m) == ADDRESS ? "CHECK IP ADDRESS" : "PORT 1 TO 65535";
    m->sound = 0;
}

/* Begin with what the player went online with last, if that was since the game was started: whoever comes back from there does not have
 * to type it again. */
static void begin_as_before(swd_menu *m) {
    kr_online_launch_req last;
    if (!kr_overlay_last_online(&last) || (last.mode != KR_ONLINE_HOST && last.mode != KR_ONLINE_JOIN)) return;
    if (last.mode == KR_ONLINE_JOIN) {
        char address[sizeof last.addr];
        snprintf(address, sizeof address, "%s", last.addr);
        char *colon = strchr(address, ':');
        if (colon) *colon = '\0';
        if (!ipv4(address, m->address, 0)) return;
        if (colon && port_number(colon + 1)) snprintf(m->port, sizeof m->port, "%u", port_number(colon + 1));
        m->delay = last.rollback ? ROLLBACK_DELAY : LOCKSTEP_DELAY;         /* It was the host's. */
    } else {
        if (last.port) snprintf(m->port, sizeof m->port, "%u", (unsigned)last.port);
        if (last.players >= FEWEST && last.players <= MOST) m->players = last.players;
        if (last.delay >= 1 && last.delay <= 30) m->delay = last.delay;
    }
    m->rollback = last.rollback != 0;
}

static int start_session(swd_menu *m) {
    kr_online_launch_req request = {0};
    unsigned port = port_number(m->port);
    if (!port) {
        focus(m, m->page, row_of(m, m->page, PORT));
        m->error = "PORT 1 TO 65535";
        return 0;
    }
    if (m->page == HOST_GAME) {
        request.mode = KR_ONLINE_HOST;
        request.port = (unsigned short)port;
        request.delay = m->delay;
        request.players = m->players;
    } else {
        char host[16];
        if (!ipv4(m->address, host, 0)) {
            focus(m, JOIN_GAME, 0);
            m->error = "CHECK IP ADDRESS";
            return 0;
        }
        request.mode = KR_ONLINE_JOIN;
        snprintf(request.addr, sizeof request.addr, "%s:%u", host, port);
    }
    if (m->rollback) request.rollback = ROLLBACK_FRAMES;
    /* Everybody starts from power-on and uses the host's delay; each has its own rollback. */
    kr_overlay_launch_online(&request);
    return 1;
}

static void menu_key(swd_menu *m, unsigned key, int pad) {
    if (m->page == MAIN) return;
    enum field field = item(m);
    int count = rows_of(m);
    int numeric = field == ADDRESS || field == PORT;
    int direction = key == KR_OVK_LEFT || key == KR_OVK_UP ? -1 : 1;
    m->sound = key == KR_OVK_CONFIRM ? 7 : key == KR_OVK_BACK ? 1 : 0;
    if (m->editing) {
        digit_key(m, key);
    } else if (key == KR_OVK_BACK || (key == KR_OVK_CONFIRM && field == BACK)) {
        if (m->page == ONLINE) focus(m, MAIN, 0);
        else focus(m, ONLINE, m->page == JOIN_GAME);
        m->sound = 1;
    } else if (key == KR_OVK_UP || key == KR_OVK_DOWN || key == KR_OVK_TAB) {
        focus(m, m->page, (m->row + count + direction) % count);
    } else if (numeric && (key == KR_OVK_DELETE || key == KR_OVK_BACKSPACE)) {
        char *s = field == ADDRESS ? m->address : m->port;
        if (*s) s[key == KR_OVK_DELETE ? 0 : strlen(s)-1] = '\0';
        m->replace = m->rejected = 0;
        m->error = NULL;
    } else if (key == KR_OVK_LEFT || key == KR_OVK_RIGHT) {
        if (numeric) edit_digits(m);
        if (field == PLAYERS && (direction < 0 ? m->players > FEWEST : m->players < MOST))
            m->players = (unsigned)((int)m->players + direction);
        if (field == DELAY && ((direction < 0 && m->delay > 1) || (direction > 0 && m->delay < 30)))
            m->delay = (unsigned)((int)m->delay + direction);
        if (field == ROLLBACK) switch_rollback(m);
    } else if (key == KR_OVK_CONFIRM) {
        if (field == HOST) focus(m, HOST_GAME, row_of(m, HOST_GAME, START));
        else if (field == JOIN) focus(m, JOIN_GAME, 0);
        else if (field == START) start_session(m);
        else if (field == ROLLBACK) switch_rollback(m);
        else if (numeric && pad) edit_digits(m);
        else if (field == ADDRESS && !ipv4(m->address, NULL, 0)) m->error = "CHECK IP ADDRESS";
        else if (field == PORT && !port_number(m->port)) m->error = "PORT 1 TO 65535";
        else accepted(m);
    }
}

/* The mouse, in pixels of 640 by 480. It chooses the row that it is on, a click does what A does, or left and right on either side of
 * what has several values, and with the right button it goes back. A field to type in is only chosen. */
static void menu_mouse(swd_menu *m, float x, float y, int click) {
    if (m->page == MAIN) return;
    if (click == 3) {
        menu_key(m, KR_OVK_BACK, 0);
        return;
    }
    if (x >= 376 && x < 504 && y >= 412 && y < 458) {                       /* what the game's page says below: A  accept */
        if (click == 1) menu_key(m, KR_OVK_CONFIRM, 0);
        return;
    }
    int row = -1;
    for (int i = 0; i < rows_of(m); ++i)
        if (x >= 40 && x < 600 && y >= (float)(2 * row_top(m, i) - 4) && y < (float)(2 * row_top(m, i) + 24)) row = i;
    if (row < 0 || (m->editing && row == m->row)) return;
    if (row != m->row) {
        focus(m, m->page, row);
        m->sound = 0;
    }
    if (click != 1) return;
    enum field field = item(m);
    if (field == PLAYERS || field == DELAY || field == ROLLBACK) menu_key(m, x < 320 ? KR_OVK_LEFT : KR_OVK_RIGHT, 0);
    else if (field != ADDRESS && field != PORT) menu_key(m, KR_OVK_CONFIRM, 0);
}

#endif
