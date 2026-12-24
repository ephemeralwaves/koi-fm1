/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's listen.c, Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* The ears: the room's floor, the gate, onsets, the levelling, the pitch, the feedback guard. The pitch search is spread
 * over several blocks, so no block carries it all. */

static struct {
    float presence, gate, level, note;   /* level: the voice's envelope after the levelling; note: MIDI, kept when unvoiced */
    int32_t onsets, voiced, fresh;       /* fresh: a pitch was measured in this block */
    float vel;
} E = {0, 0, 0, 57, 0, 0, 0, 0};

static const int8_t SC[AU_SCALES][8] = {
    {5, 0, 2, 4, 7, 9}, {5, 0, 3, 5, 7, 10}, {5, 0, 2, 3, 7, 8}, {5, 0, 1, 5, 7, 8},
    {7, 0, 2, 4, 6, 7, 9, 11}, {7, 0, 2, 3, 5, 7, 9, 10}, {7, 0, 2, 4, 5, 7, 9, 11}, {6, 0, 2, 4, 6, 8, 10}};
static int32_t h_key, h_scale;
ONCE int32_t in_scale(int32_t m)
{
    int32_t i, pc = (((m - h_key) % 12) + 12) % 12;
    for (i = 1; i <= SC[h_scale][0]; i++)
        if (SC[h_scale][i] == pc)
            return 1;
    return 0;
}
ONCE float snap(float x)               /* the scale note nearest x (MIDI) */
{
    int32_t f = (int32_t)x, m, best = f;
    float bd = 99.0f;
    for (m = f - 3; m <= f + 4; m++)
        if (in_scale(m)) {
            float d = fm_fabsf((float)m - x);
            if (d < bd) { bd = d; best = m; }
        }
    return (float)best;
}
ONCE float scale_up(float note, int32_t steps)   /* so many scale steps above (or below) a note */
{
    int32_t m = (int32_t)(note + 0.5f), d = steps < 0 ? -1 : 1, g = 0;
    steps *= d;
    while (steps > 0 && g++ < 64) {
        m += d;
        if (in_scale(m)) steps--;
    }
    return (float)m;
}

/* pitch: YIN on every 4th sample (11 kHz), 60 Hz .. 1 kHz, a window each 1024 samples */
#define YW 256
#define YTMAX 200
#define YTMIN 12
#define YLAGS 64                         /* lags a block: a window's search takes 3 of the 4 blocks until the next */
static float yring[YW + YTMAX], ywin[YW + YTMAX], yd[YTMAX + 1], yl1, yl2, yl3, yrun, yen;
static int32_t ypos, ydec, ylag;         /* ylag: the next lag, 0 idle */
static float howl_ms, howl_note;
static int32_t guard_left;

ONCE float yin_pick(void)              /* the pitch in Hz, 0 none */
{
    static int32_t unsure;
    int32_t t, bt = 0;
    float best = 1e9f, p;
    if (yen < YW * 1e-6f) return 0.0f;   /* silence matches itself at every lag: under -60 dB there is no note */
    for (t = YTMIN + 1; t < YTMAX; t++)
        if (yd[t] < (E.voiced ? 0.15f : 0.3f) && yd[t] <= yd[t - 1] && yd[t] <= yd[t + 1]) { bt = t; break; }
    if (!bt) {
        for (t = YTMIN; t <= YTMAX; t++)
            if (yd[t] < best) { best = yd[t]; bt = t; }
        if (best > 0.3f)
            return 0.0f;
        /* (as a note begins the window is half silence, and a guess may be anything: it is asked once more) */
        if (!E.voiced && !unsure) { unsure = 1; return 0.0f; }
    }
    unsure = 0;
    p = (float)bt;
    if (bt > YTMIN && bt < YTMAX) {
        float a = yd[bt - 1], b = yd[bt], c = yd[bt + 1], den = a - 2.0f * b + c;
        if (fm_fabsf(den) > 1e-9f)
            p += 0.5f * (a - c) / den;
    }
    return AU_SR * 0.25f / p;
}

static float em, jump;
ONCE void pitch_heard(float hz, const au_ctl_t *c)
{
    const float dt = YW * 4000.0f / AU_SR;
    float note;
    if (hz <= 0.0f) {
        E.voiced = 0;
        howl_ms = 0;
        return;
    }
    note = 69.0f + 12.0f * fm_log2f(hz * (1.0f / 440.0f));
    /* a sudden leap of an octave or more is usually a slip of the search: believed when it is heard twice */
    if (E.voiced && fm_fabsf(note - E.note) > 11.0f && fm_fabsf(note - jump) > 1.0f) { jump = note; return; }
    jump = note;
    E.note = note;
    E.voiced = 1;
    E.fresh = 1;
    /* the guard: a howl is a rigid sine; no voice holds a pitch within 8 cents for 1.5 s */
    if (fm_fabsf(note - howl_note) < 0.08f && lin2db(em) > -36.0f) howl_ms += dt;
    else { howl_ms = 0; howl_note = note; }
    if (c->guard > 0.5f && howl_ms > 1500.0f) { guard_left = (int32_t)(AU_SR * 5.0f); howl_ms = 0; }
}
static void pitch_step(const au_ctl_t *c)
{
    int32_t k, j;
    if (!ylag)
        return;
    if (ylag == YTMIN) for (yen = 0, j = 0; j < YW; j++) yen += ywin[j] * ywin[j];
    for (k = 0; k < YLAGS && ylag <= YTMAX; k++, ylag++) {
        const float *p = ywin, *q = ywin + ylag;
        float d = 0;
        for (j = 0; j < YW; j += 2) {
            float a = p[j] - q[j], b = p[j + 1] - q[j + 1];
            d += a * a + b * b;
        }
        yrun += d;
        yd[ylag] = d * (float)ylag / (yrun + 1e-12f);
    }
    if (ylag > YTMAX) {
        ylag = 0;
        pitch_heard(yin_pick(), c);
    }
}

static float hp1, hp2, ef, gate_s, agc_s = 1, lev, floor_db = -60;
static int32_t gate_on, since_onset;

/* once a block: the floor, the gate, presence, the levelling */
ONCE void listen_gate(const au_ctl_t *c, float peak, float thr_db, int32_t guard, float bsr)
{
    float em_db, over, t;
    em_db = lin2db(em);
    if (!c->mute)                        /* (muted, it keeps the room it knew) */
        floor_db = fm_clampf(floor_db + (em_db - floor_db) * pole(em_db > floor_db ? 45.0f : 1.5f, bsr), -84, -24);
    over = em_db - floor_db - thr_db;
    if (gate_on ? over < -5.0f : over > 0.0f) gate_on = !gate_on;
    if (!gate_on) E.voiced = 0;
    t = gate_on ? fm_clampf(over / 16.0f + 0.2f, 0, 1) : 0.0f;
    E.presence += (t - E.presence) * pole(t > E.presence ? 0.08f : 0.7f, bsr);
    if (gate_on) {
        t = fm_clampf(0.16f / (em + 1e-6f), 0.25f, c->guard > 0.5f ? 5.0f : 10.0f);
        agc_s += (t - agc_s) * pole(t < agc_s ? 0.05f : 0.6f, bsr);
    }
    E.gate = gate_s;
    E.level = lev;
    ST.in_db = lin2db(peak);
    ST.thr_db = floor_db + thr_db;
    ST.presence = E.presence;
    ST.level = lev;
    ST.heard = E.voiced ? E.note : 0.0f;
    ST.onsets += E.onsets;
    ST.guarding = guard;
}
static void listen_block(const au_ctl_t *c, const float *raw, float *mic, int32_t n)
{
    int32_t i, j, guard = c->guard > 0.5f && guard_left > 0;
    const float bsr = AU_SR / (float)n;
    const float a_hp = pole_hz(80), fa = pole(0.002f, AU_SR), fr = pole(0.06f, AU_SR), ma = pole(0.02f, AU_SR),
                mr = pole(0.2f, AU_SR), ga = pole(0.004f, AU_SR), gr = pole(0.12f, AU_SR), la = pole(0.01f, AU_SR);
    const float gain = db2lin(c->gain_db), thr_db = 24.0f - c->sense * 18.0f, thr = db2lin(floor_db + thr_db);
    const float duck = guard ? 0.06f : 1.0f, gt = gate_on ? 1.0f : 0.0f;
    float peak = 0;
    h_key = (int32_t)(c->key + 0.5f) % 12;
    h_scale = (int32_t)(c->scale + 0.5f) % AU_SCALES;
    E.onsets = E.fresh = 0;
    E.vel = 0;
    float q_hp1 = hp1, q_hp2 = hp2, q_ef = ef, q_em = em, q_gate_s = gate_s, q_lev = lev, q_yl1 = yl1, q_yl2 = yl2, q_yl3 = yl3;
    static float agc_now = 1;            /* (it slides: a step each block is a buzz) */
    const float dagc = (agc_s * duck - agc_now) / (float)n;
    float q_agc = agc_now;
    for (i = 0; i < n; i++) {
        float x = raw[i] * gain, y, ay;
        q_hp1 += (x - q_hp1) * a_hp;
        y = x - q_hp1;
        q_hp2 += (y - q_hp2) * a_hp;
        y -= q_hp2;
        ay = fm_fabsf(y);
        if (ay > peak) peak = ay;
        q_ef += (ay - q_ef) * (ay > q_ef ? fa : fr);
        q_em += (ay - q_em) * (ay > q_em ? ma : mr);
        if (since_onset < 1 << 30) since_onset++;
        if (q_ef > q_em * 1.8f && q_ef > thr && since_onset > (int32_t)(0.12f * AU_SR)) {
            since_onset = 0;
            E.onsets++;
            E.vel = fm_clampf(q_ef / (thr * 6.0f), 0.25f, 1.0f);
        }
        q_gate_s += (gt - q_gate_s) * (gt > q_gate_s ? ga : gr);
        q_agc += dagc;
        mic[i] = y = sat(y * q_agc) * q_gate_s;
        q_lev += (fm_fabsf(y) - q_lev) * la;
        q_yl1 += (x - q_hp1 - q_yl1) * 0.18f;
        q_yl2 += (q_yl1 - q_yl2) * 0.18f;
        q_yl3 += (q_yl2 - q_yl3) * 0.18f;
        if (++ydec >= 4) {
            ydec = 0;
            yring[ypos++] = q_yl3;
            if (ypos >= YW + YTMAX) {
                if (gate_on && !ylag) {
                    for (j = 0; j < YW + YTMAX; j++) ywin[j] = yring[j];
                    ylag = YTMIN;
                    yrun = 0;
                }
                for (j = 0; j < YTMAX; j++) yring[j] = yring[YW + j];
                ypos = YTMAX;
            }
        }
    }
    agc_now = q_agc;
    hp1 = q_hp1; hp2 = q_hp2; ef = q_ef; em = q_em; gate_s = q_gate_s; lev = q_lev; yl1 = q_yl1; yl2 = q_yl2; yl3 = q_yl3;
    pitch_step(c);
    if (guard_left > 0) guard_left -= n;
    listen_gate(c, peak, thr_db, guard, bsr);
}
