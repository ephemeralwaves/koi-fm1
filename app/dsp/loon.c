/* SPDX-License-Identifier: GPL-3.0-only */
/* LOON: it listens while you sing, and when you have stopped it sings your tune back, a whistle over the water. It keeps
 * the line of your voice, not its sound: the pitch and the loudness, 43 times a second, the last 7 seconds. */
#define LO_N 300
#define LO_EVERY 4                       /* blocks a point */
#ifndef LO_MORE
#define LO_MORE 10.0f                    /* dB: so much louder than at first may its echo prove to be */
#endif
#ifndef LO_SURE
#define LO_SURE 18.0f                    /* dB over its echo: a phrase begun on its heels must once be that, or it is its echo */
#endif
enum { LO_IDLE, LO_HEAR, LO_WAIT, LO_CALL };
static int16_t lo_note[LO_N];            /* 1/128 semitones, 0: no voice */
static uint8_t lo_lev[LO_N];
/* (one block, so that the FM-1 reaches all of it from one address: its code is a good deal smaller) */
static struct {
    int32_t state, w, from, to, div, again, told;
    float quiet, sung, wait, pos, peak, up, turn, cut, age, echo, mi, mo, own, doubt, more, from_own, best, top, out, now, pitch, dt, g, ph, vib;
    float past[8];     /* what it sang in the last 0.4 s */
    int32_t tick;
    uint32_t seen;
    svf_t f;
} lo = {.echo = -12, .own = 1e6f, .top = -90, .out = -90, .pitch = 72};

/* (once a phrase: it is in the FM-1's flash, tools/ram_engine.py; what it calls is in the RAM) */
static float (*volatile far_up)(float, int32_t) = scale_up, (*volatile far_rnd)(uint32_t *) = rnd01;
/* the phrase is over: how the answer will be. Into the loon's own octave, and its end turned up, down, or left as it was */
ONCE void lo_think(void)
{
    static const int32_t TURN[4] = {0, 2, -1, 1};
    float sum = 0, last = 0;
    int32_t i, k = 0;
    lo.from = lo.w > LO_N ? lo.w - LO_N : 0;
    while (lo.to > lo.from && !lo_note[(lo.to - 1) % LO_N]) lo.to--;
    while (lo.from < lo.to && !lo_note[lo.from % LO_N]) lo.from++;
    for (i = lo.from; i < lo.to; i++) if (lo_note[i % LO_N]) { last = (float)lo_note[i % LO_N] * (1.0f / 128.0f); sum += last; k++; }
    if (!k) { lo.state = LO_IDLE; return; }
    sum /= (float)k;
    lo.up = 0;
    while (sum + lo.up < 68.0f) lo.up += 12.0f;
    while (sum + lo.up > 80.0f) lo.up -= 12.0f;
    last = (float)(int32_t)(last + 0.5f);
    i = TURN[(int32_t)(far_rnd(&kseed) * 3.99f)];
    lo.turn = i ? far_up(last, i) - last : 0.0f;
    lo.again = 0;
    lo.wait = 0.04f * AU_SR;
    lo.state = LO_WAIT;
}
static void (*volatile far_think)(void) = lo_think;

/* the whistle: a sine, a little of its octave, a little air */
ONCE void loon_sing(float *l, float *r, int32_t n, float dt, float g)
{
    const float pl = lo.again ? 0.9f : 0.55f, pr = lo.again ? 0.35f : 0.83f, ddt = (dt - lo.dt) / (float)n, dg = (g - lo.g) / (float)n;
    float ph = lo.ph, x = lo.dt, y = lo.g;
    svf_t f = lo.f;
    svfc_t k;
    int32_t i;
    svf_set(&k, dt * AU_SR, 9);
    for (i = 0; i < n; i++) {
        const float q = ph < 0.5f ? ph + ph : ph + ph - 1.0f, s = (sinp(ph) + 0.13f * sinp(q) + 0.12f * svf_bp(&f, &k, noise(&kseed))) * y;
        l[i] += s * pl;
        r[i] += s * pr;
        if ((ph += x) >= 1) ph -= 1;
        x += ddt;
        y += dg;
    }
    lo.ph = ph;
    lo.f = f;
}

/* one block; 1: the call begins (the chord comes with it) */
ONCE int32_t loon_run(const au_ctl_t *c, float *l, float *r, int32_t n, float level, int32_t frozen)
{
    const float fn = (float)n;
    int32_t hear = E.voiced && !frozen, i, begun = 0;
    float want = 0, g, dt, to = lo.now;
    if (c->kind != V_LOON) { lo.state = LO_IDLE; if (lo.g < 1e-4f) return 0; hear = 0; }
    /* they take turns: over a loudspeaker it hears itself, and that is not you. It knows how loud it plays, and learns as a
     * call begins how much of that the room gives back (next to nothing, with headphones): what is well over that is you */
    lo.out = fm_maxf(lin2db(ST.out_peak), lo.out - 40.0f * fn / AU_SR);
    if (lo.state == LO_CALL) {
        if (lo.age <= 0) { lo.mi = lo.mo = -90; lo.more = fm_maxf(0, lo.more - 1.0f); }
        if ((lo.age += fn) < 0.35f * AU_SR) {
            lo.mi = fm_maxf(lo.mi, ST.in_db);
            lo.mo = fm_maxf(lo.mo, lo.out);
            lo.echo = fm_minf(lo.mi - lo.mo, 3) + lo.more;
        }
    } else lo.age = 0;
    lo.own = lo.state == LO_CALL || cr_n < ans_n(c) || lo.seen != ST.drop_n ? 0 : lo.own + fn;       /* (your keys and the looper too: not a song) */
    lo.seen = ST.drop_n;
    if (lo.own > 2.0f * AU_SR) lo.doubt = fm_maxf(0, lo.doubt - 6.0f * fn / AU_SR);
    if (hear && lo.state != LO_HEAR && !(nheld && lo.own > 2.0f * AU_SR)) {   /* (the choir of held keys is your voice too: no measure) */
        const float over = ST.in_db - lo.out - lo.echo;
        float near = 9;
        for (i = 0; i < 16 && lo.own < 1.2f * AU_SR; i++) {                  /* is it a note it has just sung or played? */
            float d = fm_fabsf(E.note - (i < 8 ? lo.past[i] : ST.drop_note[i - 8]));
            while (d > 6.0f) d = fm_fabsf(d - 12.0f);
            near = fm_minf(near, d);
        }
        /* (a room gives some notes back far louder than others: it goes on learning. And whoever answers it at once, again
         * and again, may be its own echo: each time it wants to be surer, till it has been quiet for a while) */
        if (near < 0.9f && over > 0 && over < 15.0f && lo.own < 0.3f * AU_SR && lo.more < LO_MORE) { const float m = fm_minf(over, LO_MORE - lo.more); lo.more += m; lo.echo += m; }
        lo.cut = over > (near < 0.9f ? 18.0f : 8.0f) + lo.doubt ? lo.cut + fn : 0;
        if (lo.cut < (lo.own < 0.5f * AU_SR ? 0.1f : 0.03f) * AU_SR) hear = 0;
        else if (lo.own < 3.0f * AU_SR) lo.doubt = fm_minf(lo.doubt + 5.0f, 20);
    } else lo.cut = 0;
    /* a breath, or the room, after the note: far under it, and it is over */
    lo.top -= (lo.state == LO_HEAR ? 6.0f : 20.0f) * fn / AU_SR;
    if (ST.in_db < lo.top - 16.0f) hear = 0;
    else if (hear) lo.top = fm_maxf(lo.top, ST.in_db);
    if (hear) {
        if (lo.state != LO_HEAR) { lo.best = nheld && lo.own > 2.0f * AU_SR ? 99 : 0; lo.from_own = lo.own; lo.state = LO_HEAR; lo.w = lo.div = 0; lo.peak = lo.sung = 0; }
        lo.best = fm_maxf(lo.best, ST.in_db - lo.out - lo.echo);
        lo.quiet = 0;
        lo.sung += fn;
    }
    if (lo.state == LO_HEAR) {
        if (!lo.div) {
            lo_note[lo.w % LO_N] = hear ? (int16_t)(int32_t)(E.note * 128.0f) : 0;
            lo_lev[lo.w % LO_N] = (uint8_t)(int32_t)fm_clampf(E.level * 800.0f, 0, 255);
            lo.peak = fm_maxf(lo.peak, E.level * 800.0f);
            lo.w++;
            if (hear) lo.to = lo.w;
        }
        lo.div = (lo.div + 1) % LO_EVERY;
        if (!hear && (lo.quiet += fn) > 0.3f * AU_SR) {
            if (lo.sung > 0.12f * AU_SR && lo.best > (lo.from_own < 1.2f * AU_SR ? LO_SURE : 10.0f) + lo.doubt) far_think();
            else lo.state = LO_IDLE;     /* (a cough; or itself) */
        }
    } else if (lo.state == LO_WAIT && !frozen) {
        if ((lo.wait -= fn) <= 0) { lo.state = LO_CALL; lo.pos = (float)lo.from; lo.told = 0; }
    } else if (lo.state == LO_CALL && !frozen) {
        i = (int32_t)lo.pos;
        if (i >= lo.to) {
            lo.state = LO_IDLE;
            if (c->answer > 0.6f && !lo.again) { lo.state = LO_WAIT; lo.again = 1; lo.wait = 0.8f * AU_SR; }   /* another, far off */
        } else {
            const float len = (float)(lo.to - lo.from), end = fm_clampf((lo.pos - (float)lo.from) / len * 3.3f - 2.3f, 0, 1);
            const int32_t a = lo_note[i % LO_N], b = i + 1 < lo.to ? lo_note[(i + 1) % LO_N] : 0;
            if (a) {
                to = ((float)a + (b ? (float)(b - a) * (lo.pos - (float)i) : 0.0f)) * (1.0f / 128.0f);
                /* (your own notes, cleaned: with TUNE up, the scale's) */
                to += ((c->tune > 0.5f ? snap(to) : (float)(int32_t)(to + 0.5f)) - to) * 0.8f + lo.up + lo.turn * end * end * (3.0f - 2.0f * end);
                want = 0.45f + 0.55f * (float)lo_lev[i % LO_N] / fm_maxf(lo.peak, 1.0f);
                if (lo.again) want *= 0.4f;
                i = (int32_t)(to + 0.5f);
                if (i != lo.told) { begun = !lo.told && !lo.again; lo.told = i; tell_drop((float)i); }      /* (a ring on the water for each note) */
            }
            lo.pos += 1.0f / LO_EVERY;
        }
    }
    if (lo.g < 1e-3f) lo.pitch = to;     /* (from silence it begins on its note; else it slides) */
    lo.now = to;
    if (lo.state == LO_CALL && !(++lo.tick & 7)) lo.past[lo.tick >> 3 & 7] = lo.pitch;
    lo.pitch += (to - lo.pitch) * pole(0.022f, AU_SR / fn);
    lo.vib += 5.2f * fn / AU_SR;
    if (lo.vib >= 1) lo.vib -= 1;
    want *= level * 0.27f;
    g = lo.g + (want - lo.g) * pole(want > lo.g ? 0.05f : 0.09f, AU_SR / fn);
    if (g < 1e-4f && want <= 0) g = 0;
    dt = mtof(lo.pitch + 0.13f * sin1(lo.vib)) / AU_SR;
    if (lo.g <= 0) lo.dt = dt;
    if (g > 0 || lo.g > 0) loon_sing(l, r, n, dt, g);
    lo.dt = dt;
    lo.g = g;
    if (want > 0) ST.sung = lo.pitch;
    return begun;
}
