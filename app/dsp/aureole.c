/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's main.c, Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* The engine, one unit: ears -> chimes -> space -> master. On the FM-1 its code runs from RAM (tools/ram_engine.py):
 * it may call nothing in the flash, so no memcpy and no struct copies big enough to need one. */
#include "aureole.h"
#include "dsp_util.h"

static au_status_t ST;
#include "listen.c"
#include "chimes.c"
#include "space.c"

static au_sound_t snd;                   /* the sound now, gliding to the one asked for */
static uint32_t seq_seen, strike_seen;
static float morph_left;
static int32_t started;

void au_init(int16_t *ln, int16_t *sh)
{
    int32_t i;
    lines = ln;
    shim_buf = sh;
    for (i = 0; i < AU_LINES * AU_LINE_LEN; i++) ln[i] = 0;
    for (i = 0; i < AU_SHIM_LEN; i++) sh[i] = 0;
    for (i = 0; i < AU_LINES; i++) flfo[i] = (float)i * 0.137f - (float)(int32_t)((float)i * 0.137f);
    sin_init();
    listen_init();
}

void au_process(const au_ctl_t *c, const int32_t *in, int32_t *out, uint32_t un)
{
    static float raw[AU_MAX_BLOCK], mic[AU_MAX_BLOCK], l[AU_MAX_BLOCK], r[AU_MAX_BLOCK];
    float *ps = (float *)&snd, k;
    const float *pt = (const float *)&c->s;
    int32_t n = (int32_t)un, i, src = (int32_t)(c->src + 0.5f), hand;
    if (seq_seen != c->prog_seq) {
        seq_seen = c->prog_seq;
        morph_left = c->morph;
    }
    k = started ? pole((morph_left > 0.05f ? fm_maxf(c->morph, 0.05f) : 0.05f) / 3.0f, AU_SR / (float)n) : 1.0f;
    started = 1;
    if (morph_left > 0) morph_left -= (float)n / AU_SR;
    for (i = 0; i < (int32_t)AU_SOUND_N; i++) ps[i] += (pt[i] - ps[i]) * k;
    snd.key = c->s.key; snd.scale = c->s.scale; snd.octave = c->s.octave;
    snd.voicing = c->s.voicing; snd.respond = c->s.respond;
    for (i = 0; i < n; i++) {
        float x = 0;
        if (in) {
            float a = (float)in[2 * i], b = (float)in[2 * i + 1];
            x = (src == AU_SRC_L ? a : src == AU_SRC_R ? b : 0.5f * (a + b)) * (1.0f / 8388608.0f);
        }
        raw[i] = x;
    }
    hand = (int32_t)(c->strike_seq - strike_seen);
    strike_seen = c->strike_seq;
    listen_block(c, raw, mic, n, &snd);
    chimes(c, l, r, n, &snd, hand > 4 ? 4 : hand);
    space_run(l, r, mic, n, &snd);
    master_run(c, l, r, out, n);
}

void au_status(au_status_t *st)          /* (a word at a time: the audio may write meanwhile) */
{
    const volatile uint32_t *a = (const volatile uint32_t *)&ST;
    uint32_t *b = (uint32_t *)st, i;
    for (i = 0; i < sizeof ST / 4u; i++) b[i] = a[i];
}
