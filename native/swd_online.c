/* OpenDemolition US V1.001. Add Online to the retail front end. All fonts,
 * panels, transitions, background animation and sounds come from the player's
 * own game. No changes to its executable, disc or menu string tables.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr.h"
#include "swd_online_menu.h"
#if defined(KR_STANDALONE) && !defined(KR_TRANSLATES)
#include "../port/pointer.h"
#define HAS_ARROW                   /* The recompiled game knows nothing of a mouse in its menus. */
#endif

/* The game's own, which are in port/ now. With --no-port these run the recompiled routines. */
void port_8c069020(kr_ctx *c);  /* the main menu (page_main.c) */
void port_8c0576a0(kr_ctx *c);  /* text in a rectangle (text.c) */
void port_8c05e4c0(kr_ctx *c);  /* menu cue (menus.c) */

enum { SELECTED = 0x2a8, FIRST = 0x2ac, LAST = 0x2b0, TITLE = 0x2b4, POPUP = 0x2b8 };
static const uint32_t TITLE_RETURN = 0x8c06981au, DIM_RETURN = 0x8c06988cu, LIT_RETURN = 0x8c069936u;
enum { DIM = 0x403030, LIT = 0x808080, TIP = 0x605454 };

static swd_menu menu = { .port = "7845", .players = FEWEST, .delay = ROLLBACK_DELAY, .rollback = 1, .sound = -1 };
/* The guest keeps its original row numbers. The extra stop between row 3
 * and row 4 is local UI state and is never present during network play. */
static int on_online;
static int drawing_main;

static int modal(void) { return menu.page != MAIN; }

static int event(const kr_overlay_event *ev) {
    if (!modal()) return 0;
    if (ev->type == KR_EV_KEY_DOWN || ev->type == KR_EV_PAD_BTN)
        menu_key(&menu, ev->key, ev->type == KR_EV_PAD_BTN);
    if (ev->type == KR_EV_TEXT) {
        const char *t = ev->text;
        if (t[0] && t[1]) paste(&menu, t);
        else if (t[0] && !t[1] && strchr("jJ ", t[0])) menu_key(&menu, KR_OVK_CONFIRM, 0);
        else if (t[0] && !t[1] && strchr("kK", t[0])) menu_key(&menu, KR_OVK_BACK, 0);
        else if (item(&menu) == ADDRESS || item(&menu) == PORT) type_number(&menu, t);
    }
    if (ev->type == KR_EV_MOUSE_MOVE || ev->type == KR_EV_MOUSE_DOWN)
        menu_mouse(&menu, ev->mouse_x, ev->mouse_y, ev->type == KR_EV_MOUSE_DOWN ? ev->mouse_btn : 0);
    return 1;
}

static void cue(kr_ctx *c, int id) {
    kr_ctx call = *c;
    call.r[4] = 1;
    call.r[5] = (uint32_t)id;
    port_8c05e4c0(&call);
}

/* 0x8c069080 reads the combined pad edges in the high word. Consume just
 * the extra step. All other movement and retail actions stay in the game. */
static int take_input(kr_ctx *c, uint32_t obj) {
    unsigned pad = kr_read32(c, 0x8c1e9504u) >> 16;
    unsigned row = kr_read32(c, obj + SELECTED);
    if (menu.sound >= 0) {
        cue(c, menu.sound);
        menu.sound = -1;
    }
    if (modal()) return 1;
    if (!on_online) {
        if (!((row == 3 && (pad & 32)) || (row == 4 && (pad & 16)))) return 0;
        on_online = 1;
        cue(c, 0);
    } else if (pad & (16 | 32)) {
        on_online = 0;
        kr_write32(c, obj + SELECTED, (pad & 16) ? 3 : 4);
        cue(c, 0);
    } else if (pad & (4 | 8)) {
        focus(&menu, ONLINE, 0);
        kr_overlay_register(NULL, event, modal);
        cue(c, 7);
    } else if (pad & 2) {
        on_online = 0;
        return 0;
    }
    return 1;
}

void swd_main(kr_ctx *c) {
    uint32_t obj = c->r[4], action = c->r[5];
    /* The isolated agent driver supplies virtual pads, never SDL events.
     * Preserve its retail navigation and never offer a network handoff. */
    static int agent = -1;
    if (agent < 0) agent = kr_overlay_agent_observer(NULL);
    if (agent || !kr_overlay_is_player() || kr_overlay_classic_mode() || kr_overlay_is_online()) {
        port_8c069020(c);
        return;
    }
    static int begun;
    if (!begun) begin_as_before(&menu);
    begun = 1;
    int main = (action == 0 || action == 16) && obj &&
        kr_read32(c, obj + FIRST) <= 1 && kr_read32(c, obj + LAST) == 6 &&
        kr_read32(c, obj + TITLE) == 24 && !kr_read32(c, obj + POPUP);
    /* The idle animation sends action 5 every 220 frames, including while entering an IP. */
    if (!main && action != 5) {
        on_online = 0;
        focus(&menu, MAIN, 0);
    } else if (action == 0 && take_input(c, obj)) {
        c->r[0] = 0;
        return;
    }
    drawing_main = main && action == 16;
    port_8c069020(c);
    drawing_main = 0;
}

/* Call the original label routine with a temporary stack frame. The fifth
 * argument is the menu's render pass. Keep its font opacity and alignment. */
static void label(kr_ctx *c, const char *text, unsigned y, unsigned rgb) {
    kr_ctx call = *c;
    uint32_t sp = c->r[15] - 64u;
    uint32_t ink = c->r[4] + 40;
    uint32_t old = kr_read32(c, ink);
    if (strlen(text) >= 48) return;
    call.r[15] = sp;
    call.r[5] = sp + 16;
    call.r[6] = sp + 4;
    kr_write32(c, sp, kr_read32(c, c->r[15]));
    kr_write16(c, sp+4, 20);
    kr_write16(c, sp+6, (uint16_t)y);
    kr_write16(c, sp+8, 280);
    kr_write16(c, sp+10, kr_read16(c, c->r[6]+6));
    for (unsigned i = 0; ; ++i) {
        kr_write8(c, sp + 16 + i, (uint8_t)text[i]);
        if (!text[i]) break;
    }
    kr_write32(c, ink, (old & 0xff000000u) | rgb);
    port_8c0576a0(&call);
    kr_write32(c, ink, old);
}

static void draw_page(kr_ctx *c) {
    swd_menu *m = &menu;
    if (m->page == ONLINE) {
        static const char *const choices[] = {"HOST GAME", "JOIN GAME", "BACK"};
        for (int i = 0; i < 3; ++i) label(c, choices[i], (unsigned)row_top(m, i), m->row == i ? LIT : DIM);
        if (m->row == 0) label(c, "PLAYER 1   CREATE A GAME", 138, TIP);
        if (m->row == 1) label(c, "PLAYERS 2 TO 4   ENTER HOST IP", 138, TIP);
        return;
    }
    char ip[36], port[30], delay[30], players[24], wait[30], edit[20];
    const char *hint = "", *detail = "";
    enum field current = item(m);
    if (m->editing) {
        snprintf(edit, sizeof edit, "%.*s[%c]%s", m->digit, m->digits,
                 m->digits[m->digit], m->digits + m->digit + 1);
    }
    /* The precisions are the widest text that fits: GCC at -O2 takes each field to run to
     * the end of the menu's record and warns that it might be cut. */
    snprintf(ip, sizeof ip, "HOST IP   %.25s", (m->editing && current == ADDRESS) ? edit :
             m->address[0] ? m->address : "ENTER IP");
    snprintf(port, sizeof port, "PORT   %.22s", (m->editing && current == PORT) ? edit :
             m->port[0] ? m->port : "ENTER PORT");
    snprintf(delay, sizeof delay, "INPUT DELAY   %u", m->delay);
    snprintf(players, sizeof players, "PLAYERS   %u", m->players);
    snprintf(wait, sizeof wait, m->players > 2 ? "WAITS FOR PLAYERS 2 TO %u" : "WAITS FOR PLAYER %u", m->players);
    int host = m->page == HOST_GAME;
    const char *const rollback = m->rollback ? "ROLLBACK   ON" : "ROLLBACK   OFF";
    const char *const hosting[] = {players, port, delay, rollback, "HOST GAME", "BACK"};
    const char *const joining[] = {ip, port, rollback, "JOIN GAME", "BACK"};
    for (int i = 0; i < rows_of(m); ++i)
        label(c, (host ? hosting : joining)[i], (unsigned)row_top(m, i), m->row == i ? LIT : DIM);
    if (m->editing) {
        hint = "LEFT RIGHT   MOVE";
        detail = "UP DOWN   CHANGE DIGIT";
    } else if (current == ADDRESS || current == PORT) {
        hint = current == ADDRESS ? "TYPE OR PASTE HOST IP" : "TYPE THE HOST PORT";
        detail = "GAMEPAD A   EDIT DIGITS";
    } else if (current == PLAYERS) {
        hint = "LEFT RIGHT   2 TO 4 PLAYERS";
        detail = m->players > 2 ? "ALL NEED THE SAME VERSION" : "";
    } else if (current == DELAY) {
        hint = "LEFT RIGHT   CHANGE DELAY";
        detail = "IN FRAMES";
    } else if (current == ROLLBACK) {
        hint = m->rollback ? "KEEPS THE GAME SMOOTH" : "WAITS FOR THE OTHER PLAYER";
        detail = m->rollback ? "LEFT RIGHT   TURN OFF" : "LEFT RIGHT   TURN ON";
    } else if (current == START) {
        hint = host ? "SHOWS YOUR IP TO SHARE" : "CONNECT TO PLAYER 1";
        detail = host ? wait : "HOST STARTS FIRST";
    }
    label(c, m->error ? m->error : hint, 138, m->error ? LIT : TIP);
    label(c, detail, 154, TIP);
}

#ifdef HAS_ARROW
/* What the mouse can point at in the main menu, with our line in it. The page has said where the game's lines are without that. */
static void point_at_lines(unsigned chosen, unsigned first, unsigned top, unsigned height) {
    int is = on_online ? 4 : (int)(chosen + (chosen > 3));
    swd_forget_spots();
    for (int place = (int)first; place <= 7; ++place) {
        int row = place > 4 ? place - 1 : place;
        unsigned y = place == 4 ? top + (4 - first) * height :
            top + ((unsigned)row - first) * height + (row > 3 ? height + 6 : 0) + (row > 5 ? 6 : 0);
        swd_can_point_at_pairs((struct spot){.x = 64, .y = (int)y, .width = 192, .height = (int)height, .down = place - is, .button = 4});
    }
}
#endif

/* Intercept only the three text calls in the main list's draw pass. The
 * selected label always comes last. Keep the profile row when a VMU exists. */
void swd_text(kr_ctx *c) {
    uint32_t ret = c->pr;
    if (!drawing_main || (ret != TITLE_RETURN && ret != DIM_RETURN && ret != LIT_RETURN)) {
        port_8c0576a0(c);
        return;
    }
    if (modal()) {
        if (ret == TITLE_RETURN) {
            const char *title = menu.page == ONLINE ? "ONLINE" : menu.page == HOST_GAME ? "HOST GAME" : "JOIN GAME";
            label(c, title, 16, kr_read32(c, c->r[4]+40) & 0xffffffu);
        } else if (ret == LIT_RETURN) draw_page(c);
        return;
    }
    if (ret == TITLE_RETURN) { port_8c0576a0(c); return; }
    uint32_t obj = c->r[13], rect = c->r[6], ink = c->r[4] + 40;
    unsigned row = ret == DIM_RETURN ? c->r[10] : kr_read32(c, obj + SELECTED);
    unsigned first = kr_read32(c, obj + FIRST);
    unsigned height = kr_read16(c, rect + 6);
    uint16_t old_y = kr_read16(c, rect + 2);
    uint32_t color = kr_read32(c, ink);
    /* Fit all original rows and the extra entry inside the hologram. */
    unsigned top = first ? 48 : 43;
    unsigned y = top + (row-first) * height + (row > 3 ? height+6 : 0) + (row > 5 ? 6 : 0);
    kr_write16(c, rect + 2, (uint16_t)y);
    if (ret == LIT_RETURN && on_online) kr_write32(c, ink, (color & 0xff000000u) | DIM);
    kr_ctx original = *c;
    port_8c0576a0(c);
    kr_write16(c, rect + 2, old_y);
    kr_write32(c, ink, color);
    if (ret == LIT_RETURN)
        label(&original, "ONLINE", top + (4-first)*height, on_online ? LIT : DIM);
#ifdef HAS_ARROW
    if (ret == LIT_RETURN) point_at_lines(row, first, top, height);
#endif
}
