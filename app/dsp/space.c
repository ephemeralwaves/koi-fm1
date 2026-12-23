/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's space.c, Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* SPACE: an 8-line feedback delay network with shimmer; MASTER: DC block, limiter, soft clip.
 * Changed for the FM-1: the lines are 16-bit (74 KiB, HALO's floats are 256) and their sway is worked out once a block
 * and slid between. A sample is rounded toward zero as it is stored, so a tail dies out instead of buzzing. */

#define LINE_FS 4.0f                     /* a line's full scale */
#define TO_LINE (32767.0f / LINE_FS)
#define FROM_LINE (LINE_FS / 32767.0f)
static int16_t *lines, *shim_buf;
static float fdl[AU_LINES], flfo[AU_LINES], fpos[AU_LINES], sh_ph, sh_hp, sh_lp, sh_fb, pre_l, pre_r;
static int32_t fw, sh_w, space_on;
static const float FLEN[AU_LINES] = {1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116};
static const float FRATE[AU_LINES] = {0.11f, 0.13f, 0.17f, 0.19f, 0.23f, 0.07f, 0.29f, 0.31f};

static void space_run(float *l, float *r, const float *mic, int32_t n, const au_sound_t *s)
{
    const float scale = (0.55f + s->size * 2.6f) * AU_SR / 48000.0f, t60 = 2.0f + s->decay * s->decay * 58.0f;
    const float dc = pole_hz(1500.0f + (1.0f - s->damp) * (1.0f - s->damp) * 12000.0f), mod = s->mod * 14.0f * AU_SR / 48000.0f;
    const float wet = sin1(0.25f * s->mix) * 0.42f, dry = sin1(0.25f * (1.0f - s->mix));
    const float shim = s->shimmer * 0.42f, micg = s->mic * 0.8f, wd = s->width * 1.4f;
    const float a_hp = pole_hz(120), sh_hpa = pole_hz(300), sh_lpa = pole_hz(6000), W = 2048.0f;
    float g[AU_LINES], dpos[AU_LINES];
    int32_t i, k, h, a, b;
    for (k = 0; k < AU_LINES; k++) {
        float len = fm_clampf(FLEN[k] * scale, 64, AU_LINE_LEN - 40), to;
        g[k] = fm_exp2f(-9.9658f * len / (AU_SR * t60)) * 0.35355339f;
        flfo[k] += FRATE[k] * (float)n / AU_SR;
        if (flfo[k] >= 1) flfo[k] -= 1;
        to = len + mod * (1.0f + sin1(flfo[k]));
        if (!space_on) fpos[k] = to;
        dpos[k] = (to - fpos[k]) / (float)n;
    }
    space_on = 1;
    for (i = 0; i < n; i++) {
        float il = l[i], ir = r[i], m = mic[i] * micg, sl, sr, y[AU_LINES], outl, outr, ol, orr, mid, side;
        pre_l += (il - pre_l) * a_hp;
        pre_r += (ir - pre_r) * a_hp;
        sl = il - pre_l * 0.7f + m + sh_fb * shim;
        sr = ir - pre_r * 0.7f + m * 0.9f + sh_fb * shim;
        for (k = 0; k < AU_LINES; k++) {
            const int16_t *ln = lines + k * AU_LINE_LEN;
            float p = (float)fw - fpos[k], f, v;
            int32_t i0, i1;
            if (p < 0) p += AU_LINE_LEN;
            i0 = (int32_t)p;
            f = p - (float)i0;
            if (i0 >= AU_LINE_LEN) i0 = 0;
            i1 = i0 + 1 >= AU_LINE_LEN ? 0 : i0 + 1;
            v = ((float)ln[i0] + (float)(ln[i1] - ln[i0]) * f) * FROM_LINE;
            fdl[k] += (v - fdl[k]) * dc;
            y[k] = fdl[k];
            fpos[k] += dpos[k];
        }
        outl = y[0] + y[2] + y[4] + y[6] - (y[1] + y[5]) * 0.3f;
        outr = y[1] + y[3] + y[5] + y[7] - (y[0] + y[4]) * 0.3f;
        for (h = 1; h < AU_LINES; h <<= 1)
            for (a = 0; a < AU_LINES; a += h << 1)
                for (b = a; b < a + h; b++) {
                    float u = y[b], w = y[b + h];
                    y[b] = u + w;
                    y[b + h] = u - w;
                }
        for (k = 0; k < AU_LINES; k++) {
            float v = y[k] * g[k] + ((k & 1) ? sr : sl) * ((k & 2) ? 0.35f : -0.35f);
            lines[k * AU_LINE_LEN + fw] = (int16_t)(int32_t)(fm_clampf(v, -LINE_FS, LINE_FS) * TO_LINE);
        }
        if (++fw >= AU_LINE_LEN) fw = 0;
        if (shim > 0.0001f) {            /* the tail an octave up (two heads, crossfaded), into the network again */
            float t = (outl + outr) * 0.21f, o = 0;
            sh_hp += (t - sh_hp) * sh_hpa;
            t -= sh_hp;
            shim_buf[sh_w] = (int16_t)(int32_t)(fm_clampf(t, -LINE_FS, LINE_FS) * TO_LINE);
            sh_ph += 1.0f / W;
            if (sh_ph >= 1) sh_ph -= 1;
            for (h = 0; h < 2; h++) {
                float ph = sh_ph + (float)h * 0.5f, rp, f;
                int32_t i0;
                if (ph >= 1) ph -= 1;
                rp = (float)sh_w - ((1.0f - ph) * W + 4.0f);
                if (rp < 0) rp += AU_SHIM_LEN;
                i0 = (int32_t)rp;
                f = rp - (float)i0;
                i0 &= AU_SHIM_LEN - 1;
                o += ((float)shim_buf[i0] + (float)(shim_buf[(i0 + 1) & (AU_SHIM_LEN - 1)] - shim_buf[i0]) * f) * FROM_LINE *
                     sin1(ph * 0.5f);
            }
            sh_w = (sh_w + 1) & (AU_SHIM_LEN - 1);
            sh_lp += (o - sh_lp) * sh_lpa;
            sh_fb = sat(sh_lp * 1.2f);
        } else sh_fb = 0;
        ol = il * dry + outl * wet;
        orr = ir * dry + outr * wet;
        mid = (ol + orr) * 0.5f;
        side = (ol - orr) * 0.5f * wd;
        l[i] = mid + side;
        r[i] = mid - side;
    }
}

static float dc_l, dc_r, lim_env, fade, hush_g = 1;
static void master_run(const au_ctl_t *c, float *l, float *r, int32_t *out, int32_t n)
{
    const float g = db2lin(c->out_db), ceil = 0.89f, att = pole(0.001f, AU_SR), rel = pole(0.25f, AU_SR), fa = pole(1.2f, AU_SR);
    float peak = 0, h0 = hush_g, dh;
    int32_t i;
    hush_g += ((c->hush ? 0.0f : 1.0f) - hush_g) * pole(c->hush ? 1.5f : 0.8f, AU_SR / (float)n);
    dh = (hush_g - h0) / (float)n;
    for (i = 0; i < n; i++) {
        float a = l[i], b = r[i], m, k = g * (h0 + dh * (float)i);
        dc_l += (a - dc_l) * 0.0004f;
        dc_r += (b - dc_r) * 0.0004f;
        fade += (1.0f - fade) * fa;
        a = (a - dc_l) * k * fade;
        b = (b - dc_r) * k * fade;
        m = fm_maxf(fm_fabsf(a), fm_fabsf(b));
        lim_env += (m - lim_env) * (m > lim_env ? att : rel);
        k = (lim_env > ceil ? ceil / lim_env : 1.0f) * 1.05f;
        a = sat(a * k) * 0.95f;
        b = sat(b * k) * 0.95f;
        peak = fm_maxf(peak, fm_maxf(fm_fabsf(a), fm_fabsf(b)));
        out[2 * i] = (int32_t)(a * 8388607.0f);
        out[2 * i + 1] = (int32_t)(b * 8388607.0f);
    }
    ST.out_peak = peak;
}
