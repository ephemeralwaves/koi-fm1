/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's space.c, Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* SPACE: an 8-line feedback delay network with shimmer; MASTER: DC block, limiter, soft clip.
 * Changed for the FM-1: the lines are 16-bit (74 KiB, HALO's floats are 256) and their sway is worked out once a block
 * and slid between; the network runs at half the rate. A sample is rounded toward zero as it is stored, so a tail dies out instead of buzzing. */

#define LINE_FS 4.0f                     /* a line's full scale */
#define TO_LINE (32767.0f / LINE_FS)
#define FROM_LINE (LINE_FS / 32767.0f)
typedef struct { float mix, decay, damp, shimmer, size, mod, width; } space_t;
#define SP_CH 16
#define SP_AIR 1.35f                     /* the half rate's reading dulls each round a little: the damping opens as much */
static int16_t *lines, *shim_buf;
static float fdl[AU_LINES], flfo[AU_LINES], fpos[AU_LINES], sh_ph, sh_hp, sh_lp, sh_fb, pre_l, pre_r;
static int32_t fw, sh_w, space_on;
static const float FLEN[AU_LINES] = {1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116};
static const float FRATE[AU_LINES] = {0.11f, 0.13f, 0.17f, 0.19f, 0.23f, 0.07f, 0.29f, 0.31f};

static float sp_l, sp_r;                 /* the tail's last sample */
/* The network runs at half the rate (its own damping leaves next to nothing above 11 kHz) and is drawn straight between:
 * it was the dearest part of the engine. All in locals: the FM-1's memory is slow */
static void space_run(float *l, float *r, int32_t n, const space_t *s)
{
    const float scale = 0.5f * (0.55f + s->size * 2.6f) * AU_SR / 48000.0f, t60 = 2.0f + s->decay * s->decay * 58.0f;
    const float dc = pole_hz(2.0f * SP_AIR * (1500.0f + (1.0f - s->damp) * (1.0f - s->damp) * 12000.0f)), mod = s->mod * 7.0f * AU_SR / 48000.0f;
    const float wet = sin1(0.25f * s->mix) * 0.42f, dry = sin1(0.25f * (1.0f - s->mix));
    const float shim = s->shimmer * 0.42f, wd = s->width * 1.4f, wa_ = 0.5f + 0.5f * wd, wb_ = 0.5f - 0.5f * wd;
    const float a_hp = pole_hz(240), sh_hpa = pole_hz(600), sh_lpa = pole_hz(12000), W = 1024.0f;
    static float got[SP_CH][AU_LINES];
    float g[AU_LINES], dpos[AU_LINES], zl[AU_LINES], zp[AU_LINES];
    float ph_ = sh_ph, shp = sh_hp, slp = sh_lp, sfb = sh_fb, pl = pre_l, pr = pre_r, wl = sp_l, wr = sp_r;
    int32_t i, k, h, w_ = fw, sw = sh_w;
    for (k = 0; k < AU_LINES; k++) {
        float len = fm_clampf(FLEN[k] * scale, 32, AU_LINE_LEN - 40), to;
        g[k] = fm_exp2f(-9.9658f * len / (0.5f * AU_SR * t60)) * 0.35355339f;
        flfo[k] += FRATE[k] * (float)n / AU_SR;
        if (flfo[k] >= 1) flfo[k] -= 1;
        to = len + mod * (1.0f + sin1(flfo[k]));
        zp[k] = space_on ? fpos[k] : to;
        dpos[k] = (to - zp[k]) * 2.0f / (float)n;
        zl[k] = fdl[k];
    }
    space_on = 1;
    for (i = 0; i + 1 < n; i += 2) {
        const int32_t j = (i >> 1) & (SP_CH - 1);
        if (!j) for (k = 0; k < AU_LINES; k++) {             /* so many samples of each line at once, in registers (none is so short) */
            const int16_t *ln = lines + k * AU_LINE_LEN;
            float z = zl[k], q = zp[k], w = (float)w_;
            const float dq = dpos[k];
            int32_t m;
            for (m = 0; m < SP_CH; m++) {
                float p = w - q, f;
                int32_t i0, i1;
                if (p < 0) p += AU_LINE_LEN;
                i0 = (int32_t)p;
                f = p - (float)i0;
                if (i0 >= AU_LINE_LEN) i0 = 0;
                i1 = i0 + 1 >= AU_LINE_LEN ? 0 : i0 + 1;
                z += (((float)ln[i0] + (float)(ln[i1] - ln[i0]) * f) * FROM_LINE - z) * dc;
                got[m][k] = z;
                q += dq;
                if ((w += 1.0f) >= AU_LINE_LEN) w = 0;
            }
            zl[k] = z;
            zp[k] = q;
        }
        const float l0 = l[i], l1 = l[i + 1], r0 = r[i], r1 = r[i + 1], il = 0.5f * (l0 + l1), ir = 0.5f * (r0 + r1);
        float sl, sr, *const y = got[j], outl, outr, a, b;
        pl += (il - pl) * a_hp;
        pr += (ir - pr) * a_hp;
        sl = (il - pl * 0.7f + sfb * shim) * 0.35f;
        sr = (ir - pr * 0.7f + sfb * shim) * 0.35f;
        outl = y[0] + y[2] + y[4] + y[6] - (y[1] + y[5]) * 0.3f;
        outr = y[1] + y[3] + y[5] + y[7] - (y[0] + y[4]) * 0.3f;
        for (h = 1; h < AU_LINES; h <<= 1)
            for (k = 0; k < AU_LINES; k++)
                if (!(k & h)) {
                    const float u = y[k], v = y[k + h];
                    y[k] = u + v;
                    y[k + h] = u - v;
                }
        for (k = 0; k < AU_LINES; k++) {
            const float x = (k & 1) ? sr : sl, v = y[k] * g[k] + ((k & 2) ? x : -x);
            lines[k * AU_LINE_LEN + w_] = (int16_t)(int32_t)(fm_clampf(v, -LINE_FS, LINE_FS) * TO_LINE);
        }
        if (++w_ >= AU_LINE_LEN) w_ = 0;
        if (shim > 0.0001f) {            /* the tail an octave up (two heads, crossfaded), into the network again */
            float t = (outl + outr) * 0.21f, o = 0;
            shp += (t - shp) * sh_hpa;
            t -= shp;
            shim_buf[sw] = (int16_t)(int32_t)(fm_clampf(t, -LINE_FS, LINE_FS) * TO_LINE);
            ph_ += 1.0f / W;
            if (ph_ >= 1) ph_ -= 1;
            for (h = 0; h < 2; h++) {
                float ph = ph_ + (float)h * 0.5f, rp, f;
                int32_t i0;
                if (ph >= 1) ph -= 1;
                rp = (float)sw - ((1.0f - ph) * W + 4.0f);
                if (rp < 0) rp += AU_SHIM_LEN;
                i0 = (int32_t)rp;
                f = rp - (float)i0;
                i0 &= AU_SHIM_LEN - 1;
                o += ((float)shim_buf[i0] + (float)(shim_buf[(i0 + 1) & (AU_SHIM_LEN - 1)] - shim_buf[i0]) * f) * FROM_LINE *
                     sinp(ph * 0.5f);
            }
            sw = (sw + 1) & (AU_SHIM_LEN - 1);
            slp += (o - slp) * sh_lpa;
            sfb = sat(slp * 1.2f);
        } else sfb = 0;
        outl *= wet;
        outr *= wet;
        a = l0 * dry + 0.5f * (wl + outl);
        b = r0 * dry + 0.5f * (wr + outr);
        l[i] = a * wa_ + b * wb_;
        r[i] = b * wa_ + a * wb_;
        a = l1 * dry + outl;
        b = r1 * dry + outr;
        l[i + 1] = a * wa_ + b * wb_;
        r[i + 1] = b * wa_ + a * wb_;
        wl = outl;
        wr = outr;
    }
    sh_ph = ph_; sh_hp = shp; sh_lp = slp; sh_fb = sfb; pre_l = pl; pre_r = pr; sp_l = wl; sp_r = wr;
    fw = w_; sh_w = sw;
    for (k = 0; k < AU_LINES; k++) { fdl[k] = zl[k]; fpos[k] = zp[k]; }
}

static float dc_l, dc_r, lim_env, fade;
static void master_run(const au_ctl_t *c, float *l, float *r, int32_t *out, int32_t n)
{
    const float g = db2lin(c->out_db + 3.0f), ceil = 0.85f, att = pole(0.001f, AU_SR), rel = pole(0.2f, AU_SR), fa = pole(0.15f, AU_SR);
    float peak = 0;
    int32_t i;
    float q_dc_l = dc_l, q_dc_r = dc_r, q_lim_env = lim_env, q_fade = fade;
    for (i = 0; i < n; i++) {
        float a = l[i], b = r[i], m, k;
        q_dc_l += (a - q_dc_l) * 0.0015f;
        q_dc_r += (b - q_dc_r) * 0.0015f;
        q_fade += (1.0f - q_fade) * fa;
        a = (a - q_dc_l) * g * q_fade;
        b = (b - q_dc_r) * g * q_fade;
        m = fm_maxf(fm_fabsf(a), fm_fabsf(b));
        q_lim_env += (m - q_lim_env) * (m > q_lim_env ? att : rel);
        k = (q_lim_env > ceil ? ceil / q_lim_env : 1.0f) * 1.05f;
        a = sat(a * k) * 0.95f;
        b = sat(b * k) * 0.95f;
        peak = fm_maxf(peak, fm_maxf(fm_fabsf(a), fm_fabsf(b)));
        out[2 * i] = (int32_t)(a * 8388607.0f);
        out[2 * i + 1] = (int32_t)(b * 8388607.0f);
    }
    dc_l = q_dc_l; dc_r = q_dc_r; lim_env = q_lim_env; fade = q_fade;
    ST.out_peak = peak;
}
