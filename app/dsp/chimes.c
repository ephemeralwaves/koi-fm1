/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's engines.c (CHIMES), Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* CHIMES: every sound in the room strikes an FM bell from the chord, near the pitch just heard; a soft pad under it. */

static uint32_t rn_seed = 0xC0FFEE11u;
static inline float rnd(void) { return noise(&rn_seed); }
static inline float rnd01(void) { return 0.5f + 0.5f * noise(&rn_seed); }

static float near_chord(float src)       /* the chord note nearest src, in any octave */
{
    float best = src, bd = 99.0f;
    int j;
    for (j = 1; j < AU_HARM; j++) {
        float t = E.harm[j];
        while (t - src > 6) t -= 12;
        while (src - t > 6) t += 12;
        if (fm_fabsf(t - src) < bd) { bd = fm_fabsf(t - src); best = t; }
    }
    return best;
}

typedef struct { float cph, mph, cdt, mdt, idx, idx_c, amp, amp_c, gl, gr; } bell_t;
static bell_t bells[AU_BELLS];
static float pad_ph[3], pad_lfo, cm_rand, drift_ph, gain_s;
#define BELL_OFF 0.0005f

static void strike(const au_sound_t *s, float vel)
{
    int32_t j = 1 + (int32_t)(rnd01() * ((float)AU_HARM - 1.001f)), k, v = 0;
    float note = E.harm[j] + 12.0f, hz, ratio, dec, pan;
    bell_t *b;
    if (E.heard > 0 && rnd01() < 0.7f) note = near_chord(E.heard) + (E.heard < 60 ? 12.0f : 0.0f);
    if (rnd01() < 0.25f) note += 12;
    while (note > 96) note -= 12;
    for (k = 0; k < AU_BELLS; k++) {     /* a silent bell, or the quietest (HALO: the next in turn) */
        if (bells[k].amp < bells[v].amp) v = k;
    }
    b = &bells[v];
    hz = mtof(note);
    ratio = s->metal < 0.5f ? 1.0f + s->metal * 2.0f : 3.5f + (s->metal - 0.5f) * 1.6f;
    b->cdt = hz / AU_SR;
    b->mdt = hz * ratio / AU_SR;
    b->cph = b->mph = 0;
    b->idx = 0.3f + s->metal * 3.2f * (0.5f + 0.5f * vel);
    dec = s->bell_decay * (note > 84 ? 0.5f : note > 72 ? 0.75f : 1.0f);
    b->amp = 0.22f * (0.35f + 0.65f * vel);
    b->amp_c = 1.0f - pole(dec / 6.9f, AU_SR);
    b->idx_c = 1.0f - pole(dec / 18.0f, AU_SR);
    pan = 0.5f + rnd() * 0.42f;
    b->gl = fm_sqrtf(1.0f - pan);
    b->gr = fm_sqrtf(pan);
}

static void chimes(const au_ctl_t *c, float *l, float *r, int32_t n, const au_sound_t *s, int32_t by_hand)
{
    static const int8_t PAD_H[3] = {0, 2, 1};
    float pdt[3], g0 = gain_s, dg, pg, sec = (float)n / AU_SR;
    int32_t i, j, k;
    for (; by_hand > 0; by_hand--) strike(s, 0.8f);
    if (!c->freeze) {
        for (k = 0; k < E.onsets; k++) strike(s, E.onset_vel);
        cm_rand += sec * s->density * (0.15f + 2.5f * E.presence) * (0.5f + rnd01());
        while (cm_rand >= 1.0f) { cm_rand -= 1.0f; strike(s, 0.2f + 0.5f * rnd01()); }
    }
    drift_ph += sec * 0.08f;
    if (drift_ph >= 1) drift_ph -= 1;
    pad_lfo += sec * 0.07f;
    if (pad_lfo >= 1) pad_lfo -= 1;
    for (j = 0; j < 3; j++)
        pdt[j] = mtof(E.harm[PAD_H[j]] + (j == 2 ? 0.08f * s->drift * sin1(drift_ph) : 0.0f)) / AU_SR;
    pg = s->pad * 0.09f * 1.6f * (0.7f + 0.3f * sin1(pad_lfo));
    gain_s += (s->level * E.swell - gain_s) * pole(0.08f, AU_SR / (float)n);
    dg = (gain_s - g0) / (float)n;
    for (i = 0; i < n; i++) l[i] = r[i] = 0;
    for (k = 0; k < AU_BELLS; k++) {     /* a bell at a time: its state stays in registers */
        bell_t b = bells[k];
        if (b.amp >= BELL_OFF) {
            for (i = 0; i < n; i++) {
                float v;
                b.mph += b.mdt;
                if (b.mph >= 1) b.mph -= 1;
                b.cph += b.cdt;
                if (b.cph >= 1) b.cph -= 1;
                v = sin1(b.cph + b.idx * sin1(b.mph) * 0.16f) * b.amp * 2.5f;
                b.amp *= b.amp_c;
                b.idx *= b.idx_c;
                l[i] += v * b.gl;
                r[i] += v * b.gr;
            }
            bells[k].mph = b.mph; bells[k].cph = b.cph; bells[k].amp = b.amp; bells[k].idx = b.idx;
        }
        ST.bell[k] = b.amp < BELL_OFF ? 0.0f : b.amp;
    }
    for (i = 0; i < n; i++) {
        float pad = 0, g = g0 + dg * (float)i;
        for (j = 0; j < 3; j++) {
            pad_ph[j] += pdt[j];
            if (pad_ph[j] >= 1) pad_ph[j] -= 1;
            pad += sin1(pad_ph[j]) * (j == 0 ? 1.0f : 0.6f);
        }
        pad *= pg;
        l[i] = (l[i] + pad) * g;
        r[i] = (r[i] + pad) * g;
    }
}
