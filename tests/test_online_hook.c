/* Exercise the primary retail menu and the handoff to modal events without
 * any disc data. SPDX-License-Identifier: Apache-2.0
 * (with the project's AI Attribution Addendum)
 */
#include "../native/swd_online.c"
#include <assert.h>

static uint8_t ram[0x200000];
uint8_t *kr_ram = ram;
uint8_t kr_ram_pages[4096];
static int network, classic, agent_test, original_calls, triggers;
static int (*dispatch)(const kr_overlay_event *);
static int (*active)(void);

int kr_overlay_is_player(void) { return 1; }
int kr_overlay_is_online(void) { return network; }
int kr_overlay_classic_mode(void) { return classic; }
int kr_overlay_agent_observer(kr_agent_observer callback) { (void)callback; return agent_test; }
void kr_overlay_register(void (*draw)(void), int (*callback)(const kr_overlay_event *), int (*modal_fn)(void)) {
    assert(!draw);
    dispatch = callback;
    active = modal_fn;
}
void kr_overlay_launch_online(const kr_online_launch_req *req) {
    assert(req->mode == KR_ONLINE_HOST && req->port == 7845 && req->delay == 2 && req->rollback == 8);
    triggers++;
}
int kr_overlay_last_online(kr_online_launch_req *req) { (void)req; return 0; }
void port_8c069020(kr_ctx *c) { (void)c; ++original_calls; }
void port_8c0576a0(kr_ctx *c) { (void)c; abort(); }
void port_8c05e4c0(kr_ctx *c) { assert(c->r[4] == 1); }
uint32_t kr_read32_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; abort(); }
uint16_t kr_read16_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; abort(); }
void kr_write32_slow(kr_ctx *c, uint32_t a, uint32_t v) { (void)c; (void)a; (void)v; abort(); }
void kr_write16_slow(kr_ctx *c, uint32_t a, uint16_t v) { (void)c; (void)a; (void)v; abort(); }
void kr_write8_slow(kr_ctx *c, uint32_t a, uint8_t v) { (void)c; (void)a; (void)v; abort(); }

static const uint32_t object = 0x8c002000u;
static kr_ctx cpu;
static void input(unsigned buttons) {
    cpu.r[4] = object;
    cpu.r[5] = 0;
    kr_write32(&cpu, 0x8c1e9504u, buttons << 16);
    swd_main(&cpu);
}
static void type(const char *text) {
    kr_overlay_event ev = { .type = KR_EV_TEXT };
    snprintf(ev.text, sizeof ev.text, "%s", text);
    assert(dispatch(&ev));
}
static void press(unsigned key) {
    kr_overlay_event ev = { .type = KR_EV_PAD_BTN, .key = key };
    assert(dispatch(&ev));
}

int main(int argc, char **argv) {
    (void)argv;
    agent_test = argc > 1;
    kr_write32(&cpu, object + FIRST, 1);
    kr_write32(&cpu, object + LAST, 6);
    kr_write32(&cpu, object + TITLE, 24);
    kr_write32(&cpu, object + SELECTED, 3);

    network = 1; input(32); network = 0;
    classic = 1; input(32); classic = 0;
    kr_write32(&cpu, object + POPUP, 1); input(32);
    kr_write32(&cpu, object + POPUP, 0);
    kr_write32(&cpu, object + TITLE, 25); input(32);
    kr_write32(&cpu, object + TITLE, 24);
    assert(!on_online && original_calls == 4);
    input(32);
    if (agent_test) {
        assert(original_calls == 5 && !on_online);
        return 0;
    }
    assert(on_online && original_calls == 4);
    input(32);
    assert(!on_online && kr_read32(&cpu, object + SELECTED) == 4);
    input(16);
    input(4);
    assert(on_online && active() && menu.page == ONLINE);
    cpu.r[5] = 5;
    swd_main(&cpu); /* idle animation must leave the page open */
    assert(active() && menu.page == ONLINE);
    press(KR_OVK_DOWN); press(KR_OVK_CONFIRM);
    assert(menu.page == JOIN_GAME);
    type("203.0.113.7:7846");                 /* what Ctrl+V brings comes at once */
    assert(!strcmp(menu.address, "203.0.113.7") && !strcmp(menu.port, "7846") && item(&menu) == START && !triggers);
    press(KR_OVK_UP); press(KR_OVK_UP);
    type("7845");
    press(KR_OVK_BACK); press(KR_OVK_UP); press(KR_OVK_CONFIRM);
    assert(menu.page == HOST_GAME && !triggers);
    press(KR_OVK_UP);
    assert(item(&menu) == ROLLBACK && menu.rollback);
    type("9");                                /* a digit is no entry on this row */
    assert(!strcmp(menu.port, "7845") && menu.rollback && menu.delay == 2);
    type("j");                                /* the keyboard's A */
    assert(!menu.rollback && menu.delay == 4);
    type(" ");
    assert(menu.rollback && menu.delay == 2 && !triggers);
    press(KR_OVK_DOWN);
    press(KR_OVK_CONFIRM);
    assert(triggers == 1);
    press(KR_OVK_BACK); press(KR_OVK_BACK);
    assert(!active() && on_online);
    input(16);
    assert(!on_online && kr_read32(&cpu, object + SELECTED) == 3);
    input(4);
    assert(original_calls == 6);
    return 0;
}
