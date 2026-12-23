/* OpenDemolition's port: what the game still calls and what does nothing, or no more than say no. Its makers had something here
 * to find faults with, and took it out before they sold it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

PORT(8c04dc40) { ENTER(0x8c04dc40u); }
PORT(8c055b40) { ENTER(0x8c055b40u); c->r[0] = 0; }
PORT(8c055b60) { ENTER(0x8c055b60u); c->r[0] = 0; }
PORT(8c055f20) { ENTER(0x8c055f20u); }
PORT(8c058800) { ENTER(0x8c058800u); }
PORT(8c058820) { ENTER(0x8c058820u); }
PORT(8c058840) { ENTER(0x8c058840u); }
PORT(8c058880) { ENTER(0x8c058880u); c->r[0] = 0; }
PORT(8c0588a0) { ENTER(0x8c0588a0u); }
PORT(8c0588c0) { ENTER(0x8c0588c0u); }
PORT(8c074720) { ENTER(0x8c074720u); }
PORT(8c074da0) { ENTER(0x8c074da0u); }
PORT(8c079860) { ENTER(0x8c079860u); }
