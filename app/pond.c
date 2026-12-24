/* SPDX-License-Identifier: GPL-3.0-only */
/* The pond: the whole screen, drawn in three bands from one moment's state. Everything is smooth-edged: shapes are
 * filled by coverage (4 lines a row, exact across), so the koi stay fine at 240 pixels. */

typedef struct { float x, y; } pt_t;
#define SPN 22                           /* points along a koi */
#define TRN 36                           /* and its wake, for the siren's voices */
typedef struct {
    float a, r, sp, L, W, tl, fl, al;    /* where on its round, how wide, how fast; length, width, tail, fins, clearness */
    uint16_t base, spot, fin;
    uint8_t nspot, wake;                 /* wake: 1 the siren's voices, 2 the northern lights */
    int8_t spots[5][4];                  /* along (%), across, long, wide */
    pt_t p[TRN];
    float c, s, v, ph;                   /* the way it faces, its speed (pixels a second), its tail's beat */
} fish_t;

#define CREAM RGB(244, 236, 221)
#define VERMILION RGB(222, 84, 48)
#define GOLD RGB(245, 220, 142)
static const fish_t KIND[V_N + 1] = {
    {0, 48, .5f, 60, 7, 16, 13, 1, CREAM, VERMILION, CREAM, 2, 0, {{12, 0, 5, 4}, {55, 1, 6, 4}}},
    {0, 54, .24f, 118, 15.5f, 27, 23, 1, RGB(124, 135, 136), RGB(57, 71, 75), RGB(152, 162, 161), 4, 0,
     {{10, 2, 9, 7}, {36, -4, 15, 8}, {52, 5, 12, 7}, {75, 0, 10, 7}}},
    {0, 57, .42f, 87, 9.2f, 21, 16, 1, RGB(233, 190, 98), RGB(250, 232, 180), RGB(243, 216, 152), 2, 1, {{30, 0, 18, 2}, {60, 0, 15, 1}}},
    {0, 52, .3f, 96, 9.8f, 31, 21, .36f, RGB(220, 235, 234), RGB(220, 235, 234), RGB(220, 235, 234), 0, 0, {{0}}},
    {0, 56, .42f, 84, 9.2f, 21, 16, 1, CREAM, VERMILION, CREAM, 4, 0, {{8, 0, 6, 4}, {33, 2, 10, 6}, {43, -3, 8, 6}, {68, 1, 8, 6}}},
    {0, 53, .33f, 85, 8.8f, 45, 32, 1, CREAM, VERMILION, CREAM, 3, 0, {{9, 0, 6, 6}, {45, 1, 12, 6}, {74, 0, 5, 4}}},
    {0, 55, .36f, 92, 9.4f, 26, 18, 1, RGB(230, 235, 234), RGB(22, 28, 36), RGB(150, 164, 170), 5, 0,
     {{6, 0, 8, 6}, {27, 3, 9, 6}, {42, -3, 12, 7}, {62, 2, 9, 7}, {82, 0, 9, 6}}},                                     /* ink on snow: a loon's coat */
    {0, 54, .32f, 88, 9.6f, 58, 40, 1, RGB(206, 250, 232), RGB(72, 236, 170), RGB(140, 96, 250), 3, 2,
     {{14, 1, 8, 5}, {42, -2, 12, 6}, {68, 2, 9, 5}}},                                      /* the northern lights: aurora_at() colors it */
    {3.14159f, 56, .42f, 84, 9.2f, 21, 16, 1, CREAM, VERMILION, CREAM, 3, 0, {{22, -2, 8, 6}, {50, 2, 12, 6}, {80, 0, 6, 5}}},   /* the other twin */
};
#define NRING 8
#define NWAY 96
#define REST_AFTER 3.5f                  /* seconds without a sound, and the koi swim away */
static struct {
    fish_t f[2];
    int32_t nf, kind;
    float t, fade, depth, glow, rip, pres, voice;
    int32_t keyed;                       /* a key is down */
    float call, call_ring;               /* the loon calls (seconds left of it); until its next ring */
    float push, stir;                    /* the notes played; that or the voice: how lively the koi are */
    struct { float x, y, t; uint8_t soft; } ring[NRING];
    uint32_t ring_at, drop_seen, seed;
    int32_t lilies;
    float lily[6];
    float mic, cloud, mic_to;            /* the moon: how broken, how covered; what the microphone asks (-1: none) */
    int32_t seq, seq_n;                  /* the note looper: its notes are fireflies in a row, lit in turn */
    float seq_pos, sq_al[AU_NOTES], sq_r[AU_NOTES], sq_w[AU_NOTES];      /* where; how lit; how far out, by its pitch; how far out the koi passes */
    float orbit, lap;                    /* 0 the koi swims as it likes .. 1 round the notes; seconds a round takes */
    int32_t sq_rep, sq_round;            /* the loop is so many times round the ring (a short one would make it race) */
    uint32_t sq[AU_NOTES];
    float way[NWAY];                     /* the koi's way round the notes: how far out, all round */
    float calm, wake, ft;                /* seconds since a sound; 0 the koi are gone .. 1 they are here; their own time */
    int32_t playing;                     /* keys are held, or the loop sounds */
    int32_t chord, root;                 /* the KOI pad's chord: AC_*, and its root */
    float note[2], note_al[2];           /* the notes on the two pads: yours, the koi's; how fresh they are */
} po;
static int32_t pby;                      /* the band's first row on the screen */
#define BAND 80

/* -------- smooth shapes -------- */
static inline void px_mix(int32_t x, int32_t y, uint16_t c, int32_t a)   /* a 0 .. 256; x, y inside the band */
{
    uint16_t *p = &cv_px[(uint32_t)y * 240u + (uint32_t)x];
    int32_t b = swap16(*p), r = b >> 11, g = (b >> 5) & 63, u = b & 31;
    if (a >= 255) { *p = swap16(c); return; }
    r += (((c >> 11) - r) * a + 128) >> 8;
    g += ((((c >> 5) & 63) - g) * a + 128) >> 8;
    u += (((c & 31) - u) * a + 128) >> 8;
    *p = swap16((uint32_t)(r << 11 | g << 5 | u));
}
#define POLY_MAX 64
static void poly(const pt_t *v, int32_t n, uint16_t c, float alpha)
{
    static int16_t cov[244];             /* how far each pixel's cover differs from the one before it (a span costs its ends, not its length) */
    static uint8_t by[POLY_MAX];         /* the edges that reach this row */
    float lo = 1e9f, hi = -1e9f;
    int32_t i, y, y0, y1, a256 = (int32_t)(fm_clampf(alpha, 0, 1) * 256.0f);
    for (i = 0; i < n; i++) { lo = fm_minf(lo, v[i].y); hi = fm_maxf(hi, v[i].y); }
    y0 = (int32_t)fm_clampf(lo - (float)pby, 0, BAND);
    y1 = (int32_t)fm_clampf(hi - (float)pby + 1.0f, 0, BAND);
    for (y = y0; y < y1; y++) {
        const float s0 = (float)(y + pby) + 0.125f, s3 = s0 + 0.75f;
        int32_t s, xl = 240, xr = -1, nb = 0, e;
        for (i = 0; i < n; i++) {
            const float a = v[i].y, b = v[i + 1 < n ? i + 1 : 0].y;
            if (!((a <= s0 && b <= s0) || (a > s3 && b > s3))) by[nb++] = (uint8_t)i;
        }
        for (s = 0; s < 4 && nb; s++) {        /* (nonzero winding: a body crossing itself stays whole) */
            const float sy = (float)(y + pby) + 0.125f + 0.25f * (float)s;
            float xs[12];
            int8_t ws[12];
            int32_t m = 0, j, w = 0;
            for (e = 0; e < nb && m < 12; e++) {
                const int32_t i = by[e];
                const pt_t *a = &v[i], *b = &v[i + 1 < n ? i + 1 : 0];
                float x;
                int32_t d = 1;
                if ((a->y <= sy) == (b->y <= sy)) continue;
                if (a->y > b->y) d = -1;
                x = a->x + (sy - a->y) * (b->x - a->x) / (b->y - a->y);
                for (j = m++; j > 0 && xs[j - 1] > x; j--) { xs[j] = xs[j - 1]; ws[j] = ws[j - 1]; }
                xs[j] = x;
                ws[j] = (int8_t)d;
            }
            for (j = 0; j + 1 < m; j++) {
                int32_t a, b, ia, ib;
                w += ws[j];
                if (!w) continue;
                a = (int32_t)(fm_clampf(xs[j], 0, 239.9f) * 16.0f);
                b = (int32_t)(fm_clampf(xs[j + 1], 0, 239.9f) * 16.0f);
                if (b <= a) continue;
                ia = a >> 4; ib = b >> 4;
                if (xr < 0) { xl = ia; xr = ia - 1; }
                while (xl > ia) cov[--xl] = 0;
                while (xr < ib + 2) cov[++xr] = 0;
                if (ia == ib) { cov[ia] = (int16_t)(cov[ia] + b - a); cov[ia + 1] = (int16_t)(cov[ia + 1] - (b - a)); }
                else {
                    cov[ia] = (int16_t)(cov[ia] + 16 - (a & 15));
                    cov[ia + 1] = (int16_t)(cov[ia + 1] + (a & 15));
                    cov[ib] = (int16_t)(cov[ib] + (b & 15) - 16);
                    cov[ib + 1] = (int16_t)(cov[ib + 1] - (b & 15));
                }
            }
        }
        for (i = xl, s = 0; i <= xr; i++) {
            s += cov[i];
            if (s) px_mix(i, y, c, (s > 64 ? 64 : s) * a256 >> 6);
        }
    }
}
static void disc(float x, float y, float r, uint16_t c, float al)      /* a smooth dot */
{
    int32_t i, j, x0 = (int32_t)fm_clampf(x - r - 1, 0, 240), x1 = (int32_t)fm_clampf(x + r + 2, 0, 240);
    int32_t y0 = (int32_t)fm_clampf(y - r - 1 - (float)pby, 0, BAND), y1 = (int32_t)fm_clampf(y + r + 2 - (float)pby, 0, BAND);
    const float in = r > .5f ? (r - .5f) * (r - .5f) : 0, out = (r + .5f) * (r + .5f);
    const int32_t all = (int32_t)(al * 256.0f);
    for (j = y0; j < y1; j++) {
        const float dy = (float)(j + pby) + .5f - y, dy2 = dy * dy;
        for (i = x0; i < x1; i++) {
            const float dx = (float)i + .5f - x, q = dx * dx + dy2;
            if (q < in) px_mix(i, j, c, all);
            else if (q < out) px_mix(i, j, c, (int32_t)(fm_minf(r + .5f - fm_sqrtf(q), 1) * al * 256.0f));
        }
    }
}
static void glow_at(float x, float y, float r, uint16_t c, float al)   /* light: falls off from the middle */
{
    int32_t i, j, x0 = (int32_t)fm_clampf(x - r, 0, 240), x1 = (int32_t)fm_clampf(x + r + 1, 0, 240);
    int32_t y0 = (int32_t)fm_clampf(y - r - (float)pby, 0, BAND), y1 = (int32_t)fm_clampf(y + r + 1 - (float)pby, 0, BAND);
    const float k = 1.0f / (r * r);
    const float a = al * 256.0f;
    for (j = y0; j < y1; j++) {
        const float dy = (float)(j + pby) + .5f - y, e = 1.0f - dy * dy * k;
        for (i = x0; i < x1; i++) {
            const float dx = (float)i + .5f - x, d = e - dx * dx * k;
            if (d > 0) {
                const int32_t q = (int32_t)(d * d * a) + ((i ^ j) & 1);
                if (q) px_mix(i, j, c, q);
            }
        }
    }
}
static void ring_draw(float x, float y, float r, float w, uint16_t c, float al)
{
    int32_t j, s, y0 = (int32_t)fm_clampf(y - r - 2 - (float)pby, 0, BAND), y1 = (int32_t)fm_clampf(y + r + 3 - (float)pby, 0, BAND);
    const float o = r + w * .5f + .5f, in = fm_maxf(r - w * .5f - .5f, 0);
    for (j = y0; j < y1; j++) {
        float dy = (float)(j + pby) + .5f - y, q = o * o - dy * dy, xo, xi;
        if (q <= 0) continue;
        xo = fm_sqrtf(q);
        q = in * in - dy * dy;
        xi = q > 0 ? fm_sqrtf(q) : 0;
        for (s = -1; s <= 1; s += 2) {
            int32_t a = (int32_t)fm_clampf(s < 0 ? x - xo : x + xi, 0, 239), b = (int32_t)fm_clampf(s < 0 ? x - xi : x + xo, 0, 239);
            for (; a <= b; a++) {
                float dx = (float)a + .5f - x, d;
                if ((dx < 0) != (s < 0)) continue;
                d = w * .5f + .5f - fm_fabsf(fm_sqrtf(dx * dx + dy * dy) - r);
                if (d > 0) px_mix(a, j, c, (int32_t)(fm_minf(d, 1) * al * 256.0f));
            }
        }
    }
}

/* -------- a koi -------- */
static float koi_w(float u, float W)
{
    if (u < .3f) { float q = 1 - u * (1 / .3f); return W * fm_sqrtf(fm_maxf(0, 1 - q * q)); }
    u = (u - .3f) * (1 / .7f);
    return W * (1 - .87f * u * fm_sqrtf(fm_sqrtf(u)));
}
static void dir_at(const pt_t *p, int32_t n, int32_t i, float *c, float *s)      /* toward the tail */
{
    const pt_t *a = &p[i > 0 ? i - 1 : 0], *b = &p[i + 1 < n ? i + 1 : n - 1];
    float x = b->x - a->x, y = b->y - a->y, l = fm_rsqrtf(x * x + y * y + 1e-6f);
    *c = x * l;
    *s = y * l;
}
static void curve(pt_t *o, int32_t *n, float x1, float y1, float x2, float y2, float x3, float y3)   /* a bezier, 6 steps on */
{
    pt_t a = o[*n - 1];
    int32_t i;
    for (i = 1; i <= 6; i++) {
        float t = (float)i / 6.0f, u = 1 - t, b0 = u * u * u, b1 = 3 * u * u * t, b2 = 3 * u * t * t, b3 = t * t * t;
        o[*n].x = b0 * a.x + b1 * x1 + b2 * x2 + b3 * x3;
        o[(*n)++].y = b0 * a.y + b1 * y1 + b2 * y2 + b3 * y3;
    }
}
static void place(pt_t *v, int32_t n, float x, float y, float c, float s, float flip)
{
    int32_t i;
    for (i = 0; i < n; i++) {
        float a = v[i].x, b = v[i].y * flip;
        v[i].x = x + a * c - b * s;
        v[i].y = y + a * s + b * c;
    }
}
static float po_fr = 1;                  /* how long this picture lasts, in twentieths of a second: all goes at one pace, however many there are */
static float near_to(float v, float to, float k) { return v + (to - v) * fm_minf(1, k * po_fr); }
/* the note looper's ring: the loop is a circle, begun at the top; a note is further out the higher it is. The koi's way
 * leads through every note, so its nose is there as it sounds */
#define SQ_NOTE(i) ((int32_t)(po.sq[i] >> 8 & 127u))
#define SQ_AT(i) ((float)(po.sq[i] & 255u) * (1 / 255.0f))
static float way_frac(float x) { x -= (float)(int32_t)x; return x < 0 ? x + 1 : x; }
static void way_xy(float turn, float r, float *x, float *y)
{
    const float a = turn * FM_TWO_PI - FM_PI * .5f;
    *x = 120 + fm_cosf(a) * r;
    *y = 116 + fm_sinf(a) * r;
}
static float way_to(float turn)         /* how far out its way leads there */
{
    const float t = way_frac(turn * (float)po.sq_rep);
    float back = 2, fwd = 2, ra = 0, rb = 0, na = 0, nb = 0, q;
    int32_t i, n = 0;
    for (i = 0; i < po.seq_n; i++) {
        float d;
        if (!SQ_NOTE(i)) continue;
        n++;
        d = way_frac(t - SQ_AT(i) + 1);
        if (d < back - .012f) { back = d; ra = na = 0; }
        if (d < back + .012f) { ra += po.sq_w[i]; na++; }           /* (a chord: through its middle) */
        d = 1 - d;
        if (d < fwd - .012f) { fwd = d; rb = nb = 0; }
        if (d < fwd + .012f) { rb += po.sq_w[i]; nb++; }
    }
    if (!n) return 53;
    ra /= na; rb /= nb;
    q = back / fm_maxf(back + fwd, .001f);
    q = q * q * (3 - 2 * q);
    return ra + (rb - ra) * q;
}
static float way_r(float turn)           /* .. and how far it is out now: a new note bends it gently */
{
    const float u = way_frac(turn) * NWAY;
    const int32_t i = (int32_t)u;
    const float a = po.way[i % NWAY];
    return a + (po.way[(i + 1) % NWAY] - a) * (u - (float)i);
}
static void way_lap(void)
{
    static const float BEATS[4] = {4, 8, 16, 32};
    const float loop = BEATS[(int32_t)(set.c.bars + .5f)] * 60 / set.c.tempo, least = po.kind == V_STONE ? 7.0f : 4.5f;
    int32_t rep = 1;
    while (rep < 8 && loop * (float)rep < least) rep *= 2;
    po.sq_rep = rep;
    po.lap = loop * (float)rep;
}
static void way_step(float dt, const au_status_t *st)
{
    float lo = 127, hi = 0, mid, k;
    int32_t i, j;
    if (po.seq < SQ_REC && st->seq >= SQ_REC) po.sq_round = 0;
    else if (st->seq_pos < po.seq_pos - .5f) po.sq_round++;
    way_lap();
    po.seq = st->seq;
    po.seq_n = st->seq_n < AU_NOTES ? st->seq_n : AU_NOTES;
    po.seq_pos = st->seq_pos;
    po.orbit += ((po.seq >= SQ_REC ? 1.0f : 0.0f) - po.orbit) * fm_minf(1, dt * 3);
    for (i = 0; i < po.seq_n; i++) {
        const float m = (float)(st->seq_note[i] >> 8 & 127u);
        const int lit = st->seq_note[i] >> 16 & 1u;
        if (po.sq[i] == 0) po.sq_r[i] = 0;
        po.sq[i] = st->seq_note[i];
        po.sq_al[i] = near_to(po.sq_al[i], lit ? 1 : 0, lit ? .7f : .16f);
        if (m > 0) { lo = fm_minf(lo, m); hi = fm_maxf(hi, m); }
    }
    for (; i < AU_NOTES; i++) { po.sq[i] = 0; po.sq_al[i] = 0; }
    mid = (lo + hi) * .5f;
    k = fm_minf(3, 17 / fm_maxf((hi - lo) * .5f, 1));
    for (i = 0; i < po.seq_n; i++) po.sq_w[i] = 53 + ((float)SQ_NOTE(i) - mid) * k;
    /* quick leaps would make a zigzag no koi can swim: there its way is evened out, as far as its length asks */
    for (j = 0; j < 12; j++) {
        int32_t a = -1, b, first = -1;
        for (i = 0; i <= po.seq_n; i++) {
            float gap, most, d;
            b = i < po.seq_n ? i : first;
            if (b < 0 || !SQ_NOTE(b)) continue;
            if (first < 0) first = b;
            if (a >= 0 && a != b) {
                gap = way_frac(SQ_AT(b) - SQ_AT(a) + 1) * (333.0f / (float)po.sq_rep);
                most = gap * gap / (2.2f * po.f[0].L);
                d = po.sq_w[b] - po.sq_w[a];
                d = d > most ? d - most : d < -most ? d + most : 0;
                po.sq_w[a] += d * .5f;
                po.sq_w[b] -= d * .5f;
            }
            a = b;
        }
    }
    for (i = 0; i < po.seq_n; i++) {     /* the note itself: beside its way, toward its own height */
        const float r = po.sq_w[i] + fm_clampf(53 + ((float)SQ_NOTE(i) - mid) * k - po.sq_w[i], -6, 6);
        po.sq_r[i] = po.sq_r[i] < 1 ? r : near_to(po.sq_r[i], r, .25f);
    }
    for (i = 0; i < NWAY; i++) {
        const float r = way_to((float)i * (1.0f / NWAY));
        po.way[i] = po.orbit < .02f ? r : near_to(po.way[i], r, .2f);
    }
}
static float way_turn(void) { return ((float)(po.sq_round % po.sq_rep) + po.seq_pos) / (float)po.sq_rep; }
/* A koi swims: always forward and the same way round, never faster nor in a tighter bend than a fish can. f->a is its
 * place on its round; it makes for where that will be a moment from now, and so it is there in time. For the looper it
 * hurries or dawdles until its place is the loop's. */
#define AHEAD .28f
static void fish_goal(const fish_t *f, float a, float *x, float *y)
{
    *x = 120 + fm_cosf(a) * f->r * 1.15f + fm_sinf(a * .37f) * 11;
    *y = 118 + fm_sinf(a) * f->r + fm_cosf(a * .53f) * 9;
    if (po.orbit > .003f) {
        const float t = way_frac(a * (1 / FM_TWO_PI) + .25f);
        float u, v;
        way_xy(t, way_r(t), &u, &v);
        *x += (u - *x) * po.orbit;
        *y += (v - *y) * po.orbit;
    }
}
static float fish_pace(const fish_t *f, float ago)       /* how fast it goes round, radians a second */
{
    const float w = FM_TWO_PI / po.lap, hi = fm_maxf((150 - f->L * .4f) * (1 / 53.0f), w * 1.25f), lo = fm_minf(w * .5f, .55f);
    float d;
    if (po.seq < SQ_REC) return f->sp * (0.55f + 1.6f * po.stir) * (po.wake > 0 ? 1.0f : 0.0f);
    d = way_frac(way_turn() - ago / po.lap + (f == &po.f[1] ? .5f : 0) + .75f - way_frac(f->a * (1 / FM_TWO_PI)) + 1) * FM_TWO_PI;     /* so far behind */
    if (d * (w - lo) > (FM_TWO_PI - d) * (hi - w)) d -= FM_TWO_PI;       /* (sooner there by waiting) */
    return fm_clampf(w + d * 2.5f, lo, hi);
}
static void fish_trail(fish_t *f)
{
    const float s = f->L / SPN;
    int32_t i;
    for (i = 1; i < TRN; i++) {
        float dx = f->p[i].x - f->p[i - 1].x, dy = f->p[i].y - f->p[i - 1].y, l = s * fm_rsqrtf(dx * dx + dy * dy + 1e-6f);
        f->p[i].x = f->p[i - 1].x + dx * l;
        f->p[i].y = f->p[i - 1].y + dy * l;
    }
}
static void fish_step(fish_t *f, float dt)
{
    const int32_t n = 1 + (int32_t)(dt * 100.0f);
    const float h = dt / (float)n, bend = 1 / (f->L * .3f), top = 175 - f->L * .5f;
    int32_t k;
    for (k = n - 1; k >= 0; k--) {
        float pace = fish_pace(f, (float)k * h), x, y, dx, dy, q, on, turn, v, c;
        fish_goal(f, f->a, &x, &y);          /* (its place dawdles for it, should it be left behind) */
        dx = x - f->p[0].x; dy = y - f->p[0].y;
        pace *= fm_clampf(1.4f - fm_sqrtf(dx * dx + dy * dy) * (1 / 30.0f), .35f, 1);
        f->a += pace * h;
        if (f->a > 6283.0f) f->a -= 6220.353f;               /* (never near 0: its body reaches back) */
        fish_goal(f, f->a + pace * AHEAD, &x, &y);
        dx = x - f->p[0].x; dy = y - f->p[0].y;
        q = fm_rsqrtf(dx * dx + dy * dy + .01f);
        on = (dx * f->c + dy * f->s) * q;                    /* 1 it lies ahead .. -1 behind */
        turn = 2 * (f->c * dy - f->s * dx) * q * q;          /* the arc that leads there */
        if (on < 0) turn = turn < 0 ? -bend : bend;
        turn = fm_clampf(turn, -bend, bend);
        v = fm_minf(1 / (q * AHEAD), top) * (on < .3f ? .55f : 1);
        if (po.seq < SQ_REC) v *= po.wake > 0 ? 1.0f : 0.0f;      /* (they swim until the last of them is gone) */
        f->v += fm_clampf(v - f->v, -420 * h, 260 * h);
        v = f->v * h;
        turn *= v;
        c = f->c - f->s * turn; f->s += f->c * turn; f->c = c;
        q = fm_rsqrtf(f->c * f->c + f->s * f->s);
        f->c *= q; f->s *= q;
        f->p[0].x += f->c * v;
        f->p[0].y += f->s * v;
        f->ph += fm_minf(f->v * 9 / f->r, 17) * h;
        if (f->ph > FM_TWO_PI) f->ph -= FM_TWO_PI;
        fish_trail(f);
    }
}
/* the northern lights: green, blue, violet, rose, and back the way they came; t in turns */
static uint16_t aurora_at(float t)
{
    static const uint8_t C[6][3] = {{70, 240, 160}, {56, 190, 236}, {146, 92, 255}, {246, 98, 190}, {146, 92, 255}, {56, 190, 236}};
    const uint8_t *a, *b;
    float q;
    int32_t i;
    t -= (float)(int32_t)t;
    if (t < 0) t += 1;
    i = (int32_t)(t * 6) % 6;
    q = t * 6 - (float)i;
    a = C[i]; b = C[(i + 1) % 6];
    return RGB((int32_t)(a[0] + (b[0] - a[0]) * q), (int32_t)(a[1] + (b[1] - a[1]) * q), (int32_t)(a[2] + (b[2] - a[2]) * q));
}
static void fish_draw(const fish_t *f, int shadow, float al)
{
    static pt_t p[TRN], v[POLY_MAX];
    const float ph = f->ph, ox = shadow ? 4 + po.depth * 6 : 0, oy = shadow ? 6 + po.depth * 11 : 0;
    const float body_al = (shadow ? .22f : f->al) * al;
    const uint16_t dark = RGB(2, 9, 12), fin = shadow ? dark : f->fin;
    const float sky = po.ft * .05f;      /* (once round in 20 s) */
    const int lights = f->wake == 2 && !shadow;
    float c, s, w;
    int32_t i, k, n;
    for (i = 0; i < TRN; i++) {          /* the swimming: a wave growing toward the tail */
        float u = (float)i / SPN, m = fm_sinf(ph - (float)i * .29f) * fm_minf(1.3f, u * u) * f->L * .055f;
        dir_at(f->p, TRN, i, &c, &s);
        p[i].x = f->p[i].x - s * m + ox;
        p[i].y = f->p[i].y + c * m + oy;
    }
    if (f->wake == 1 && !shadow)              /* the siren's voices in its wake: you and the two that join */
        for (k = -1; k <= 1; k++)
            for (i = SPN + 3; i < TRN - 1; i++) {
                float x0, y0, x1, y1, o0 = (float)k * 5.2f + fm_sinf(po.ft * 9 + (float)k * 2 + (float)i * .7f) * (.3f + 2.2f * po.stir),
                      o1 = (float)k * 5.2f + fm_sinf(po.ft * 9 + (float)k * 2 + (float)(i + 1) * .7f) * (.3f + 2.2f * po.stir), g = .8f * (1 - (float)(i - SPN - 3) / (TRN - SPN - 4));
                dir_at(p, TRN, i, &c, &s); x0 = p[i].x - s * o0; y0 = p[i].y + c * o0;
                dir_at(p, TRN, i + 1, &c, &s); x1 = p[i + 1].x - s * o1; y1 = p[i + 1].y + c * o1;
                dir_at(p, TRN, i, &c, &s);
                v[0].x = x0 - s * .45f; v[0].y = y0 + c * .45f; v[1].x = x1 - s * .45f; v[1].y = y1 + c * .45f;
                v[2].x = x1 + s * .45f; v[2].y = y1 - c * .45f; v[3].x = x0 + s * .45f; v[3].y = y0 - c * .45f;
                poly(v, 4, GOLD, g * al * po.voice);
            }
    /* the tail: two veils, twice */
    {
        float sw = fm_sinf(ph - 6.6f) * .22f, cs = fm_cosf(sw), sn = fm_sinf(sw), l, c2, s2;
        dir_at(p, TRN, SPN - 1, &c, &s);
        c2 = c * cs - s * sn; s2 = s * cs + c * sn;
        for (i = 0; i < 2; i++)
            for (k = -1; k <= 1; k += 2) {
                l = f->tl * (i ? .68f : 1.0f);
                v[0].x = v[0].y = 0; n = 1;
                curve(v, &n, l * .35f, l * .05f, l * .6f, l * .5f, l, l * .42f);
                curve(v, &n, l * .86f, l * .2f, l * .7f, l * .06f, l * .5f, 0);
                place(v, n, p[SPN - 2].x, p[SPN - 2].y, c2, s2, (float)k);
                poly(v, n, lights ? aurora_at(sky + .55f - .22f * (float)i + .06f * (float)k) : fin, body_al * (f->wake == 2 ? .6f : .42f));
            }
    }
    for (i = 0; i < 2; i++)              /* the fins */
        for (k = -1; k <= 1; k += 2) {
            const int32_t at = i ? (int32_t)(.6f * SPN) : (int32_t)(.27f * SPN);
            const float l = f->fl * (i ? .55f : 1), an = (i ? .5f : .8f) + fm_sinf(po.ft * 1.7f + (float)k) * .14f + .25f * po.stir, cs = fm_cosf(an), sn = fm_sinf(an) * (float)k;
            dir_at(p, TRN, at, &c, &s);
            w = koi_w((float)at / SPN, f->W) * .75f * (float)k;
            v[0].x = v[0].y = 0; n = 1;
            curve(v, &n, l * .3f, -l * .36f, l * .8f, -l * .32f, l, -l * .04f);
            curve(v, &n, l * .85f, l * .16f, l * .4f, l * .18f, 0, 0);
            place(v, n, p[at].x - s * w, p[at].y + c * w, c * cs - s * sn, s * cs + c * sn, (float)k);
            poly(v, n, lights ? aurora_at(sky + .12f + .2f * (float)i + .06f * (float)k) : fin, body_al * (f->wake == 2 ? .66f : .55f));
        }
    for (n = 0, i = 0; i < SPN; i++) { dir_at(p, TRN, i, &c, &s); w = koi_w(((float)i + .15f) / SPN, f->W); v[n].x = p[i].x - s * w; v[n++].y = p[i].y + c * w; }
    for (i = SPN - 1; i >= 0; i--) { dir_at(p, TRN, i, &c, &s); w = koi_w(((float)i + .15f) / SPN, f->W); v[n].x = p[i].x + s * w; v[n++].y = p[i].y - c * w; }
    poly(v, n, shadow ? dark : f->base, body_al);
    if (shadow) return;
    for (k = 0; k < f->nspot; k++) {     /* the markings: laid along the body, never past its edge */
        const float u0 = (float)f->spots[k][0] * .01f * SPN, ln = (float)f->spots[k][2] / f->L * SPN;
        for (n = 0, i = 0; i < 20; i++) {
            float an = (float)i * (FM_TWO_PI / 20), wob = 1 + .16f * fm_sinf(an * 3 + (float)k * 2), u = fm_clampf(u0 + ln * wob * fm_cosf(an), 0, SPN - 1.01f), h, e, q;
            int32_t j = (int32_t)u;
            q = u - (float)j;
            dir_at(p, TRN, j, &c, &s);
            e = koi_w((u + .15f) / SPN, f->W) - .35f;
            h = fm_clampf((float)f->spots[k][1] + (float)f->spots[k][3] * wob * fm_sinf(an), -e, e);
            v[n].x = p[j].x + (p[j + 1].x - p[j].x) * q - s * h;
            v[n++].y = p[j].y + (p[j + 1].y - p[j].y) * q + c * h;
        }
        poly(v, n, lights ? aurora_at(sky + .2f * (float)k) : f->spot, body_al * po.voice);
    }
    for (n = 0, i = (int32_t)(.36f * SPN); i < (int32_t)(.7f * SPN); i++) { dir_at(p, TRN, i, &c, &s); v[n].x = p[i].x - s * .55f; v[n++].y = p[i].y + c * .55f; }
    for (i = (int32_t)(.7f * SPN) - 1; i >= (int32_t)(.36f * SPN); i--) { dir_at(p, TRN, i, &c, &s); v[n].x = p[i].x + s * .55f; v[n++].y = p[i].y - c * .55f; }
    poly(v, n, C_WHITE, body_al * .5f);
    dir_at(p, TRN, 2, &c, &s);
    w = koi_w(2.0f / SPN, f->W) * .72f;
    disc(p[2].x - s * w, p[2].y + c * w, .9f, RGB(20, 38, 42), fm_minf(1, body_al * 1.5f));
    disc(p[2].x + s * w, p[2].y - c * w, .9f, RGB(20, 38, 42), fm_minf(1, body_al * 1.5f));
}

/* -------- lilies: one for each layer of the loop -------- */
static const struct { int16_t x, y; int8_t r; float a; uint8_t flower; } LILY[6] = {
    {26, 206, 29, -.7f, 1}, {22, 34, 20, .6f, 0}, {216, 214, 24, 3.9f, 1}, {63, 228, 14, -2, 0}, {196, 226, 12, 2.4f, 0}, {92, 10, 13, 1.2f, 1}};
static void pad_draw(float x, float y, float r, float a, uint16_t leaf, float warm)
{
    static pt_t v[POLY_MAX];
    int32_t k, n, j;
    for (j = 0; j < 2; j++) {
        v[0].x = x + r * .12f * fm_cosf(a) + (j ? 0 : 3); v[0].y = y + r * .12f * fm_sinf(a) + (j ? 0 : 5);
        for (n = 1, k = 0; k <= 28; k++) {
            float b = a + .2f + (float)k * (5.88f / 28);
            v[n].x = x + r * fm_cosf(b) + (j ? 0 : 3);
            v[n++].y = y + r * fm_sinf(b) + (j ? 0 : 5);
        }
        poly(v, n, j ? leaf : RGB(2, 9, 12), j ? 1 : .28f);
    }
    for (k = 1; k < 8; k++) {
        float b = a + .2f + (float)k * .735f, c = fm_cosf(b), s = fm_sinf(b);
        v[0].x = x - s * .4f; v[0].y = y + c * .4f; v[1].x = x + c * r * .86f; v[1].y = y + s * r * .86f; v[2].x = x + s * .4f; v[2].y = y - c * .4f;
        poly(v, 3, RGB(143, 176, 154), .4f);
    }
    if (warm > .02f) glow_at(x, y, r * .95f, GOLD, .42f * warm);
}
/* the two pads at the sides: the note you sing, and the one the koi answers with */
static void note_pad(int32_t i)
{
    static const char *const WHO[2] = {"YOU", "KOI"}, *const CH[AC_N] = {"", "MAJ", "MIN", "PENT"};
    const int32_t chord = i ? po.chord : 0;
    const float x = (i ? 217.0f : 23.0f) + fm_sinf(po.t * .4f + (float)i * 2) * 1.2f, y = (i ? 122.0f : 116.0f) + fm_cosf(po.t * .35f + (float)i) * 1.2f, al = po.note_al[i];
    const int32_t m = chord ? po.root : (int32_t)(po.note[i] + .5f);
    char t[8] = "";
    if (y + 34 < (float)pby || y - 32 > (float)(pby + BAND)) return;
    pad_draw(x, y, 27, i ? 3.6f : -.5f, RGB(50, 91, 75), al * .8f);
    cv_text((int32_t)x - text_w(&FONT_XS, WHO[i]) / 2, (int32_t)y - (chord ? 24 : 20) - pby, &FONT_XS, WHO[i], RGB(168, 196, 178));
    if (m <= 0) { t[0] = '-'; t[1] = 0; }
    else {
        const char *s = NOTE_N[m % 12];
        int32_t n = 0;
        while (*s) t[n++] = *s++;
        if (!chord) t[n++] = (char)('0' + (m / 12 - 1 < 0 ? 0 : m / 12 - 1));
        t[n] = 0;
    }
    cv_text((int32_t)x - text_w(&FONT_M, t) / 2, (int32_t)y - (chord ? 12 : 6) - pby, &FONT_M, t, al > .5f ? CREAM : RGB(140, 170, 154));
    if (chord) cv_text((int32_t)x - text_w(&FONT_XS, CH[chord]) / 2, (int32_t)y + 8 - pby, &FONT_XS, CH[chord], GOLD);
}
static void lily_draw(int32_t i, float g)
{
    static pt_t v[POLY_MAX];
    const float x = (float)LILY[i].x + fm_sinf(po.t * .4f + (float)i) * 1.4f, y = (float)LILY[i].y + fm_cosf(po.t * .35f + (float)i * 2) * 1.4f;
    const float r = (float)LILY[i].r * g, a = LILY[i].a + fm_sinf(po.t * .2f + (float)i) * .05f;
    int32_t k, n, j;
    if (r < 1) return;
    pad_draw(x, y, r, a, i & 1 ? RGB(47, 87, 73) : RGB(55, 96, 79), 0);
    if (LILY[i].flower)
        for (j = 0; j < 2; j++)
            for (k = 0; k < (j ? 7 : 8); k++) {
                float b = (float)k * (FM_TWO_PI / (j ? 7.0f : 8.0f)) + (float)j * .3f, l = (j ? 6.0f : 9.5f) * g;
                v[0].x = v[0].y = 0; n = 1;
                curve(v, &n, l * .4f, -l * .34f, l * .7f, -l * .28f, l, 0);
                curve(v, &n, l * .7f, l * .28f, l * .4f, l * .34f, 0, 0);
                place(v, n, x + 7, y - 7, fm_cosf(b), fm_sinf(b), 1);
                poly(v, n, j ? RGB(246, 218, 208) : RGB(233, 183, 172), .96f);
            }
    if (LILY[i].flower) disc(x + 7, y - 7, 1.7f * g, RGB(235, 196, 108), 1);
}

/* -------- the picture -------- */
static void ring_add(float x, float y, int soft)    /* soft: no drop falls, one faint ring, wide and slow */
{
    uint32_t k = po.ring_at++ % NRING;
    po.ring[k].x = x; po.ring[k].y = y; po.ring[k].t = 0; po.ring[k].soft = (uint8_t)soft;
}
static void pond_kind(int32_t k)
{
    int32_t i, j;
    float a = po.f[0].a;
    po.kind = k;
    po.nf = k == V_TWINS ? 2 : 1;
    for (i = 0; i < po.nf; i++) {
        po.f[i] = KIND[i ? V_N : k];
        po.f[i].a += a;
        way_lap();
        if (po.seq >= SQ_REC) po.f[i].a = (way_turn() + (i ? .5f : 0) + .75f) * FM_TWO_PI;
        while (po.f[i].a < 60) po.f[i].a += FM_TWO_PI;
        for (j = 0; j <= 90; j++) {      /* its body follows its nose along its way: already swimming when it is seen */
            fish_t *f = &po.f[i];
            const float back = (float)(90 - j) * (2.6f / 90) * f->L / f->r;
            float x, y, dx, dy, q;
            int32_t n;
            fish_goal(f, f->a - back, &x, &y);
            if (j == 0) for (n = 0; n < TRN; n++) {
                float u, v;
                fish_goal(f, f->a - back - .05f, &u, &v);
                f->p[n].x = x + (u - x) * (float)(n + 1); f->p[n].y = y + (v - y) * (float)(n + 1);
            }
            dx = x - f->p[0].x; dy = y - f->p[0].y;
            q = fm_rsqrtf(dx * dx + dy * dy + 1e-6f);
            f->c = dx * q; f->s = dy * q;
            f->p[0].x = x; f->p[0].y = y;
            fish_trail(f);
        }
        po.f[i].v = po.seq >= SQ_REC ? 333 / po.lap : po.f[i].sp * .55f * po.f[i].r;
    }
    po.fade = 0;
    po.calm = 0;                         /* (a koi just chosen shows itself) */
}
static void pond_step(float dt, const au_status_t *st)
{
    int32_t i;
    po_fr = dt * 20;
    po.t += dt;
    if (po.t > 5026.5f) po.t -= 5026.548f;
    po.fade = fm_minf(1, po.fade + dt * 1.8f);
    /* the koi come out to listen: while there is no sound the pond is empty; what stirs the moon calls them */
    po.calm = fm_minf(99, po.calm + dt);
    if (st->drop_n != po.drop_seen || po.playing || st->seq >= SQ_REC || (st->presence > .1f && po.mic > .03f) || (po.kind == V_LOON && st->sung > 0)) po.calm = 0;
    po.wake = po.calm < REST_AFTER ? fm_minf(1, po.wake + dt * .4f) : fm_maxf(0, po.wake - dt * .45f);
    if (po.wake > 0) po.ft += dt;
    if (po.ft > 5026.5f) po.ft -= 5026.548f;
    po.depth = near_to(po.depth, set.c.depth, .15f);
    po.glow = near_to(po.glow, set.c.answer, .15f);
    po.rip = near_to(po.rip, set.c.ripples, .15f);
    po.voice = near_to(po.voice, .12f + .88f * set.c.voice, .15f);
    po.mic += (fm_maxf(po.mic_to, 0) - po.mic) * fm_minf(1, dt * (po.mic_to > po.mic ? 14.0f : 2.6f));   /* breaks at once, settles slowly */
    if (po.mic_to <= 0 && po.mic < .03f) po.mic = 0;
    po.cloud += ((po.mic_to < 0 ? 1.0f : 0.0f) - po.cloud) * fm_minf(1, dt * 2.4f);
    po.pres = near_to(po.pres, st->presence, .3f);
    /* what stirs the koi: your voice, or the notes played: each one a push, a run of them a good pace, a held key a little */
    po.call = po.kind != V_LOON ? 0 : st->sung > 0 ? 2.5f : st->drop_n != po.drop_seen && po.call > 0 ? fm_maxf(po.call, 1.2f) : fm_maxf(0, po.call - dt);
    po.call_ring = po.call > 0 ? po.call_ring - dt : 0;
    if (st->drop_n != po.drop_seen && (po.call <= 0 || po.keyed)) po.push = fm_minf(1, po.push + .4f);
    else po.push = fm_maxf(po.playing ? .35f : 0, po.push - dt * .6f);
    { const float q = fm_maxf(po.pres, po.push); po.stir += (q - po.stir) * fm_minf(1, dt * (q > po.stir ? 6.0f : 1.6f)); }
    way_step(dt, st);
    for (i = 0; i < po.nf; i++) fish_step(&po.f[i], dt);
    for (i = 0; i < NRING; i++) if (po.ring[i].t >= 0) { po.ring[i].t += dt; if (po.ring[i].t > 5) po.ring[i].t = -1; }
    if (st->drop_n - po.drop_seen > 8) po.drop_seen = st->drop_n - 8;
    for (; po.drop_seen != st->drop_n; po.drop_seen++) {     /* a raindrop for each note of the pond's answer, the low to the left; none for the keys', the arpeggio's, the looper's */
        if (po.call > 0 && !po.keyed) {  /* the loon's call: a ring now and then, from where it is */
            if (po.call_ring <= 0) { ring_add(po.f[0].p[0].x, po.f[0].p[0].y, 1); po.call_ring = 1.3f; }
        } else if (st->drop_ans >> (po.drop_seen & 7u) & 1u) {
            po.seed = po.seed * 1664525u + 1013904223u;
            ring_add(fm_clampf(120 + (st->drop_note[po.drop_seen & 7u] - 72) * 4.6f, 14, 226), 48 + (float)((po.seed >> 16) % 140u), 0);
        }
    }
    for (i = 0; i < 2; i++) {
        const float m = po.mic < .02f && !(i && po.kind == V_LOON) ? 0 : i ? st->sung : st->heard;   /* (what does not stir the moon is not a note) */
        if (m > 0) po.note[i] = m;
        if (i) po.root = (int32_t)(st->root + .5f);
        po.note_al[i] = near_to(po.note_al[i], m > 0 ? 1 : 0, m > 0 ? .5f : .12f);
    }
    for (i = 0; i < 6; i++) po.lily[i] = near_to(po.lily[i], i < st->layers ? .4f + .6f * fm_minf(1, st->layer[i]) : 0, .09f);   /* they shrink as their sound fades */
}
static void pond_water(void)
{
    static const uint8_t BAY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const float d = po.depth;
    int32_t y, x;
    for (y = 0; y < BAND; y++) {         /* a slow gradient, dithered so that it shows no steps */
        float v = (float)(y + pby) * (1.0f / 240), k = 1.18f - .42f * v;
        int32_t r = (int32_t)((24 - d * 14) * k * 2), g = (int32_t)((58 - d * 30) * k * 4), b = (int32_t)((66 - d * 28) * k * 2);
        uint16_t c[4];
        uint16_t *p = &cv_px[y * 240];
        for (x = 0; x < 4; x++) { int32_t q = BAY[y & 3][x]; c[x] = swap16((uint32_t)(((r + q) >> 4) << 11 | ((g + q) >> 4) << 5 | ((b + q) >> 4))); }
        for (x = 0; x < 240; x += 4) { p[x] = c[0]; p[x + 1] = c[1]; p[x + 2] = c[2]; p[x + 3] = c[3]; }
    }
}
/* the moon's reflection is the microphone's sign: whole while it is quiet, broken into slivers by your voice, the outer
 * ones red when it is too loud; two clouds cover it while there is no microphone, or it is muted */
#define MOON_X 166.0f
#define MOON_Y 65.0f
#define MOON_R 25.0f
static void cloud(float x, float y, uint16_t c, float al)
{
    static const float E_[4][4] = {{-1.05f, .12f, .8f, .2f}, {-.45f, -.08f, .62f, .36f}, {.25f, -.02f, .72f, .42f}, {.95f, .14f, .72f, .2f}};
    const float R = MOON_R * 1.3f;
    int32_t i, j, k, x0 = (int32_t)fm_clampf(x - 1.95f * R, 0, 240), x1 = (int32_t)fm_clampf(x + 1.8f * R, 0, 240);
    int32_t y0 = (int32_t)fm_clampf(y - .5f * R - (float)pby, 0, BAND), y1 = (int32_t)fm_clampf(y + .5f * R - (float)pby, 0, BAND);
    for (j = y0; j < y1; j++)
        for (i = x0; i < x1; i++) {
            float in = 0;                /* (their union, so that they overlap without a seam) */
            for (k = 0; k < 4; k++) {
                const float dx = ((float)i + .5f - x - E_[k][0] * R) / (E_[k][2] * R), dy = ((float)(j + pby) + .5f - y - E_[k][1] * R) / (E_[k][3] * R);
                const float d = (1.0f - dx * dx - dy * dy) * E_[k][3] * R * .5f + .5f;
                if (d > in) in = d;
            }
            if (in > 0) px_mix(i, j, c, (int32_t)(fm_minf(in, 1) * al * 256.0f));
        }
}
static void moon_draw(float al0)        /* al0: this pass's share. Uncovered it lies over the koi; under its clouds, below them */
{
    static const float SEA[5][3] = {{-.3f, -.25f, .24f}, {.22f, -.42f, .12f}, {.3f, .2f, .3f}, {-.2f, .42f, .14f}, {-.52f, .16f, .1f}};
    static float cov[240];
    const float R = MOON_R, x = MOON_X, y = MOON_Y, l = po.mic, c = po.cloud, t = po.t, dim = al0 * (1 - c * .72f) * (.8f + .2f * po.glow), H = l < .03f ? R : R * (1 + l * .75f);
    int32_t i, j, s;
    if (al0 < .01f) return;
    if (y - R * 2.2f > (float)(pby + BAND) || y + R * 3 < (float)pby) return;
    if (l > .04f)                        /* the water it stirs */
        for (i = 0; i < 3; i++) {
            float q = t * .22f + (float)i * (1 / 3.0f);
            q -= (float)(int32_t)q;
            ring_draw(x, y, R * (1.22f + q * (.6f + l * 1.1f)), 1, RGB(220, 235, 234), fm_sinf(q * FM_PI) * .28f * al0 * fm_minf(1, l * 1.5f));
        }
    glow_at(x, y, R * (2.1f + .5f * po.glow) * (1 + l * .12f), CREAM, (.1f + .16f * po.glow) * dim * (1 + l * .6f));
    for (j = 0; j < BAND; j++) {
        int32_t x0 = 240, x1 = -1;
        float hot = 0, al = 0;
        if (fm_fabsf((float)(j + pby) + .5f - y) > H + 1) continue;
        for (s = 0; s < 2; s++) {        /* two lines a row, each exact across */
            const float d = (float)(j + pby) + .25f + .5f * (float)s - y, u = d / H, e = fm_fabsf(u), v = d / R;
            float w, m = x, a, b;
            if (e >= 1) continue;
            w = R * fm_sqrtf(1 - u * u);
            if (l >= .03f) {
                const float g = .5f + .5f * fm_sinf(v * (13 + l * 5) - t * 2.2f + fm_sinf(v * 4 + t) * .9f), z = 1 - g, k = fm_minf(1, l * (.75f + e * 1.5f));
                w *= (1 - k * z * (.7f + .3f * z)) * (1 + l * .22f * g);
                m += R * l * ((.1f + e * .26f) * fm_sinf(v * 5.2f + t * 2.7f) + .07f * fm_sinf(v * 11 - t * 4));
                hot = fm_maxf(0, (l - .8f) * 5) * fm_maxf(0, (e - .42f) * (1 / .58f));
            }
            al = .9f - l * e * .3f;
            if (w < .3f) continue;
            a = fm_clampf(m - w, 0, 239.9f);
            b = fm_clampf(m + w, 0, 239.9f);
            for (; x1 >= 0 && x0 > (int32_t)a; ) cov[--x0] = 0;
            if (x1 < 0) { x0 = (int32_t)a; x1 = x0 - 1; }
            while (x1 < (int32_t)b) cov[++x1] = 0;
            for (i = (int32_t)a; i <= (int32_t)b; i++) cov[i] += .5f * (fm_minf(b, (float)i + 1) - fm_maxf(a, (float)i));
        }
        for (i = x0; i <= x1; i++)
            if (cov[i] > .01f) px_mix(i, j, RGB((int32_t)(243 - hot * 25), (int32_t)(238 - hot * 150), (int32_t)(220 - hot * 165)), (int32_t)(cov[i] * al * dim * 256.0f));
    }
    if (l < .25f)
        for (i = 0; i < 5; i++) disc(x + SEA[i][0] * R, y + SEA[i][1] * R, SEA[i][2] * R, RGB(207, 205, 187), .4f * (1 - l * 4) * dim);
    if (c > .01f) {
        const float o = (1 - c) * R * 3.4f, a = .95f * al0 * fm_minf(1, c * 1.6f);
        cloud(x + .1f * R + o + fm_sinf(t * .3f) * R * .06f, y + .42f * R, RGB(29, 61, 67), a);
        cloud(x - .12f * R - o + fm_sinf(t * .3f + 1) * R * .06f, y - .36f * R, RGB(40, 73, 78), a);
    }
}
static void way_draw(void)               /* the koi's way, a fine line: the melody's shape */
{
    static float wx[NWAY + 1], wy[NWAY + 1];
    int32_t i;
    if (pby == 0) for (i = 0; i <= NWAY; i++) { const float t = (float)(i % NWAY) * (1.0f / NWAY); way_xy(t, way_r(t), &wx[i], &wy[i]); }
    for (i = 0; i < NWAY; i++) {
        const float dx = wx[i + 1] - wx[i], dy = wy[i + 1] - wy[i], l = .5f * fm_rsqrtf(dx * dx + dy * dy + 1e-6f), nx = -dy * l, ny = dx * l;
        pt_t v[4];
        if (fm_maxf(wy[i], wy[i + 1]) + 1 < (float)pby || fm_minf(wy[i], wy[i + 1]) - 1 > (float)(pby + BAND)) continue;
        v[0].x = wx[i] + nx; v[0].y = wy[i] + ny; v[1].x = wx[i + 1] + nx; v[1].y = wy[i + 1] + ny;
        v[2].x = wx[i + 1] - nx; v[2].y = wy[i + 1] - ny; v[3].x = wx[i] - nx; v[3].y = wy[i] - ny;
        poly(v, 4, RGB(245, 220, 142), .3f * po.orbit);
    }
}
static void way_notes(int over)          /* the koi swim over the resting ones; one that sounds, or lies on the moon, shines through */
{
    int32_t i, k, now = po.sq_round % po.sq_rep;
    float x, y;
    for (i = 0; i < po.seq_n; i++) {
        if (!SQ_NOTE(i)) continue;
        for (k = 0; k < po.sq_rep; k++) {
            const int here = k == now || (po.nf > 1 && k == (now + po.sq_rep / 2) % po.sq_rep);
            const float a = here ? po.sq_al[i] : 0, dim = (po.sq[i] >> 17 & 1u ? .3f : 1) * po.orbit;       /* (left out this time: dark) */
            if (po.seq == SQ_REC && k > now) continue;
            way_xy(((float)k + SQ_AT(i)) / (float)po.sq_rep, po.sq_r[i], &x, &y);
            if (over != (a > .12f || (x - MOON_X) * (x - MOON_X) + (y - MOON_Y) * (y - MOON_Y) < 30 * 30)) continue;
            if (y < (float)pby - 20 || y > (float)(pby + BAND + 20)) continue;
            disc(x, y, 4.2f + 1.5f * a, RGB(8, 28, 34), .35f * dim);     /* (it shows on the moon and on a koi too) */
            glow_at(x, y, 9 + 9 * a, GOLD, (.4f + .5f * a) * dim);
            disc(x, y, 2 + 1.8f * a, a > .3f ? RGB(255, 248, 222) : GOLD, (.85f + .15f * a) * dim);
        }
    }
    if (over && po.seq == SQ_REC) { const float t = way_turn(); way_xy(t, way_r(t), &x, &y); ring_draw(x, y, 6, 1.4f, VERMILION, .9f); }
}
static void pond_band(int32_t y0, uint32_t held, int32_t note0)
{
    const float seen = po.wake * po.wake * (3 - 2 * po.wake);
    int32_t i, k, n;
    pby = y0;
    pond_water();
    moon_draw(po.cloud);
    if (po.orbit > .02f && po.seq_n) { way_draw(); way_notes(0); }
    if (seen > .004f) {
        for (i = 0; i < po.nf; i++) fish_draw(&po.f[i], 1, po.fade * seen);
        for (i = 0; i < po.nf; i++) fish_draw(&po.f[i], 0, po.fade * seen);
    }
    for (i = 0; i < NRING; i++) {
        float a = po.ring[i].t;
        if (a < 0) continue;
        if (po.ring[i].soft) {
            const float b = a * (1 / 3.6f), q = (1 - b) * (1 - b);
            if (b < 1) ring_draw(po.ring[i].x, po.ring[i].y, 4 + 50 * (1 - q), 1.5f - b * .6f, RGB(220, 235, 234), .34f * q * fm_minf(1, a * 3));
            continue;
        }
        if (a < .16f) { float z = 1 - a / .16f; disc(po.ring[i].x, po.ring[i].y - z * z * 18, 1.4f + z * 1.6f, RGB(230, 243, 241), 1 - z * .5f); continue; }
        n = 1 + (int32_t)fm_minf(po.rip * 4.4f, 2);          /* ECHO: more rings */
        for (k = 0; k < n; k++) {
            float b = (a - .16f - (float)k * (.2f + .4f * set.c.time)) * (1 / 2.4f), q;
            if (b < 0 || b > .82f) continue;                 /* (from there on too faint to see) */
            q = (1 - b) * (1 - b);
            ring_draw(po.ring[i].x, po.ring[i].y, 2 + 42 * (1 - q), 1.3f - b * .6f, RGB(220, 235, 234), .62f * q * (1 - (float)k * .14f));
        }
    }
    moon_draw(1 - po.cloud);
    for (i = 0; i < 6; i++) if (po.lily[i] > .04f) lily_draw(i, po.lily[i]);
    note_pad(0);
    note_pad(1);
    n = (int32_t)(po.glow * (po.kind == V_PIXIE ? 26 : 11) + (po.kind == V_PIXIE ? 4 : 0));   /* fireflies: ANSWER */
    for (i = 0; i < n; i++) {
        float fi = (float)i, x = 120 + fm_sinf(po.t * .13f * (1 + (float)(i % 3) * .3f) + fi * 2.4f) * 108, y = 120 + fm_cosf(po.t * .11f * (1 + (float)(i % 4) * .25f) + fi * 1.7f) * 106;
        float b = .5f + .5f * fm_sinf(po.t * 1.1f + fi * 1.9f), l;
        l = .15f + .85f * b * b + (po.kind == V_PIXIE ? .5f * po.stir : 0);
        if (y < (float)pby - 9 || y > (float)(pby + BAND + 9)) continue;
        glow_at(x, y, 8, GOLD, .34f * l);
        disc(x, y, .9f, RGB(255, 243, 200), fm_minf(1, .95f * l));
    }
    if (po.orbit > .02f) way_notes(1);
    for (i = 0; i < NKEYS; i++)          /* a light on the water for each held key, or the arpeggio's */
        if (held >> i & 1u) {
            float x = 14 + (float)i * 8.15f, y = 150 + fm_sinf(po.t * 2 + (float)(i + note0)) * 4 - 26 * po.pres;
            glow_at(x, y, 15 + 5 * po.pres, GOLD, .3f + .5f * po.pres);
            disc(x, y, 2.1f + po.pres, RGB(255, 246, 214), 1);
        }
}
