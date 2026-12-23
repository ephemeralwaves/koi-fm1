/* SPDX-License-Identifier: GPL-3.0-only
 * After murmur's app.c (GPL-3.0-only, murmur contributors) for the USB input and the panel. */
/* KOI: a pond that sings with you, on the M-VAVE FM-1. A microphone on a USB sound card is its ear; each koi is a voice.
 *
 *   K1..K4      VOICE (yours .. the koi's)  REVERB  ECHO  ANSWER (how much the pond plays along): the pond's page, HOME
 *   PRESET      the koi: PIXIE STONE SIREN GHOST TWINS QUEEN MOTH LOON AURORA      ALGO  the instrument
 *               (LOON is silent while you sing, and answers when you stop: dsp/loon.c)
 *   three leftmost black keys: the chord your notes rain, MAJOR MINOR PENTATONIC (the lit one again: off)
 *   other keys  a droplet each; held while you sing: a choir on those notes
 *   REC         hold: loop what sounds; again: a layer over it. Each layer is a lily pad
 *   PLAY        the loop stops / goes on; hold: cleared
 *   ARP         the held keys in turn, on / off, and its page (MODE TEMPO STEP OCTAVES); hold: LATCH
 *   LFO         FREEZE: the vowel stays, the keys play it; hold: a surprise
 *   SEQ         the note looper on / off, and its page (BARS DRIFT TEMPO MEMORY); hold: new notes. It waits for a note,
 *               sung or played, keeps BARS bars of them and plays them round as they sounded        SAVE  keep it all for power-on
 *   FX WATER  ENV THROAT  EDIT SCALE  SEL MIC  GLO LEVELS: the other pages; SELECT turns through them
 *   HOME        hold: OPTIONS (SELECT a row, any knob its value, HOME back): INPUT (COMPUTER / INTERFACE: a USB sound
 *               card; the FM-1 gives the port no power). Kept at once. INTERFACE comes back 3 s after power-on, unless a
 *               computer is on the cable or HOME is held: then it is COMPUTER, so the FM-1 can always be updated
 * Part of the unity build (device/unity.c), after the platform: gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "dsp/koi.h"
#define au_init(...) PLAT_FAR(au_init)(__VA_ARGS__)          /* (the engine is in RAM: a direct call does not reach) */
#define au_process(...) PLAT_FAR(au_process)(__VA_ARGS__)
#define au_lite(...) PLAT_FAR(au_lite)(__VA_ARGS__)
#define au_status(...) PLAT_FAR(au_status)(__VA_ARGS__)

static int16_t line_mem[AU_LINES * AU_LINE_LEN] PLAT_POOL;   /* 74 KiB */
static int16_t shim_mem[AU_SHIM_LEN] PLAT_POOL;              /* 8 */
static int16_t ring_mem[AU_RING] PLAT_POOL;                  /* 64 */
static int16_t echo_mem_[AU_ECHO];                           /* 32, beside the pool: that one is full */
static int16_t str_mem_[AU_STRINGS * AU_STR_LEN] PLAT_POOL;  /* 16 */
static uint8_t loop_mem_[AU_LOOP] PLAT_POOL;                 /* 120 */

/* ------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x4B4F4938u            /* "KOI8" */
typedef struct { uint32_t magic; au_ctl_t c; int32_t octave, host; } settings_t;   /* host: INPUT, 1 INTERFACE */
#define NSET 33u                         /* the words of au_ctl_t that are settings: voice .. src, kind */
static settings_t set;
static uint8_t input_done;               /* the port is as it should be: nothing left to do after power-on */
static uint32_t input_since;
static settings_t kept;                  /* what the flash holds, for the next power-on */
static au_ctl_t ctl;                     /* what the audio interrupt reads: aligned words, written one at a time */
static uint8_t edited;
static volatile uint8_t panicked;
static volatile uint32_t rend_pk;        /* the longest block lately, in 24 MHz ticks */
#define BLOCK_TICKS (APP_BLOCK * 24000u / 44u)
static volatile uint32_t overloads;      /* the engine rested so often (OPTIONS' LOAD shows it) */

static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const SCALE_N[AU_SCALES] = {"PENTA", "MINOR 5", "HIRA", "IN", "LYDIAN", "DORIAN", "MAJOR", "WHOLE"};
static const char *const KOI_N[V_N] = {"PIXIE", "STONE", "SIREN", "GHOST", "TWINS", "QUEEN MOTH", "LOON", "AURORA"};
static const char *const INSTR_N[IN_N] = {"WATER", "STRINGS", "KALIMBA", "BELL", "GLASS", "BOWL", "MIST", "FLUTE", "WHALE", "RECORDER"};
static const char *const BARS_N[] = {"1", "2", "4", "8"};
static const char *const CHORD_N[AC_N] = {"OFF", "MAJOR", "MINOR", "PENTATONIC"};
static const char *const MODE_N[AM_N] = {"UP", "DOWN", "UP+DN", "ORDER", "RANDOM"};
static const char *const FALL_N[] = {"UP", "DOWN", "UP+DN"};
static const char *const DIV_N[AD_N] = {"1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"};
static const char *const OCTS_N[] = {"1", "2", "3"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const char *const SRC_N[] = {"L+R", "LEFT", "RIGHT"};

enum { F_PCT, F_DB, F_INT, F_BPM, F_NAME };
typedef struct {
    const char *label;
    float *v, min, max, step;
    uint8_t fmt;
    const char *const *names;
} pdef_t;
#define S_(f) &set.c.f
#define PCT(l, p) {l, p, 0, 1, 0.02f, F_PCT, 0}
#define NAMES(l, p, n) {l, p, 0, (float)(sizeof(n) / sizeof(n[0]) - 1u), 1, F_NAME, n}
#define NOPAR {0, 0, 0, 0, 0, 0, 0}
enum { PG_POND, PG_WATER, PG_THROAT, PG_SCALE, PG_MIC, PG_LEVELS, PG_ARP, PG_LOOPS, NPAGES };
static const char *const PAGE_NAME[NPAGES] = {"POND", "WATER", "THROAT", "SCALE", "MIC", "LEVELS", "ARP", "LOOPS"};
static const pdef_t PD[NPAGES][4] = {
    {PCT("VOICE", S_(voice)), PCT("REVERB", S_(depth)), PCT("ECHO", S_(ripples)), PCT("ANSWER", S_(answer))},
    {PCT("TIME", S_(time)), PCT("SIZE", S_(size)), PCT("RAIN", S_(rain)), NAMES("PLAYS", S_(instr), INSTR_N)},
    {{"BODY", S_(body), -1, 1, 0.04f, F_PCT, 0}, {"PITCH", S_(shift), -12, 12, 1, F_INT, 0}, PCT("TUNE", S_(tune)), PCT("FLUTTER", S_(flutter))},
    {NAMES("KEY", S_(key), NOTE_N), NAMES("SCALE", S_(scale), SCALE_N), NAMES("ORDER", S_(fall), FALL_N), PCT("SHIMMER", S_(glow))},
    {{"GAIN", S_(gain_db), -12, 40, 1, F_DB, 0}, PCT("SENSE", S_(sense)), NAMES("GUARD", S_(guard), ONOFF_N), NAMES("SOURCE", S_(src), SRC_N)},
    {{"OUTPUT", S_(out_db), -40, 6, 1, F_DB, 0}, PCT("DROPS", S_(drops)), PCT("CHOIR", S_(choir)), PCT("LOOP", S_(loop))},
    {NAMES("MODE", S_(arp_mode), MODE_N), {"TEMPO", S_(tempo), 40, 240, 1, F_BPM, 0}, NAMES("STEP", S_(arp_div), DIV_N), NAMES("OCTAVES", S_(arp_oct), OCTS_N)},
    {NAMES("BARS", S_(bars), BARS_N), PCT("DRIFT", S_(drift)), {"TEMPO", S_(tempo), 40, 240, 1, F_BPM, 0}, PCT("MEMORY", S_(keep))},
};

static void apply(void)                  /* the settings to the engine */
{
    volatile uint32_t *d = (volatile uint32_t *)&ctl;
    const uint32_t *f = (const uint32_t *)&set.c;
    uint32_t i;
    for (i = 0; i < NSET; i++) d[i] = f[i];
}
static void settings_defaults(void)
{
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC;
    set.c.voice = 0.85f; set.c.depth = 0.5f; set.c.ripples = 0.4f; set.c.glow = 0.35f;
    set.c.key = 2; set.c.scale = 0; set.c.time = 0.35f; set.c.size = 0.5f;
    set.c.drops = 0.7f; set.c.choir = 0.8f; set.c.loop = 0.8f;
    set.c.gain_db = 12; set.c.sense = 0.5f; set.c.guard = 1;
    set.c.tempo = 100; set.c.arp_div = AD_8; set.c.arp_oct = 1;
    set.c.chord = AC_MAJ; set.c.answer = 0.5f;
    set.c.bars = 1; set.c.keep = 0.6f;
    set.c.kind = V_TWINS; set.c.instr = IN_KALIMBA;
}
static int settings_ok(void)             /* every value inside its range (NaN fails too) */
{
    uint32_t p, k;
    if (set.magic != SET_MAGIC || (set.host & ~1) || set.c.kind < 0 || set.c.kind >= V_N || set.octave < -2 || set.octave > 2 || !(set.c.chord >= 0 && set.c.chord <= AC_N - 1))
        return 0;
    for (p = 0; p < NPAGES; p++)
        for (k = 0; k < 4u; k++) {
            const pdef_t *d = &PD[p][k];
            if (d->v && !(*d->v >= d->min - 0.001f && *d->v <= d->max + 0.001f))
                return 0;
        }
    return 1;
}
/* saved by an earlier KOI: its knobs are kept, but it starts as this one does, with the twins and the kalimba */
static void settings_newer(void)
{
    set.magic = SET_MAGIC;
    set.c.kind = V_TWINS; set.c.instr = IN_KALIMBA;
    if (!settings_ok()) settings_defaults();
}
typedef char nset_is_right[__builtin_offsetof(au_ctl_t, freeze) == NSET * 4u ? 1 : -1];

void app_init(void)
{
    au_mem_t m;
    int got = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if (got == (int)sizeof set - 12 && set.magic == 0x4B4F4935u) {   /* KOI5 had neither ORDER nor ANSWER: the rest is kept */
        uint32_t *w = (uint32_t *)&set;
        const uint32_t at = 1u + (uint32_t)(__builtin_offsetof(au_ctl_t, fall) / 4u);
        uint32_t i;
        for (i = sizeof set / 4u - 2u; i >= at + 2u; i--) w[i] = w[i - 2u];
        set.c.fall = AM_UP; set.c.answer = 0.5f;
        set.host = 0;
        settings_newer();
    } else if (got == (int)sizeof set - 4 && set.magic >= 0x4B4F4936u && set.magic <= SET_MAGIC) {   /* before INPUT was kept */
        set.host = 0;
        if (set.magic == 0x4B4F4936u) set.c.answer *= 0.125f;        /* KOI6 had NOTES, 1 .. 8, in its place */
        if (set.magic != SET_MAGIC) settings_newer();
        else if (!settings_ok()) settings_defaults();
    } else if (got != (int)sizeof set || !settings_ok())
        settings_defaults();
    kept = set;
    input_done = 0; input_since = 0;
    palette_set(APP_PALETTE);
    ctl.play = 1;
    apply();
    m.lines = line_mem; m.shim = shim_mem; m.ring = ring_mem; m.echo = echo_mem_; m.str = str_mem_; m.loop = loop_mem_;
    au_init(&m);
    plat_usb_audio_route(1);             /* the USB audio is the engine's input */
}

#ifdef PLAT_WEB                          /* the browser version (web.c): the page's microphone, while it is on */
static const int32_t *web_mic_block(void);
static int web_mic_live(void);
#else
#define web_mic_block() ((const int32_t *)0)
#define web_mic_live() 0
#endif

/* ----------------------------------------------------------------- audio --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    const float g = (float)master_q12 * (1.0f / 4096.0f);
    static uint32_t over, rest, lite;
    uint32_t i, t0 = plat_ticks24(), d;
    const int32_t *in = web_mic_block();
    if (panicked || rest) {
        if (rest) rest--;
        for (i = 0; i < 2u * n; i++) lr[i] = 0;
        return;
    }
    au_lite(lite != 0);
    au_process(&ctl, in ? in : plat_usb_audio_in(), lr, n);
    d = plat_ticks24() - t0;
    if (d > rend_pk) rend_pk = d;
    /* short of time: for a second the engine lets its quietest go (the ghost's breath, notes over five) */
    if (d > BLOCK_TICKS * 8u / 10u) lite = 172;
    else if (lite) lite--;
    /* a safety: were the engine too slow, block after block, the main loop would starve, and with it the update over
     * USB. So after 6 blocks over 90 % (net) it rests for 0.15 s: the sound gaps, the FM-1 stays in reach */
    over = d > BLOCK_TICKS * 9u / 10u ? over + 1u : over ? over - 1u : 0u;
    if (over >= 6u) { over = 0; rest = 26; overloads++; }
    for (i = 0; i < 2u * n; i++) lr[i] = (int32_t)((float)lr[i] * g);
}

void app_panic(void) { panicked = 1; }
int app_sysex(const uint8_t *p, uint32_t n) { (void)p; (void)n; return 0; }   /* (none is ours) */

#include "pond.c"
#include "chengyu.h"

/* -------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until, keys, btn, home_at, play_at, arp_at, seq_at, lfo_at, strip_until, hint_until;
    uint32_t pk_last, drop_last, rate_t, pk_rate, drop_rate, load, seed;
    uint8_t page, opt, opt_row, home_held, play_held, arp_held, seq_held, lfo_held, host_audio, redraw;
    int8_t hot;                          /* the knob last turned */
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}
static void int_cat(char *d, int32_t v)
{
    char t[12];
    int32_t n = 0;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    while (*d) d++;
    if (v < 0) *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    while (n) *d++ = t[--n];
    *d = 0;
}

void app_say(const char *a, const char *b)
{
    char t[52];
    uint32_t i;
    for (i = 0; i < 23u && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1500u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

static void value_text(const pdef_t *d, char *b)
{
    float v = *d->v;
    int32_t i;
    b[0] = 0;
    if (d->fmt == F_NAME) { text_cat(b, d->names[(int32_t)(v + 0.5f)]); return; }
    if (d->fmt == F_PCT) v *= 100.0f;
    i = (int32_t)(v < 0 ? v - 0.5f : v + 0.5f);
    if (i > 0 && d->fmt != F_BPM && (d->fmt != F_PCT || d->min < 0)) text_cat(b, "+");
    int_cat(b, i);
    if (d->fmt == F_DB) text_cat(b, " dB");
}

static void param_turn(uint32_t pg, uint32_t k, int32_t e)
{
    const pdef_t *d = &PD[pg][k];
    char t[16];
    if (!d->v)
        return;
    *d->v = fm_clampf(*d->v + (float)e * d->step, d->min, d->max);
    if (d->fmt == F_NAME) *d->v = (float)(int32_t)(*d->v + 0.5f);
    if (fm_fabsf(*d->v) < 0.001f) *d->v = 0;
    edited = 1;
    apply();
    ui.hot = (int8_t)k;
    ui.strip_until = plat_ms() + 2200u;
    if (ann_on() || pg != ui.page) {
        value_text(d, t);
        app_say(d->label, t);
    }
}
static void page_go(uint32_t p)
{
    ui.page = (uint8_t)p;
    ui.hot = -1;
    ui.strip_until = plat_ms() + 2200u;
    if (ann_on()) app_say("PAGE", PAGE_NAME[p]);
}
static void koi_go(int32_t i)
{
    set.c.kind = (i % V_N + V_N) % V_N;
    edited = 1;
    apply();
    pond_kind(set.c.kind);
    ui.hint_until = plat_ms() + 1800u;
    if (ann_on()) app_say("KOI", KOI_N[set.c.kind]);
}
static float dice(float lo, float hi)
{
    ui.seed = ui.seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * (float)(ui.seed >> 8) * (1.0f / 16777216.0f);
}
static void surprise(void)               /* another koi in other water (not the levels, not the microphone) */
{
    ui.seed ^= plat_ms() * 2654435761u;
    set.c.voice = dice(0.7f, 1);
    set.c.depth = dice(0.2f, 0.95f);
    set.c.ripples = dice(0, 0.8f);
    set.c.glow = dice(0, 0.9f);
    set.c.time = dice(0.1f, 0.9f);
    set.c.size = dice(0.2f, 0.9f);
    set.c.scale = (float)(int32_t)dice(0, AU_SCALES - 0.01f);
    set.c.body = dice(0, 1) > 0.6f ? dice(-0.6f, 0.6f) : 0;
    set.c.instr = (float)(int32_t)dice(0, IN_N - 0.01f);
    set.c.flutter = dice(0, 1) > 0.75f ? dice(0.2f, 0.7f) : 0;
    koi_go(set.c.kind + 1 + (int32_t)dice(0, V_N - 1.01f));
    app_say("SURPRISE", KOI_N[set.c.kind]);
}

/* the USB port (after murmur): a computer's sound card, or the host of one */
static void host_messages(void)
{
    switch (plat_usb_host_msg()) {
    case USBH_MSG_ON: app_say("USB IN", "PLUG IN CARD"); break;
    case USBH_MSG_OFF: ui.host_audio = 0; app_say("USB", "COMPUTER"); break;
    case USBH_MSG_AUDIO: ui.host_audio = 1; app_say("USB IN", "READY"); break;
    case USBH_MSG_MIDI: ui.host_audio = 0; app_say("USB IN", "MIDI DEVICE"); break;
    case USBH_MSG_NOMIDI: app_say("USB IN", "NOT 16BIT 44.1/48K"); break;
    case USBH_MSG_LOW: app_say("USB IN", "LOW SPEED: NO"); break;
    case USBH_MSG_LOST: ui.host_audio = 0; app_say("USB IN", "DEVICE LOST"); break;
    default: break;
    }
}

enum { OPT_INPUT, OPT_LOAD, OPT_DROPS, OPT_VERSION, NOPT };
static const char *const OPT_NAME[NOPT] = {"INPUT", "LOAD", "INPUT DROPS", "VERSION"};
static void opt_text(uint32_t o, char *b)
{
    b[0] = 0;
    switch (o) {
    case OPT_INPUT: text_cat(b, plat_usb_host_state() == USBH_OFF ? "COMPUTER" : "INTERFACE"); break;
    case OPT_LOAD:
        int_cat(b, (int32_t)ui.load);
        text_cat(b, "%");
        if (overloads) { text_cat(b, " OVER "); int_cat(b, (int32_t)overloads); }
        break;
    case OPT_DROPS: int_cat(b, (int32_t)ui.drop_last); break;
    default: text_cat(b, APP_VERSION); break;
    }
}
static void opt_turn(int32_t e)
{
    if (ui.opt_row == OPT_INPUT && (e > 0) == (plat_usb_host_state() == USBH_OFF)) {
        set.host = plat_usb_host_state() == USBH_OFF;
        kept.host = set.host;            /* (kept at once, and only this: the knobs wait for SAVE) */
        input_done = 1;
        if (plat_store_save(OBJ_SETTINGS, &kept, sizeof kept) != 0) app_say("INPUT", "NOT SAVED");
        plat_usb_host(set.host);
        ui.host_audio = 0;
    }
}
/* INTERFACE comes back by itself after a power-on, but a computer can not reach the FM-1 then, and an update needs one.
 * So first the port is a computer's for 3 s: one on the cable, or HOME held, and it stays so (this time only). A start
 * that fails after the change counts for the platform's safe mode, which is a computer's again */
static void input_back(uint32_t now, uint32_t btn)
{
    if (input_done) return;
    if (!input_since) input_since = now | 1u;
    if (!set.host) { input_done = 1; return; }
    if (btn & (1u << B_HOME)) { input_done = 1; app_say("INPUT", "COMPUTER"); return; }
    if (now - input_since < 3000u) return;
    input_done = 1;
    if (plat_usb_session()) app_say("INPUT", "COMPUTER");
    else plat_usb_host(1);
}
static void opt_open(int on)
{
    ui.opt = (uint8_t)on;
    ui.opt_row = 0;
    if (ann_on()) app_say(on ? "OPTIONS" : "PAGE", on ? "INPUT" : PAGE_NAME[ui.page]);
}

static void note_ev(int32_t note, int on)
{
    if (note < 0 || note > 127) return;
    ctl.ev[ctl.ev_w % AU_EV] = (uint32_t)note | (on ? 256u : 0u);
    __asm__ volatile("" ::: "memory");   /* (the note before the count: the audio reads both) */
    *(volatile uint32_t *)&ctl.ev_w = ctl.ev_w + 1u;
}
static void midi(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st == 0x90u && d2) note_ev((int32_t)d1, 1);
        else if (st == 0x80u || st == 0x90u) note_ev((int32_t)d1, 0);
        else if (st == 0xC0u && d1 < V_N) koi_go((int32_t)d1);
    }
}

static void save(void)
{
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) { kept = set; edited = 0; app_say("SAVED", "FOR POWER-ON"); }
    else app_say("SAVE", "FAILED");
}

#define HOLD_MS 600u
static au_status_t st_now;
static uint32_t arp_key(void)            /* the arpeggio's note as a key's bit, 0 none or off the keyboard */
{
    int32_t k = (int32_t)(st_now.arp_note + 0.5f) - 53 - 12 * set.octave;
    while (k >= NKEYS) k -= 12;          /* (its upper octaves light the same keys) */
    return st_now.arp_note > 0 && k >= 0 ? 1u << k : 0u;
}
#define CHORD_KEYS (1u << 1 | 1u << 3 | 1u << 5)   /* the three leftmost black keys: they choose, they do not play */
static uint32_t chord_led(void) { return set.c.chord > 0.5f ? 1u << (2 * (int32_t)(set.c.chord + 0.5f) - 1) : 0u; }
static uint32_t pond_lights(void) { return (ctl.arp ? arp_key() : ui.keys) & ~CHORD_KEYS; }
static void input(void)
{
    static const uint8_t PAGE_BTN[NPAGES] = {B_HOME, B_FX, B_ENV, B_EDIT, B_SEL, B_GLO, B_ARP, B_SEQ};
    static int8_t key_note[NKEYS];
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, p, now = plat_ms();
    int32_t e;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if (bit & CHORD_KEYS) {
            if ((keys & bit) && !(ui.keys & bit)) {
                const float want = (float)((k + 1) / 2);
                set.c.chord = set.c.chord == want ? AC_OFF : want;
                edited = 1;
                apply();
                app_say("CHORD", CHORD_N[(int32_t)set.c.chord]);
            }
            continue;
        }
        if ((keys & bit) && !(ui.keys & bit)) { key_note[k] = (int8_t)(53 + (int32_t)k + 12 * set.octave); note_ev(key_note[k], 1); }
        if (!(keys & bit) && (ui.keys & bit)) note_ev(key_note[k], 0);   /* (the note it began, whatever OCT did since) */
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        for (p = 1; p < PG_ARP; p++)     /* (ARP has more to do: below) */
            if (PAGE_BTN[p] == k) {
                int back = !ui.opt && ui.page == p;
                if (ui.opt) opt_open(0);
                page_go(back ? PG_POND : p);
            }
        switch (k) {
        case B_HOME: ui.home_at = now | 1u; ui.home_held = 0; break;
        case B_PLAY: ui.play_at = now | 1u; ui.play_held = 0; break;
        case B_ARP: ui.arp_at = now | 1u; ui.arp_held = 0; break;
        case B_LFO:                      /* at once: a vowel is caught as it is sung */
            ui.lfo_at = now | 1u;
            ui.lfo_held = 0;
            ctl.freeze = !ctl.freeze;
            app_say("FREEZE", ONOFF_N[ctl.freeze]);
            break;
        case B_SEQ:
            ui.seq_at = now | 1u;
            ui.seq_held = 0;
            break;
        case B_SAVE: save(); break;
        case B_OCTDN:
        case B_OCTUP: {
            char t[8] = "";
            set.octave = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            int_cat(t, set.octave);
            app_say("OCTAVE", t);
            break;
        }
        default: break;
        }
    }
    if (ctl.rec != (int32_t)((btn >> B_REC) & 1u)) {
        ctl.rec = (int32_t)((btn >> B_REC) & 1u);
        if (ctl.rec) ctl.play = 1;
    }
    if (ui.play_at) {                    /* PLAY: a tap stops or starts the loop, held it empties it */
        if (!(btn & (1u << B_PLAY))) {
            if (!ui.play_held) { ctl.play = !ctl.play; app_say("LOOP", st_now.layers ? ctl.play ? "ON" : "STOPPED" : "HOLD REC FIRST"); }
            ui.play_at = 0;
        } else if (!ui.play_held && (now | 1u) - ui.play_at >= HOLD_MS) {
            ui.play_held = 1;
            ctl.clear_seq++;
            ctl.play = 1;
            app_say("LOOP", "CLEARED");
        }
    }
    if (ui.seq_at) {                     /* SEQ: a tap turns the note looper on or off, held it takes new notes */
        if (!(btn & (1u << B_SEQ))) {
            if (!ui.seq_held) {
                ctl.seq = !ctl.seq;
                if (ui.opt) opt_open(0);
                page_go(ctl.seq ? PG_LOOPS : PG_POND);
                app_say("NOTES", ctl.seq && !st_now.seq_n ? "SING OR PLAY" : ONOFF_N[ctl.seq]);
            }
            ui.seq_at = 0;
        } else if (!ui.seq_held && (now | 1u) - ui.seq_at >= HOLD_MS) {
            ui.seq_held = 1;
            ctl.seq_clear++;
            ctl.seq = 1;
            app_say("NEW NOTES", "SING OR PLAY");
        }
    }
    if (ui.arp_at) {                     /* ARP: a tap turns it on or off, held it latches the keys */
        if (!(btn & (1u << B_ARP))) {
            if (!ui.arp_held) {
                ctl.arp = !ctl.arp;
                if (!ctl.arp) ctl.latch = 0;
                if (ui.opt) opt_open(0);
                page_go(ctl.arp ? PG_ARP : PG_POND);
                app_say("ARP", ONOFF_N[ctl.arp]);
            }
            ui.arp_at = 0;
        } else if (!ui.arp_held && (now | 1u) - ui.arp_at >= HOLD_MS) {
            ui.arp_held = 1;
            ctl.latch = !ctl.latch;
            if (ctl.latch) ctl.arp = 1;
            app_say("ARP LATCH", ONOFF_N[ctl.latch]);
        }
    }
    if (ui.lfo_at) {
        if (!(btn & (1u << B_LFO))) ui.lfo_at = 0;
        else if (!ui.lfo_held && (now | 1u) - ui.lfo_at >= HOLD_MS) {
            ui.lfo_held = 1;
            ctl.freeze = !ctl.freeze;    /* (as it was) */
            surprise();
        }
    }
    if (ui.home_at) {                    /* HOME: held, the options; a tap, the pond (or out of the options) */
        if (!(btn & (1u << B_HOME))) {
            if (!ui.home_held) {
                if (ui.opt) opt_open(0);
                else page_go(PG_POND);
            }
            ui.home_at = 0;
        } else if (!ui.home_held && (now | 1u) - ui.home_at >= HOLD_MS) {
            ui.home_held = 1;
            opt_open(1);
        }
    }
    {                                    /* the knobs settle as the power comes on: a click then is not a hand */
        static uint32_t since;
        if (!since) since = now | 1u;
        if (now - since < 500u) for (k = 0; k < NE; k++) (void)plat_enc((int)k);
    }
    for (k = 0; k < 4u; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) {
            if (ui.opt) opt_turn(e);
            else param_turn(ui.page, k, e);
        }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (ui.opt) opt_turn(e);
        else {
            set.c.instr = (float)(((int32_t)(set.c.instr + 0.5f) + (e > 0 ? 1 : IN_N - 1)) % IN_N);
            edited = 1;
            apply();
            app_say("PLAYS", INSTR_N[(int32_t)set.c.instr]);
        }
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.opt) opt_turn(e);
        else koi_go(set.c.kind + (e > 0 ? 1 : -1));
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (ui.opt) {
            ui.opt_row = (uint8_t)clamp((int32_t)ui.opt_row + (e > 0 ? 1 : -1), 0, NOPT - 1);
            if (ann_on()) { char t[24]; opt_text(ui.opt_row, t); app_say(OPT_NAME[ui.opt_row], t); }
        } else page_go((uint32_t)(((int32_t)ui.page + (e > 0 ? 1 : NPAGES - 1)) % NPAGES));
    }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(1u << PAGE_BTN[ui.opt ? 0 : ui.page] | (ctl.rec ? 1u << B_REC : 0u) | (ctl.freeze ? 1u << B_LFO : 0u) | (ctl.arp ? 1u << B_ARP : 0u) |
                  (st_now.seq >= SQ_REC || (st_now.seq == SQ_WAIT && (now >> 8 & 1u)) ? 1u << B_SEQ : 0u) | (edited ? 1u << B_SAVE : 0u) |
                  (st_now.layers && ctl.play && (st_now.loop_pos > 0.08f || st_now.layers == 0) ? 1u << B_PLAY : 0u),   /* (it blinks at the loop's start) */
              ((keys | arp_key()) & ~CHORD_KEYS) | chord_led());
}

/* --------------------------------------------------------------- drawing --- */
#define INK RGB(6, 18, 22)
static void veil(int32_t y0, int32_t y1, float al)          /* darken rows for text, feathered at the top */
{
    int32_t x, y;
    for (y = y0 - pby < 0 ? 0 : y0 - pby; y < BAND && y + pby < y1; y++) {
        int32_t a = (int32_t)(al * 256.0f * fm_minf(1, (float)(y + pby - y0 + 1) * (1 / 14.0f)));
        for (x = 0; x < 240; x++) px_mix(x, y, INK, a);
    }
}
static void text_at(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y - pby, f, s, c); }
static const char *input_text(uint32_t now)                 /* only what needs saying */
{
    int state = plat_usb_host_state();
    if (st_now.guarding) return "FEEDBACK: MIC DOWN";
    if (st_now.seq == SQ_WAIT) return "SING OR PLAY A NOTE";
    if (st_now.seq == SQ_REC) return "KEEPING YOUR NOTES";
    if (state == USBH_LOOKING) return "LOOKING FOR THE MIC";
    if (state != USBH_OFF && !ui.host_audio) return "NOT A SOUND CARD";
    if (state != USBH_OFF && !ui.pk_rate) return "MIC: NO DATA";
    if (state == USBH_OFF && (input_done || !set.host) && !web_mic_live() && now < 12000u) return "HOLD HOME FOR THE MIC";
    return 0;
}
/* the microphone: its sign, and a bar for how loud it is. Grey: too soft to count; cream, gold: heard; red: too loud */
static float mt_lev, mt_top;
static void meter(void)
{
    const int heard = st_now.presence > 0.03f;
    const uint16_t dim = RGB(92, 118, 120), on = st_now.guarding ? VERMILION : heard ? CREAM : dim;
    const float x = 163, w = 5.2f;
    int32_t i;
    disc(x, 7.5f, 2.9f, on, 1);
    cv_rect((int32_t)x - 3, 7, 6, 4, on);
    disc(x, 10.5f, 2.9f, on, 1);
    ring_draw(x, 10.2f, 5.2f, 1.1f, on, .75f);
    cv_rect((int32_t)x - 1, 15, 2, 3, on);
    cv_rect((int32_t)x - 3, 18, 6, 1, on);
    for (i = 0; i < 10; i++) {
        const float at = (float)i + .5f;
        const uint16_t c = i >= 9 ? VERMILION : i >= 6 ? GOLD : CREAM;
        const int32_t bx = 173 + (int32_t)((float)i * (w + .8f));
        const int lit = mt_lev * 10 > at, top = (int32_t)(mt_top * 10) == i && mt_top > .06f;
        cv_rect(bx, 6, 5, 11, lit ? heard ? c : dim : top ? c : RGB(30, 54, 58));
    }
}
/* what the moon shows: -1 no microphone, 0 quiet .. 1 too loud */
static float moon_level(uint32_t now)
{
    static uint32_t heard_at;
    float q;
    if (st_now.in_db > -75.0f) heard_at = now | 1u;          /* (a computer can be the microphone too: by its sound) */
    if (!web_mic_live() && !(ui.host_audio && ui.pk_rate) && (!heard_at || (now | 1u) - heard_at > 2500u)) return -1;
    if (st_now.guarding) return 1;
    if (st_now.presence < .03f) return 0;                    /* the room's own noise leaves it whole */
    q = fm_clampf((st_now.in_db + 38.0f) * (1 / 35.0f), 0, 1);
    return q * (.3f + .7f * q);
}
/* the opening: KOI, what it stands for, and the saying, over the still pond; a touch or a sound lets it go */
static float open_t, open_al;
static void opening_step(float dt)
{
    open_t += dt;
    if (open_t < 5 && open_t > .3f && (ui.keys || ui.btn || po.mic > .15f)) open_t = 5;
    open_al = open_t < 5 ? fm_minf(1, open_al + dt * 1.2f) : fm_maxf(0, open_al - dt * 1.1f);
}
static void opening(void)
{
    static const char *const KIN = "KIN, ON INVOCATION";
    const float al = open_al * open_al * (3 - 2 * open_al);
    const int32_t a256 = (int32_t)(al * 256);
    int32_t g, i, j;
    veil(-14, 240, .72f * al);
    if (al < .1f) return;
    for (g = 0; g < 4; g++)              /* (brushed by tools/brush.py) */
        for (j = 0; j < CY_N; j++) {
            const int32_t y = 104 + j - pby, x = 120 - 2 * CY_N - 9 + g * (CY_N + 6);
            if (y < 0 || y >= BAND) continue;
            for (i = 0; i < CY_N; i++) {
                const int32_t v = CHENGYU[g][(j * CY_N + i) / 2] >> (i & 1 ? 0 : 4) & 15;
                if (v) px_mix(x + i, y, GOLD, v * a256 / 15);
            }
        }
    {                                    /* (letters have no alpha: they come out of the dark by colour) */
        const uint16_t c = RGB((int32_t)(10 + 234 * al), (int32_t)(24 + 212 * al), (int32_t)(30 + 191 * al)), d = RGB((int32_t)(10 + 140 * al), (int32_t)(24 + 148 * al), (int32_t)(30 + 140 * al));
        text_at(120 - text_w(&FONT_L, "KOI") / 2, 62, &FONT_L, "KOI", c);
        text_at(120 - text_w(&FONT_XS, KIN) / 2, 150, &FONT_XS, KIN, d);
    }
}
static void overlay(uint32_t now)
{
    const uint16_t soft = RGB(150, 172, 170);
    int strip = ui.page != PG_POND || now < ui.strip_until, msg = now < ui.msg_until;
    const char *s;
    char t[24];
    uint32_t k;
    int32_t x;
    if (pby == 0) {
        s = input_text(now);
        x = 0;
        if (msg || s || ui.page == PG_MIC) veil(-14, 21, .3f);
        if (msg) {
            x = cv_text(10, 5, &FONT_B, ui.msg[0], CREAM);
            x = cv_text(x + 7, 5, &FONT_B, ui.msg[1], GOLD);
        } else if (s) cv_text(10, 6, &FONT_XS, s, soft);
        if (ui.page == PG_MIC && x < 154) meter();           /* (to set GAIN by; a long message has the row to itself) */
        if (st_now.recording) { disc(226, 34, 3.4f, VERMILION, 1); ring_draw(226, 34, 8, 1.6f, VERMILION, .95f); }
        else if (st_now.loop_len > 0)
            for (k = 0; k < 12u; k++) {
                float a = (float)k * (FM_TWO_PI / 12) - FM_PI * .5f;
                disc(226 + 8.5f * fm_cosf(a), 34 + 8.5f * fm_sinf(a), .8f, CREAM, (float)k <= st_now.loop_pos * 12 && ctl.play ? .9f : .25f);
            }
        return;
    }
    if (pby != 160) return;
    if (!strip) {
        s = KOI_N[set.c.kind];
        if (now < ui.hint_until) text_at(120 - text_w(&FONT_L, s) / 2, 200, &FONT_L, s, CREAM);
        else {                           /* the koi, and what it plays */
            const char *in = INSTR_N[(int32_t)(set.c.instr + 0.5f)];
            x = 120 - (text_w(&FONT_XS, s) + 12 + text_w(&FONT_XS, in)) / 2;
            text_at(x, 220, &FONT_XS, s, soft);
            x += text_w(&FONT_XS, s) + 6;
            disc((float)x, 226, 1.2f, soft, 1);
            text_at(x + 6, 220, &FONT_XS, in, GOLD);
        }
        return;
    }
    veil(184, 240, .72f);
    text_at(10, 187, &FONT_XS, PAGE_NAME[ui.page], soft);
    text_at(230 - text_w(&FONT_XS, KOI_N[set.c.kind]), 187, &FONT_XS, KOI_N[set.c.kind], soft);
    for (k = 0; k < 4u; k++) {
        const pdef_t *d = &PD[ui.page][k];
        float q, z;
        int hot = ui.hot == (int8_t)k;
        x = 10 + (int32_t)k * 57;
        if (!d->v) continue;
        text_at(x, 203, &FONT_XS, d->label, hot ? CREAM : soft);
        value_text(d, t);
        text_at(x, 216, &FONT_B, t, hot ? GOLD : CREAM);
        q = 48 * (*d->v - d->min) / (d->max - d->min);
        z = d->min < 0 && d->fmt != F_DB ? 24.0f : 0.0f;
        cv_rect(x, 235 - pby, 48, 1, RGB(60, 84, 86));
        cv_rect(x + (int32_t)fm_minf(q, z), 234 - pby, 1 + (int32_t)fm_fabsf(q - z), 2, hot ? GOLD : CREAM);
    }
}

static void options_band(void)
{
    uint32_t i;
    char t[24];
    veil(-20, 240, .74f);
    if (pby == 0) text_at(14, 14, &FONT_B, "OPTIONS", CREAM);
    for (i = 0; i < NOPT; i++) {
        int32_t y = 46 + (int32_t)i * 26;
        int on = i == ui.opt_row;
        opt_text(i, t);
        text_at(14, y, &FONT_B, OPT_NAME[i], on ? CREAM : RGB(120, 142, 142));
        text_at(226 - text_w(&FONT_B, t), y, &FONT_B, t, on ? GOLD : RGB(120, 142, 142));
        cv_rect(14, y + 20 - pby, 212, 1, RGB(40, 62, 66));
    }
    if (pby == 160) {
        text_at(14, 184, &FONT_XS, "TURN ANY KNOB: COMPUTER / INTERFACE", RGB(150, 172, 170));
        text_at(14, 200, &FONT_XS, "THE SOUND CARD NEEDS ITS OWN POWER", RGB(150, 172, 170));
        text_at(14, 216, &FONT_XS, "HOME: BACK TO THE POND", RGB(150, 172, 170));
    }
}

void app_ui_init(void)
{
    uint32_t i;
    lcd_fill(0, 0, 240, 240, INK);
    for (i = 0; i < NRING; i++) po.ring[i].t = -1;
    pond_kind(set.c.kind);
    po.calm = 99;                        /* (the pond begins empty, its moon behind clouds) */
    po.cloud = 1;
    ui.hint_until = plat_ms() + 8000u;
    ui.hot = -1;
}
void app_input_only(void) { input(); }

void app_frame(void)
{
    static uint32_t band, view_at;
    float q;
    uint32_t now = plat_ms();
    input_back(now, plat_buttons());
    input();
    midi();
    host_messages();
    if (ann_on()) ann_tick(now);
    if (now - ui.rate_t >= 1000u) {      /* the input's packets and drops, each second (after murmur) */
        plat_usb_audio_stats_t s;
        uint32_t drops;
        plat_usb_audio_stats(&s);
        drops = s.out_underruns + s.out_overruns;
        ui.pk_rate = web_mic_live() ? 1u : s.out_packets - ui.pk_last;
        ui.drop_rate = drops - ui.drop_last;
        ui.pk_last = s.out_packets;
        ui.drop_last = drops;
        ui.rate_t = now;
        ui.load = rend_pk * 100u / BLOCK_TICKS;
        rend_pk = 0;
    }
    if (band == 0) {                     /* a picture is three bands, one a call, all from one moment */
        au_status(&st_now);
        po.mic_to = moon_level(now);
        po.chord = (int32_t)(set.c.chord + 0.5f);
        po.keyed = pond_lights() != 0;
        po.playing = po.keyed || ctl.freeze || (ctl.play && st_now.layers > 0);
        opening_step(fm_minf((float)(now - view_at) * 0.001f, 0.15f));
        pond_step(fm_minf((float)(now - view_at) * 0.001f, 0.15f), &st_now);
        view_at = now;
        q = fm_clampf((st_now.in_db + 60.0f) * (1 / 57.0f), 0, 1);   /* -60 .. -3 dB, after GAIN */
        mt_lev = q > mt_lev ? q : near_to(mt_lev, q, .35f);
        mt_top = q > mt_top ? q : mt_top - .012f;
    }
    cv_begin(240, BAND, INK);
    pond_band((int32_t)band * BAND, pond_lights(), 0);
    if (ui.opt) {
        options_band();
        if (band == 0 && now < ui.msg_until) { cv_rect(0, 8, 240, 24, INK); overlay(now); }
    } else if (open_al > 0) opening();
    else overlay(now);
    cv_blit(0, band * BAND);
    band = (band + 1u) % 3u;
}
