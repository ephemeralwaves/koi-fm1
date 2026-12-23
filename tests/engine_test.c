/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine alone. voice: the pitch each koi sings; play: keys, freeze, loop; limits: extremes, the guard, a long run;
 * demo DIR: a WAV of a synthetic singer through each koi. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../app/dsp/koi.c"
static int16_t LN[AU_LINES * AU_LINE_LEN], SH[AU_SHIM_LEN], RG[AU_RING], EC[AU_ECHO], SR_[AU_STRINGS * AU_STR_LEN];
static uint8_t LO[AU_LOOP];
static int fails;
static void check(const char *w, int ok, double v) { printf("%-4s %-54s %.3f\n", ok ? "ok" : "FAIL", w, v); fails += !ok; }
static au_ctl_t base(int kind) {
    au_ctl_t c; memset(&c, 0, sizeof c);
    c.kind = kind; c.voice = 1; c.time = 0.35f; c.size = 0.5f; c.drops = 0.8f; c.choir = 0.8f; c.loop = 0.8f; c.play = 1; c.keep = 1; c.tempo = 120; c.bars = 1; c.count = 4;
    c.gain_db = 12; c.sense = 0.5f; c.guard = 1; c.key = 2;
    return c;
}
/* a singer: a glottal pulse train with vibrato through three formants, a little breath */
static double gph, gvib; static svf_t gf[3]; static uint32_t gs = 9;
static float singer(double note, double amp, double vib) {
    static const float HZ[3] = {700, 1150, 2700}, G[3] = {1, .6f, .3f}; svfc_t k; float x, y = 0; double hz;
    gvib += 5.1 / AU_SR; hz = 440 * pow(2, (note + vib * sin(2 * M_PI * gvib) - 69) / 12);
    gph += hz / AU_SR; if (gph >= 1) gph -= 1;
    x = saw((float)gph, (float)(hz / AU_SR)) + 0.02f * noise(&gs);
    for (int i = 0; i < 3; i++) { svf_set(&k, HZ[i], 7); y += G[i] * svf_bp(&gf[i], &k, x); }
    return (float)(amp * y) + 0.0002f * noise(&gs);
}
static double pk; static float cap[1 << 19]; static int ncap;
static FILE *wav;
static void go(au_ctl_t *c, double note, double amp, double sec, double vib) {
    int32_t in[512], out[512]; pk = 0; ncap = 0;
    for (int b = 0; b < (int)(sec * AU_SR / 256); b++) {
        for (int i = 0; i < 256; i++) { double x = singer(note, amp, vib); in[2 * i] = in[2 * i + 1] = (int32_t)(fmax(-.99, fmin(.99, x)) * 8388607); }
        au_process(c, in, out, 256);
        for (int i = 0; i < 256; i++) {
            double a = out[2 * i] / 8388608.0, d = out[2 * i + 1] / 8388608.0;
            if (fabs(a) > pk) pk = fabs(a); if (fabs(d) > pk) pk = fabs(d);
            if (ncap < (1 << 19)) cap[ncap++] = (float)(0.5 * (a + d));
            if (wav) { int16_t s[2] = {(int16_t)(a * 32767), (int16_t)(d * 32767)}; fwrite(s, 2, 2, wav); }
        }
    }
}
static double rms(void) { double s = 0; for (int i = 0; i < ncap; i++) s += cap[i] * cap[i]; return sqrt(s / (ncap + 1)); }
static double tone(double note) {        /* how much of the energy is at a note's harmonics 1..14 */
    double e = 0, tot = 1e-12, f = 440 * pow(2, (note - 69) / 12); int N = 16384, o = ncap - N;
    for (int i = 0; i < N; i++) { double w = .5 - .5 * cos(2 * M_PI * i / N); tot += cap[o + i] * cap[o + i] * w * w; }
    for (int h = 1; h <= 14; h++) { double re = 0, im = 0;
        for (int i = 0; i < N; i++) { double w = .5 - .5 * cos(2 * M_PI * i / N), p = 2 * M_PI * f * h * i / AU_SR; re += cap[o + i] * w * cos(p); im += cap[o + i] * w * sin(p); }
        e += (re * re + im * im) * 2 / N / 1.5; }
    return e / tot;
}
static void key(au_ctl_t *c, int note, int on) { c->ev[c->ev_w % AU_EV] = (uint32_t)(note | on << 8); c->ev_w++; }
static void wopen(const char *p) { wav = fopen(p, "wb"); if (!wav) exit(2); for (int i = 0; i < 44; i++) fputc(0, wav); }
static void wclose(void) { long n = ftell(wav) - 44; uint32_t h[11] = {0x46464952, (uint32_t)n + 36, 0x45564157, 0x20746d66, 16, 2 << 16 | 1, 44100, 176400, 16 << 16 | 4, 0x61746164, (uint32_t)n};
    fseek(wav, 0, 0); fwrite(h, 4, 11, wav); fclose(wav); wav = 0; }
int main(int argc, char **argv) {
    static const char *N[V_N] = {"PIXIE", "STONE", "HARP", "GHOST", "TWINS", "BUTTERFLY"};
    const char *part = argc > 1 ? argv[1] : ""; char w[99]; au_status_t st; au_ctl_t c;
    au_mem_t m = {LN, SH, RG, EC, SR_, LO};
    au_init(&m); c = base(0); c.drops = 0; go(&c, 57, 0, 2, 0);
    if (!strcmp(part, "voice")) {
        static const struct { int k; double off; } T[] = {{V_PIXIE, 12}, {V_STONE, -12}, {V_TWINS, 0}};
        for (int t = 0; t < 3; t++) for (double n = 48; n < 73; n += 6) {
            c = base(T[t].k); c.drops = 0; go(&c, n, 0, .6, 0); go(&c, n, .2, 1.6, 0); au_status(&st);
            snprintf(w, sizeof w, "%s: %.0f sung as %.0f (share of the sound)", N[T[t].k], n, n + T[t].off);
            /* (pixie's own twinkles and scale take a part) */
            double want = n + T[t].off; if (T[t].k == V_PIXIE) want = 12 + n + (snap(n) - n) * .6;
            double q = T[t].k == V_TWINS ? tone(want) + tone(want + .07) + tone(want - .07) : tone(want);   /* (the twins stand apart) */ if (T[t].k == V_STONE) {   /* (it skips now and then to catch up: the middle of three windows) */
                double x = q, y, z; go(&c, n, .2, .4, 0); y = tone(want); go(&c, n, .2, .4, 0); z = tone(want); q = fmax(fmin(x, y), fmin(fmax(x, y), z)); }
            check(w, q > (T[t].k == V_PIXIE ? .2 : .35), q);
            if (T[t].k == V_PIXIE || T[t].k == V_STONE) { double q0 = tone(want + 5.5); check("     and not elsewhere", q0 < q * .6, q0); }
        }
        /* the butterfly's vibrato, a violin's: straight at first, then the pitch rocks 5 to 6 times a second, the loudness barely */
        { static int32_t in[512], out[512]; static double f[4000], at[4000], e[700]; double ph = 0, z = 0, lp = 0, per = 0, T = 0, mid = 0, a0 = 99, a1 = -99, b0 = 99, b1 = -99, lo = 9, hi = 0, t0 = 0, t1 = 0; int nf = 0, up = 0, k = 0, nm = 0;
          c = base(V_BUTTERFLY); c.drops = 0; c.ev_w = ev_r; c.depth = c.time = c.ripples = 0; go(&c, 57, 0, 2, 0);
          for (int b = 0; b < 690; b++) { double s = 0; for (int i = 0; i < 256; i++) { ph += 220 / AU_SR; ph -= floor(ph); in[2 * i] = in[2 * i + 1] = (int32_t)((2 * ph - 1) * .2 * 8388607); } au_process(&c, in, out, 256);
              for (int i = 0; i < 256; i++) { double x = (out[2 * i] + (double)out[2 * i + 1]) / 2 / 8388607, p = lp; s += x * x; z += (x - z) * .025; lp += (z - lp) * .025; per++; T += 1 / AU_SR;
                  if (p <= 0 && lp > 0 && per > 120) { double fr = lp / (lp - p); if (nf < 4000) { f[nf] = 12 * log2(AU_SR / (per - fr) / 220); at[nf++] = T; } per = fr; } } e[b] = sqrt(s / 256); }
          for (int i = 4; i < nf; i++) { double m = 0; for (int q = 0; q < 5; q++) m += f[i - q] / 5; if (at[i] > .13 && at[i] < .24) { a0 = fmin(a0, m); a1 = fmax(a1, m); } if (at[i] > 1.2) { mid += m; nm++; b0 = fmin(b0, m); b1 = fmax(b1, m); } } mid /= nm;
          for (int i = 4; i < nf; i++) if (at[i] > 1.2) { double m = 0; for (int q = 0; q < 5; q++) m += f[i - q] / 5; if (!up && m > mid + .12) { up = 1; if (!k++) t0 = at[i]; t1 = at[i]; } if (m < mid - .12) up = 0; }
          for (int b = 210; b < 685; b++) { double m = 0; for (int q = 0; q < 5; q++) m += e[b + q] / 5; lo = fmin(lo, m); hi = fmax(hi, m); }
          double rate = (k - 1) / (t1 - t0); check("butterfly: the vibrato's rate, a second", rate > 4.7 && rate < 6.2, rate); check("     its width, semitones", b1 - b0 > .5 && b1 - b0 < 1, b1 - b0); check("     a note begins straight", a1 - a0 < .4 * (b1 - b0), a1 - a0); check("     the loudness barely moves", hi / lo < 1.5, hi / lo); }
        c = base(V_TWINS); c.drops = 0; c.tune = 1; c.voice = 1; go(&c, 60.6, 0, .5, 0); go(&c, 60.6, .2, 1.5, 0);
        { double q = tone(snap(60.6)) + tone(snap(60.6) + .07) + tone(snap(60.6) - .07); check("TUNE: 60.6 drawn to its scale note", q > .35, q); }
    } else if (!strcmp(part, "play")) {
        c = base(V_TWINS); key(&c, 72, 1); go(&c, 57, 0, .5, 0); check("a key alone: a droplet", pk > .05, pk); key(&c, 72, 0);
        c.drops = 0; c.voice = 0; key(&c, 64, 1); key(&c, 69, 1); go(&c, 57, .2, 2, .1); check("the choir sings 64 with a hum of 57", tone(64) > .08, tone(64)); check("and 69", tone(69) > .08, tone(69));
        c.freeze = 1; go(&c, 57, 0, 3, 0); check("freeze: still singing 3 s after the hum", rms() > .02, rms());
        key(&c, 64, 0); key(&c, 69, 0); c.freeze = 0; go(&c, 57, 0, 4, 0); go(&c, 57, 0, 1, 0); check("let go: silent", pk < .003, pk);
        c.rec = 1; go(&c, 60, .2, 2, 0); c.rec = 0; go(&c, 60, 0, 1.9, 0); check("a loop plays the take", tone(60) > .3 && rms() > .02, rms()); au_status(&st); check("its length", fabs(st.loop_len - 2) < .05, st.loop_len);
        c.rec = 1; go(&c, 67, .2, 2, 0); c.rec = 0; go(&c, 60, 0, 1.8, 0); check("a layer over it: 60", tone(60) > .1, tone(60)); check("and 67", tone(67) > .1, tone(67)); au_status(&st); check("layers", st.layers == 2, st.layers);
        c.play = 0; go(&c, 60, 0, 1, 0); go(&c, 60, 0, 1, 0); check("stopped", pk < .003, pk); c.play = 1; c.clear_seq++; go(&c, 60, 0, 1, 0); check("cleared", pk < .003, pk);
        c = base(V_HARP); c.ev_w = ev_r; go(&c, 62, .2, 2, .1); au_status(&st); check("a hum plucks the harp", st.drop_n > 4, st.drop_n);
        /* the twins: a short "ah" comes back twice, left then right */
        c = base(V_TWINS); c.drops = 0; c.ev_w = ev_r; c.clear_seq = 7; go(&c, 57, 0, 2, 0); go(&c, 57, .2, .15, 0);
        { double e[3]; go(&c, 57, 0, .13, 0); for (int j = 0; j < 2; j++) { go(&c, 57, 0, .16, 0); e[j] = rms(); if (!j) go(&c, 57, 0, .11, 0); } go(&c, 57, 0, .3, 0); go(&c, 57, 0, .2, 0); e[2] = rms();
          check("twins: the first echo", e[0] > .02, e[0]); check("the second, softer", e[1] > .012 && e[1] < e[0], e[1]); check("and no third", e[2] < e[1] * .15, e[2]); }
        c = base(V_BUTTERFLY); c.drops = 0; c.ev_w = ev_r; go(&c, 57, 0, 2, 0); go(&c, 57, .2, .8, 0); go(&c, 57, 0, .35, 0); go(&c, 57, 0, .1, 0); double q0 = rms();
        c = base(V_STONE); c.drops = 0; c.ev_w = ev_r; slow_late = 0; go(&c, 57, 0, 2, 0); slow_late = 0; go(&c, 57, .2, .8, 0); go(&c, 57, 0, .35, 0); go(&c, 57, 0, .1, 0);
        check("stone drags on after you stop", rms() > .02 && rms() > 5 * q0, rms());
        /* the arpeggio */
        { static const struct { int mode, oct; int n[8]; } A[] = {{AM_UP, 0, {60, 64, 67, 60, 64, 67, 60, 64}}, {AM_DOWN, 0, {67, 64, 60, 67, 64, 60, 67, 64}}, {AM_UPDOWN, 0, {60, 64, 67, 64, 60, 64, 67, 64}}, {AM_ORDER, 0, {64, 60, 67, 64, 60, 67, 64, 60}}, {AM_UP, 1, {60, 64, 67, 72, 76, 79, 60, 64}}};
          static const char *MN[] = {"up", "down", "up and down", "order", "up, 2 octaves"};
          for (int a = 0; a < 5; a++) { c = base(V_BUTTERFLY); c.ev_w = ev_r; c.arp = 0; go(&c, 57, 0, .3, 0); c.arp = 1; c.tempo = 120; c.arp_div = AD_8; c.arp_mode = A[a].mode; c.arp_oct = A[a].oct;
            au_status(&st); uint32_t d0 = st.drop_n; key(&c, 64, 1); key(&c, 60, 1); key(&c, 67, 1); go(&c, 57, 0, 1.9, 0); au_status(&st);
            int ok = st.drop_n - d0 == 8; for (int j = 0; j < 8; j++) ok &= (int)st.drop_note[(d0 + j) & 7] == A[a].n[j]; snprintf(w, sizeof w, "arp %s: 8 steps in 1.9 s, in order", MN[a]); check(w, ok, st.drop_n - d0);
            key(&c, 64, 0); key(&c, 60, 0); key(&c, 67, 0); go(&c, 57, 0, .5, 0); au_status(&st); d0 = st.drop_n; go(&c, 57, 0, .6, 0); au_status(&st); check("     keys up: it stops", st.drop_n == d0, st.drop_n - d0); }
          c.latch = 1; key(&c, 60, 1); key(&c, 60, 0); go(&c, 57, 0, .5, 0); au_status(&st); uint32_t d0 = st.drop_n; go(&c, 57, 0, 1.01, 0); au_status(&st); check("latched: it goes on", st.drop_n - d0 >= 3, st.drop_n - d0);
          key(&c, 72, 1); go(&c, 57, 0, 1.2, 0); au_status(&st); int ok = 1; for (int j = 1; j < 5; j++) ok &= ((int)st.drop_note[(st.drop_n - j) & 7] - 72) % 12 == 0 && st.drop_note[(st.drop_n - j) & 7] >= 72; check("a new chord takes its place", ok, st.arp_note);
          c.latch = 0; key(&c, 72, 0); go(&c, 57, 0, .5, 0); au_status(&st); check("latch off: it stops", st.arp_note == 0, st.arp_note); }
    } else if (!strcmp(part, "chord")) {
        /* a sung note's chord: so many notes, in order, once; held on, once more after a rest */
        { static const struct { int ch, n, fall, count; const char *w; int d[8]; } R[] = {{AC_MAJ, 57, AM_UP, 4, "A major up", {0, 4, 7, 12}}, {AC_MIN, 57, AM_UP, 4, "A minor up", {0, 3, 7, 12}}, {AC_PENT, 57, AM_UP, 5, "A pentatonic up", {0, 2, 4, 7, 9}},
            {AC_MIN, 54, AM_DOWN, 4, "F# minor down", {12, 7, 3, 0}}, {AC_MAJ, 64, AM_UPDOWN, 5, "E major up and down", {0, 4, 7, 4, 0}}, {AC_MAJ, 57, AM_UP, 8, "A major up, 8 notes", {0, 4, 7, 12, 16, 19, 24, 28}}, {AC_MAJ, 57, AM_UP, 1, "one note", {0}}};
          for (int a = 0; a < 7; a++) for (int k = 0; k < V_N; k++) { if (a && a != 3 && k != V_TWINS && k != V_HARP) continue;
            c = base(k); c.ev_w = ev_r; c.tune = 0; go(&c, 57, 0, 1, 0); c.chord = R[a].ch; c.fall = R[a].fall; c.count = R[a].count; go(&c, 57, 0, 2.5, 0); au_status(&st); uint32_t d = st.drop_n; int ok = 1, root = 0, got[200], ng = 0;
            for (int j = 0; j < 90; j++) { go(&c, R[a].n, j < 24 ? .2 : 0, .05, 0); au_status(&st); if (j == 20) root = (int)st.root;
              for (; d != st.drop_n; d++) if (ng < 200) got[ng++] = (int)(st.drop_note[d & 7] + .5); }
            int want = k == V_HARP || k == V_PIXIE || k == V_BUTTERFLY ? root : R[a].n, from = k == V_HARP ? ng - R[a].count : 0;   /* (these three pull the voice into the scale; the harp plucks your note first) */
            ok = root == want && from >= 0 && from <= 2 && ng - from == R[a].count; for (int j = 0; j < R[a].count && ok; j++) ok &= got[from + j] == 60 + (root + 120) % 12 + R[a].d[j];
            snprintf(w, sizeof w, "%s, %s: just those, in order", N[k], R[a].w); check(w, ok, ng); }
          c = base(V_TWINS); c.ev_w = ev_r; go(&c, 57, 0, 1, 0); c.chord = AC_MAJ; au_status(&st); uint32_t h0 = st.drop_n; go(&c, 57, .2, 8, 0); au_status(&st); check("held for 8 s: it rests between", st.drop_n - h0 >= 8 && st.drop_n - h0 <= 12, st.drop_n - h0);
          h0 = st.drop_n; for (int j = 0; j < 8; j++) go(&c, j & 1 ? 57 : 62, .2, .25, 0); au_status(&st); check("eight quick notes: not a flood", st.drop_n - h0 >= 6 && st.drop_n - h0 <= 16, st.drop_n - h0);
          c = base(V_TWINS); c.ev_w = ev_r; c.chord = AC_MAJ; go(&c, 57, .2, 1, 0); au_status(&st); int r1 = (int)st.root; go(&c, 62, .2, .5, 0); au_status(&st); check("a new note, a new chord", r1 == 57 && (int)st.root == 62, st.root); }
    } else if (!strcmp(part, "instr")) {
        static const char *IN[IN_N] = {"WATER", "STRINGS", "KALIMBA", "BELL", "GLASS", "BOWL", "MIST", "FLUTE", "WHALE"};
        static const int LOW[IN_N] = {0, 0, 0, 0, 0, -12, -12, 0, -12}, SLOW[IN_N] = {0, 0, 0, 0, 1, 0, 1, 1, 1};
        c = base(V_TWINS); c.depth = c.ripples = 0; go(&c, 57, 0, .5, 0);
        for (int k = 0; k < IN_N; k++) {
            c.ev_w = ev_r; c.instr = k; go(&c, 57, 0, 1, 0); go(&c, 57, 0, 9, 0);
            pk = 0; key(&c, 65, 1); go(&c, 57, 0, .6, 0); double p1 = pk, r1 = rms(); go(&c, 57, 0, k == IN_STRINGS ? .5 : 1.2, 0); double t = tone(65 + LOW[k]), off = fmax(tone(64 + LOW[k]), tone(66 + LOW[k])), r2 = rms();
            snprintf(w, sizeof w, "%-8s in tune (share of the sound)", IN[k]); check(w, t > (k == IN_FLUTE || k == IN_WHALE ? .2 : .33) && t > 5 * off, t);   /* (a still sine measures .44; vibrato spreads it) */
            check("         as loud as the others", r1 > .02 && p1 < .7, r1);
            go(&c, 57, 0, 2, 0); go(&c, 57, 0, 1.2, 0); double r3 = rms(); if (SLOW[k]) check("         lasts while held", r3 > .6 * r2, r3 / r2);
            key(&c, 65, 0); go(&c, 57, 0, 10, 0); go(&c, 57, 0, .3, 0); check("         then dies away", rms() < .0015, rms());
            c.rain = 1; pk = 0; for (int j = 0; j < 20; j++) go(&c, 57, 0, 1, 0); check("         rain: no overload", pk > .03 && pk < .95, pk); c.rain = 0;
        }
        /* a voice cut short must not click: the steepest step between samples, against one note's own */
        for (int k = IN_GLASS; k <= IN_MIST; k++) { double j1 = 0, j2 = 0; c = base(V_TWINS); c.depth = c.ripples = 0; c.instr = k; c.ev_w = ev_r; go(&c, 57, 0, 1, 0); go(&c, 57, 0, 12, 0);
            for (int j = 0; j < 8; j++) key(&c, 60 + j, 1); go(&c, 57, 0, .5, 0); go(&c, 57, 0, .3, 0); for (int i = 1; i < ncap; i++) j1 = fmax(j1, fabs(cap[i] - cap[i - 1]));
            for (int j = 8; j < 13; j++) key(&c, 60 + j, 1); go(&c, 57, 0, .3, 0); for (int i = 1; i < ncap; i++) j2 = fmax(j2, fabs(cap[i] - cap[i - 1]));
            snprintf(w, sizeof w, "%s: 13 keys, no click", IN[k]); check(w, j2 < 3 * j1, j2 / j1); }
    } else if (!strcmp(part, "loops")) {
        c = base(V_TWINS); c.instr = IN_KALIMBA; c.ev_w = ev_r; go(&c, 57, 0, 1, 0); c.seq = 1; go(&c, 57, 0, 1, 0); au_status(&st); check("it waits for a note", st.seq == SQ_WAIT && !st.seq_n, st.seq);
        /* sung: A3 C4 E4 A3, 0.5 s apart, into 2 bars at 120 (4 s) */
        { static const int T[4] = {57, 60, 64, 57}; for (int j = 0; j < 4; j++) { go(&c, T[j], .2, .4, 0); go(&c, 57, 0, .6, 0); } go(&c, 57, 0, .15, 0); au_status(&st);
          int ok = st.seq_n == 4; double worst = 0; for (int j = 0; j < 4 && ok; j++) { ok &= (int)(st.seq_note[j] >> 8 & 127) == T[j]; worst = fmax(worst, fabs((st.seq_note[j] & 255) * 4 / 255. - j)); }
          check("four sung notes kept, as sung", ok, st.seq_n); check("     each in its place (s)", worst < .06, worst); check("     then it plays", st.seq == SQ_PLAY, st.seq);
          uint32_t d = st.drop_n; double at[9]; int n[9], k = 0; for (int j = 0; j < 1600 && k < 8; j++) { go(&c, 57, 0, .00581, 0); au_status(&st); for (; d != st.drop_n && k < 8; d++) { n[k] = (int)st.drop_note[d & 7]; at[k++] = j * 256 / AU_SR; } }
          ok = k == 8 && n[0] == T[1] && n[1] == T[2] && n[2] == T[3] && n[3] == T[0]; double gap = 0; for (int j = 4; j < k; j++) { gap = fmax(gap, fabs(at[j] - at[j - 4] - 4)); ok &= n[j] == n[j - 4]; }
          check("     round and round, the same", ok, k); check("     every 4 s (error, s)", k == 8 && gap < .01, gap); }
        c.tempo = 240; go(&c, 57, 0, .1, 0); au_status(&st); { uint32_t d = st.drop_n; go(&c, 57, 0, 4, 0); au_status(&st); check("twice the tempo: twice the notes", st.drop_n - d == 8, st.drop_n - d); }
        c.instr = IN_BOWL; go(&c, 57, 0, 2, 0); check("another instrument, the same notes", rms() > .02, rms());
        c.seq = 0; go(&c, 57, 0, 14, 0); { au_status(&st); uint32_t d = st.drop_n; go(&c, 57, 0, 3, 0); au_status(&st); check("off: silent", st.drop_n == d && rms() < .002, rms()); }
        c.seq = 1; go(&c, 57, 0, 2, 0); au_status(&st); check("on again: it remembers", st.seq == SQ_PLAY && st.seq_n == 4, st.seq_n);
        c.seq_clear++; go(&c, 57, 0, .1, 0); au_status(&st); check("held: new notes", st.seq == SQ_WAIT && !st.seq_n, st.seq_n);
        /* played, a pad held: it must let go */
        c.instr = IN_MIST; c.tempo = 120; key(&c, 60, 1); go(&c, 57, 0, 1, 0); key(&c, 60, 0); go(&c, 57, 0, 3.05, 0); go(&c, 57, 0, .9, 0); au_status(&st); check("a key: kept and played", st.seq == SQ_PLAY && st.seq_n == 1 && rms() > .02, rms());
        c.seq = 0; go(&c, 57, 0, 9, 0); go(&c, 57, 0, .5, 0); check("     no note hangs", rms() < .001, rms());
        /* drift: varied, but in the chord and near */
        c.seq_clear++; c.seq = 1; c.instr = IN_KALIMBA; c.chord = AC_MIN; c.drift = 0; go(&c, 57, .2, .6, 0); for (int j = 0; j < 3; j++) { go(&c, 57, 0, .5, 0); key(&c, 69, 1); go(&c, 57, 0, .1, 0); key(&c, 69, 0); } go(&c, 57, 0, 6, 0); c.drift = 1;
        { au_status(&st); uint32_t d = st.drop_n; int n = 0, other = 0, bad = 0; for (int j = 0; j < 800; j++) { go(&c, 57, 0, .05, 0); au_status(&st); for (; d != st.drop_n; d++) { int q = (int)st.drop_note[d & 7], pc = (q - 57 + 120) % 12; n++; other += q != 57 && q != 69; bad += !(pc == 0 || pc == 3 || pc == 7); } }
          check("drift: some left out", n > 15 && n < 39, n); check("     some changed", other > 4, other); check("     all in the chord", !bad, bad); }
        /* a full memory and a turned BARS knob must not break it */
        c = base(V_TWINS); c.ev_w = ev_r; c.seq = 1; c.seq_clear = 9; c.bars = 3; c.tempo = 60; for (int j = 0; j < 150; j++) { key(&c, 60 + j % 12, 1); go(&c, 57, 0, .05, 0); key(&c, 60 + j % 12, 0); go(&c, 57, 0, .05, 0); } au_status(&st); check("150 notes: it keeps the first 64", st.seq_n == 64, st.seq_n);
        go(&c, 57, 0, 20, 0); c.bars = 0; go(&c, 57, 0, 5, 0); au_status(&st); check("fewer bars while it plays", st.seq == SQ_PLAY && st.seq_pos <= 1, st.seq_pos);
        /* notes switched on and off out of digital silence: no others may be heard */
        { static const double F[3] = {196, 246.94, 293.66}; static int32_t in[512], out[512]; double ph = 0; c = base(V_TWINS); c.ev_w = ev_r; c.seq = 1; c.seq_clear = 9; c.clear_seq = 19; for (int b = 0; b < 690; b++) au_process(&c, in, out, 256); c.seq_clear = 10;
          for (int b = 0; b < 172 * 5; b++) { int seg = b / 172, on = seg < 3 && b % 172 < 100; for (int i = 0; i < 256; i++) { ph += F[seg % 3] / AU_SR; ph -= floor(ph); in[2 * i] = in[2 * i + 1] = on ? (int32_t)((2 * ph - 1) * 670000) : 0; } au_process(&c, in, out, 256); }
          au_status(&st); int ok = st.seq_n == 3; for (int j = 0; j < 3 && ok; j++) ok &= (int)(st.seq_note[j] >> 8 & 127) == (int[]){55, 59, 62}[j]; check("notes out of dead silence: those three and no other", ok, st.seq_n); c.seq_clear = 9; }
        /* the voice loop's memory */
        for (int k = 0; k < 2; k++) { c = base(V_TWINS); c.ev_w = ev_r; c.seq_clear = 9; c.clear_seq = 20 + k; c.keep = k ? 1 : .6; go(&c, 57, 0, 2, 0); c.rec = 1; go(&c, 60, .2, 1, 0); c.rec = 0; go(&c, 57, 0, 1, 0); go(&c, 57, 0, 1, 0); double r0 = rms(); go(&c, 57, 0, 17, 0); go(&c, 57, 0, 1, 0); double r1 = rms(), db = 20 * log10(r1 / r0); au_status(&st);
          if (k) { check("MEMORY 100: as loud 18 rounds on (dB)", fabs(db) < .3, db); check("     its layer whole", st.layer[0] > .99, st.layer[0]); }
          else { check("MEMORY 60: 18 rounds fade it as reckoned (dB)", fabs(db - 16 * 20 * log10(1 - .4 * pow(.4, 1.5))) < 1, db)   /* (written back every other round, heard the round after: 16 of them) */; check("     its lily pad too", st.layer[0] < .25 && st.layer[0] > .08, st.layer[0]); check("     still the same note", tone(60) > .3, tone(60)); go(&c, 57, 0, 20, 0); go(&c, 57, 0, 1, 0); au_status(&st); check("     in the end it is gone", !st.layers && st.loop_len == 0 && rms() < .003, rms());
            c.rec = 1; go(&c, 64, .2, 1.5, 0); c.rec = 0; go(&c, 57, 0, .5, 0); au_status(&st); check("     and a new loop begins", st.layers == 1 && fabs(st.loop_len - 1.5) < .05, st.loop_len); } }
    } else if (!strcmp(part, "limits")) {
        for (int k = 0; k < V_N; k++) { c = base(k); c.ev_w = ev_r; c.depth = c.ripples = c.glow = c.rain = c.drops = c.choir = c.loop = c.time = c.size = c.flutter = 1; c.gain_db = 40; c.out_db = 6; c.body = k & 1 ? 1 : -1; c.shift = k & 2 ? 12 : -12; c.rec = k & 1;
            for (int j = 0; j < 7; j++) key(&c, 50 + 5 * j, 1); go(&c, 45 + 6 * k, .9, 8, .3); snprintf(w, sizeof w, "%s, all at maximum: the peak", N[k]); check(w, pk <= 1 && pk > .05, pk); for (int j = 0; j < 7; j++) key(&c, 50 + 5 * j, 0); go(&c, 50, 0, .2, 0); }
        c = base(V_TWINS); c.ev_w = ev_r; c.clear_seq = 1; go(&c, 77, .3, 4, 0); au_status(&st); check("a rigid tone trips the guard", st.guarding, st.guarding);
        for (int j = 0; j < 40; j++) go(&c, 57, 0, 10, 0); check("then quiet for minutes: silent", pk < .001, pk);
        c.rain = .5; c.depth = c.ripples = c.glow = .6; for (int j = 0; j < 40; j++) go(&c, 57, 0, 10, 0); check("rain for minutes: steady", isfinite(pk) && pk > .02 && pk < .95, pk);
    } else if (!strcmp(part, "demo") && argc > 2) {
        static const int TUNE[] = {62, 64, 66, 69, 71, 69, 66, 62};
        for (int k = 0; k < V_N; k++) { snprintf(w, sizeof w, "%s/%d_%s.wav", argv[2], k + 1, N[k]); wopen(w); c = base(k); c.ev_w = ev_r; c.depth = .5; c.ripples = .4; c.glow = .4;
            double lv = 0; for (int j = 0; j < 8; j++) { go(&c, TUNE[j] - 7, .2, .55, .15); lv += rms() / 8; go(&c, 57, 0, .12, 0); } printf("%-10s level while singing %.3f\n", N[k], lv);
            key(&c, 62, 1); key(&c, 66, 1); key(&c, 69, 1); go(&c, 55, .2, 2.5, .15); key(&c, 62, 0); key(&c, 66, 0); key(&c, 69, 0); go(&c, 57, 0, 3, 0); wclose(); }
        return 0;
    }
    printf("%s: %s\n", part, fails ? "ENGINE FAILED" : "engine ok");
    return fails != 0;
}
