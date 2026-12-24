/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine alone. voice: the pitch each koi sings; play: keys, mute, loop; limits: extremes, the guard, a long run;
 * demo DIR: a WAV of a synthetic singer through each koi. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../app/dsp/koi.c"
static int16_t LN[AU_LINES * AU_LINE_LEN], SH[AU_SHIM_LEN], RG[AU_RING], EC[AU_ECHO], SR_[AU_STRINGS * AU_STR_LEN];
static uint8_t LO[AU_LOOP];
static int fails;
static uint32_t h0_;
static void check(const char *w, int ok, double v) { printf("%-4s %-54s %.3f\n", ok ? "ok" : "FAIL", w, v); fails += !ok; }
static au_ctl_t base(int kind) {
    au_ctl_t c; memset(&c, 0, sizeof c);
    c.kind = kind; c.voice = 1; c.time = 0.35f; c.size = 0.5f; c.drops = 0.8f; c.choir = 0.8f; c.loop = 0.8f; c.play = 1; c.keep = 1; c.tempo = 120; c.bars = 1; c.answer = .5f;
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
static int tone_n = 16384;               /* (shorter for a voice with vibrato: a long look smears it) */
static double tone(double note) {        /* how much of the energy is at a note's harmonics 1..14 */
    double e = 0, tot = 1e-12, f = 440 * pow(2, (note - 69) / 12); int N = tone_n, o = ncap - N;
    for (int i = 0; i < N; i++) { double w = .5 - .5 * cos(2 * M_PI * i / N); tot += cap[o + i] * cap[o + i] * w * w; }
    for (int h = 1; h <= 14; h++) { double re = 0, im = 0;
        for (int i = 0; i < N; i++) { double w = .5 - .5 * cos(2 * M_PI * i / N), p = 2 * M_PI * f * h * i / AU_SR; re += cap[o + i] * w * cos(p); im += cap[o + i] * w * sin(p); }
        e += (re * re + im * im) * 2 / N / 1.5; }
    return e / tot;
}
static double near(double note) { double m = 0; for (int i = -3; i <= 3; i++) m = fmax(m, tone(note + i * .08)); return m; }   /* (vibrato carries a note about) */
static void key(au_ctl_t *c, int note, int on) { c->ev[c->ev_w % AU_EV] = (uint32_t)(note | on << 8); c->ev_w++; }
static void wopen(const char *p) { wav = fopen(p, "wb"); if (!wav) exit(2); for (int i = 0; i < 44; i++) fputc(0, wav); }
static void wclose(void) { long n = ftell(wav) - 44; uint32_t h[11] = {0x46464952, (uint32_t)n + 36, 0x45564157, 0x20746d66, 16, 2 << 16 | 1, 44100, 176400, 16 << 16 | 4, 0x61746164, (uint32_t)n};
    fseek(wav, 0, 0); fwrite(h, 4, 11, wav); fclose(wav); wav = 0; }
int main(int argc, char **argv) {
    static const char *N[V_N] = {"PIXIE", "STONE", "SIREN", "GHOST", "TWINS", "QUEEN MOTH", "LOON", "AURORA"};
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
        /* the queen moth's vibrato, a violin's: straight at first, then the pitch rocks 5 to 6 times a second, the loudness barely */
        { static int32_t in[512], out[512]; static double f[4000], at[4000], e[700]; double ph = 0, z = 0, lp = 0, per = 0, T = 0, mid = 0, a0 = 99, a1 = -99, b0 = 99, b1 = -99, lo = 9, hi = 0, t0 = 0, t1 = 0; int nf = 0, up = 0, k = 0, nm = 0;
          c = base(V_MOTH); c.drops = 0; c.ev_w = ev_r; c.depth = c.time = c.ripples = 0; go(&c, 57, 0, 2, 0);
          for (int b = 0; b < 690; b++) { double s = 0; for (int i = 0; i < 256; i++) { ph += 220 / AU_SR; ph -= floor(ph); in[2 * i] = in[2 * i + 1] = (int32_t)((2 * ph - 1) * .2 * 8388607); } au_process(&c, in, out, 256);
              for (int i = 0; i < 256; i++) { double x = (out[2 * i] + (double)out[2 * i + 1]) / 2 / 8388607, p = lp; s += x * x; z += (x - z) * .025; lp += (z - lp) * .025; per++; T += 1 / AU_SR;
                  if (p <= 0 && lp > 0 && per > 120) { double fr = lp / (lp - p); if (nf < 4000) { f[nf] = 12 * log2(AU_SR / (per - fr) / 220); at[nf++] = T; } per = fr; } } e[b] = sqrt(s / 256); }
          for (int i = 4; i < nf; i++) { double m = 0; for (int q = 0; q < 5; q++) m += f[i - q] / 5; if (at[i] > .13 && at[i] < .24) { a0 = fmin(a0, m); a1 = fmax(a1, m); } if (at[i] > 1.2) { mid += m; nm++; b0 = fmin(b0, m); b1 = fmax(b1, m); } } mid /= nm;
          for (int i = 4; i < nf; i++) if (at[i] > 1.2) { double m = 0; for (int q = 0; q < 5; q++) m += f[i - q] / 5; if (!up && m > mid + .12) { up = 1; if (!k++) t0 = at[i]; t1 = at[i]; } if (m < mid - .12) up = 0; }
          for (int b = 210; b < 685; b++) { double m = 0; for (int q = 0; q < 5; q++) m += e[b + q] / 5; lo = fmin(lo, m); hi = fmax(hi, m); }
          double rate = (k - 1) / (t1 - t0); check("queen moth: the vibrato's rate, a second", rate > 4.7 && rate < 6.2, rate); check("     its width, semitones", b1 - b0 > .5 && b1 - b0 < 1, b1 - b0); check("     a note begins straight", a1 - a0 < .4 * (b1 - b0), a1 - a0); check("     the loudness barely moves", hi / lo < 1.5, hi / lo); }
        for (int n = 50; n < 75; n += 8) { c = base(V_MOTH); c.drops = 0; c.ev_w = ev_r; c.depth = c.ripples = 0; go(&c, n, 0, .7, 0); go(&c, n, .2, 1.4, .1);   /* it must not screech */
            double e = 0, t = 1e-12, x[4] = {0}; for (int i = ncap / 4; i < ncap; i++) { double v = cap[i]; t += v * v; for (int q = 0; q < 4; q++) { x[q] += (v - x[q]) * .39; v -= x[q]; } e += v * v; }
            snprintf(w, sizeof w, "queen moth at %d: no screech (share above 3.5 kHz, %%)", n); check(w, 100 * e / t < .03, 100 * e / t); }
        c = base(V_TWINS); c.drops = 0; c.tune = 1; c.voice = 1; go(&c, 60.6, 0, .5, 0); go(&c, 60.6, .2, 1.5, 0);
        { double q = tone(snap(60.6)) + tone(snap(60.6) + .07) + tone(snap(60.6) - .07); check("TUNE: 60.6 drawn to its scale note", q > .35, q); }
    } else if (!strcmp(part, "play")) {
        c = base(V_TWINS); key(&c, 72, 1); go(&c, 57, 0, .5, 0); check("a key alone: a droplet", pk > .05, pk); key(&c, 72, 0);
        c.drops = 0; c.voice = 0; key(&c, 64, 1); key(&c, 69, 1); go(&c, 57, .2, 2, .1); check("the choir sings 64 with a hum of 57", tone(64) > .08, tone(64)); check("and 69", tone(69) > .08, tone(69));
        key(&c, 64, 0); key(&c, 69, 0); go(&c, 57, 0, 4, 0); go(&c, 57, 0, 1, 0); check("let go: silent", pk < .003, pk);
        c.rec = 1; go(&c, 60, .2, 2, 0); c.rec = 0; go(&c, 60, 0, 1.9, 0); check("a loop plays the take", tone(60) > .3 && rms() > .02, rms()); au_status(&st); check("its length", fabs(st.loop_len - 2) < .05, st.loop_len);
        c.rec = 1; go(&c, 67, .2, 2, 0); c.rec = 0; go(&c, 60, 0, 1.8, 0); check("a layer over it: 60", tone(60) > .1, tone(60)); check("and 67", tone(67) > .1, tone(67)); au_status(&st); check("layers", st.layers == 2, st.layers);
        c.play = 0; go(&c, 60, 0, 1, 0); go(&c, 60, 0, 1, 0); check("stopped", pk < .003, pk); c.play = 1; c.clear_seq++; go(&c, 60, 0, 1, 0); check("cleared", pk < .003, pk);
        /* the siren: a third and a fifth over you, the chord's or the scale's */
        { static const struct { int ch, sc, n; int a, b; const char *w; } S[] = {{AC_MAJ, 0, 57, 4, 7, "major"}, {AC_MIN, 0, 57, 3, 7, "minor"}, {AC_OFF, 6, 57, 4, 7, "D major's A"}, {AC_OFF, 6, 64, 3, 7, "D major's E"}};
          tone_n = 4096; for (int q = 0; q < 4; q++) { c = base(V_SIREN); c.ev_w = ev_r; c.drops = 0; c.guard = 0; c.chord = S[q].ch; c.scale = S[q].sc; c.key = 2; c.depth = c.ripples = 0; go(&c, 57, 0, 1, 0); go(&c, S[q].n, .2, 1.2, 0);
            double t0 = near(S[q].n), t1 = near(S[q].n + S[q].a), t2 = near(S[q].n + S[q].b), no = fmax(near(S[q].n + S[q].a + (S[q].a == 4 ? -1 : 1)), near(S[q].n + 6)); snprintf(w, sizeof w, "siren, %s: +%d and +%d", S[q].w, S[q].a, S[q].b); check(w, t0 > .1 && t1 > 1.5 * no && t2 > 1.5 * no && t1 > .04 && t2 > .015, fmin(t1, t2)); printf("       %.2f %.2f %.2f, not %.2f\n", t0, t1, t2, no); } tone_n = 16384; }
        /* the loon: quiet while you sing, then your tune, an octave of its own; it gives way; it does not answer itself */
        /* aurora: your own note; wide; and its hall lasts a few seconds */
        for (int q = 0; q < 4; q++) { static const int S[4] = {45, 52, 60, 69}; c = base(V_AURORA); c.ev_w = ev_r; c.drops = 0; c.depth = c.ripples = 0; go(&c, 57, 0, 3, 0); go(&c, S[q], .2, 1.5, 0); au_status(&st); double t0 = near(S[q]);
          snprintf(w, sizeof w, "AURORA: %d sung is still %d", S[q], S[q]); check(w, t0 > .3 && t0 > 5 * near(S[q] + 6) && fabs(st.sung - S[q]) < .3, t0); }
        { double e[2]; c = base(V_AURORA); c.ev_w = ev_r; c.drops = 0; c.depth = .5; c.ripples = 0; go(&c, 57, 0, 3, 0); go(&c, 57, .2, 2, 0); go(&c, 57, 0, .5, 0); go(&c, 57, 0, .4, 0); e[0] = rms(); go(&c, 57, 0, 1, 0); go(&c, 57, 0, .4, 0); e[1] = rms();
          double t60 = 60 * 1.4 / (20 * log10(e[0] / e[1])); check("     its hall, REVERB half way: 3 to 7 s", t60 > 3 && t60 < 7, t60); }
        /* no note begins an octave too low */
        { int low = 0, all = 0; for (int s = 45; s <= 76; s++) for (int g = 0; g < 4; g++) { c = base(V_TWINS); c.ev_w = ev_r; c.drops = 0; go(&c, s, 0, .5 + .0061 * g, 0); for (int j = 0; j < 30; j++) { go(&c, s, .2, .0059, 0); if (E.voiced) { all++; low += fabs(E.note - s) > 5; } } } check("a note begins where it is, not an octave off", low * 100 <= all, (double)low / all); printf("       %d of %d\n", low, all); }
        { c = base(V_LOON); c.ev_w = ev_r; c.drops = 0; c.depth = c.ripples = 0; c.key = 2; c.scale = 6; go(&c, 57, 0, 2, 0); int calls = 0, seen[64], ns = 0; double t = 0, first = 0, last = 0;
          static const int T[3] = {57, 62, 59}; for (int j = 0; j < 3; j++) { go(&c, T[j], .2, .6, 0); calls += lo.state >= LO_WAIT; } check("loon: it waits while you sing", !calls, calls);
          for (int j = 0; j < 800; j++) { go(&c, 57, 0, .00581, 0); t += .0058; au_status(&st); if (lo.state == LO_CALL) { if (first == 0) first = t; last = t; int q = (int)floor(lo.now + .5); if (lo.g > .05 && (!ns || seen[ns - 1] != q) && ns < 64) seen[ns++] = q; } }
          check("     then calls, soon (s)", first > .25 && first < .5, first); check("     for as long as you sang (s)", fabs(last - first - 1.8) < .3, last - first);
          int a = 0, k = 0; for (; k < ns; k++) if (a < 3 && (seen[k] - T[a]) % 12 == 0 && seen[k] > 66) a++; check("     your notes, in order", a >= 2 && (seen[0] - 57) % 12 == 0, a); printf("       it sang"); for (k = 0; k < ns; k++) printf(" %d", seen[k]); puts("");
          { double off = 0; c.tune = 0; c.scale = 6; c.key = 0; go(&c, 61, .2, 1, 0); int m = 0; for (int j = 0; j < 400; j++) { go(&c, 57, 0, .00581, 0); if (lo.state == LO_CALL && lo.g > .05 && m++ < 80) off = fmax(off, fabs(lo.now - floor(lo.now + .5))); } check("     never between two notes", m > 80 && off < .12, off); go(&c, 57, 0, 3, 0); }
          check("     then it is still", lo.state == LO_IDLE && lo.g == 0, lo.g);
          go(&c, 57, .2, 1.6, 0); go(&c, 57, 0, 1.4, 0); int was = lo.state; go(&c, 64, .2, .5, 0); check("you sing over it: it listens", was == LO_CALL && lo.state == LO_HEAR && lo.g < .01, lo.g); go(&c, 57, 0, 4, 0);
          go(&c, 57, .2, .02, 0); go(&c, 57, 0, 2, 0); check("a click is no song", lo.state == LO_IDLE, lo.state);
          /* its own call in the microphone, a little later and softer */
          static int32_t in[512], out[512], d[40][512]; int n2 = 0, p = LO_IDLE; go(&c, 57, .2, 1.2, 0); for (int b = 0; b < 172 * 14; b++) { for (int i = 0; i < 512; i++) in[i] = d[b % 6][i] / 3; au_process(&c, in, out, 256); for (int i = 0; i < 512; i++) d[b % 6][i] = out[i]; n2 += lo.state == LO_CALL && p != LO_CALL; p = lo.state; } check("over a loudspeaker it does not answer itself", n2 == 1, n2);
          c.chord = AC_MAJ; c.drops = .7; go(&c, 57, 0, 8, 0); au_status(&st); uint32_t d0 = st.drop_n; go(&c, 57, .2, 1.5, 0); au_status(&st); int early = (int)(st.drop_n - d0); go(&c, 57, 0, 3, 0); au_status(&st); check("the chord comes with the call, not before", !early && st.drop_n - d0 >= 4, st.drop_n - d0); check("     on its first note", ((int)st.root - 57) % 12 == 0, st.root);
          int again = 0, most = 0, none = 0, rooms = 0; for (int q = 0; q < 9; q++) for (int g = 4; g <= 8; g += 2) { int dl = 2 + q % 3 * 4; c = base(V_LOON); c.ev_w = ev_r; c.chord = q & 1 ? AC_MAJ : AC_OFF; c.drops = .7; c.depth = q / 3 * .3; c.ripples = 0; go(&c, 57, 0, 2.5, 0); memset(d, 0, sizeof d);
            go(&c, 57 + q % 5, .2, .5, 0); go(&c, 61, .2, .4, 0); go(&c, 59, .2, .5, 0); n2 = 0; p = lo.state; for (int b = 0; b < 172 * 9; b++) { for (int i = 0; i < 512; i++) in[i] = d[b % dl][i] / g + (int)(8388608 * .0009 * (rand() % 2001 / 1000. - 1)); au_process(&c, in, out, 256); memcpy(d[b % dl], out, sizeof out); n2 += lo.state == LO_CALL && p != LO_CALL; p = lo.state; }
            rooms++; again += n2 > 1; none += !n2; if (n2 > most) most = n2; } printf("       %d rooms: answered itself in %d, no call in %d\n", rooms, again, none); check("27 rooms with a loudspeaker: hardly ever, and it stops", again <= 3 && none <= 1 && most <= 2, again); }
        /* the twins: a short "ah" comes back twice, left then right */
        c = base(V_TWINS); c.drops = 0; c.ev_w = ev_r; c.clear_seq = 7; go(&c, 57, 0, 2, 0); go(&c, 57, .2, .15, 0);
        { double e[3]; go(&c, 57, 0, .13, 0); for (int j = 0; j < 2; j++) { go(&c, 57, 0, .16, 0); e[j] = rms(); if (!j) go(&c, 57, 0, .11, 0); } go(&c, 57, 0, .3, 0); go(&c, 57, 0, .2, 0); e[2] = rms();
          check("twins: the first echo", e[0] > .02, e[0]); check("the second, softer", e[1] > .012 && e[1] < e[0], e[1]); check("and no third", e[2] < e[1] * .15, e[2]); }
        c = base(V_MOTH); c.drops = 0; c.ev_w = ev_r; go(&c, 57, 0, 2, 0); go(&c, 57, .2, .8, 0); go(&c, 57, 0, .35, 0); go(&c, 57, 0, .1, 0); double q0 = rms();
        c = base(V_STONE); c.drops = 0; c.ev_w = ev_r; slow_late = 0; go(&c, 57, 0, 2, 0); slow_late = 0; go(&c, 57, .2, .8, 0); go(&c, 57, 0, .35, 0); go(&c, 57, 0, .1, 0);
        check("stone drags on after you stop", rms() > .02 && rms() > 5 * q0, rms());
        /* the arpeggio */
        { static const struct { int mode, oct; int n[8]; } A[] = {{AM_UP, 0, {60, 64, 67, 60, 64, 67, 60, 64}}, {AM_DOWN, 0, {67, 64, 60, 67, 64, 60, 67, 64}}, {AM_UPDOWN, 0, {60, 64, 67, 64, 60, 64, 67, 64}}, {AM_ORDER, 0, {64, 60, 67, 64, 60, 67, 64, 60}}, {AM_UP, 1, {60, 64, 67, 72, 76, 79, 60, 64}}};
          static const char *MN[] = {"up", "down", "up and down", "order", "up, 2 octaves"};
          for (int a = 0; a < 5; a++) { c = base(V_MOTH); c.ev_w = ev_r; c.arp = 0; go(&c, 57, 0, .3, 0); c.arp = 1; c.tempo = 120; c.arp_div = AD_8; c.arp_mode = A[a].mode; c.arp_oct = A[a].oct;
            au_status(&st); uint32_t d0 = st.drop_n; key(&c, 64, 1); key(&c, 60, 1); key(&c, 67, 1); go(&c, 57, 0, 1.9, 0); au_status(&st);
            int ok = st.drop_n - d0 == 8; for (int j = 0; j < 8; j++) ok &= (int)st.drop_note[(d0 + j) & 7] == A[a].n[j]; snprintf(w, sizeof w, "arp %s: 8 steps in 1.9 s, in order", MN[a]); check(w, ok, st.drop_n - d0);
            key(&c, 64, 0); key(&c, 60, 0); key(&c, 67, 0); go(&c, 57, 0, .5, 0); au_status(&st); d0 = st.drop_n; go(&c, 57, 0, .6, 0); au_status(&st); check("     keys up: it stops", st.drop_n == d0, st.drop_n - d0); }
          c.latch = 1; key(&c, 60, 1); key(&c, 60, 0); go(&c, 57, 0, .5, 0); au_status(&st); uint32_t d0 = st.drop_n; go(&c, 57, 0, 1.01, 0); au_status(&st); check("latched: it goes on", st.drop_n - d0 >= 3, st.drop_n - d0);
          key(&c, 72, 1); go(&c, 57, 0, 1.2, 0); au_status(&st); int ok = 1; for (int j = 1; j < 5; j++) ok &= ((int)st.drop_note[(st.drop_n - j) & 7] - 72) % 12 == 0 && st.drop_note[(st.drop_n - j) & 7] >= 72; check("a new chord takes its place", ok, st.arp_note);
          c.latch = 0; key(&c, 72, 0); go(&c, 57, 0, .5, 0); au_status(&st); check("latch off: it stops", st.arp_note == 0, st.arp_note); }
        for (int k = 0; k < V_N; k++) {  /* MUTE: whatever is sung, nothing; then it hears again, and the room it knew is still under its gate */
            au_ctl_t q = base(k); q.ev_w = c.ev_w; q.rain = q.ripples = q.depth = 0; q.answer = 0; q.mute = 0; go(&q, 57, .2, 1, .1); q.mute = 1; go(&q, 57, .2, 5, .1); go(&q, 57, .2, 2, .1); au_status(&st);
            snprintf(w, sizeof w, "%s, muted: silent", N[k]); check(w, pk < .003 && st.heard == 0 && st.presence < .03, pk);
            q.mute = 0; go(&q, 57, 0, .5, 0); au_status(&st); snprintf(w, sizeof w, "%s, let hear again in a quiet room: no note", N[k]); check(w, st.heard == 0 && st.presence < .1, st.presence);
            go(&q, 57, .2, .6, .1); au_status(&st); snprintf(w, sizeof w, "%s, and hears you", N[k]); check(w, fabs(st.heard - 57) < .5, st.heard); }
        { au_ctl_t q = base(V_TWINS); q.ev_w = c.ev_w; q.mute = 1; key(&q, 72, 1); go(&q, 57, .2, .5, .1); check("muted, the keys still play", pk > .05, pk); key(&q, 72, 0); go(&q, 57, 0, 4, 0); c.ev_w = q.ev_w; }
    } else if (!strcmp(part, "chord")) {
        /* a sung note's chord: so many notes, in order, once; held on, once more after a rest */
        { static const struct { int ch, n, fall, count; const char *w; int d[8]; } R[] = {{AC_MAJ, 57, AM_UP, 4, "A major up", {0, 4, 7, 12}}, {AC_MIN, 57, AM_UP, 4, "A minor up", {0, 3, 7, 12}}, {AC_PENT, 57, AM_UP, 5, "A pentatonic up", {0, 2, 4, 7, 9}},
            {AC_MIN, 54, AM_DOWN, 4, "F# minor down", {12, 7, 3, 0}}, {AC_MAJ, 64, AM_UPDOWN, 5, "E major up and down", {0, 4, 7, 4, 0}}, {AC_MAJ, 57, AM_UP, 8, "A major up, 8 notes", {0, 4, 7, 12, 16, 19, 24, 28}}, {AC_MAJ, 57, AM_UP, 1, "one note", {0}}};
          for (int a = 0; a < 7; a++) for (int k = 0; k < V_N; k++) { if (k == V_LOON || (a && a != 3 && k != V_TWINS && k != V_SIREN)) continue;   /* (the loon's chord comes later: its own test) */
            c = base(k); c.ev_w = ev_r; c.tune = 0; go(&c, 57, 0, 1, 0); c.chord = R[a].ch; c.fall = R[a].fall; c.answer = R[a].count / 8.f; go(&c, 57, 0, 2.5, 0); au_status(&st); uint32_t d = st.drop_n; int ok = 1, root = 0, got[200], ng = 0;
            for (int j = 0; j < 90; j++) { go(&c, R[a].n, j < 24 ? .2 : 0, .05, 0); au_status(&st); if (j == 20) root = (int)st.root;
              for (; d != st.drop_n; d++) if (ng < 200) got[ng++] = (int)(st.drop_note[d & 7] + .5); }
            int want = k == V_SIREN || k == V_PIXIE || k == V_MOTH ? root : R[a].n, from = 0;   /* (these three pull the voice into the scale; the harp plucks your note first) */
            ok = root == want && from >= 0 && from <= 2 && ng - from == R[a].count; for (int j = 0; j < R[a].count && ok; j++) ok &= got[from + j] == 60 + (root + 120) % 12 + R[a].d[j];
            snprintf(w, sizeof w, "%s, %s: just those, in order", N[k], R[a].w); check(w, ok, ng); }
          c = base(V_TWINS); c.ev_w = ev_r; go(&c, 57, 0, 1, 0); c.chord = AC_MAJ; au_status(&st); uint32_t h0 = st.drop_n; go(&c, 57, .2, 8, 0); au_status(&st); check("held for 8 s: it rests between", st.drop_n - h0 >= 8 && st.drop_n - h0 <= 12, st.drop_n - h0);
          h0 = st.drop_n; for (int j = 0; j < 8; j++) go(&c, j & 1 ? 57 : 62, .2, .25, 0); au_status(&st); check("eight quick notes: not a flood", st.drop_n - h0 >= 6 && st.drop_n - h0 <= 16, st.drop_n - h0);
          c = base(V_TWINS); c.ev_w = ev_r; c.chord = AC_MAJ; go(&c, 57, .2, 1, 0); au_status(&st); int r1 = (int)st.root; go(&c, 62, .2, .5, 0); au_status(&st); check("a new note, a new chord", r1 == 57 && (int)st.root == 62, st.root); }
        /* ANSWER: nothing at 0, whatever you do; then more and more */
        for (int k = 0; k < V_N; k++) if (k != V_LOON) for (int ch = 0; ch < 2; ch++) { int got[5]; static const float A[5] = {0, .12f, .25f, .5f, 1};
            for (int a = 0; a < 5; a++) { c = base(k); c.ev_w = ev_r; c.chord = ch ? AC_MAJ : AC_OFF; c.answer = A[a]; go(&c, 57, 0, 2, 0); au_status(&st); uint32_t d = st.drop_n; for (int j = 0; j < 3; j++) { go(&c, 57 + 5 * (j & 1), .2, 2.5, 0); go(&c, 57, 0, .5, 0); } au_status(&st); got[a] = (int)(st.drop_n - d); }
            int ok = !got[0] && got[1] >= 3;
            if (ch) ok &= got[1] < got[2] && got[2] < got[3] && got[3] < got[4];
            snprintf(w, sizeof w, "%s, chord %s: ANSWER 0 to 1", N[k], ch ? "on" : "off"); check(w, ok, got[4]); printf("       notes:"); for (int a = 0; a < 5; a++) printf(" %d", got[a]); puts(""); }
        c = base(V_TWINS); c.ev_w = ev_r; c.chord = AC_MAJ; c.answer = 0; go(&c, 57, .2, 1, 0); go(&c, 57, 0, 1, 0); au_status(&st); h0_ = st.drop_n; c.answer = 1; go(&c, 57, 0, 2, 0); au_status(&st); check("turned up in silence: no late answer", st.drop_n == h0_, st.drop_n - h0_);
        check("the answers are marked, for their raindrops", st.drop_ans >> ((st.drop_n - 1) & 7) & 1, st.drop_ans);
        c.answer = 0; key(&c, 64, 1); go(&c, 57, 0, .1, 0); key(&c, 64, 0); au_status(&st); check("at 0 the keys still play", st.drop_n - h0_ == 1, st.drop_n - h0_);
        check("     a key's note is not", !(st.drop_ans >> ((st.drop_n - 1) & 7) & 1), st.drop_ans);
        /* short of time (au_lite): five notes at most, no click, and all of them again after */
        { c = base(V_TWINS); c.ev_w = ev_r; c.depth = c.ripples = 0; c.instr = IN_MIST; go(&c, 57, 0, 9, 0); for (int j = 0; j < 8; j++) key(&c, 60 + 2 * j, 1); go(&c, 57, 0, 2, 0); int n8 = 0, n5 = 0; double j0 = 0, j1 = 0;
          for (int j = 0; j < DR_N; j++) n8 += dr[j].env[0] > .0003f; for (int i = 1; i < ncap; i++) j0 = fmax(j0, fabs(cap[i] - cap[i - 1])); au_lite(1); go(&c, 57, 0, 2, 0); for (int j = 0; j < DR_N; j++) n5 += dr[j].env[0] > .0003f; for (int i = 1; i < ncap; i++) j1 = fmax(j1, fabs(cap[i] - cap[i - 1]));
          check("short of time: eight notes become five", n8 == 8 && n5 == 5, n5); check("     without a click", j1 < 1.3 * j0, j1 / j0); au_lite(0); for (int j = 0; j < 8; j++) key(&c, 60 + 2 * j, 0); go(&c, 57, 0, 9, 0);
          for (int j = 0; j < 8; j++) key(&c, 60 + 2 * j, 1); go(&c, 57, 0, 1, 0); n8 = 0; for (int j = 0; j < DR_N; j++) n8 += dr[j].env[0] > .0003f; check("     and eight again", n8 == 8, n8); for (int j = 0; j < 8; j++) key(&c, 60 + 2 * j, 0); go(&c, 57, 0, 1, 0); }
        /* a plucked string rests when it has died away: it cost as much silent as loud */
        { c = base(V_TWINS); c.ev_w = ev_r; c.instr = IN_STRINGS; key(&c, 60, 1); key(&c, 60, 0); go(&c, 57, 0, .3, 0); int a = 0, b = 0; for (int j = 0; j < AU_STRINGS; j++) a += st_[j].len > 0; go(&c, 57, 0, 12, 0); for (int j = 0; j < AU_STRINGS; j++) b += st_[j].len > 0; check("a string that has died away rests", a >= 1 && !b, b); }
    } else if (!strcmp(part, "instr")) {
        static const char *IN[IN_N] = {"WATER", "STRINGS", "KALIMBA", "BELL", "GLASS", "BOWL", "MIST", "FLUTE", "WHALE", "RECORDER"};
        static const int LOW[IN_N] = {0, 0, 0, 0, 0, -12, -12, 0, -12, 0}, SLOW[IN_N] = {0, 0, 0, 0, 1, 0, 1, 1, 1, 1};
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
        c.tempo = 120; go(&c, 57, 0, 8, 0);
        { double e[3][80], x[3] = {0}, n[3] = {0}; for (int a = 0; a < 2; a++) { for (int j = 0; j < 400; j++) { go(&c, 57, 0, .00581, 0); au_status(&st); if (st.seq_pos < .02) break; } go(&c, 57, 0, .0, 0);
              for (int guard = 0; guard < 900 && !(st.seq_pos < .01); guard++) { go(&c, 57, 0, .00581, 0); au_status(&st); } for (int j = 0; j < 76; j++) { go(&c, 57, 0, .05, 0); e[a][j] = rms(); } if (!a) { c.instr = IN_MIST; go(&c, 57, 0, 9, 0); } }
          for (int j = 0; j < 76; j++) { x[0] += e[0][j] * e[1][j]; n[0] += e[0][j] * e[0][j]; n[1] += e[1][j] * e[1][j]; } x[0] /= sqrt(n[0] * n[1]); int same = 1; for (int j = 0; j < sq_n; j++) same &= sq[j].in == IN_KALIMBA;
          check("ALGORITHM turned: the loop keeps its kalimba", same && x[0] > .97, x[0]); }
        key(&c, 72, 1); go(&c, 57, 0, .1, 0); { int mist = 0, kal = 0; for (int j = 0; j < DR_N; j++) if (dr[j].note == 72) { mist = fabs(dr[j].breath - INSTR[IN_MIST].breath) < 1e-6 && dr[j].hold > 0; kal = 1; } check("     while the keys play the new one", mist && kal, mist); } key(&c, 72, 0); go(&c, 57, 0, 3, 0); c.tempo = 240;
        c.seq = 0; go(&c, 57, 0, 14, 0); { au_status(&st); uint32_t d = st.drop_n; go(&c, 57, 0, 3, 0); au_status(&st); check("off: silent", st.drop_n == d && rms() < .002, rms()); }
        c.seq = 1; go(&c, 57, 0, 2, 0); au_status(&st); check("on again: it remembers", st.seq == SQ_PLAY && st.seq_n == 4, st.seq_n);
        c.seq_clear++; go(&c, 57, 0, .1, 0); au_status(&st); check("held: new notes", st.seq == SQ_WAIT && !st.seq_n, st.seq_n);
        /* played, a pad held: it must let go */
        c.instr = IN_MIST; c.tempo = 120; key(&c, 60, 1); go(&c, 57, 0, 1, 0); key(&c, 60, 0); go(&c, 57, 0, 3.05, 0); go(&c, 57, 0, .9, 0); au_status(&st); check("a key: kept and played", st.seq == SQ_PLAY && st.seq_n == 1 && rms() > .02, rms());
        c.seq = 0; go(&c, 57, 0, 9, 0); go(&c, 57, 0, .5, 0); check("     no note hangs", rms() < .001, rms());
        /* drift: varied, but in the chord and near */
        c.seq_clear++; c.seq = 1; c.instr = IN_KALIMBA; c.chord = AC_MIN; c.drift = 0; go(&c, 57, .2, .6, 0); for (int j = 0; j < 3; j++) { go(&c, 57, 0, .5, 0); key(&c, 69, 1); go(&c, 57, 0, .1, 0); key(&c, 69, 0); } go(&c, 57, 0, 6, 0); c.drift = 1;
        { au_status(&st); uint32_t d = st.drop_n; int n = 0, other = 0, bad = 0; for (int j = 0; j < 2400; j++) { go(&c, 57, 0, .05, 0); au_status(&st); for (; d != st.drop_n; d++) { int q = (int)st.drop_note[d & 7], pc = (q - 57 + 120) % 12; n++; other += q != 57 && q != 69; bad += !(pc == 0 || pc == 3 || pc == 7); } }
          check("drift: some left out", n > 45 && n < 117, n); check("     some changed", other > 12, other); check("     all in the chord", !bad, bad); }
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
        /* REC: ALL keeps the notes, VOICE only the voice (each: 2 s of a hum of 57, in the last two with the key 78 over it, no overtone of 57; then the loop alone) */
        { double note[4], all[4], live[4], len[4]; for (int k = 0; k < 4; k++) { c = base(V_TWINS); c.ev_w = ev_r; c.seq_clear = 9; c.instr = IN_FLUTE; c.choir = 0; c.answer = 0; c.clear_seq = 40 + k; go(&c, 57, .1, 2, 0); go(&c, 57, 0, 4, 0);
            c.rec = 1 + (k & 1); if (k > 1) key(&c, 78, 1); go(&c, 57, .1, 2, 0); live[k] = tone(78); if (k > 1) key(&c, 78, 0); c.rec = 0; go(&c, 57, 0, 4, 0); go(&c, 57, 0, 1.6, 0); note[k] = tone(78) * rms(); all[k] = rms(); au_status(&st); len[k] = st.loop_len; }
          check("REC ALL: the loop has the key's note", note[2] > .005, note[2]); check("REC VOICE: it has not", note[3] < .001 * note[2], note[3]);
          check("     but it was heard while recording", live[3] > .8 * live[2] && live[2] > .1, live[3]); check("     the voice is as loud as with ALL", all[1] > .9 * all[0] && all[1] < 1.1 * all[0] && all[3] > .9 * all[1] && all[3] < 1.1 * all[1], all[3] / all[0]); check("     its length", fabs(len[3] - 2) < .05, len[3]);
          for (int k = 0; k < V_N; k++) { if (k == V_LOON) continue; c = base(k); c.ev_w = ev_r; c.seq_clear = 9; c.answer = 0; c.clear_seq = 50 + k; go(&c, 57, 0, 1, 0); c.rec = 2; go(&c, 57, .1, 1.5, 0); c.rec = 0; go(&c, 57, 0, 5, 0); snprintf(w, sizeof w, "REC VOICE keeps %s", N[k]); check(w, rms() > .005, rms()); } }
    } else if (!strcmp(part, "limits")) {
        for (int k = 0; k < V_N; k++) { c = base(k); c.ev_w = ev_r; c.answer = c.depth = c.ripples = c.glow = c.rain = c.drops = c.choir = c.loop = c.time = c.size = c.flutter = 1; c.gain_db = 40; c.out_db = 6; c.body = k & 1 ? 1 : -1; c.shift = k & 2 ? 12 : -12; c.rec = k & 1;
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
