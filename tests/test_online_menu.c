/* Drive the Online controls without a game, window or network connection.
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_online_menu.h"
#include <assert.h>

static kr_online_launch_req sent, before;
static unsigned launches;

int kr_overlay_last_online(kr_online_launch_req *req) {
    *req = before;
    return before.mode != 0;
}

void kr_overlay_launch_online(const kr_online_launch_req *req) {
    sent = *req;
    ++launches;
}

static swd_menu open_menu(void) {
    swd_menu m = { .port = "7845", .players = FEWEST, .delay = ROLLBACK_DELAY, .rollback = 1 };
    focus(&m, ONLINE, 0);
    launches = 0;
    return m;
}

static void check_numbers(void) {
    char out[16];
    assert(ipv4("010.000.008.001", out, 0) && !strcmp(out, "10.0.8.1"));
    assert(ipv4("10.0.8.1", out, 1) && !strcmp(out, "010.000.008.001"));
    assert(ipv4("127.0.0.1", out, 0));
    assert(ipv4("223.255.255.254", out, 0));
    const char *bad[] = {"", "10.0.1", "1..2.3", "1.2.3.4.", "1.2.3.4:7845", "1.2.3.256",
                         "0001.2.3.4", "-1.2.3.4", "0.0.0.0", "224.1.2.3", "255.255.255.255"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) assert(!ipv4(bad[i], out, 0));
    assert(port_number("00001") == 1 && port_number("65535") == 65535);
    assert(!port_number("") && !port_number("0") && !port_number("65536") && !port_number("12a"));
}

static void host(void) {
    swd_menu m = open_menu();
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(m.page == HOST_GAME && item(&m) == START && !launches);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(launches == 1 && sent.mode == KR_ONLINE_HOST && sent.port == 7845 && sent.players == 2);
    assert(sent.delay == 2 && sent.rollback == 8 && !sent.addr[0]);

    m = open_menu();
    menu_key(&m, KR_OVK_CONFIRM, 1);
    menu_key(&m, KR_OVK_UP, 1);
    menu_key(&m, KR_OVK_UP, 1);
    assert(item(&m) == DELAY);
    for (int i = 0; i < 32; ++i) menu_key(&m, KR_OVK_LEFT, 1);
    assert(m.delay == 1);
    for (int i = 0; i < 32; ++i) menu_key(&m, KR_OVK_RIGHT, 1);
    assert(m.delay == 30);
    menu_key(&m, KR_OVK_UP, 1);
    type_number(&m, "65536");
    for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_DOWN, 1);
    assert(item(&m) == START);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(!launches && m.error && item(&m) == PORT);
    menu_key(&m, KR_OVK_BACKSPACE, 0);
    type_number(&m, "5");
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(item(&m) == START && !launches);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(launches == 1 && sent.mode == KR_ONLINE_HOST && sent.port == 65535 && sent.delay == 30);
    assert(sent.rollback == 8);
}

/* Two to four, and no further either way. The guests get to know it from the host. */
static void players(int pad) {
    swd_menu m = open_menu();
    menu_key(&m, KR_OVK_CONFIRM, pad);
    while (item(&m) != PLAYERS) menu_key(&m, KR_OVK_UP, pad);
    assert(m.row == 0 && m.players == 2);
    for (unsigned more = 2; more <= 5; ++more) {
        assert(m.players == (more < 5 ? more : 4) && item(&m) == PLAYERS && !m.editing);
        menu_key(&m, KR_OVK_RIGHT, pad);
    }
    for (int i = 0; i < 5; ++i) menu_key(&m, KR_OVK_LEFT, pad);
    assert(m.players == 2);
    menu_key(&m, KR_OVK_RIGHT, pad);
    menu_key(&m, KR_OVK_CONFIRM, pad);
    assert(item(&m) == START && !launches);
    menu_key(&m, KR_OVK_CONFIRM, pad);
    assert(launches == 1 && sent.mode == KR_ONLINE_HOST && sent.players == 3 && sent.port == 7845);
}

/* Both pages: on to begin with, switched by left, right, Enter and A, and never by going past. */
static void rollback_row(enum page page, int pad) {
    swd_menu m = open_menu();
    int join = page == JOIN_GAME;
    if (join) menu_key(&m, KR_OVK_DOWN, pad);
    menu_key(&m, KR_OVK_CONFIRM, pad);
    if (join) type_number(&m, "10.0.0.8");
    while (item(&m) != ROLLBACK) menu_key(&m, KR_OVK_DOWN, pad);
    assert(m.page == page && m.row == (join ? 2 : 3) && m.rollback && m.delay == 2);
    unsigned keys[] = {KR_OVK_LEFT, KR_OVK_RIGHT, KR_OVK_CONFIRM, KR_OVK_RIGHT, KR_OVK_LEFT};
    for (int i = 0; i < 5; ++i) {                      /* ends off */
        menu_key(&m, keys[i], pad);
        assert(m.rollback == i % 2 && item(&m) == ROLLBACK && !m.editing && !m.error);
        assert(m.delay == (m.rollback ? 2u : 4u));     /* the usual delay follows */
    }
}

static void rollback_launch(void) {
    for (int join = 0; join < 2; ++join)
        for (int off = 0; off < 2; ++off) {
            swd_menu m = open_menu();
            if (join) menu_key(&m, KR_OVK_DOWN, 0);
            menu_key(&m, KR_OVK_CONFIRM, 0);
            if (join) {
                type_number(&m, "10.0.0.8");
                menu_key(&m, KR_OVK_CONFIRM, 0);
                menu_key(&m, KR_OVK_CONFIRM, 0);
            }
            assert(item(&m) == START && !launches);     /* nobody has to pass the choice */
            menu_key(&m, KR_OVK_UP, 0);
            if (off) menu_key(&m, KR_OVK_CONFIRM, 0);
            menu_key(&m, KR_OVK_DOWN, 0);
            menu_key(&m, KR_OVK_CONFIRM, 0);
            assert(launches == 1 && sent.rollback == (off ? 0u : 8u));
            assert(sent.mode == (join ? KR_ONLINE_JOIN : KR_ONLINE_HOST));
            assert(sent.delay == (join ? 0u : off ? 4u : 2u));   /* a guest gets the host's */
        }
}

/* A delay the player chose stays, whichever way rollback is switched. */
static void own_delay(void) {
    swd_menu m = open_menu();
    menu_key(&m, KR_OVK_CONFIRM, 0);
    while (item(&m) != DELAY) menu_key(&m, KR_OVK_UP, 0);
    menu_key(&m, KR_OVK_RIGHT, 0);
    assert(m.delay == 3);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(item(&m) == START);
    menu_key(&m, KR_OVK_UP, 0);
    menu_key(&m, KR_OVK_LEFT, 0);
    assert(!m.rollback && m.delay == 3);
    menu_key(&m, KR_OVK_LEFT, 0);
    assert(m.rollback && m.delay == 3);
}

static void join_keyboard(void) {
    swd_menu m = open_menu();
    menu_key(&m, KR_OVK_DOWN, 0);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(m.page == JOIN_GAME && item(&m) == ADDRESS);
    type_number(&m, "10.0.0.256");
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(m.error && item(&m) == ADDRESS);
    for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_TAB, 0);
    assert(item(&m) == START);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(!launches && m.error && item(&m) == ADDRESS);
    type_number(&m, "010.000.008.001");
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(!m.error && item(&m) == PORT);
    menu_key(&m, KR_OVK_DELETE, 0);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(m.error && item(&m) == PORT && !launches);
    type_number(&m, "07845");
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(item(&m) == START && !launches);
    focus(&m, JOIN_GAME, 0);                                                /* key by key, with the colon */
    for (const char *c = "010.000.008.001:07845"; *c; ++c) type_number(&m, (char[]){*c, 0});
    assert(item(&m) == PORT && !strcmp(m.port, "07845") && !m.error);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(launches == 1 && sent.mode == KR_ONLINE_JOIN && !strcmp(sent.addr, "10.0.8.1:7845"));
    assert(!sent.delay && sent.rollback == 8 && !sent.players);
}

/* Never launch a valid-looking prefix, even if the player skips straight
 * to the action. Text events can arrive one key at a time. */
static void reject_text(enum page page, const char *text) {
    swd_menu m = open_menu();
    int join = page == JOIN_GAME;
    if (join) menu_key(&m, KR_OVK_DOWN, 0);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    if (!join) {
        for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_DOWN, 0);   /* back, then round past the players to the port */
    }
    assert(m.page == page && item(&m) == (join ? ADDRESS : PORT));
    type_number(&m, text);
    assert(m.error);
    type_number(&m, join ? "10.0.0.1" : "7845");
    for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_DOWN, 0);
    assert(item(&m) == START);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(!launches && m.error && item(&m) == (join ? ADDRESS : PORT));
    menu_key(&m, KR_OVK_DELETE, 0);
    type_number(&m, join ? "10.0.0.8" : "8080");
    for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_DOWN, 0);
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(launches == 1);
    if (join) assert(sent.mode == KR_ONLINE_JOIN && !strcmp(sent.addr, "10.0.0.8:7845"));
    else assert(sent.mode == KR_ONLINE_HOST && sent.port == 8080);
}

static void join_controller(void) {
    swd_menu m = open_menu();
    menu_key(&m, KR_OVK_DOWN, 1);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(m.editing && m.digit == 0);
    for (int i = 0; i < 3; ++i) menu_key(&m, KR_OVK_RIGHT, 1);
    assert(m.digit == 4); /* Skip the dot in both directions. */
    menu_key(&m, KR_OVK_LEFT, 1);
    assert(m.digit == 2);
    menu_key(&m, KR_OVK_BACK, 1);
    assert(!m.editing && !m.address[0] && item(&m) == ADDRESS);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    menu_key(&m, KR_OVK_UP, 1); /* 192 -> 292 */
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(m.editing && m.error && !launches);
    menu_key(&m, KR_OVK_DOWN, 1);
    menu_key(&m, KR_OVK_LEFT, 1); /* Wrap to the final digit. */
    menu_key(&m, KR_OVK_UP, 1);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(!m.editing && !strcmp(m.address, "192.168.1.2") && item(&m) == PORT);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    menu_key(&m, KR_OVK_DOWN, 1); /* 07845 -> 97845 */
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(m.editing && m.error && !launches);
    menu_key(&m, KR_OVK_UP, 1);
    menu_key(&m, KR_OVK_LEFT, 1);
    menu_key(&m, KR_OVK_UP, 1);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(item(&m) == START && !launches);
    menu_key(&m, KR_OVK_CONFIRM, 1);
    assert(launches == 1 && sent.mode == KR_ONLINE_JOIN && !strcmp(sent.addr, "192.168.1.2:7846"));
}

/* As a friend sends it: with the port, and by a finger that has caught more or less than that */
static void paste_address(void) {
    static const struct { const char *text, *address, *port; enum field next; } all[] = {
        {"203.0.113.7:7846", "203.0.113.7", "7846", START}, {"203.0.113.7", "203.0.113.7", "7000", PORT},
        {"010.000.008.001:07845", "010.000.008.001", "07845", START}, {"223.255.255.255:65535", "223.255.255.255", "65535", START}};
    for (unsigned i = 0; i < sizeof all / sizeof *all; ++i)
        for (enum field from = ADDRESS; from <= START; ++from) {            /* wherever the player is on the page */
            if (from == PLAYERS || from == DELAY) continue;
            swd_menu m = open_menu();
            focus(&m, JOIN_GAME, row_of(&m, JOIN_GAME, from));
            snprintf(m.address, sizeof m.address, "10.0.0.8");
            snprintf(m.port, sizeof m.port, "7000");
            paste(&m, all[i].text);
            assert(!strcmp(m.address, all[i].address) && !strcmp(m.port, all[i].port) && item(&m) == all[i].next && !m.error);
        }
    static const char *const bad[] = {"203.0.113", "203.0.113.7:", "203.0.113.7:0", "203.0.113.7:65536", "203.0.113.7:78450", "203.0.113.256",
                                      "203.0.113.7 7845", "my ip is 203.0.113.7:7845", "203.0.113.7:7845:1", "http://203.0.113.7", "300.0.0.1", "..."};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        swd_menu m = open_menu();
        focus(&m, JOIN_GAME, 0);
        paste(&m, bad[i]);
        assert(!launches);
        focus(&m, JOIN_GAME, row_of(&m, JOIN_GAME, START));
        if (!strcmp(bad[i], "203.0.113.7:")) continue;                      /* The port is the one from before. */
        menu_key(&m, KR_OVK_CONFIRM, 0);
        assert(!launches && m.error);
    }
    swd_menu m = open_menu();
    paste(&m, "203.0.113.7:7845");                                          /* no page for that */
    assert(m.page == ONLINE && !m.address[0]);
    focus(&m, HOST_GAME, row_of(&m, HOST_GAME, DELAY));
    paste(&m, "7000");
    assert(!strcmp(m.port, "7845") && item(&m) == DELAY);
    focus(&m, HOST_GAME, row_of(&m, HOST_GAME, PORT));
    paste(&m, "7000");
    assert(!strcmp(m.port, "7000") && item(&m) == START);
}

/* Back from the waiting page or from a match: what was typed is still there. */
static void as_before(void) {
    swd_menu m = open_menu();
    begin_as_before(&m);
    assert(!m.address[0] && !strcmp(m.port, "7845") && m.players == 2 && m.delay == 2 && m.rollback);
    before = (kr_online_launch_req){.mode = KR_ONLINE_JOIN, .addr = "203.0.113.7:7846", .port = 7845, .delay = 3, .rollback = 8, .players = 2};
    begin_as_before(&m);
    assert(!strcmp(m.address, "203.0.113.7") && !strcmp(m.port, "7846") && m.delay == 2 && m.rollback);
    focus(&m, JOIN_GAME, row_of(&m, JOIN_GAME, START));
    menu_key(&m, KR_OVK_CONFIRM, 0);
    assert(launches == 1 && !strcmp(sent.addr, "203.0.113.7:7846") && sent.rollback == 8);
    m = open_menu();
    before = (kr_online_launch_req){.mode = KR_ONLINE_HOST, .port = 7000, .delay = 5, .rollback = 0, .players = 4};
    begin_as_before(&m);
    assert(!m.address[0] && !strcmp(m.port, "7000") && m.delay == 5 && !m.rollback && m.players == 4);
    m = open_menu();
    before = (kr_online_launch_req){.mode = KR_ONLINE_JOIN, .addr = "somewhere.example:7000"};
    begin_as_before(&m);
    assert(!m.address[0] && !strcmp(m.port, "7845") && m.rollback);
    before.mode = KR_ONLINE_RELAY;
    begin_as_before(&m);
    assert(!m.address[0] && !strcmp(m.port, "7845") && m.rollback);
    before.mode = 0;
}

/* The middle of a row, so far across the screen */
static void mouse(swd_menu *m, enum field field, float x, int click) {
    menu_mouse(m, x, (float)(2 * row_top(m, row_of(m, m->page, field)) + 8), click);
}

static void with_the_mouse(void) {
    swd_menu m = open_menu();
    m.sound = -1;
    mouse(&m, JOIN, 320, 0);
    assert(item(&m) == JOIN && m.sound == 0 && m.page == ONLINE);          /* It chooses what it is on, with a sound, */
    m.sound = -1;
    mouse(&m, JOIN, 330, 0);
    menu_mouse(&m, 320, 20, 0);                                             /* and once. Elsewhere there is nothing. */
    menu_mouse(&m, 320, 20, 1);
    menu_mouse(&m, 20, (float)(2 * row_top(&m, 0) + 8), 1);
    assert(item(&m) == JOIN && m.sound == -1 && m.page == ONLINE);
    mouse(&m, HOST, 320, 1);
    assert(m.page == HOST_GAME && item(&m) == START && m.sound == 7);
    mouse(&m, PLAYERS, 400, 1);
    mouse(&m, PLAYERS, 400, 1);
    mouse(&m, PLAYERS, 400, 1);
    assert(m.players == 4);
    mouse(&m, PLAYERS, 200, 1);
    assert(m.players == 3 && item(&m) == PLAYERS);
    mouse(&m, DELAY, 400, 1);
    mouse(&m, ROLLBACK, 200, 1);
    assert(m.delay == ROLLBACK_DELAY + 1 && !m.rollback);
    mouse(&m, PORT, 320, 1);
    assert(item(&m) == PORT && !m.editing && !launches);                    /* to type in */
    type_number(&m, "7000");
    mouse(&m, START, 320, 1);
    assert(launches == 1 && sent.mode == KR_ONLINE_HOST && sent.port == 7000 && sent.players == 3 && sent.delay == 3 && !sent.rollback);
    mouse(&m, BACK, 320, 0);
    menu_mouse(&m, 440, 435, 0);
    assert(m.page == HOST_GAME && item(&m) == BACK);
    menu_mouse(&m, 440, 435, 1);                                            /* A  accept, at the bottom of the page */
    assert(m.page == ONLINE && item(&m) == HOST);
    mouse(&m, JOIN, 320, 1);
    assert(m.page == JOIN_GAME && item(&m) == ADDRESS);
    menu_key(&m, KR_OVK_RIGHT, 1);
    assert(m.editing);
    mouse(&m, ADDRESS, 320, 1);                                             /* A gamepad is at its digits. */
    assert(m.editing);
    mouse(&m, PORT, 320, 0);
    assert(!m.editing && item(&m) == PORT);
    mouse(&m, PORT, 320, 3);                                                /* the right button */
    assert(m.page == ONLINE && item(&m) == JOIN);
    mouse(&m, JOIN, 320, 3);
    assert(m.page == MAIN);
    mouse(&m, HOST, 320, 1);
    assert(m.page == MAIN && launches == 1);
    for (enum page page = ONLINE; page <= JOIN_GAME; ++page) {              /* No two rows overlap. */
        focus(&m, page, 0);
        for (int i = 1; i < rows_of(&m); ++i) assert(row_top(&m, i) >= row_top(&m, i - 1) + 14);
    }
}

int main(void) {
    check_numbers();
    with_the_mouse();
    host();
    for (int pad = 0; pad < 2; ++pad) {
        players(pad);
        rollback_row(HOST_GAME, pad);
        rollback_row(JOIN_GAME, pad);
    }
    rollback_launch();
    own_delay();
    join_keyboard();
    join_controller();
    paste_address();
    as_before();
    reject_text(HOST_GAME, "100000");
    reject_text(HOST_GAME, "78x45");
    reject_text(JOIN_GAME, "192.168.100:7845");
    reject_text(JOIN_GAME, "192.168.100.300:7845");
    reject_text(JOIN_GAME, "192.168.100.1000");
    return 0;
}
