/* SPDX-License-Identifier: GPL-3.0-only */
/* Do the koi look like fish the whole time? The pond's own movement code, watched picture by picture while the note
 * looper starts, stops, changes and plays: no koi may leap, go backwards or fold, and its nose must meet the notes. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "fastmath.h"
#include "dsp/koi.h"
#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define NKEYS 27
#define C_WHITE 0xFFFF
typedef struct { int x; } font_t;
static font_t FONT_B, FONT_XS, FONT_S, FONT_L, FONT_M;
static uint16_t cv_px[240 * 80];
static struct { uint32_t magic; au_ctl_t c; int32_t octave; } set;
static au_ctl_t ctl;
static int32_t note0;
static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static uint16_t swap16(uint32_t v) { return (uint16_t)(v << 8 | (v >> 8 & 255)); }
static int32_t text_w(const font_t *f, const char *s) { (void)f; (void)s; return 0; }
static void cv_text(int32_t x, int32_t y, const font_t *f, const char *s, uint16_t c) { (void)x; (void)y; (void)f; (void)s; (void)c; }
#include "../app/pond.c"

static au_status_t st;
static double beat, clk, w_speed, w_bend, w_back, w_miss; static int playing, nn, misses, passes;
static struct { double at; int note; } N[64];
static double LEN(void) { return (double[]){4, 8, 16, 32}[(int)set.c.bars]; }
static void show(void)
{
    st.seq = playing; st.seq_n = nn; st.seq_pos = (float)(beat / LEN());
    for (int i = 0; i < nn; i++) { double d = beat - N[i].at; st.seq_note[i] = (uint32_t)(N[i].at / LEN() * 255) | (uint32_t)N[i].note << 8 | (d >= 0 && d < .5 ? 1u << 16 : 0); }
}
static void run(double sec, int judge)
{
    for (double t = 0; t < sec;) {
        const double dt = .020 + .025 * (rand() % 100) * .01, b0 = beat; pt_t was[2]; int n0 = po.nf;
        for (int k = 0; k < 2; k++) was[k] = po.f[k].p[0];
        t += dt; clk += dt;
        if (playing >= SQ_REC) { beat += dt * set.c.tempo / 60; if (beat >= LEN()) { beat -= LEN(); playing = SQ_PLAY; } }
        show(); pond_step((float)dt, &st);
        for (int k = 0; k < po.nf && k < n0; k++) {
            const pt_t *p = po.f[k].p; double mx = p[0].x - was[k].x, my = p[0].y - was[k].y, hx = p[0].x - p[1].x, hy = p[0].y - p[1].y, hl = hypot(hx, hy) + 1e-9, v = hypot(mx, my) / dt;
            if (v > w_speed) w_speed = v;
            v = -(mx * hx + my * hy) / hl; if (v > w_back) w_back = v;
            for (int i = 1; i < SPN - 1; i++) {   /* how far it turns within a sixth of its length: a fold */
                int a = i - 1, e = i + 2 < SPN ? i + 2 : SPN - 1; double ax = p[a].x - p[i].x, ay = p[a].y - p[i].y, bx = p[i].x - p[e].x, by = p[i].y - p[e].y;
                v = fabs(atan2(ax * by - ay * bx, ax * bx + ay * by)) * 57.3; if (v > w_bend) w_bend = v;
            }
        }
        if (judge) for (int i = 0; i < nn; i++) if (N[i].at > b0 && N[i].at <= beat) {
            float x, y; way_xy(((float)(po.sq_round % po.sq_rep) + SQ_AT(i)) / (float)po.sq_rep, po.sq_r[i], &x, &y);
            const double v = hypot(po.f[0].p[0].x - x, po.f[0].p[0].y - y); passes++; if (v > 10) misses++; if (v > w_miss) w_miss = v;
        }
    }
}
static int bad;
static void verdict(const char *what, double vmax)
{
    const int ok = w_speed < vmax && w_back < .5 && w_bend < 30 && misses * 50 <= passes;
    printf("%s %-34s fastest %4.0f px/s  back %4.1f px  bend %4.0f deg  nose off %4.1f px (%d of %d)\n", ok ? "ok  " : "FAIL", what, w_speed, w_back, w_bend, w_miss, misses, passes);
    bad |= !ok; w_speed = w_bend = w_back = w_miss = 0; misses = passes = 0;
}
static void add(int note) { N[nn].at = beat; N[nn++].note = note; show(); }
int main(void)
{
    static const char *const K[] = {"pixie", "stone", "harp", "ghost", "twins", "butterfly"};
    set.c.tempo = 100; set.c.bars = 1; set.c.time = .5f; set.c.glow = .3f;
    for (int i = 0; i < NRING; i++) po.ring[i].t = -1;
    for (int k = 0; k < 6; k++) for (int bars = 0; bars < 4; bars++) {
        char w[64]; double vm = 240;
        for (int go = 0; go < 60; go++) {        /* begun wherever the koi happen to be */
            set.c.kind = (float)k; set.c.bars = (float)bars; set.c.tempo = 100; nn = 0; playing = SQ_OFF; beat = 0;
            if (go == 0) pond_kind(k);
            run(1.7 + go % 7 * .9 + (rand() % 100) * .02, 0); playing = SQ_REC; add(60); for (int j = 0, m = go % 3 == 2 ? 14 : 3; j < m; j++) { run(.12 + (go % 3 ? .1 * (rand() % 9) : .7), 0); if (playing == SQ_REC) add(48 + rand() % 30); }
            while (playing == SQ_REC) run(.3, 0);
            run(5, 0); run(LEN() * .6 * (go ? 1 : 3), 1);
        }
        snprintf(w, sizeof w, "%s, %d bars", K[k], (int[]){1, 2, 4, 8}[bars]); verdict(w, vm);
    }
    set.c.kind = V_TWINS; pond_kind(V_TWINS); run(2, 0);
    set.c.bars = 1; for (int i = 0; i < 12; i++) { set.c.tempo = (float)(40 + 17 * i); set.c.bars = (float)(i % 4); if (beat >= LEN()) beat = 0; run(1.5, 0); } verdict("twins, BARS and TEMPO turned", 260);
    set.c.tempo = 100; set.c.bars = 1; beat = 0; for (int i = 0; i < 12; i++) { playing = playing ? SQ_OFF : SQ_PLAY; beat = 0; run(.8, 0); } verdict("twins, SEQ on and off", 260);
    ctl.freeze = 1; playing = SQ_OFF; run(4, 0); ctl.freeze = 0; run(3, 0); verdict("twins, frozen", 260);
    for (int i = 0; i < 40; i++) { st.presence = (float)(i % 3) * .5f; run(.4, 0); } verdict("twins, singing", 260);
    playing = SQ_PLAY; beat = 0; for (int i = 0; i < 24; i++) { pond_kind(i % 6); set.c.kind = (float)(i % 6); run(1.1, 0); } verdict("koi changed while it plays", 260);
    return bad;
}
