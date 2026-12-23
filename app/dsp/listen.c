/* SPDX-License-Identifier: GPL-3.0-only
 * After HALO's listen.c, Copyright 2026 Sven Trogus (zvenson), GPL-3.0-or-later. */
/* The ears: the room's floor, presence, onsets, pitch, the harmony, the feedback guard, the keys' test voice.
 * Changed for the FM-1: no doubles (its FPU is single); times are countdowns, so it can run for weeks; the pitch search
 * is spread over several blocks, so no block carries it all. */

static struct {
    float swell, presence, bright, gate, heard, onset_vel;
    int32_t onsets;
    float harm[AU_HARM];
} E;

static const int8_t SC[AU_SCALES][8] = {
    {7, 0, 2, 4, 5, 7, 9, 11}, {7, 0, 2, 4, 6, 7, 9, 11}, {7, 0, 2, 4, 5, 7, 9, 10}, {7, 0, 2, 3, 5, 7, 9, 10},
    {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {5, 0, 2, 4, 7, 9}, {5, 0, 3, 5, 7, 10},
    {5, 0, 2, 3, 7, 8}, {6, 0, 2, 4, 6, 8, 10}};

int au_scale_has(int s, int pc)
{
    int i;
    pc = ((pc % 12) + 12) % 12;
    for (i = 1; i <= SC[s][0]; i++)
        if (SC[s][i] == pc)
            return 1;
    return 0;
}

static int32_t h_key, h_scale, h_oct, h_voicing = -1, chord_off;
static float harm_t[AU_HARM];
static float snap(float x)               /* the scale note nearest x (MIDI) */
{
    int32_t f = (int32_t)x, m, best;
    float bd = 99.0f;
    if ((float)f > x) f--;
    best = f;
    for (m = f - 3; m <= f + 4; m++)
        if (au_scale_has(h_scale, m - h_key)) {
            float d = fm_fabsf((float)m - x);
            if (d < bd) { bd = d; best = m; }
        }
    return (float)best;
}
static const float VOICE_IV[AU_VOICINGS][AU_HARM] = {
    {-12, 0, 7, 15.6f, 19, 26}, {-12, 0, 7, 12, 19, 24}, {-12, 0, 3.6f, 7, 10.6f, 14}, {-12, 0, 2, 5, 7, 14}};
static void chord_build(void)
{
    float root = (float)(36 + 12 * h_oct + h_key + chord_off - (chord_off >= 6 ? 12 : 0));
    int i;
    for (i = 2; i < AU_HARM; i++)
        harm_t[i] = snap(root + VOICE_IV[h_voicing][i]);
    harm_t[1] = root;
    harm_t[0] = root - 12.0f;
    ST.chord_pc = (h_key + chord_off) % 12;
}

/* pitch: YIN on every 4th sample (11 kHz), 60 Hz .. 1 kHz, a window each 1024 samples */
#define YW 256
#define YTMAX 200
#define YTMIN 12
#define YLAGS 64                         /* lags a block: a window's search takes 3 of the 4 blocks until the next */
static float yring[YW + YTMAX], ywin[YW + YTMAX], yd[YTMAX + 1], yl1, yl2, yl3, yrun;
static int32_t ypos, ydec, ylag;         /* ylag: the next lag, 0 idle */
static float cand = -1, stable_ms, howl_ms, howl_note;
static int32_t cand_used, guard_left, heard_left, move_left;

static float yin_pick(void)              /* the pitch in Hz, 0 none */
{
    int32_t t, bt = 0;
    float best = 1e9f, p;
    for (t = YTMIN + 1; t < YTMAX; t++)
        if (yd[t] < 0.15f && yd[t] <= yd[t - 1] && yd[t] <= yd[t + 1]) { bt = t; break; }
    if (!bt) {
        for (t = YTMIN; t <= YTMAX; t++)
            if (yd[t] < best) { best = yd[t]; bt = t; }
        if (best > 0.3f)
            return 0.0f;
    }
    p = (float)bt;
    if (bt > YTMIN && bt < YTMAX) {
        float a = yd[bt - 1], b = yd[bt], c = yd[bt + 1], den = a - 2.0f * b + c;
        if (fm_fabsf(den) > 1e-9f)
            p += 0.5f * (a - c) / den;
    }
    return AU_SR * 0.25f / p;
}

static float em;                         /* the mid envelope */
static void pitch_heard(float hz, const au_ctl_t *c, const au_sound_t *s)
{
    const float dt = YW * 4000.0f / AU_SR;
    float note;
    if (hz <= 0.0f) {
        if (stable_ms > 0) stable_ms -= dt * 0.5f;
        howl_ms = 0;
        return;
    }
    note = 69.0f + 12.0f * fm_log2f(hz * (1.0f / 440.0f));
    if (cand > 0 && fm_fabsf(note - cand) < 0.7f) { stable_ms += dt; cand += (note - cand) * 0.2f; }
    else { cand = note; stable_ms = 0; cand_used = 0; }
    heard_left = (int32_t)(AU_SR * 1.5f);
    /* the guard: a howl is a rigid sine; no voice holds a pitch within 8 cents for 1.5 s */
    if (fm_fabsf(note - howl_note) < 0.08f && lin2db(em) > -36.0f) howl_ms += dt;
    else { howl_ms = 0; howl_note = note; }
    if (c->guard > 0.5f && howl_ms > 1500.0f) { guard_left = (int32_t)(AU_SR * 8.0f); howl_ms = 0; }
    /* FOLLOW: a steady pitch moves the chord to its degree */
    if (s->follow > 0.01f && !cand_used && stable_ms >= 250.0f + (1.0f - s->follow) * 3500.0f) {
        int32_t off = (((int32_t)snap(cand) - h_key) % 12 + 12) % 12;
        cand_used = 1;
        if (off != chord_off) { chord_off = off; chord_build(); }
    }
}
static void pitch_step(const au_ctl_t *c, const au_sound_t *s)
{
    int32_t k, j;
    if (!ylag)
        return;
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
        pitch_heard(yin_pick(), c, s);
    }
}

/* the keys sing an "ah" into the input */
static float tv_ph, tv_vib, tv_env, tv_hz;
static svf_t tv_f1, tv_f2;
static svfc_t tv_c1, tv_c2;
static float test_voice(int32_t gate, float hz)
{
    float dt, x;
    tv_env += ((gate ? 1.0f : 0.0f) - tv_env) * (gate ? 0.0008f : 0.0002f);
    if (tv_env < 0.0001f && !gate)
        return 0.0f;
    tv_hz = tv_hz > 0 ? tv_hz + (hz - tv_hz) * 0.002f : hz;
    tv_vib += 5.3f / AU_SR;
    if (tv_vib >= 1) tv_vib -= 1;
    dt = tv_hz * (1.0f + 0.012f * sin1(tv_vib)) * (1.0f / AU_SR);
    tv_ph += dt;
    if (tv_ph >= 1) tv_ph -= 1;
    x = saw(tv_ph, dt);
    return (svf_bp(&tv_f1, &tv_c1, x) + 0.6f * svf_bp(&tv_f2, &tv_c2, x)) * tv_env * 0.35f;
}

static float hp1, hp2, ef, eb, bhp, gate_s, agc_s = 1, presence_s, bright_s = 0.3f, floor_db = -60, start_s;
static int32_t gate_on, since_onset;
static uint32_t ln_seed = 0x5EED1234u;

static void listen_init(void)
{
    int i;
    svf_set(&tv_c1, 730, 6);
    svf_set(&tv_c2, 1090, 7);
    for (i = 0; i < AU_HARM; i++)
        harm_t[i] = E.harm[i] = 36;
}

static void listen_block(const au_ctl_t *c, const float *raw, float *mic, int32_t n, const au_sound_t *s)
{
    int32_t i, j, k = (int32_t)(s->key + 0.5f) % 12, sc = (int32_t)(s->scale + 0.5f), oc = (int32_t)(s->octave + 0.5f),
            vc = (int32_t)(s->voicing + 0.5f), guard = c->guard > 0.5f && guard_left > 0;
    const float bsr = AU_SR / (float)n;
    const float a_hp = pole_hz(90), a_b = pole_hz(2500), fa = pole(0.002f, AU_SR), fr = pole(0.06f, AU_SR),
                ma = pole(0.03f, AU_SR), mr = pole(0.3f, AU_SR), ga = pole(0.02f, AU_SR), gr = pole(0.4f, AU_SR);
    const float gain = db2lin(c->gain_db), thr_db = 24.0f - c->sense * 18.0f, thr = db2lin(floor_db + thr_db);
    const float key_hz = mtof((float)c->key_note), duck = guard ? 0.125f : 1.0f, gt = gate_on ? 1.0f : 0.0f;
    float peak = 0, em_db, over, act, t;
    if (k != h_key || sc != h_scale || oc != h_oct || vc != h_voicing) {
        int32_t first = h_voicing < 0;
        h_key = k; h_scale = sc; h_oct = oc; h_voicing = vc;
        if (!au_scale_has(sc, chord_off))
            chord_off = (((int32_t)snap((float)(60 + k + chord_off)) - k) % 12 + 12) % 12;
        chord_build();
        for (i = 0; first && i < AU_HARM; i++)
            E.harm[i] = harm_t[i];
    }
    E.onsets = 0;
    E.onset_vel = 0;
    for (i = 0; i < n; i++) {
        float x = raw[i] * gain + test_voice(c->key_gate, key_hz) * c->keys_level, y, ay, hb;
        hp1 += (x - hp1) * a_hp;
        y = x - hp1;
        hp2 += (y - hp2) * a_hp;
        y -= hp2;
        ay = fm_fabsf(y);
        if (ay > peak) peak = ay;
        ef += (ay - ef) * (ay > ef ? fa : fr);
        em += (ay - em) * (ay > em ? ma : mr);
        bhp += (y - bhp) * a_b;
        hb = fm_fabsf(y - bhp);
        eb += (hb - eb) * mr;
        if (since_onset < 1 << 30) since_onset++;
        if (ef > em * 2.0f && ef > thr && since_onset > (int32_t)(0.12f * AU_SR)) {
            float v = fm_clampf(ef / (thr * 6.0f), 0.15f, 1.0f);
            since_onset = 0;
            E.onsets++;
            if (v > E.onset_vel) E.onset_vel = v;
        }
        gate_s += (gt - gate_s) * (gt > gate_s ? ga : gr);
        mic[i] = y * agc_s * gate_s * duck;
        yl1 += (y - yl1) * 0.18f;
        yl2 += (yl1 - yl2) * 0.18f;
        yl3 += (yl2 - yl3) * 0.18f;
        if (++ydec >= 4) {
            ydec = 0;
            yring[ypos++] = yl3;
            if (ypos >= YW + YTMAX) {
                if (gate_on && !c->freeze && !ylag) {
                    for (j = 0; j < YW + YTMAX; j++) ywin[j] = yring[j];
                    ylag = YTMIN;
                    yrun = 0;
                }
                for (j = 0; j < YTMAX; j++) yring[j] = yring[YW + j];
                ypos = YTMAX;
            }
        }
    }
    pitch_step(c, s);
    if (guard_left > 0) guard_left -= n;
    if (heard_left > 0) heard_left -= n;
    /* once a block: the floor, the gate, presence, brightness, the levelling */
    em_db = lin2db(em);
    if (em_db > floor_db) { if (!c->freeze) floor_db += (em_db - floor_db) * pole(fm_clampf(c->adapt, 5, 600), bsr); }
    else if (!c->freeze) floor_db += (em_db - floor_db) * pole(2.0f, bsr);
    floor_db = fm_clampf(floor_db, -84, -12);
    over = em_db - floor_db - thr_db;
    if (gate_on ? over < -3.0f : over > 0.0f) gate_on = !gate_on;
    act = fm_clampf(over / 18.0f + (over > 0 ? 0.08f : 0.0f), 0, 1);
    if (!c->freeze) {
        presence_s += (act - presence_s) * pole(fm_clampf(act > presence_s ? s->rise : s->fall, 0.05f, 120), bsr);
        if (gate_on) bright_s += (fm_clampf(eb / (em + 1e-9f) * 1.6f, 0, 1) - bright_s) * pole(0.6f, bsr);
    }
    t = fm_clampf(0.12f / (em + 1e-6f), 0.25f, c->guard > 0.5f ? 2.0f : 8.0f);
    agc_s += (t - agc_s) * pole(0.25f, bsr);
    start_s += (1.0f - start_s) * pole(1.5f, bsr);
    switch ((int32_t)(s->respond + 0.5f)) {
    case AU_CALM: t = 1.0f - (1.0f - s->idle) * presence_s; break;
    case AU_STEADY: t = 1.0f; break;
    default: t = s->idle + (1.0f - s->idle) * presence_s; break;
    }
    E.swell = t * start_s;
    /* MOVE: the chord wanders by itself */
    if (s->move > 0.01f && !c->freeze) {
        if (move_left == 0)
            move_left = (int32_t)(AU_SR * (20.0f + (1.0f - s->move) * 100.0f) * (1.0f + 0.3f * noise(&ln_seed)));
        if ((move_left -= n) <= 0) {
            static const int8_t USUAL[8] = {0, 3, 4, 5, 3, 0, 4, 1};
            int32_t cnt = SC[h_scale][0], at = 0, pick;
            for (j = 1; j <= cnt; j++)
                if (SC[h_scale][j] == chord_off) at = j - 1;
            pick = at;
            for (j = 0; j < 6 && pick == at; j++) {
                noise(&ln_seed);
                pick = cnt == 7 ? USUAL[(ln_seed >> 16) & 7] : (int32_t)((ln_seed >> 16) % (uint32_t)cnt);
            }
            chord_off = SC[h_scale][pick + 1];
            chord_build();
            move_left = 0;
        }
    } else move_left = 0;
    if (!c->freeze) {
        t = pole(fm_clampf(s->glide, 0.05f, 30), bsr);
        for (j = 0; j < AU_HARM; j++) E.harm[j] += (harm_t[j] - E.harm[j]) * t;
    }
    E.presence = presence_s;
    E.bright = bright_s;
    E.gate = gate_s;
    E.heard = heard_left > 0 ? cand : 0.0f;
    ST.in_db = lin2db(peak);
    ST.floor_db = floor_db;
    ST.thr_db = thr_db;
    ST.presence = presence_s;
    ST.swell = E.swell;
    ST.bright = bright_s;
    ST.heard = E.heard;
    ST.onsets += E.onsets;
    ST.guarding = guard_left > 0;
}
