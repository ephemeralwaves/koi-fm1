/* SPDX-License-Identifier: GPL-3.0-only */
/* KOI's engine, one unit: ears -> the koi (voice) + the choir + strings + droplets -> loop -> ripples -> depth -> master.
 * On the FM-1 its code runs from RAM (tools/ram_engine.py): it may call nothing in the flash, so no memcpy and no
 * struct copies big enough to need one. */
#include "koi.h"
#include "dsp_util.h"

static au_status_t ST;
#include "listen.c"
#include "voice.c"
#include "water.c"
#include "space.c"

typedef struct { float st, fr, g, pan, late; } sung_t;   /* semitones, throat, level, side, seconds behind you */
typedef struct {                         /* a koi: up to three sung voices, and its own magic */
    sung_t v[PS_LEAD];
    float tune, whisper, harmony, twinkle, memory, sub, drive, flutter, buzz, far, slow, vib, hall;
} koi_t;
#define KOI_F (sizeof(koi_t) / sizeof(float))
static const koi_t KOI[V_N] = {
    /* PIXIE: high and small, twinkling */
    {{{12, 1.42f, 0.75f, -0.25f, 0}, {19, 1.6f, 0.22f, 0.6f, 0}, {0, 1, 0, 0, 0}}, 0.6f, 0, 0, 0.9f, 0, 0, 0, 0.1f, 0, 0, 0},
    /* STONE: a giant, too slow to keep up: it drags the voice out behind you */
    {{{-12, 0.66f, 0.8f, 0, 0.05f}, {-19, 0.58f, 0.28f, 0, 0.05f}, {0, 1, 0, 0, 0}}, 0, 0, 0, 0, 0, 0.5f, 0.6f, 0, 0, 0.1f, 1},
    /* SIREN: two more sing with you, a third and a fifth above, always in key; they come in as a note is held */
    {{{0, 1.0f, 0.6f, 0, 0}, {4, 1.03f, 0.62f, -0.75f, 0.025f}, {7, 1.05f, 0.55f, 0.75f, 0.045f}}, 0.5f, 0, 1, 0, 0, 0, 0, 0, 0, 0.12f, 0, 0.4f},
    /* GHOST: your own voice from across the water, soft and dark, coming back from both shores */
    {{{0, 1.0f, 0.5f, 0, 0.09f}, {0.05f, 0.97f, 0.36f, -0.7f, 0.31f}, {-0.05f, 0.95f, 0.26f, 0.7f, 0.53f}}, 0, 0.1f, 0, 0, 0.12f, 0, 0, 0, 0, 1, 0},
    /* TWINS: you, then one twin says it again on the left, then the other on the right */
    {{{0, 1.0f, 0.72f, 0, 0}, {0.07f, 1.06f, 0.62f, -0.85f, 0.27f}, {-0.07f, 0.94f, 0.34f, 0.85f, 0.54f}}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* QUEEN MOTH: a cello: a big dark body, a round bow, a second player softly behind; a note begins straight, then the
     * pitch rocks and the loudness barely. (No voice above yours and no raw edge: they screech) */
    {{{0, 0.94f, 0.85f, -0.15f, 0}, {0, 0.88f, 0.22f, 0.6f, 0.045f}, {0, 1, 0, 0, 0}}, 0.3f, 0, 0, 0, 0, 0, 0, 0.12f, 0.35f, 0.5f, 0, 1},
    /* LOON: silent while you sing; its own voice comes when you have stopped (loon.c) */
    {{{0, 1.0f, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 1, 0, 0, 0}}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.4f, 0, 0},
    /* AURORA: your own voice, made large: itself in the middle, as it is, and a copy on each side, a little late and
     * drifting, as two more takes would (aurora(): the sound itself, not sung again: that has a rasp); a hall round them.
     * (These three sound only while she comes and goes) */
    {{{0.07f, 1.02f, 0.3f, -0.8f, 0.018f}, {-0.08f, 0.97f, 0.3f, 0.8f, 0.031f}, {0, 0.9f, 0.24f, 0, 0.009f}}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
};
static koi_t kn;                         /* the koi now, swimming toward the one chosen */
static float k_voice, k_depth, k_rip, k_glow, sung = 57, flut_ph, buzz_ph, sub_ph, buzz_lp, buzz_lp2, rain_wait;
static float harm[2] = {4, 7}, harm_in;  /* the siren's two, semitones over you; how far they have come in */
static int32_t started, last_snap;
static uint32_t ev_r, kseed = 0xA511E9B3u;

#define CH_N (PS_N - PS_LEAD)
static struct { int32_t note, on; float env, vib, det; uint32_t age; } ch[CH_N];
static uint32_t ch_age;

#define VH 128                           /* the pitch lately, a block each (0.74 s): what a late voice sings from */
static float vh_note[VH], vh_sung[VH];
static uint8_t vh_on[VH];
static uint32_t vh_w;
static float lite_s;
static float slow_late, far_l, far_r, far_l2, far_r2;

void au_lite(int32_t on) { lite = on; }  /* from the audio interrupt, before au_process */
void au_init(const au_mem_t *m)
{
    int32_t i;
    lines = m->lines;
    shim_buf = m->shim;
    for (i = 0; i < AU_LINES * AU_LINE_LEN; i++) lines[i] = 0;
    for (i = 0; i < AU_SHIM_LEN; i++) shim_buf[i] = 0;
    for (i = 0; i < AU_LINES; i++) flfo[i] = (float)i * 0.137f - (float)(int32_t)((float)i * 0.137f);
    sin_init();
    voice_init(m->ring);
    water_init(m);
}

static int32_t instr, instr_was = -1;
/* a note of the instrument chosen */
static int32_t instr_heard, instr_seq = -1;                  /* the one chosen; a looped note's own */
ONCE void play(const au_ctl_t *c, float note, float vel, int32_t held)
{
    const int32_t in = instr_seq >= 0 ? instr_seq : instr_heard;
    if (in == IN_STRINGS) pluck(note, vel);
    else ring(in, note, vel, held);
    if (!held) ST.drop_ans |= 1u << ((ST.drop_n - 1u) & 7u);
}
/* the note looper: what you sing or play for so many bars comes round again, on the instrument of the moment. Beats, not
 * seconds: it follows TEMPO */
static struct { float at, len, left; int32_t note, now, out, in; } sq[AU_NOTES];
static int32_t sq_n, sq_state;
static uint32_t sq_seen;
static float sq_beat, sq_bpb;            /* the place; beats a sample */
ONCE void sq_note(int32_t note, int32_t on, float late)    /* late: it began so many samples ago */
{
    int32_t i;
    if (on) {
        if (sq_state == SQ_WAIT) { sq_state = SQ_REC; sq_beat = late * sq_bpb; }
        if (sq_state != SQ_REC || sq_n >= AU_NOTES) return;
        sq[sq_n].at = fm_maxf(0, sq_beat - late * sq_bpb);
        sq[sq_n].len = sq[sq_n].left = 0;
        sq[sq_n].out = 0;
        sq[sq_n].in = instr_heard;       /* it keeps the sound it was made with */
        sq[sq_n].note = sq[sq_n].now = note;
        sq_n++;
        return;
    }
    if (sq_state != SQ_REC) return;
    for (i = sq_n - 1; i >= 0; i--)
        if (sq[i].note == note && sq[i].len <= 0) { sq[i].len = fm_maxf(sq_beat - sq[i].at, 0.1f); break; }
}
ONCE void key_event(const au_ctl_t *c, int32_t note, int32_t down)
{
    int32_t k, best = 0;
    if (!down) {
        for (k = 0; k < CH_N; k++)
            if (ch[k].on && ch[k].note == note) ch[k].on = 0;
        ring_off(note);
        sq_note(note, 0, 0);
        return;
    }
    play(c, (float)note, 0.75f * c->drops, 1);
    sq_note(note, 1, 0);
    for (k = 0; k < CH_N; k++) {         /* the quietest released voice, else the oldest */
        float a = (ch[k].on ? 10.0f : ch[k].env) - 0.0001f * (float)(ch_age - ch[k].age);
        float b = (ch[best].on ? 10.0f : ch[best].env) - 0.0001f * (float)(ch_age - ch[best].age);
        if (a < b) best = k;
    }
    ch[best].note = note;
    ch[best].on = 1;
    ch[best].age = ch_age++;
    ch[best].vib = rnd01(&kseed);
    ch[best].det = 0.06f * noise(&kseed);
}

/* the keys held (or latched), in the order they came; with ARP on they are played in turn */
#define HELD 16
static uint8_t held[HELD], down[HELD];   /* down: still under a finger */
static int32_t nheld, arp_was, arp_i, arp_on = -1, arp_gate;
static float arp_t;
ONCE void held_event(const au_ctl_t *c, uint32_t e)
{
    int32_t note = (int32_t)(e & 127u), i, j, any = 0;
    for (i = 0; i < nheld; i++) any |= down[i];
    for (i = 0; i < nheld && held[i] != note; i++) {}
    if (e & 256u) {
        if (c->latch && !any) nheld = i = 0;                 /* latched: a new hand, a new chord */
        if (!nheld) { arp_t = 0; arp_i = 0; }                /* (the first note sounds at once) */
        if (i >= HELD) return;
        if (i >= nheld) { nheld = i + 1; held[i] = (uint8_t)note; }
        down[i] = 1;
    } else if (i < nheld) {
        down[i] = 0;
        if (!(c->arp && c->latch)) {
            for (j = i; j + 1 < nheld; j++) { held[j] = held[j + 1]; down[j] = down[j + 1]; }
            nheld--;
        }
    }
}
ONCE void arp_off(const au_ctl_t *c)
{
    if (arp_on >= 0) key_event(c, arp_on, 0);
    arp_on = -1;
    ST.arp_note = 0;
}
ONCE void arp_run(const au_ctl_t *c, int32_t n)
{
    static const float DIV[AD_N] = {1, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};
    int32_t i, j, k;
    if (!c->latch || !c->arp)            /* what no finger holds goes, once nothing latches it */
        for (i = j = 0, k = nheld; i < k; i++) {
            if (down[i]) { held[j] = held[i]; down[j++] = 1; }
            nheld = j;
        }
    if ((c->arp != 0) != arp_was) {
        arp_was = c->arp != 0;
        arp_off(c);
        for (i = 0; i < CH_N; i++) ch[i].on = 0;
        arp_t = 0;
        arp_i = 0;
    }
    if (!arp_was) return;
    if (sq_state == SQ_PLAY && nheld && !arp_i && arp_on < 0 && arp_t == 0) {    /* it falls in with the note looper */
        const float s = DIV[(int32_t)fm_clampf(c->arp_div + 0.5f, 0, AD_N - 1)], q = sq_beat / s, w = 1.0f - (q - (float)(int32_t)q);
        if (w < 0.97f) arp_t = w * s / sq_bpb;
    }
    if (!nheld) { arp_off(c); return; }
    if (arp_on >= 0 && (arp_gate -= n) <= 0) { key_event(c, arp_on, 0); arp_on = -1; }
    arp_t -= (float)n;
    if (arp_t <= 0) {
        const float step = AU_SR * 60.0f / fm_clampf(c->tempo, 30, 300) * DIV[(int32_t)fm_clampf(c->arp_div + 0.5f, 0, AD_N - 1)];
        const int32_t mode = (int32_t)(c->arp_mode + 0.5f), oct = (int32_t)(c->arp_oct + 1.5f), all = nheld * oct;
        uint8_t s[HELD];
        for (i = 0; i < nheld; i++) {    /* low to high, or as they came */
            for (j = i; mode != AM_ORDER && j > 0 && s[j - 1] > held[i]; j--) s[j] = s[j - 1];
            s[j] = held[i];
        }
        if (mode == AM_RANDOM) i = (int32_t)(rnd01(&kseed) * ((float)all - 0.01f));
        else if (mode == AM_UPDOWN && all > 1) { i = arp_i % (2 * all - 2); if (i >= all) i = 2 * all - 2 - i; }
        else i = arp_i % all;
        if (mode == AM_DOWN) i = all - 1 - i;
        arp_i = arp_i > 1 << 28 ? 0 : arp_i + 1;
        j = s[i % nheld] + 12 * (i / nheld);
        while (j > 115) j -= 12;
        arp_off(c);
        key_event(c, j, 1);
        arp_on = j;
        ST.arp_note = (float)j;
        arp_gate = (int32_t)(step * 0.6f);
        arp_t += step;
        if (arp_t < 0) arp_t = 0;
    }
}

/* the chord rain: the note you sing is a chord's root, and drops of that chord follow it */
static int32_t cr_root, cr_cand, cr_first, cr_n = 99, cr_next;     /* cr_n: how many of the answer's notes have come */
static float cr_held, cr_wait, clap_wait;
static int32_t in_chord(int32_t m, int32_t kind)
{
    static const uint16_t IN[AC_N] = {0, 1u | 1u << 4 | 1u << 7, 1u | 1u << 3 | 1u << 7, 1u | 1u << 2 | 1u << 4 | 1u << 7 | 1u << 9};
    return IN[kind] >> ((m - cr_root + 120) % 12) & 1u;
}
ONCE float chord_up(float note, int32_t steps, int32_t kind)
{
    int32_t m = (int32_t)(note + 0.5f), g = 0;
    while (steps > 0 && g++ < 48) { m++; if (in_chord(m, kind)) steps--; }
    return (float)m;
}
/* ANSWER: so many notes to each of yours, 0 .. 8; and how loud, how far apart (half way: 1) */
ONCE int32_t ans_n(const au_ctl_t *c) { return (int32_t)(fm_clampf(c->answer, 0, 1) * 8.0f + 0.99f); }
ONCE float ans_vel(const au_ctl_t *c) { return (0.7f + 0.6f * fm_clampf(c->answer, 0, 1)) * c->drops; }
ONCE float ans_gap(const au_ctl_t *c) { return 1.6f - 1.2f * fm_clampf(c->answer, 0, 1); }
/* the answer's note j of n: up from the one you sang, or down to it, or up and down again */
ONCE float chord_at(const au_ctl_t *c, int32_t kind, int32_t j, int32_t n)
{
    const int32_t top = n / 2;
    j %= n;
    if (c->fall > 1.5f) j = j <= top ? j : 2 * top - j;
    else if (c->fall > 0.5f) j = n - 1 - j;
    return chord_up((float)(60 + (cr_root + 120) % 12), j, kind);
}
ONCE void sq_quiet(void)
{
    int32_t i;
    for (i = 0; i < sq_n; i++) { if (sq[i].left > 0) ring_off(sq[i].now + 128); sq[i].left = 0; }
}
ONCE void sq_run(const au_ctl_t *c, int32_t chord, float fn)
{
    static const float BEATS[4] = {4, 8, 16, 32};
    const float len = BEATS[(int32_t)(fm_clampf(c->bars, 0, 3) + 0.5f)], d = fn * sq_bpb, b0 = sq_beat;
    float b1;
    int32_t i, wrap = 0;
    if (sq_seen != c->seq_clear) { sq_seen = c->seq_clear; sq_quiet(); sq_n = 0; sq_state = SQ_OFF; }
    if (!c->seq && sq_state != SQ_OFF) {
        for (i = 0; i < sq_n; i++) if (sq[i].len <= 0) sq[i].len = fm_maxf(sq_beat - sq[i].at, 0.1f);
        sq_quiet();
        sq_state = SQ_OFF;
    } else if (c->seq && sq_state == SQ_OFF) { sq_state = sq_n ? SQ_PLAY : SQ_WAIT; sq_beat = 0; }
    else if (sq_state >= SQ_REC) {
        b1 = b0 + d;
        if (b1 >= len) {
            wrap = 1;
            b1 = b1 - len < d ? b1 - len : 0;                /* (fewer BARS than before: from the top) */
            if (sq_state == SQ_REC) for (i = 0; i < sq_n; i++) if (sq[i].len <= 0) sq[i].len = fm_maxf(len - sq[i].at, 0.1f);
        }
        for (i = 0; i < sq_n; i++) {
            if (sq[i].left > 0 && (sq[i].left -= d) <= 0) ring_off(sq[i].now + 128);
            if (sq[i].at >= len || !(wrap ? sq[i].at < b1 || (sq_state == SQ_PLAY && sq[i].at >= b0) : sq_state == SQ_PLAY && sq[i].at >= b0 && sq[i].at < b1)) continue;
            if (sq[i].left > 0) ring_off(sq[i].now + 128);
            sq[i].left = 0;
            sq[i].out = 0;
            if (c->drift > 0.01f) {      /* it leaves a note out, takes another near it, or comes back to yours */
                const float x = rnd01(&kseed);
                if (x < 0.25f * c->drift) { sq[i].out = 1; continue; }
                if (x < 0.6f * c->drift) {
                    const float n = (float)sq[i].note;
                    const int32_t up = 1 + (int32_t)(rnd01(&kseed) * 2.99f);
                    sq[i].now = (int32_t)(chord && cr_root ? chord_up(n - 6.0f, up, chord) : scale_up(n - 5.0f, up));
                } else if (x > 1.0f - 0.35f * c->drift - 0.05f) sq[i].now = sq[i].note;
            } else sq[i].now = sq[i].note;
            instr_seq = sq[i].in;
            play(c, (float)sq[i].now, 0.6f * c->drops, 2);
            instr_seq = -1;
            sq[i].left = fm_maxf(sq[i].len, 0.05f);
        }
        if (wrap) sq_state = SQ_PLAY;
        sq_beat = b1;
    }
    ST.seq = sq_state;
    ST.seq_n = sq_n;
    ST.seq_pos = fm_minf(sq_beat / len, 1);
    for (i = 0; i < sq_n; i++) ST.seq_note[i] = sq[i].at >= len ? 0u : (uint32_t)(sq[i].at * 255.0f / len) | (uint32_t)(sq[i].now & 127) << 8 | (sq[i].left > 0 || (sq_state == SQ_REC && sq[i].len <= 0) ? 1u << 16 : 0u) | (uint32_t)sq[i].out << 17;
}
/* your notes one by one, for it: a pitch that stands for 60 ms */
static int32_t nt_cand, nt_on;
static float nt_held;
ONCE void sung_run(float note, int32_t singing, float fn)
{
    const float late = 0.08f * AU_SR;    /* (until it stands, and the pitch's own delay) */
    if (nt_on && (!singing || fm_fabsf(note - (float)nt_cand) > 0.65f || (E.onsets && nt_held > 0.2f * AU_SR))) { sq_note(nt_on, 0, 0); nt_on = 0; nt_held = 0; }
    if (!singing) { nt_cand = 0; return; }
    if (!nt_cand || fm_fabsf(note - (float)nt_cand) > 0.65f) { nt_cand = (int32_t)(note + 0.5f); nt_held = 0; }
    nt_held += fn;
    if (!nt_on && nt_held > 0.06f * AU_SR) { nt_on = nt_cand; sq_note(nt_on, 1, late); }
}
ONCE void chord_run(const au_ctl_t *c, float note, int32_t kind, int32_t singing, float fn)
{
    const float gap = AU_SR * 36.0f / fm_clampf(c->tempo, 30, 300) * INSTR[instr].gap;
    const int32_t n = ans_n(c);
    if (singing) {                       /* a note counts once it has stood for 50 ms: a slide does not */
        const float now = note + c->shift;
        if (!cr_cand || fm_fabsf(now - (float)cr_cand) > 0.65f) { cr_cand = (int32_t)(now + 0.5f); cr_held = 0; cr_first = 1; }
        cr_held += fn;
        if (cr_first && cr_held > 0.05f * AU_SR) {
            cr_first = 0;
            if (cr_cand != cr_root || cr_n >= n) {           /* (the same again: it only goes on) */
                cr_root = cr_cand;
                cr_n = 0;
                cr_wait = fm_clampf(cr_wait, 0, 0.35f * gap);
            }
        }
        if (!cr_first && cr_n >= n && cr_wait <= 0) cr_n = 0;                /* held on: once more, after a rest */
    } else cr_cand = 0;
    if (cr_wait > 0) cr_wait -= fn;
    if (cr_n < n && cr_wait <= 0) {
        play(c, chord_at(c, kind, cr_n, n), (0.5f - 0.03f * (float)cr_n + 0.05f * rnd01(&kseed)) * ans_vel(c), 0);
        cr_wait = ++cr_n < n ? gap : 7.0f * gap * ans_gap(c);
    }
    if (!n) cr_n = 99;                   /* (turned up again later, it does not answer an old note) */
}

/* the pond's side, once a block: the looper's notes, the answer, the rain */
ONCE void pond_run(const au_ctl_t *c, float note, int32_t chord, float fn)
{
    /* the pond: a sound lets a drop fall; RAIN lets them fall by itself */
    sung_run(note + c->shift, E.voiced, fn);
    sq_run(c, chord, fn);
    if (chord) {
        chord_run(c, note, chord, E.voiced && c->kind != V_LOON, fn);     /* (the loon's comes with its call) */
        if (E.onsets && c->kind != V_LOON) clap_wait = 0.15f * AU_SR;
        if (E.voiced || !ans_n(c)) clap_wait = 0;     /* (it was a note, not a clap: the chord answers that) */
        if (clap_wait > 0 && (clap_wait -= fn) <= 0) play(c, cr_root ? chord_at(c, chord, cr_next++ & 0xFFFF, ans_n(c)) : snap(60.0f + 14.0f * rnd01(&kseed)), 0.3f * ans_vel(c), 0);
    } else {
        cr_root = cr_cand = 0;
        clap_wait = 0;
        cr_n = 99;
    }
    ST.root = (float)cr_root;
    if (!chord && ans_n(c) && E.onsets && c->kind != V_LOON)
        play(c, snap((E.voiced ? E.note : 60.0f + 14.0f * rnd01(&kseed)) + 12.0f), 0.3f * E.vel * ans_vel(c), 0);
    if (c->rain > 0.01f) {
        rain_wait -= fn;
        if (rain_wait <= 0) {
            float q = chord && cr_root ? chord_at(c, chord, cr_next++ & 0xFFFF, ans_n(c) > 4 ? ans_n(c) : 4) : scale_up(snap(60.0f + (float)h_key), (int32_t)(rnd01(&kseed) * 12.0f) - 2);
            play(c, q, (0.22f + 0.33f * rnd01(&kseed)) * c->drops, 0);
            rain_wait = AU_SR * INSTR[instr].gap * (0.09f + 2.6f * (1.0f - c->rain) * (1.0f - c->rain)) * (rnd01(&kseed) < 0.3f ? 0.5f : 1.0f + rnd01(&kseed));
        }
    } else rain_wait = 0;
}

/* the siren's harmony: with a chord chosen, that chord on your note; else the scale's own third and fifth over it. They
 * come in as a note is held */
ONCE void harmony(const au_ctl_t *c, int32_t chord, int32_t singing, float bsr)
{
    static const int8_t TH[4] = {4, 3, 5, 2}, FI[4] = {7, 8, 9, 6};
    if (c->kind == V_SIREN && last_snap) {
        const float a = pole(0.04f, bsr);
        int32_t i, t = chord == AC_MIN ? 3 : 4, f = 7;
        for (i = 3; i >= 0 && !chord; i--) {
            if (in_scale(last_snap + TH[i])) t = TH[i];
            if (in_scale(last_snap + FI[i])) f = FI[i];
        }
        harm[0] += ((float)t - harm[0]) * a;
        harm[1] += ((float)f - harm[1]) * a;
    }
    harm_in += ((float)singing - harm_in) * pole(singing ? 0.28f : 0.5f, bsr);
}

/* your note, drawn into the scale so far as tune asks (it keeps to one until you are clearly on another) */
ONCE float to_scale(float tune)
{
    float note = E.note;
    if (E.voiced) {
        const int32_t s = (int32_t)snap(note);
        if (!last_snap || fm_fabsf(note - (float)last_snap) > fm_fabsf(note - (float)s) + 0.3f || !in_scale(last_snap)) last_snap = s;
        note += ((float)last_snap - note) * tune;
    } else last_snap = 0;
    return note;
}
/* the vibrato, semitones: a violin's waits, then blooms; FLUTTER's is slow
 * and wide */
ONCE float tremble(const au_ctl_t *c, float fn)
{
    static float held, at;
    if (!E.voiced) held = 0;
    if (fm_fabsf(sung - at) > 0.6f) { at = sung; held = fm_minf(held, 0.1f); }
    held = fm_minf(held + fn * (1.0f / AU_SR), 1);
    return (kn.vib * k_voice * 0.36f * fm_clampf((held - 0.16f) * 2.4f, 0, 1) + c->flutter * 0.6f) * sin1(flut_ph);
}

/* distance: the air takes the edge off */
ONCE void distance(float *vl, float *vr, int32_t n, float w)
{
    const float lp = pole_hz(1300);
    float a = far_l, b = far_l2, p = far_r, q = far_r2;                  /* (in registers: the FM-1's memory is slow) */
    int32_t i;
    for (i = 0; i < n; i++) {
        const float x = vl[i], y = vr[i];
        a += (x - a) * lp; b += (a - b) * lp;
        p += (y - p) * lp; q += (p - q) * lp;
        vl[i] = x + (b * 1.25f - x) * w;
        vr[i] = y + (q * 1.25f - y) * w;
    }
    far_l = a; far_l2 = b; far_r = p; far_r2 = q;
}
/* stone's weight under you, and its grit */
ONCE void stone(float *vl, float *vr, int32_t n, float lead, float wetv)
{
    int32_t i;
    const float d = mtof(fm_clampf(lead - 12.0f, 24, 72)) / AU_SR, g = kn.sub * wetv * (E.voiced ? 3.0f : 0.0f), dv = 1.0f + 4.0f * kn.drive * wetv,
                lv = 1.0f / (1.0f + 1.6f * kn.drive * wetv);
    static float sg;
    for (i = 0; i < n; i++) {
        float s;
        sg += (g * E.level - sg) * 0.002f;
        sub_ph += d;
        if (sub_ph >= 1) sub_ph -= 1;
        s = sin1(sub_ph) * sg;
        vl[i] = sat((vl[i] + s) * dv) * lv;
        vr[i] = sat((vr[i] + s) * dv) * lv;
    }
}

/* queen moth's bow and wings */
ONCE void wings(const au_ctl_t *c, float *vl, float *vr, int32_t n, float note, float wetv)
{
    int32_t i;
    const float fl = fm_clampf(kn.flutter * wetv + c->flutter, 0, 1), d = mtof(note) / AU_SR, bz = kn.buzz * wetv * (E.voiced ? 1.4f : 0.0f);
    const float rate = (2.6f + 0.8f * E.presence + 2.3f * kn.vib * k_voice) / AU_SR;
    static float bg;
    if (fl > 0.005f || bz > 0.005f || bg > 0.0005f)
        for (i = 0; i < n; i++) {
            float w, q, s;
            bg += (bz * E.level - bg) * 0.003f;
            buzz_ph += d;
            if (buzz_ph >= 1) buzz_ph -= 1;
            s = saw(buzz_ph, d) * bg;
            buzz_lp += (s - buzz_lp) * 0.1f;             /* (rounded twice, from 700 Hz: a bow on a big body) */
            buzz_lp2 += (buzz_lp - buzz_lp2) * 0.1f;
            s = buzz_lp2;
            flut_ph += rate;
            if (flut_ph >= 1) flut_ph -= 1;
            w = 0.5f - sin1(flut_ph) * 0.36f;        /* (both sides: it is heard on one speaker too) */
            q = sin1(flut_ph < 0.75f ? flut_ph + 0.25f : flut_ph - 0.75f) * 0.14f;
            vl[i] = (vl[i] + s) * (1.0f - fl * (w + q));
            vr[i] = (vr[i] + s) * (1.0f - fl * (w - q));
        }
    else if ((flut_ph += rate * (float)n) >= 1) flut_ph -= 1;                  /* (the vibrato goes by it) */
}

/* aurora's voice: warmer below, the breath and the edge of the words lifted, or the hall would muffle them; and its two
 * copies out of the ring */
ONCE void aurora(const float *mic, float *l, float *r, int32_t n, float dry, float wetv)
{
    static float lo_, hi_, ph, a0, b0;
    const float h = kn.hall, lp = pole_hz(3200), lw = pole_hz(260), g = h * wetv * 0.42f, d = dry * h;
    float a, b, da, db_, x;
    int32_t i;
    if (h < 0.005f) { a0 = 0; return; }
    if ((ph += 0.23f * (float)n / AU_SR) >= 1) ph -= 1;
    a = AU_SR * (0.019f + 0.0026f * sin1(ph));               /* (some 6 cents up and down) */
    b = AU_SR * (0.031f + 0.0031f * sin1(ph + 0.37f));
    if (a0 <= 0) { a0 = a; b0 = b; }
    da = (a - a0) / (float)n;
    db_ = (b - b0) / (float)n;
    for (i = 0; i < n; i++) {
        const uint32_t w = vw + (uint32_t)i;
        x = mic[i];
        hi_ += (x - hi_) * lp;
        lo_ += (x - lo_) * lw;
        x = ((x - hi_) * 1.1f + lo_ * 0.3f) * d;            /* (added to the voice itself) */
        a0 += da;
        b0 += db_;
        l[i] += x + ring_at(w, a0) * g;
        r[i] += x + ring_at(w, b0) * g;
    }
}

#include "loon.c"

void au_process(const au_ctl_t *c, const int32_t *in, int32_t *out, uint32_t un)
{
    static float raw[AU_MAX_BLOCK], mic[AU_MAX_BLOCK], l[AU_MAX_BLOCK], r[AU_MAX_BLOCK], vl[AU_MAX_BLOCK], vr[AU_MAX_BLOCK];
    static space_t sp;
    static float live = 1;
    int32_t n = (int32_t)un, i, k, src = (int32_t)(c->src + 0.5f), kind = c->kind < 0 || c->kind >= V_N ? 0 : c->kind;
    const float *kt = (const float *)&KOI[kind];
    float *kp = (float *)&kn, a, pin, note, lead, dry, wetv, body, tune, kf, wing;
    const float fn = (float)n, bsr = AU_SR / fn;
    const int32_t chord = (int32_t)(fm_clampf(c->chord, 0, AC_N - 1) + 0.5f);

    for (i = 0; i < n; i++) {
        float x = 0;
        if (in) {
            float p = (float)in[2 * i], q = (float)in[2 * i + 1];
            x = (src == AU_SRC_L ? p : src == AU_SRC_R ? q : 0.5f * (p + q)) * (1.0f / 8388608.0f);
        }
        live = fm_clampf(live + (c->mute ? -1.0f : 1.0f) / 1024, 0, 1);      /* (MUTE: 23 ms, no click) */
        raw[i] = x * live;
        l[i] = r[i] = vl[i] = vr[i] = 0;
    }
    listen_block(c, raw, mic, n);
    ring_put(mic, n);

    a = started ? pole(0.06f, bsr) : 1.0f;
    kf = started ? pole(0.05f, bsr) : 1.0f;
    for (i = 0; i < (int32_t)KOI_F; i++) kp[i] += (kt[i] - kp[i]) * a;
    k_voice += (c->voice - k_voice) * kf;
    k_depth += (c->depth - k_depth) * kf;
    k_rip += (c->ripples - k_rip) * kf;
    k_glow += (c->glow - k_glow) * kf;
    started = 1;

    instr = (int32_t)(fm_clampf(c->instr, 0, IN_N - 1) + 0.5f);
    instr_heard = instr;
    if (instr != instr_was && instr_was >= 0)                /* turned to: it says a note, so that you know it */
        play(c, cr_root ? (float)(60 + (cr_root + 120) % 12) : snap(64.0f), 0.5f * c->drops, 0);
    instr_was = instr;
    sq_bpb = fm_clampf(c->tempo, 30, 300) * (1.0f / (60.0f * AU_SR));
    while (ev_r != c->ev_w) {
        if (c->ev_w - ev_r > AU_EV) ev_r = c->ev_w - AU_EV;
        {
            const uint32_t e = c->ev[ev_r % AU_EV];
            held_event(c, e);
            if (!c->arp) key_event(c, (int32_t)(e & 127u), (e & 256u) != 0);
        }
        ev_r++;
    }
    arp_run(c, n);

    /* the note to sing: the voice's own, drawn into the scale as TUNE (or the koi) asks */
    pin = AU_SR / mtof(E.note);
    tune = fm_maxf(c->tune, kn.tune * k_voice);
    note = to_scale(tune);
    sung += (note - sung) * (fm_fabsf(note - sung) > 5.0f ? 1.0f : pole(0.015f + 0.03f * tune, bsr));
    body = fm_exp2f(-0.6f * c->body);
    lead = sung + c->shift;
    wing = tremble(c, fn);

    harmony(c, chord, E.voiced, bsr);

    /* the koi's two voices, and the plain one under VOICE */
    wetv = sin1(0.25f * k_voice);
    dry = fm_maxf(sin1(0.25f * (1.0f - k_voice)), 1.15f * kn.hall) * (c->kind == V_LOON ? 0.0f : 0.9f);     /* (the loon's: over a loudspeaker it would go round and round) */
    vh_note[vh_w % VH] = E.note;
    vh_sung[vh_w % VH] = sung;
    vh_on[vh_w % VH] = (uint8_t)E.voiced;
    /* stone's slowness: it falls behind by 0.4 s each second; too far behind, it skips to where you are */
    if (kn.slow > 0.5f) {
        slow_late += 0.4f * fn;
        if (slow_late > 0.56f * AU_SR) slow_late = 0;
    } else slow_late = 0;
    for (k = 0; k < PS_LEAD; k++) {
        const sung_t *v = &kn.v[k];
        const float up = k && c->kind == V_SIREN ? harm[k - 1] : v->st;
        const float fr = fm_clampf(v->fr * body, 0.45f, 2.2f), g = v->g * wetv * (k ? 1.0f - kn.harmony * (1.0f - harm_in) : 1.0f) * (1.0f - kn.hall), pan = 0.5f + 0.5f * v->pan;
        const float late = fm_clampf(v->late * AU_SR + slow_late, 0, 0.66f * AU_SR);
        int32_t ago = (int32_t)(late / fn), on = E.voiced;
        float pi = pin, so = sung;
        if (ago > 0) {                   /* (the pitch is known some 4 blocks after its sound) */
            const uint32_t h = (vh_w - (uint32_t)(ago > 4 ? ago - 4 : 0)) % VH;
            pi = AU_SR / mtof(vh_note[h]);
            so = vh_sung[h];
            on = vh_on[h];
        }
        ps_run(&ps[k], vl, vr, n, pi, on ? fm_clampf(AU_SR / mtof(so + c->shift + wing + up), 24, 2400) : pi, fr,
               g * sin1(0.25f * (1.0f - pan)) * 1.3f, g * sin1(0.25f * pan) * 1.3f, late);
    }
    vh_w++;
    ST.sung = E.voiced && c->kind != V_LOON ? lead + kn.v[0].st : 0.0f;
    sparks(vl, vr, n, kn.twinkle * wetv, kn.memory * wetv);
    lite_s += ((lite ? 1.0f : 0.0f) - lite_s) * 0.1f;
    whisper(mic, vl, vr, n, (1.0f - lite_s) * kn.whisper * wetv);
    if (kn.far * wetv > 0.005f) distance(vl, vr, n, kn.far * wetv);

    if (kn.sub * wetv > 0.005f || kn.drive * wetv > 0.005f) stone(vl, vr, n, lead, wetv);
    wings(c, vl, vr, n, lead + wing, wetv);

    /* the choir: a voice for each held key, sung with yours */
    for (k = 0; k < CH_N; k++) {
        float vib, g, pan = 0.15f + 0.7f * (float)((k * 3) % CH_N) / (float)(CH_N - 1);
        ch[k].env += ((ch[k].on ? 1.0f : 0.0f) - ch[k].env) * pole(ch[k].on ? 0.06f : c->arp ? 0.09f : 0.35f, bsr);   /* (the arpeggio's go soon, or all five would always sing) */
        ch[k].vib += 4.7f / bsr;
        if (ch[k].vib >= 1) ch[k].vib -= 1;
        vib = 0.09f * sin1(ch[k].vib);
        g = ch[k].on || ch[k].env > (c->arp ? 0.02f : 0.006f) ? ch[k].env * c->choir * (E.voiced ? 0.8f : 0.2f) : 0.0f;
        ps_run(&ps[PS_LEAD + k], vl, vr, n, pin, fm_clampf(AU_SR / mtof((float)ch[k].note + ch[k].det + vib), 24, 2400),
               fm_clampf((1.0f + 0.06f * (float)(k - 2)) * body, 0.5f, 2.0f), g * sin1(0.25f * (1.0f - pan)), g * sin1(0.25f * pan), 0);
    }

    if (loon_run(c, vl, vr, n, wetv) && chord) { cr_root = lo.told; cr_n = 0; cr_wait = 0; }
    aurora(mic, vl, vr, n, dry, wetv);
    if (c->rec == 2) loop_voice(vl, vr, mic, dry, n);        /* (here it is the voice alone: the notes come next) */
    /* the strings plucked */
    strings_run(vl, vr, n);

    pond_run(c, note, chord, fn);
    rings_run(vl, vr, n);

    for (i = 0; i < n; i++) {
        l[i] = vl[i] + mic[i] * dry;
        r[i] = vr[i] + mic[i] * dry;
    }
    loop_run(c, l, r, n);
    if (k_rip > 0.005f) echo_run(l, r, n, k_rip, c->time);
    /* (aurora's hall: nearer and thicker than the pond's, and a few seconds long, not fifteen: that one blurs a voice) */
    sp.mix = fm_minf(0.62f * k_depth + (0.16f * kn.far + 0.22f * kn.hall) * wetv, 0.75f);
    sp.decay = (0.12f + 0.72f * k_depth) * (1.0f - 0.55f * kn.hall);
    sp.damp = 0.45f - 0.25f * fm_maxf(k_glow, kn.hall);
    sp.shimmer = k_glow * 1.15f;
    sp.size = c->size;
    sp.mod = 0.45f;
    sp.width = 0.75f;
    space_run(l, r, n, &sp);
    master_run(c, l, r, out, n);
    vw += (uint32_t)n;
}

void au_status(au_status_t *st)          /* (a word at a time: the audio may write meanwhile) */
{
    const volatile uint32_t *a = (const volatile uint32_t *)&ST;
    uint32_t *b = (uint32_t *)st, i;
    for (i = 0; i < sizeof ST / 4u; i++) b[i] = a[i];
}
