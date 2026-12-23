/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine alone: pitch, silence, the guard, extremes, a long run. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../app/dsp/aureole.c"
static int16_t LN[AU_LINES * AU_LINE_LEN], SH[AU_SHIM_LEN];
static int fails;
static void check(const char *w, int ok, double v) { printf("%-4s %-52s %.3f\n", ok ? "ok" : "FAIL", w, v); fails += !ok; }
static au_ctl_t base(void) {
    au_ctl_t c = {{0}};
    c.s = (au_sound_t){0.55f, 6, 0.55f, 0.25f, 0.8f, 0.3f, 7, 6, 2, 0.5f, 4, 0, 0.3f, 0.55f, 0.6f, 0.4f, 0, 0.6f, 0.4f, 0.15f, 0.7f, 0, 2, 12, 0.3f};
    c.gain_db = 12; c.sense = 0.5f; c.adapt = 60; c.guard = 1; c.keys_level = 0.8f; c.morph = 8; c.key_note = 60;
    return c;
}
static double pk;
static au_status_t go(au_ctl_t *c, double hz, double amp, double sec, int harmonics) {
    static double ph; static uint32_t seed = 1; int32_t in[512], out[512]; au_status_t st;
    pk = 0;
    for (int b = 0; b < (int)(sec * AU_SR / 256); b++) {
        for (int i = 0; i < 256; i++) {
            double x = amp * sin(ph) + 0.0004 * noise(&seed);
            if (harmonics) x += amp * (0.5 * sin(2 * ph) + 0.25 * sin(3 * ph));
            ph += 2 * M_PI * hz / AU_SR; if (ph > 200 * M_PI) ph -= 200 * M_PI;
            if (x > 0.99) x = 0.99; if (x < -0.99) x = -0.99;
            in[2 * i] = in[2 * i + 1] = (int32_t)(x * 8388607);
        }
        au_process(c, in, out, 256);
        for (int i = 0; i < 512; i++) { double a = fabs(out[i] / 8388608.0); if (a > pk) pk = a; }
    }
    au_status(&st);
    return st;
}
int main(int argc, char **argv) {
    au_ctl_t c = base(); au_status_t st; char w[80];
    const char *part = argc > 1 ? argv[1] : "";
    au_init(LN, SH);
    if (!strcmp(part, "pitch")) {
    c.guard = 0;
    go(&c, 100, 0, 5, 0);
    for (int h = 0; h < 2; h++)
        for (double hz = 82.41; hz < 900; hz *= 1.4983) {
            go(&c, hz, 0, 2, 0);
            st = go(&c, hz, 0.05, 1.5, h);
            double want = 69 + 12 * log2(hz / 440);
            snprintf(w, sizeof w, "pitch of %.1f Hz%s (semitones off)", hz, h ? " with harmonics" : "");
            check(w, fabs(st.heard - want) < 0.3, st.heard - want);
        }
    } else if (!strcmp(part, "limits")) {
    st = go(&c, 700, 0.2, 4, 0);
    check("a howl trips the guard", st.guarding, st.guarding);
    /* everything at its most: no overflow past full scale, no NaN, then it dies away */
    c.s.decay = c.s.mix = c.s.shimmer = c.s.mic = c.s.density = c.s.pad = c.s.level = c.s.size = c.s.mod = c.s.width = 1;
    c.gain_db = 40; c.out_db = 6;
    go(&c, 220, 0.9, 40, 1);
    check("all at maximum: the peak", pk <= 1.0 && pk > 0.05, pk);
    float mx = 0; for (int i = 0; i < AU_LINES * AU_LINE_LEN; i++) mx = fmaxf(mx, fabsf(LN[i] * FROM_LINE));
    printf("     the lines' peak now: %.2f of %.0f\n", mx, LINE_FS);
    c.hush = 1; go(&c, 220, 0, 20, 0); go(&c, 220, 0, 2, 0);
    check("HUSH: silent", pk < 0.05, pk);
    c.s.level = 0; c.s.shimmer = 0; c.s.mic = 0; c.s.decay = 0; c.hush = 0; go(&c, 220, 0, 60, 0); go(&c, 220, 0, 2, 0);
    check("level 0, short tail: silent (no buzz left)", pk < 0.0002, pk);
    } else {
    st = go(&c, 220, 0, 3600, 0);
    check("an hour of quiet: still in order", isfinite(st.presence) && pk > 0.01 && pk < 0.9, pk);
    }
    printf("%s: %s\n", part, fails ? "ENGINE FAILED" : "engine ok");
    return fails != 0;
}
