/* SPDX-License-Identifier: GPL-3.0-only */
/* What the voice and the keys touch: plucked strings, water droplets, the ripples (echo) and the lily pads (loop). */

static uint32_t wseed = 0x3C6EF35Fu;
ONCE void tell_drop(float note)        /* for the screen */
{
    ST.drop_note[ST.drop_n & 7u] = note;
    ST.drop_ans &= ~(1u << (ST.drop_n & 7u));
    ST.drop_n++;
}

/* plucked strings (Karplus and Strong's) */
static int16_t *str_mem;
static struct { float len, lp, fb, exc, dexc, elp, vel, gl, gr; int32_t w, left, still; } st_[AU_STRINGS];
static int32_t st_next;
ONCE void pluck(float note, float vel)
{
    int32_t k = st_next, i;
    float hz;
    while (note < 45.0f) note += 12.0f;
    while (note > 100.0f) note -= 12.0f;
    hz = mtof(note);
    st_next = (st_next + 1) % AU_STRINGS;
    for (i = 0; i < AU_STR_LEN; i++) str_mem[k * AU_STR_LEN + i] = 0;
    st_[k].len = AU_SR / hz - 0.5f;                        /* (the damping's own delay) */
    st_[k].left = (int32_t)st_[k].len;
    st_[k].exc = 1;
    st_[k].still = 0;
    st_[k].dexc = 1.0f / st_[k].len;
    st_[k].vel = vel * 0.8f;
    st_[k].fb = fm_exp2f(-9.97f / (hz * (3.6f - (note - 45.0f) * 0.045f)));
    st_[k].lp = st_[k].elp = 0;
    {
        float p = fm_clampf(0.5f + (note - 69.0f) * 0.018f, 0.1f, 0.9f);
        st_[k].gl = sin1(0.25f * (1.0f - p));
        st_[k].gr = sin1(0.25f * p);
    }
    tell_drop(note);
}
static void strings_run(float *l, float *r, int32_t n)
{
    int32_t k, i;
    for (k = 0; k < AU_STRINGS; k++) {   /* (in locals, and a string that has died away rests: they used to run for ever) */
        int16_t *m = str_mem + k * AU_STR_LEN;
        const float fb = st_[k].fb, gl = st_[k].gl, gr = st_[k].gr;
        float lp = st_[k].lp, top = 0;
        const float len = st_[k].len;
        int32_t w = st_[k].w, left = st_[k].left;
        if (len < 2.0f) continue;
        for (i = 0; i < n; i++) {
            float p = (float)w - len, f, y;
            int32_t a;
            if (p < 0) p += AU_STR_LEN;
            a = (int32_t)p;
            f = p - (float)a;
            y = ((float)m[a & (AU_STR_LEN - 1)] * (1.0f - f) + (float)m[(a + 1) & (AU_STR_LEN - 1)] * f) * (1.0f / 16384.0f);
            lp += (y - lp) * 0.72f;
            y = lp * fb;
            if (left > 0) {              /* the finger: a soft-edged burst one period long */
                float e = noise(&wseed) * 0.7f + (st_[k].exc > 0.5f ? 0.5f : -0.5f);
                st_[k].elp += (e - st_[k].elp) * 0.35f;
                y += st_[k].elp * st_[k].vel;
                st_[k].exc -= st_[k].dexc;
                left--;
            }
            m[w] = (int16_t)(int32_t)(fm_clampf(y, -1.99f, 1.99f) * 16384.0f);
            w = (w + 1) & (AU_STR_LEN - 1);
            top = fm_maxf(top, fm_fabsf(y));
            l[i] += y * gl;
            r[i] += y * gr;
        }
        st_[k].lp = lp;
        st_[k].w = w;
        st_[k].left = left;
        st_[k].still = top < 2e-4f && left <= 0 ? st_[k].still + n : 0;
        if (st_[k].still > 2 * AU_STR_LEN) st_[k].len = 0;                   /* (under -74 dB for longer than its longest period) */
    }
}

/* the instruments but STRINGS: three sines (never two alike as loud: on one speaker they would cancel), each dying in its own time, one voice for all. WATER is a small bubble's
 * note, rising as it closes; the slow ones swell, and last while their key is held */
typedef struct {
    float ratio[3], level[3], decay[3];  /* the partials; seconds */
    float attack, hold, bend, tbend;     /* seconds; bend: it starts so far below, and comes up in tbend seconds */
    float wide, breath, vib, semi, gain;
    float gap;                           /* the rain falls so much more slowly */
    float air, puff;                     /* the breath: so many times the note's pitch above it (0: on it); more of it as a note begins */
    float late;                          /* the vibrato waits so many seconds, then comes in as long */
} instr_t;
static const instr_t INSTR[IN_N] = {
    {{1, 2.76f, 1}, {1, .5f, 0}, {.44f, .045f, 1}, 0, 0, .45f, .014f, 0, 0, 0, 0, 1, 1},                                        /* WATER */
    {{1, 1, 1}, {0, 0, 0}, {1, 1, 1}, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1},                                                            /* STRINGS: pluck() */
    {{1, 5.43f, 2.0f}, {.9f, .2f, .1f}, {.55f, .05f, .3f}, .002f, 0, .02f, .01f, .2f, 0, 0, 0, .9f, 1.2f},                      /* KALIMBA */
    {{1, 2.76f, 5.4f}, {.62f, .2f, .07f}, {1.5f, .7f, .25f}, .004f, 0, 0, 1, .5f, 0, 0, 0, .75f, 1.7f},                         /* BELL */
    {{1, 1.0035f, 2.0f}, {.5f, .2f, .09f}, {.7f, .7f, .4f}, .3f, .5f, 0, 1, .7f, 0, .0015f, 0, .7f, 2.2f},                    /* GLASS */
    {{1, 1.0045f, 2.71f}, {.52f, .2f, .17f}, {2.4f, 2.1f, 1.2f}, .03f, 0, 0, 1, .5f, 0, 0, -12, .8f, 2.6f},                     /* BOWL */
    {{1, 1.004f, 2.005f}, {.5f, .22f, .15f}, {1.3f, 1.3f, .9f}, .7f, .9f, 0, 1, .9f, .35f, .002f, -12, .95f, 3},               /* MIST */
    {{1, 2.0f, 3.0f}, {.46f, .28f, .17f}, {.2f, .15f, .1f}, .03f, .35f, .02f, .03f, .15f, .16f, .0045f, 0, .85f, 1.9f, 3.6f, 2.5f},  /* FLUTE */
    {{1, 2.0f, 1.004f}, {.54f, .13f, .16f}, {.9f, .5f, .9f}, .28f, .7f, .24f, .28f, .6f, .15f, .009f, -12, .85f, 4},            /* WHALE */
    {{1, 3.0f, 2.0f}, {.62f, .075f, .025f}, {.05f, .03f, .03f}, .022f, .4f, .012f, .03f, .1f, .05f, .0075f, 0, .9f, 1.9f, 6, 5, 1.6f},  /* RECORDER: still, then it trembles a little */
};
#define DR_N 8
#define DR_SR (0.5f * AU_SR)             /* they run at half the rate, drawn straight between: few of their partials are over 5 kHz */
static struct { float ph[3], dt[3], env[3], dec[3], att, datt, bend, dbend, hold, gl, gr, wide, breath, puff, vib, late, ol, or_; int32_t note; svf_t f; svfc_t fc; } dr[DR_N];
static float dr_pl, dr_pr;
static int32_t lite;                     /* the FM-1 is short of time (au_lite): the quietest go first */
static float dr_l, dr_r, dr_vib;         /* what a voice cut short leaves, fading: no click */
/* held: until ring_off (the slow ones); else for the instrument's own while */
ONCE void ring(int32_t in, float note, float vel, int32_t held)
{
    const instr_t *d = &INSTR[in];
    int32_t k = 0, i;
    const float pan = fm_clampf(0.5f + (note - 72.0f) * 0.02f + 0.15f * noise(&wseed), 0.08f, 0.92f), m = fm_clampf(note + d->semi < 41.0f ? note + d->semi + 12.0f : note + d->semi, 24, 112);
    const float f = mtof(m) / DR_SR, len = fm_clampf(1.0f - (note - 60.0f) * 0.0127f, 0.25f, 1.3f);
    for (i = 1; i < DR_N; i++)           /* the quietest gives way */
        if (dr[i].env[0] + (dr[i].hold > 0 ? 1.0f : 0) < dr[k].env[0] + (dr[k].hold > 0 ? 1.0f : 0)) k = i;
    dr_l += dr[k].ol;
    dr_r += dr[k].or_;
    for (i = 0; i < 3; i++) {
        dr[k].ph[i] = 0;
        dr[k].dt[i] = f * d->ratio[i] < 0.4f ? f * d->ratio[i] : 0;       /* (f: turns a sample at half the rate) */
        dr[k].env[i] = vel * d->level[i];
        dr[k].dec[i] = 1.0f - pole(d->decay[i] * len, DR_SR);
    }
    dr[k].att = d->attack > 0 ? 0.0f : 1.0f;
    dr[k].datt = d->attack > 0 ? pole(d->attack * 0.5f, DR_SR) : 0.0f;
    dr[k].bend = d->bend;
    dr[k].dbend = pole(d->tbend, DR_SR);
    dr[k].hold = d->hold > 0 ? (held ? 60.0f : d->hold) * AU_SR : 0.0f;
    dr[k].note = held ? (int32_t)(note + 0.5f) + (held > 1 ? 128 : 0) : -1;   /* (2: the note looper's, apart from the keys') */
    dr[k].gl = sin1(0.25f * (1.0f - pan)) * 0.6f * d->gain;
    dr[k].gr = sin1(0.25f * pan) * 0.6f * d->gain;
    dr[k].wide = d->wide;
    dr[k].breath = d->breath;
    dr[k].puff = d->puff > 0 ? d->puff / d->bend : 0;                    /* (it goes as the bend does) */
    dr[k].vib = d->vib;
    dr[k].late = d->late * AU_SR;
    dr[k].f.a = dr[k].f.b = dr[k].ol = dr[k].or_ = 0;
    if (d->air > 0) svf_set(&dr[k].fc, fm_minf(f * d->air, 0.3f) * AU_SR, 1.2f);
    else svf_set(&dr[k].fc, f * AU_SR, 7);
    tell_drop(note);
}
ONCE void ring_off(int32_t note)
{
    int32_t k;
    for (k = 0; k < DR_N; k++) if (dr[k].note == note) { dr[k].note = -1; dr[k].hold = 0; }
}
static void rings_run(float *l, float *r, int32_t n)
{
    static float hl[128], hr[128];
    const int32_t h = n >> 1;
    int32_t k, i, on = 0, q = -1;
    float v;
    for (i = 0; i < h; i++) hl[i] = hr[i] = 0;
    if (lite) {                          /* more than five: the softest fades, one at a time */
        for (k = 0; k < DR_N; k++) if (dr[k].env[0] >= 0.0003f) { on++; if (q < 0 || dr[k].env[0] * dr[k].att < dr[q].env[0] * dr[q].att) q = k; }
        if (on > 5) { dr[q].hold = 0; for (i = 0; i < 3; i++) dr[q].env[i] *= 0.8f; }
    }
    dr_vib += 4.6f / AU_SR * (float)n;
    if (dr_vib >= 1) dr_vib -= 1;
    v = sin1(dr_vib);
    for (k = 0; k < DR_N; k++) {         /* (all in locals: the FM-1 keeps those in registers) */
        const float w = 1.0f + dr[k].wide, u = 1.0f - dr[k].wide, vb = 1.0f + v * dr[k].vib * (dr[k].late > 0 ? fm_maxf(0, 1.0f - dr[k].late * (2.0f / (1.6f * AU_SR))) : 1.0f), gl = dr[k].gl, gr = dr[k].gr;
        const float t0 = dr[k].dt[0] * vb, t1 = dr[k].dt[1] * vb, t2 = dr[k].dt[2] * vb, da = dr[k].datt, db_ = dr[k].dbend, br = 0.707f * dr[k].breath, puff = dr[k].puff;
        const int32_t fade = dr[k].hold <= 0, third = dr[k].env[2] > 0.0003f;
        const float c0 = fade ? dr[k].dec[0] : 1.0f, c1 = fade ? dr[k].dec[1] : 1.0f, c2 = fade ? dr[k].dec[2] : 1.0f;
        float a = dr[k].att, b = dr[k].bend, p0 = dr[k].ph[0], p1 = dr[k].ph[1], p2 = dr[k].ph[2], e0 = dr[k].env[0], e1 = dr[k].env[1], e2 = dr[k].env[2], yl = 0, yr = 0;
        const int32_t second = e1 > 0.0003f;
        svf_t bf = dr[k].f;
        const svfc_t fc = dr[k].fc;
        uint32_t sd = wseed;
        if (e0 < 0.0003f) { dr[k].ol = dr[k].or_ = 0; continue; }
        dr[k].hold -= (float)n;
        dr[k].late -= (float)n;
        for (i = 0; i < h; i++) {
            const float d = 1.0f - b;
            float y0 = sinp(p0) * e0, s = 0, z = 0;
            if ((p0 += t0 * d) >= 1) p0 -= 1;
            if (second) {
                const float y = sinp(p1) * e1;
                if ((p1 += t1 * d) >= 1) p1 -= 1;
                s = y * w; z = y * u;
                e1 *= c1;
            }
            if (third) {
                const float y = sinp(p2) * e2;
                if ((p2 += t2 * d) >= 1) p2 -= 1;
                s += y * u; z += y * w;
                e2 *= c2;
            }
            if (br > 0) y0 += svf_bp(&bf, &fc, noise(&sd)) * br * e0 * (1.0f + puff * b);
            b -= b * db_;
            a += (1.0f - a) * da;
            e0 *= c0;
            yl = (y0 + s) * a * gl;
            yr = (y0 + z) * a * gr;
            hl[i] += yl;
            hr[i] += yr;
        }
        dr[k].ph[0] = p0; dr[k].ph[1] = p1; dr[k].ph[2] = p2;
        dr[k].env[0] = e0; dr[k].env[1] = e1; dr[k].env[2] = e2;
        dr[k].f = bf;
        wseed = sd;
        dr[k].bend = b;
        dr[k].att = a;
        dr[k].ol = yl;
        dr[k].or_ = yr;
    }
    if (fm_fabsf(dr_l) + fm_fabsf(dr_r) > 1e-5f)
        for (i = 0; i < h; i++) { hl[i] += dr_l; hr[i] += dr_r; dr_l *= 0.988f; dr_r *= 0.988f; }
    {
        float a = dr_pl, b = dr_pr;
        for (i = 0; i < h; i++) {
            l[2 * i] += 0.5f * (a + hl[i]);
            r[2 * i] += 0.5f * (b + hr[i]);
            l[2 * i + 1] += a = hl[i];
            r[2 * i + 1] += b = hr[i];
        }
        dr_pl = a;
        dr_pr = b;
    }
}

/* ripples: one line at half the rate, heard alternately left and right */
static int16_t *echo_mem;
static float ec_len = 9000, ec_lp, ec_hp, ec_hold, ec_l, ec_r, ec_pl, ec_pr;
static int32_t ec_w, ec_half;
static void echo_run(float *l, float *r, int32_t n, float amount, float time)
{
    const float want = AU_SR * 0.5f * (0.16f + 0.56f * time), fb = 0.12f + 0.66f * amount, send = sin1(0.25f * fm_minf(1, amount * 1.6f)) * 0.85f;
    int32_t i;
    float q_len = ec_len, q_lp = ec_lp, q_hp = ec_hp, q_hold = ec_hold, q_l = ec_l, q_r = ec_r, q_pl = ec_pl, q_pr = ec_pr;
    int32_t q_w = ec_w, q_half = ec_half;
    int16_t *const mem = echo_mem;
    for (i = 0; i < n; i++) {
        float x = 0.5f * (l[i] + r[i]), t;
        if (!(q_half ^= 1)) {
            int32_t j;
            float p, f, a, b;
            q_len += fm_clampf((want - q_len) * 0.0004f, -0.6f, 0.6f);   /* (a turn of TIME bends the echoes, as tape) */
            p = (float)q_w - q_len;
            if (p < 0) p += AU_ECHO;
            j = (int32_t)p;
            f = p - (float)j;
            a = (float)mem[j & (AU_ECHO - 1)];
            a = (a + ((float)mem[(j + 1) & (AU_ECHO - 1)] - a) * f) * (1.0f / 16384.0f);
            p = (float)q_w - q_len * 0.5f;
            if (p < 0) p += AU_ECHO;
            b = (float)mem[(int32_t)p & (AU_ECHO - 1)] * (1.0f / 16384.0f);
            t = a * fb;
            q_lp += (t - q_lp) * 0.42f;
            q_hp += (q_lp - q_hp) * 0.03f;
            t = sat(q_lp - q_hp + 0.5f * (x + q_hold) * send);
            mem[q_w] = (int16_t)(int32_t)(t * 16384.0f);
            q_w = (q_w + 1) & (AU_ECHO - 1);
            q_pl = q_l; q_pr = q_r;
            q_l = b * 0.8f;
            q_r = a * 0.8f;
            l[i] += 0.5f * (q_pl + q_l);
            r[i] += 0.5f * (q_pr + q_r);
        } else {
            l[i] += q_l;
            r[i] += q_r;
        }
        q_hold = x;
    }
    ec_len = q_len; ec_lp = q_lp; ec_hp = q_hp; ec_hold = q_hold; ec_l = q_l; ec_r = q_r; ec_pl = q_pl; ec_pr = q_pr; ec_w = q_w; ec_half = q_half;
}

/* lily pads: a loop at half the rate; the first take sets its length, the next lie over it */
static uint8_t *loop_mem;
static float mu_t[256];
static int32_t lp_len, lp_pos, lp_first, lp_was, lp_half;
static float lp_rec, lp_play, lp_a, lp_b, lp_in;
static uint32_t lp_clear_seen;
static int32_t lp_pass;                  /* every other time round the loop is written back a little softer */
static float lp_fade(const au_ctl_t *c)  /* what is left of it after one round */
{
    const float q = 1.0f - fm_clampf(c->keep, 0, 1);
    return 1.0f - 0.4f * q * fm_sqrtf(q);
}
ONCE void lp_layer(void)               /* one more */
{
    int32_t i;
    if (ST.layers >= 6) { for (i = 0; i < 5; i++) ST.layer[i] = ST.layer[i + 1]; ST.layers = 5; }
    ST.layer[ST.layers++] = 1;
}
ONCE void lp_round(float g)            /* the layers' strength, for the lily pads; those gone under are let go */
{
    int32_t i, j = 0;
    for (i = 0; i < ST.layers; i++) if ((ST.layer[i] *= g) > 0.05f) ST.layer[j++] = ST.layer[i];
    ST.layers = j;
    if (!j) lp_len = 0;                  /* the pond is still: the next REC begins a new loop */
}
ONCE uint8_t mu_enc(float x, int32_t dither)   /* mu-law, 8 bits; dither: many small fades in a row stay true */
{
    int32_t v = (int32_t)(fm_clampf(x * 0.5f, -0.99f, 0.99f) * 32124.0f), s = 0, e = 7, m;
    if (v < 0) { v = -v; s = 0x80; }
    v += 132;
    for (m = 0x4000; e > 0 && !(v & m); m >>= 1) e--;
    if (dither) {
        v += (int32_t)(rnd01(&wseed) * (float)(8 << e));
        if (v >> (e + 8)) { if (e < 7) e++; else v = 0x7fff; }
    }
    return (uint8_t)(s | e << 4 | ((v >> (e + 3)) & 15));
}
static void loop_init(uint8_t *mem)
{
    int32_t i;
    loop_mem = mem;
    for (i = 0; i < 256; i++) {
        int32_t v = ((((i & 15) << 3) + 132) << ((i >> 4) & 7)) - 132;
        mu_t[i] = (float)(i & 0x80 ? -v : v) * (2.0f / 32124.0f);
    }
}
ONCE void lp_keys(const au_ctl_t *c, int32_t rec)      /* REC pressed or let go, or all cleared */
{
    if (lp_clear_seen != c->clear_seq) { lp_clear_seen = c->clear_seq; lp_len = lp_pos = lp_first = 0; lp_was = rec; lp_play = 0; ST.layers = 0; }
    if (rec && !lp_was && !lp_len) { lp_first = 1; lp_pos = 0; lp_play = 0; }
    if (!rec && lp_was) {
        if (lp_first) {
            lp_first = 0;
            if (lp_pos > 4000) { lp_len = lp_pos; ST.layers = 0; lp_layer(); lp_pass = 0; }   /* (under 0.2 s: a slip of the finger) */
            lp_pos = 0;
        } else if (lp_len) lp_layer();
    }
    lp_was = rec;
}
static float lp_v[AU_MAX_BLOCK];         /* the voice alone, for REC: VOICE */
ONCE void loop_voice(const float *l, const float *r, const float *mic, float dry, int32_t n)
{
    int32_t i;
    for (i = 0; i < n; i++) lp_v[i] = 0.5f * (l[i] + r[i]) + mic[i] * dry;
}
static void loop_run(const au_ctl_t *c, float *l, float *r, int32_t n)
{
    const float g1 = lp_fade(c), g2 = g1 * g1, over = fm_minf(g1, 0.97f);
    static int32_t alone;
    int32_t i, rec = c->rec != 0;
    if (!rec && alone) for (i = 0; i < n; i++) lp_v[i] = 0;    /* (let go: its last few ms fade without the notes too) */
    else alone = c->rec == 2;
    lp_keys(c, rec);
    for (i = 0; i < n; i++) {
        float x = alone ? lp_v[i] : 0.5f * (l[i] + r[i]);
        if (!(lp_half ^= 1)) {
            lp_rec += ((rec ? 1.0f : 0.0f) - lp_rec) * 0.01f;
            lp_play += ((lp_len && c->play ? 1.0f : 0.0f) - lp_play) * 0.004f;
            x = 0.5f * (x + lp_in);
            lp_a = lp_b;
            lp_b = 0;
            if (lp_first) {
                loop_mem[lp_pos++] = mu_enc(x, 0);
                if (lp_pos >= AU_LOOP) { lp_first = 0; lp_len = AU_LOOP; lp_pos = 0; ST.layers = 0; lp_layer(); lp_pass = 0; lp_was = 0; }
            } else if (lp_len) {
                float y = mu_t[loop_mem[lp_pos]], e = 1;
                if (lp_pos < 128) e = (float)lp_pos * (1.0f / 128.0f);              /* the seam */
                else if (lp_len - lp_pos < 128) e = (float)(lp_len - lp_pos) * (1.0f / 128.0f);
                if (lp_rec > 0.01f) loop_mem[lp_pos] = mu_enc(sat(y * over + x * lp_rec), 0);
                else if (g1 < 0.999f && (lp_pass & 1) && lp_play > 0.5f) loop_mem[lp_pos] = mu_enc(y * g2, 1);
                lp_b = y * e * lp_play;
                if ((lp_play > 0.5f || lp_rec > 0.01f) && ++lp_pos >= lp_len) {
                    lp_pos = 0;
                    lp_pass++;
                    if (lp_play > 0.5f && g1 < 0.999f) lp_round(g1);
                }
            }
            x = 0.5f * (lp_a + lp_b) * c->loop;
        } else {
            lp_in = x;
            x = lp_b * c->loop;
        }
        l[i] += x;
        r[i] += x;
    }
    ST.recording = rec;
    ST.loop_len = (float)(lp_first ? lp_pos : lp_len) * (2.0f / AU_SR);
    ST.loop_pos = lp_first ? (float)lp_pos / AU_LOOP : lp_len ? (float)lp_pos / (float)lp_len : 0.0f;
}
static void water_init(const au_mem_t *m)
{
    int32_t i;
    str_mem = m->str;
    echo_mem = m->echo;
    for (i = 0; i < AU_STRINGS * AU_STR_LEN; i++) str_mem[i] = 0;
    for (i = 0; i < AU_ECHO; i++) echo_mem[i] = 0;
    loop_init(m->loop);
}
