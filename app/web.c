/* SPDX-License-Identifier: GPL-3.0-only */
/* The browser version only (web/emu/emu_web.c includes this, app.h APP_WEB): the page's microphone as the engine's
 * input, and as the USB sound card when OPTIONS' INPUT is INTERFACE. Never part of the FM-1's firmware. */
#define WMIC_LEN 4096u                   /* frames, a power of two */
#define WMIC_AHEAD 512u                  /* the cushion: the page gives 128 at a time, the engine takes 256 */
static int32_t wmic_q[WMIC_LEN * 2u], wmic_blk[APP_BLOCK * 2u];
static float wmic_l[128], wmic_r[128];
static uint32_t wmic_w, wmic_rd;
static uint8_t wmic_on, wmic_run;

static int32_t wmic_24(float v)
{
    return !(v > -1.0f) ? -8388607 : v >= 1.0f ? 8388607 : (int32_t)(v * 8388607.0f);
}
static int web_mic_live(void) { return wmic_on; }
static const int32_t *web_mic_block(void)        /* the engine's next block; 0: no microphone */
{
    uint32_t i;
    if (!wmic_on)
        return 0;
    if (!wmic_run && wmic_w - wmic_rd >= WMIC_AHEAD) wmic_run = 1;
    if (wmic_w - wmic_rd < APP_BLOCK) wmic_run = 0;          /* ran dry: silence until the cushion is back */
    for (i = 0; i < APP_BLOCK; i++) {
        uint32_t k = (wmic_rd % WMIC_LEN) * 2u;
        wmic_blk[2u * i] = wmic_run ? wmic_q[k] : 0;
        wmic_blk[2u * i + 1u] = wmic_run ? wmic_q[k + 1u] : 0;
        wmic_rd += wmic_run;
    }
    return wmic_blk;
}

__attribute__((used, visibility("default"))) float *web_mic_l(void) { return wmic_l; }
__attribute__((used, visibility("default"))) float *web_mic_r(void) { return wmic_r; }
__attribute__((used, visibility("default"))) void web_mic(int on)
{
    wmic_on = on != 0;
    wmic_run = 0;
    wmic_rd = wmic_w;
    if (!on && uhs.conn) {                               /* the card is pulled out */
        uhs.conn = uhs.said = 0;
        uhs.lost = 1;
        uhs.msg = USBH_MSG_LOST;
    }
}
__attribute__((used, visibility("default"))) void web_mic_push(uint32_t n)   /* n (<= 128) frames from web_mic_l / _r */
{
    uint32_t i;
    if (!wmic_on || n > 128u)
        return;
    if (wmic_w - wmic_rd > WMIC_LEN / 2u) wmic_rd = wmic_w - WMIC_AHEAD;     /* fell behind: skip to the present */
    for (i = 0; i < n; i++, wmic_w++) {
        uint32_t k = (wmic_w % WMIC_LEN) * 2u;
        wmic_q[k] = wmic_24(wmic_l[i]);
        wmic_q[k + 1u] = wmic_24(wmic_r[i]);
    }
    if (usbh_port() && !uhs.conn && now_ms - uhs.t_plug >= 1000u) {          /* INPUT = INTERFACE: the card is found */
        uhs.midi_in = uhs.midi_out = 0;
        uhs.conn = 1;
        uhs.msg = USBH_MSG_AUDIO;
    }
}
