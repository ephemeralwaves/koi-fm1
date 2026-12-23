/* SPDX-License-Identifier: GPL-3.0-only */
/* KOI: the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "KOI"
#define APP_SPLASH_RGB RGB(244, 236, 221)
#define APP_PALETTE 2u                   /* cyan */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms */
#define APP_CANVAS_PX (240u * 80u)
#define APP_USB_ROUTE                    /* the USB audio (the interface's, or a computer's) is the engine's input */
#define APP_USB_STATS
#define APP_SYSEX                        /* plat_usb_session: is a computer on the cable (INPUT, at power-on) */
#define APP_WEB                          /* web.c: the browser version's microphone */
#define FM1B_ERASE_SLICED 1              /* a save's erase in ~1 ms windows, the sound on between them */

/* the store: at murmur's places (SAVE replaces its power-on settings; its user presets, 0xDE000, are not touched) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
