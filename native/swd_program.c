/* OpenDemolition US V1.001. The disc supplies data, never functions.
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_native.h"

/* Same identity as data/known-files.json. No copy of the file is needed to build. */
const uint32_t kr_boot_base = 0x8C010000u, kr_boot_bytes = 3813220u;
const uint8_t kr_boot_sha256[32] = {
    0x5a, 0x2e, 0x46, 0xe7, 0xb4, 0xc0, 0x93, 0x78, 0x37, 0x92, 0x35, 0x52, 0x59, 0x23, 0x19, 0xb0,
    0x0f, 0x06, 0xcf, 0x49, 0xe4, 0x33, 0xa7, 0xda, 0x97, 0xe2, 0x43, 0x27, 0xef, 0xba, 0xce, 0x0f
};

void port_8c04ea60(kr_ctx *c);

void swd_boot(kr_ctx *c) {
    /* The C game initializes its own globals, heap, libraries and frame loop. */
    c->r[15] = 0x8CFFFFFCu;
    c->pr = 0x8C0100A4u;
    c->t = 1;
    kr_next_event = KR_FRAME_CYCLES / 525u;
    port_8c04ea60(c);
}
