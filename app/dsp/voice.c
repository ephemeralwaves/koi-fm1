/* SPDX-License-Identifier: GPL-3.0-only */
/* The voice changer. A voice is sung again from itself, pitch-synchronously: grains two periods long are taken from the
 * voice lately and laid down at the new pitch's spacing. How far apart they are laid is the pitch; how fast each is read
 * is the size of the throat (the formants). So the two move apart: a giant, not a slowed-down tape. */

#define RMASK (AU_RING - 1)
#define PS_GR 6                          /* grains at once, a voice */
#define PS_N 8                           /* 0 .. 2: the koi; 3 .. 7: the choir of the held keys */
#define PS_LEAD 3
#define HANN_N 256
static int16_t *vring;
static uint32_t vw;                      /* the ring's write count at the block's start */
static float hann[HANN_N + 1];
static uint32_t vseed = 0x1D872B41u;

typedef struct { float age, dage, ph, dph, g; int32_t on; } gr_t;
typedef struct {
    gr_t gr[PS_GR];
    float age;                           /* the last grain's start, samples before now */
    float wait;                          /* samples until the next grain */
    float gl, gr_, pan_l, pan_r;         /* the gains now */
} ps_t;
static ps_t ps[PS_N];

static inline float ring_at(uint32_t w, float age)
{
    int32_t a = (int32_t)age;
    float f = age - (float)a;
    float x0 = (float)vring[(w - (uint32_t)a) & RMASK], x1 = (float)vring[(w - (uint32_t)a - 1u) & RMASK];
    return (x0 + (x1 - x0) * f) * (1.0f / 16384.0f);
}

static inline int32_t ups(float x) { const int32_t i = (int32_t)x; return i < 1 ? 1 : (float)i < x ? i + 1 : i; }   /* rounded up; 1 at least */
/* n samples of one voice, added to l and r: pin the period in the ring, pout the one to sing, fr the formants' ratio,
 * late: how long ago (samples) the voice it sings from was */
static void ps_run(ps_t *v, float *l, float *r, int32_t n, float pin, float pout, float fr, float tl, float tr, float late)
{
    const float amin = (fr > 1.0f ? 2.0f * pin * (1.0f - 1.0f / fr) : 0.0f) + 4.0f + late;
    const float dl = (tl - v->gl) / (float)n, dr = (tr - v->gr_) / (float)n;
    const float norm = fm_clampf(fm_sqrtf(pout * fr / pin), 0.45f, 1.5f);
    static float sum[AU_MAX_BLOCK];
    float gl = v->gl, gr = v->gr_, wait = v->wait, age = v->age;
    int32_t i, k, t, at = -1;
    if (gl < 1e-4f && gr < 1e-4f && tl < 1e-4f && tr < 1e-4f) {
        for (k = 0; k < PS_GR; k++) v->gr[k].on = 0;
        v->gl = v->gr_ = 0;
        v->age += (float)n;
        if (v->age > 8000.0f) v->age = 0;
        return;
    }
    for (i = 0; i < n; i++) sum[i] = 0;
    /* grain by grain from one start (at t) to the next, all in registers: the FM-1's memory is slow */
    for (i = 0, t = ups(wait) - 1; ; t += ups(wait)) {
        const int32_t e = t < n ? t : n;
        for (k = 0; k < PS_GR; k++) {
            gr_t *g = &v->gr[k];
            float a = g->age, ph = g->ph;
            const float da = g->dage, dph = g->dph, q = g->g;
            uint32_t w = vw + (uint32_t)i;
            int32_t m;
            if (!g->on) continue;
            for (m = i; m < e; m++) {
                sum[m] += ring_at(w, a + 1.0f) * hann[(int32_t)ph] * q;
                w++;
                a += da;
                ph += dph;
                if (ph >= HANN_N || a < -0.5f) { g->on = 0; break; }
            }
            g->age = a;
            g->ph = ph;
        }
        i = e;
        if (t >= n) break;
        wait -= (float)(t - at);
        age += (float)(t - at);
        at = t;
        {
            float m = (age - amin) / pin, a;
            int32_t q = (int32_t)m;
            wait += pout;
            if (wait < 1.0f) wait = pout;
            if (m < 0) q--;
            a = age - (float)q * pin;    /* a whole number of periods on: the grains stay in step */
            if (a > AU_RING - 8000.0f || a < 0) a = amin;
            age = a;
            for (k = 0; k < PS_GR; k++)
                if (!v->gr[k].on) {
                    gr_t *g = &v->gr[k];
                    g->on = 1;
                    g->age = a;
                    g->dage = 1.0f - fr;
                    g->ph = 0;
                    g->dph = fr * HANN_N / (2.0f * pin);
                    g->g = norm;
                    break;
                }
        }
    }
    v->wait = wait - (float)(n - 1 - at);
    v->age = age + (float)(n - 1 - at);
    for (i = 0; i < n; i++) {
        gl += dl;
        gr += dr;
        l[i] += sum[i] * gl;
        r[i] += sum[i] * gr;
    }
    v->gl = tl;
    v->gr_ = tr;
}

/* free grains, for the pixie's twinkling (fast, short) and the ghost's memory (backwards, long) */
#define FG_N 8
static struct { float age, dage, ph, dph, gl, gr; int32_t on; } fg[FG_N];
static float fg_wait;
ONCE void spark(float twinkle, float memory)             /* one more */
{
    static const float RATE[4] = {2, 2, 3, 4};
    int32_t k;
    if ((E.presence > 0.05f || memory > 0.05f) && twinkle + memory > 0.02f) {
        for (k = 0; k < FG_N && fg[k].on; k++) {}
        if (k < FG_N) {
            float pan = rnd01(&vseed), len, rate, g;
            if (twinkle >= memory) {
                len = 2200.0f + 3600.0f * rnd01(&vseed);
                rate = RATE[(int32_t)(rnd01(&vseed) * 3.99f)];
                fg[k].age = len * (rate - 1.0f) + 200.0f + 7000.0f * rnd01(&vseed);
                g = twinkle * (rate > 2.5f ? 0.6f : 0.9f);
                fg_wait = AU_SR * (0.03f + 0.09f * rnd01(&vseed));
            } else {
                len = 13000.0f + 2500.0f * rnd01(&vseed);
                rate = -1.0f;
                fg[k].age = 300.0f;
                g = memory * 0.8f;
                fg_wait = AU_SR * (0.22f + 0.2f * rnd01(&vseed));
            }
            fg[k].dage = 1.0f - rate;
            fg[k].ph = 0;
            fg[k].dph = HANN_N / len;
            fg[k].gl = g * sin1(0.25f * (1.0f - pan));
            fg[k].gr = g * sin1(0.25f * pan);
            fg[k].on = 1;
        }
    }
}
static void sparks(float *l, float *r, int32_t n, float twinkle, float memory)
{
    int32_t i, k;
    fg_wait -= (float)n;
    if (fg_wait <= 0) spark(twinkle, memory);
    for (k = 0; k < FG_N; k++) {
        float age = fg[k].age, ph = fg[k].ph;
        const float dage = fg[k].dage, dph = fg[k].dph, gl = fg[k].gl, gr = fg[k].gr;
        if (!fg[k].on) continue;
        for (i = 0; i < n; i++) {
            float s = ring_at(vw + (uint32_t)i, age + 1.0f) * hann[(int32_t)ph];
            l[i] += s * gl;
            r[i] += s * gr;
            age += dage;
            ph += dph;
            if (ph >= HANN_N || age < 0 || age > AU_RING - 400) { fg[k].on = 0; break; }
        }
        fg[k].age = age;
        fg[k].ph = ph;
    }
}

/* the ghost: the mouth's shape on breath. Bands of the voice open the same bands of noise. It is noise, so half the rate
 * does (every second sample, the ones between drawn straight), and in silence nothing runs: it was the dearest koi */
#define WB 9
static svf_t wa[WB], wn[WB];
static svfc_t wc[WB];
static float we[WB], w_l, w_r, w_quiet;
static void whisper(const float *mic, float *l, float *r, int32_t n, float g)
{
    static float hx[128], hl[128], hr[128];
    const float ea = pole(0.012f, 0.5f * AU_SR);
    const int32_t h = n >> 1;
    float top = 0;
    int32_t i, k;
    if (g < 0.001f) return;
    for (i = 0; i < h; i++) {
        hx[i] = 0.5f * (mic[2 * i] + mic[2 * i + 1]);
        hl[i] = hr[i] = 0;
        top = fm_maxf(top, fm_fabsf(hx[i]));
    }
    w_quiet = top > 2e-5f ? 0.0f : w_quiet + (float)n;
    if (w_quiet > 0.25f * AU_SR) {       /* (a quarter of a second on, the last breath is out) */
        for (k = 0; k < WB; k++) wa[k].a = wa[k].b = wn[k].a = wn[k].b = we[k] = 0;
        w_l = w_r = 0;
        return;
    }
    for (k = 0; k < WB; k++) {
        const float gg = 0.707f * g * (2.0f + 0.35f * (float)k), pl = (k & 1) ? 1.0f : 0.6f, pr = (k & 1) ? 0.6f : 1.0f;
        float e = we[k];
        for (i = 0; i < h; i++) {
            float a = svf_bp(&wa[k], &wc[k], hx[i]), b;
            e += (fm_fabsf(a) - e) * ea;
            b = svf_bp(&wn[k], &wc[k], noise(&vseed)) * e * gg;
            hl[i] += b * pl;
            hr[i] += b * pr;
        }
        we[k] = e;
    }
    for (i = 0; i < h; i++) {
        l[2 * i] += 0.5f * (w_l + hl[i]);
        r[2 * i] += 0.5f * (w_r + hr[i]);
        l[2 * i + 1] += w_l = hl[i];
        r[2 * i + 1] += w_r = hr[i];
    }
}

static void (*volatile far_set)(svfc_t *, float, float) = svf_set;   /* (voice_init is in the flash, svf_set in the RAM) */
static void voice_init(int16_t *ring)
{
    static const float HZ[WB] = {260, 420, 680, 1050, 1600, 2350, 3400, 4900, 7000};
    int32_t i;
    vring = ring;
    for (i = 0; i < AU_RING; i++) ring[i] = 0;
    for (i = 0; i <= HANN_N; i++) { float s = boot_sin(FM_PI * (float)i / HANN_N); hann[i] = s * s; }
    for (i = 0; i < WB; i++) far_set(&wc[i], 2.0f * HZ[i], 3.2f);   /* (at half the rate) */
}
static void ring_put(const float *mic, int32_t n)
{
    int32_t i;
    for (i = 0; i < n; i++)
        vring[(vw + (uint32_t)i) & RMASK] = (int16_t)(int32_t)(fm_clampf(mic[i], -1.99f, 1.99f) * 16384.0f);
}
