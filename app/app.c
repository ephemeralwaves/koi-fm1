/* SPDX-License-Identifier: GPL-3.0-only
 * After murmur's app.c (GPL-3.0-only, murmur contributors) for the USB input and the panel, and HALO's main.c
 * (GPL-3.0-or-later, Copyright 2026 Sven Trogus) for the parameters and programs. */
/* Aureole: HALO's listening drone on the M-VAVE FM-1, first build: the ears, CHIMES, the space.
 *
 *   HOME        tap: CHIMES. Hold: OPTIONS (SELECT a row, any knob its value, HOME back): INPUT (COMPUTER / INTERFACE:
 *               a USB sound card; the FM-1 gives the port no power). INPUT is never saved: power-on is always COMPUTER,
 *               so the FM-1 can always be updated
 *   SEL LISTEN  FX SPACE  EDIT TONE  ENV MOTION  LFO WANDER  GLO GLOBAL: the pages (again, or ALGO: the next row)
 *   K1..K4      the page's values         SELECT  turns the pages        PRESET  the program
 *   REC  FREEZE   ARP  HUSH (fade out)   SEQ  WANDER   PLAY  a bell   SAVE  keep it all for power-on
 *   keys        sing a test voice into the input
 * Part of the unity build (device/unity.c), after the platform: gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "dsp/aureole.h"
#define au_init(...) PLAT_FAR(au_init)(__VA_ARGS__)          /* (the engine is in RAM: a direct call does not reach) */
#define au_process(...) PLAT_FAR(au_process)(__VA_ARGS__)
#define au_status(...) PLAT_FAR(au_status)(__VA_ARGS__)

static int16_t line_mem[AU_LINES * AU_LINE_LEN] PLAT_POOL;   /* 74 KiB */
static int16_t shim_mem[AU_SHIM_LEN] PLAT_POOL;              /* 8 KiB */

/* ------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x41553031u            /* "AU01" */
typedef struct {
    uint32_t magic;
    au_sound_t s;
    float gain_db, sense, adapt, guard, keys_level, out_db, morph, src, wander, every, accent;
    int32_t prog, octave;
} settings_t;
static settings_t set;
static au_ctl_t ctl;                     /* what the audio interrupt reads: aligned words, written one at a time */
static uint8_t edited;
static volatile uint8_t panicked;
static volatile uint32_t rend_pk;        /* the longest block lately, in 24 MHz ticks */
#define BLOCK_TICKS (APP_BLOCK * 24000u / 44u)
static volatile uint32_t overloads;      /* the engine rested so often (OPTIONS' LOAD shows it) */

static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const SCALE_N[AU_SCALES] = {"MAJOR", "LYDIAN", "MIXO", "DORIAN", "MINOR", "PHRYG", "PENTA", "PENTA m",
                                               "HIRA", "WHOLE"};
static const char *const OCT_N[] = {"LOW", "MID", "HIGH", "TOP"};
static const char *const VOIC_N[] = {"OPEN", "FIFTHS", "CLOSE", "CLUSTER"};
static const char *const RESP_N[] = {"SWELL", "CALM", "STEADY"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const char *const SRC_N[] = {"L+R", "LEFT", "RIGHT"};

enum { F_PCT, F_SEC, F_DB, F_MIN, F_NAME };
typedef struct {
    const char *label;
    float *v, min, max, step;
    uint8_t fmt;
    const char *const *names;
} pdef_t;
#define S_(f) &set.s.f
#define PCT(l, p) {l, p, 0, 1, 0.02f, F_PCT, 0}
#define NAMES(l, p, n) {l, p, 0, (float)(sizeof(n) / sizeof(n[0]) - 1u), 1, F_NAME, n}
#define NOPAR {0, 0, 0, 0, 0, 0, 0}
enum { PG_CHIMES, PG_SPACE, PG_LISTEN, PG_MOTION, PG_WANDER, PG_TONE, PG_GLOBAL, NPAGES };
static const char *const PAGE_NAME[NPAGES] = {"CHIMES", "SPACE", "LISTEN", "MOTION", "WANDER", "TONE", "GLOBAL"};
static const uint8_t PAGE_ROWS[NPAGES] = {1, 2, 1, 1, 1, 2, 1};
static const pdef_t PD[NPAGES][2][4] = {
    {{PCT("DENSITY", S_(density)), {"DECAY", S_(bell_decay), 0.5f, 12, 0.25f, F_SEC, 0}, PCT("METAL", S_(metal)), PCT("PAD", S_(pad))}},
    {{PCT("MIX", S_(mix)), PCT("DECAY", S_(decay)), PCT("DAMP", S_(damp)), PCT("SHIMMER", S_(shimmer))},
     {PCT("SIZE", S_(size)), PCT("MOD", S_(mod)), PCT("WIDTH", S_(width)), PCT("MIC", S_(mic))}},
    {{{"GAIN", &set.gain_db, -12, 40, 1, F_DB, 0}, PCT("SENSE", &set.sense), {"ADAPT", &set.adapt, 5, 600, 5, F_SEC, 0},
      NAMES("GUARD", &set.guard, ONOFF_N)}},
    {{NAMES("RESPOND", S_(respond), RESP_N), {"RISE", S_(rise), 0.1f, 30, 0.1f, F_SEC, 0}, {"FALL", S_(fall), 0.5f, 120, 0.5f, F_SEC, 0},
      PCT("IDLE", S_(idle))}},
    {{NAMES("WANDER", &set.wander, ONOFF_N), {"EVERY", &set.every, 1, 120, 1, F_MIN, 0}, {"MORPH", &set.morph, 0.1f, 30, 0.1f, F_SEC, 0}, NOPAR}},
    {{NAMES("KEY", S_(key), NOTE_N), NAMES("SCALE", S_(scale), SCALE_N), NAMES("OCTAVE", S_(octave), OCT_N), PCT("FOLLOW", S_(follow))},
     {NAMES("VOICING", S_(voicing), VOIC_N), {"GLIDE", S_(glide), 0.1f, 20, 0.1f, F_SEC, 0}, PCT("MOVE", S_(move)), PCT("DRIFT", S_(drift))}},
    {{{"OUTPUT", &set.out_db, -40, 6, 1, F_DB, 0}, PCT("LEVEL", S_(level)), PCT("KEYS", &set.keys_level), NAMES("SOURCE", &set.src, SRC_N)}},
};

/* ------------------------------------------------------------- programs --- */
#define NPROG 4
static const char *const PROG_N[NPROG] = {"WIND CHIMES", "TEMPLE", "RAIN", "NIGHT"};
static void program(int32_t i, au_sound_t *s)   /* HALO's programs 13 .. 16 */
{
    s->density = 0.3f; s->bell_decay = 5; s->metal = 0.5f; s->pad = 0.4f; s->level = 0.8f; s->drift = 0.3f;
    s->key = 2; s->scale = 0; s->octave = 1; s->follow = 0.5f; s->glide = 4; s->voicing = AU_OPEN; s->move = 0.3f;
    s->mix = 0.55f; s->decay = 0.6f; s->damp = 0.4f; s->shimmer = 0; s->size = 0.6f; s->mod = 0.4f; s->mic = 0.15f; s->width = 0.7f;
    s->respond = AU_SWELL; s->rise = 2; s->fall = 12; s->idle = 0.3f;
    switch (i) {
    case 0: s->key = 7; s->scale = 6; s->octave = 2; s->density = 0.55f; s->bell_decay = 6; s->metal = 0.55f; s->pad = 0.25f; break;
    case 1: s->key = 2; s->scale = 8; s->octave = 0; s->density = 0.15f; s->bell_decay = 11; s->metal = 0.8f; s->pad = 0.6f;
            s->decay = 0.85f; break;
    case 2: s->key = 4; s->scale = 7; s->octave = 2; s->density = 0.9f; s->bell_decay = 1.5f; s->metal = 0.15f; s->pad = 0.3f;
            s->mix = 0.5f; break;
    default: s->key = 9; s->scale = 7; s->octave = 1; s->density = 0.2f; s->bell_decay = 8; s->metal = 0.45f; s->pad = 0.7f;
            s->respond = AU_STEADY; s->idle = 0.4f; s->mix = 0.75f; break;
    }
}

static void apply(void)                  /* the settings to the engine */
{
    float *d = (float *)&ctl.s;
    const float *f = (const float *)&set.s;
    uint32_t i;
    for (i = 0; i < AU_SOUND_N; i++) d[i] = f[i];
    ctl.gain_db = set.gain_db; ctl.sense = set.sense; ctl.adapt = set.adapt; ctl.guard = set.guard;
    ctl.keys_level = set.keys_level; ctl.out_db = set.out_db; ctl.morph = set.morph; ctl.src = set.src;
}

static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    program(0, &set.s);
    set.gain_db = 12; set.sense = 0.5f; set.adapt = 60; set.guard = 1; set.keys_level = 0.8f; set.out_db = 0; set.morph = 8;
    set.src = 0; set.wander = 0; set.every = 15; set.accent = APP_PALETTE;
    set.prog = 0; set.octave = 0;
}

static int settings_ok(void)             /* every value inside its range (NaN fails too) */
{
    uint32_t p, r, k;
    if (set.magic != SET_MAGIC || set.prog < 0 || set.prog >= NPROG || set.octave < -2 || set.octave > 2 ||
        !(set.accent >= 0 && set.accent < (float)NPALETTES))
        return 0;
    for (p = 0; p < NPAGES; p++)
        for (r = 0; r < PAGE_ROWS[p]; r++)
            for (k = 0; k < 4u; k++) {
                const pdef_t *d = &PD[p][r][k];
                if (d->v && !(*d->v >= d->min - 0.001f && *d->v <= d->max + 0.001f))
                    return 0;
            }
    return 1;
}

void app_init(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || !settings_ok())
        settings_defaults();
    palette_set((uint32_t)set.accent);
    ctl.key_note = 60;
    apply();
    au_init(line_mem, shim_mem);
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
    static uint32_t over, rest;
    uint32_t i, t0 = plat_ticks24(), d;
    const int32_t *in = web_mic_block();
    if (panicked || rest) {
        if (rest) rest--;
        for (i = 0; i < 2u * n; i++) lr[i] = 0;
        return;
    }
    au_process(&ctl, in ? in : plat_usb_audio_in(), lr, n);
    d = plat_ticks24() - t0;
    if (d > rend_pk) rend_pk = d;
    /* a safety: were the engine too slow, block after block, the main loop would starve, and with it the update over
     * USB. So after 6 blocks over 90 % (net) it rests for 0.15 s: the sound gaps, the FM-1 stays in reach */
    over = d > BLOCK_TICKS * 9u / 10u ? over + 1u : over ? over - 1u : 0u;
    if (over >= 6u) { over = 0; rest = 26; overloads++; }
    for (i = 0; i < 2u * n; i++) lr[i] = (int32_t)((float)lr[i] * g);
}

void app_panic(void) { panicked = 1; }

/* -------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until, keys, btn, home_at, wander_at;
    uint32_t pk_last, drop_last, rate_t, pk_rate, drop_rate, load;
    uint8_t page, row, opt, opt_row, home_held, host_audio, redraw, redraw_params;
    int32_t onsets;
    float ring;                          /* a ring running outward from the last onset: its age, 1 none */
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
    b[0] = 0;
    switch (d->fmt) {
    case F_NAME: text_cat(b, d->names[(int32_t)(v + 0.5f)]); break;
    case F_PCT: int_cat(b, (int32_t)(v * 100.0f + 0.5f)); text_cat(b, "%"); break;
    case F_MIN: int_cat(b, (int32_t)(v + 0.5f)); text_cat(b, " min"); break;
    case F_DB: {
        int32_t i = (int32_t)(v < 0 ? v - 0.5f : v + 0.5f);
        if (i > 0) text_cat(b, "+");
        int_cat(b, i);
        text_cat(b, " dB");
        break;
    }
    default:                             /* seconds, a decimal under 10 */
        if (v < 9.95f) {
            int32_t t = (int32_t)(v * 10.0f + 0.5f);
            int_cat(b, t / 10);
            text_cat(b, ".");
            int_cat(b, t % 10);
        } else int_cat(b, (int32_t)(v + 0.5f));
        text_cat(b, " s");
    }
}

static void param_turn(uint32_t k, int32_t e)
{
    const pdef_t *d = &PD[ui.page][ui.row][k];
    char t[16];
    if (!d->v)
        return;
    *d->v = fm_clampf(*d->v + (float)e * d->step, d->min, d->max);
    if (d->fmt == F_NAME) *d->v = (float)(int32_t)(*d->v + 0.5f);
    edited = 1;
    apply();
    ui.redraw = ui.redraw_params = 1;
    if (ann_on()) {
        value_text(d, t);
        app_say(d->label, t);
    }
}

static void page_go(uint32_t p, uint32_t row)
{
    ui.page = (uint8_t)p;
    ui.row = (uint8_t)row;
    ui.redraw = ui.redraw_params = 1;
    if (ann_on()) app_say("PAGE", PAGE_NAME[p]);
}

static void prog_go(int32_t i)
{
    set.prog = (i % NPROG + NPROG) % NPROG;
    program(set.prog, &set.s);
    apply();
    ctl.prog_seq++;
    edited = 0;
    ui.wander_at = plat_ms();
    ui.redraw_params = 1;
    app_say("PROGRAM", PROG_N[set.prog]);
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

enum { OPT_INPUT, OPT_COLOR, OPT_LOAD, OPT_DROPS, OPT_VERSION, NOPT };
static const char *const OPT_NAME[NOPT] = {"INPUT", "COLOR", "LOAD", "INPUT DROPS", "VERSION"};
static void opt_text(uint32_t o, char *b)
{
    b[0] = 0;
    switch (o) {
    case OPT_INPUT: text_cat(b, plat_usb_host_state() == USBH_OFF ? "COMPUTER" : "INTERFACE"); break;
    case OPT_COLOR: text_cat(b, PALETTES[(uint32_t)set.accent].name); break;
    case OPT_LOAD: int_cat(b, (int32_t)ui.load); text_cat(b, "%");
        if (overloads) { text_cat(b, " OVER "); int_cat(b, (int32_t)overloads); }
        break;
    case OPT_DROPS: int_cat(b, (int32_t)ui.drop_last); break;
    default: text_cat(b, APP_VERSION); break;
    }
}
static void opt_turn(int32_t e)
{
    if (ui.opt_row == OPT_INPUT) {
        if ((e > 0) == (plat_usb_host_state() == USBH_OFF)) {
            int on = plat_usb_host_state() == USBH_OFF;
            plat_usb_host(on);
            ui.host_audio = 0;
        }
    } else if (ui.opt_row == OPT_COLOR) {
        set.accent = (float)clamp((int32_t)set.accent + (e > 0 ? 1 : -1), 0, (int32_t)NPALETTES - 1);
        palette_set((uint32_t)set.accent);
        ui.redraw = 1;
    }
}
static void opt_open(int on)
{
    ui.opt = (uint8_t)on;
    ui.opt_row = 0;
    lcd_fill(0, 32, 240, 208, C_BLACK);
    ui.redraw = ui.redraw_params = 1;
    if (ann_on()) app_say(on ? "OPTIONS" : "PAGE", on ? "INPUT" : PAGE_NAME[ui.page]);
}

static void midi(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st == 0x90u && d2) { ctl.key_note = (int32_t)d1; ctl.key_gate = 1; }
        else if ((st == 0x80u || st == 0x90u) && ctl.key_note == (int32_t)d1) ctl.key_gate = 0;
        else if (st == 0xC0u && d1 < NPROG) prog_go((int32_t)d1);
    }
}

static void save(void)
{
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) { edited = 0; app_say("SAVED", "FOR POWER-ON"); }
    else app_say("SAVE", "FAILED");
}

#define HOME_HOLD_MS 600u
static void input(void)
{
    static const uint8_t PAGE_BTN[NPAGES] = {B_HOME, B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO};
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, p;
    int32_t e;
    for (k = 0; k < NKEYS; k++) {        /* the keys: the last one down sings */
        uint32_t bit = 1u << k;
        int32_t note = 53 + (int32_t)k + 12 * set.octave;
        if ((keys & bit) && !(ui.keys & bit)) { ctl.key_note = note; ctl.key_gate = 1; }
    }
    if (!keys && ui.keys) ctl.key_gate = 0;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        for (p = 1; p < NPAGES; p++)
            if (PAGE_BTN[p] == k) {
                if (ui.opt) opt_open(0);
                page_go(p, ui.page == p ? (ui.row + 1u) % PAGE_ROWS[p] : 0u);
            }
        switch (k) {
        case B_HOME: ui.home_at = plat_ms() | 1u; ui.home_held = 0; break;
        case B_REC: ctl.freeze = !ctl.freeze; app_say("FREEZE", ONOFF_N[ctl.freeze]); break;
        case B_ARP: ctl.hush = !ctl.hush; app_say("HUSH", ONOFF_N[ctl.hush]); break;
        case B_SEQ:
            set.wander = set.wander > 0.5f ? 0.0f : 1.0f;
            ui.wander_at = plat_ms();
            ui.redraw_params = 1;
            app_say("WANDER", ONOFF_N[set.wander > 0.5f]);
            break;
        case B_PLAY: ctl.strike_seq++; break;
        case B_SAVE: save(); break;
        case B_OCTDN:
        case B_OCTUP: {
            char t[8] = "";
            set.octave = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            int_cat(t, set.octave);
            app_say("KEYS OCTAVE", t);
            break;
        }
        default: break;
        }
    }
    if (ui.home_at) {                    /* HOME: held, the options; a tap, CHIMES (or out of the options) */
        if (!(btn & (1u << B_HOME))) {
            if (!ui.home_held) {
                if (ui.opt) opt_open(0);
                else page_go(PG_CHIMES, 0);
            }
            ui.home_at = 0;
        } else if (!ui.home_held && (plat_ms() | 1u) - ui.home_at >= HOME_HOLD_MS) {
            ui.home_held = 1;
            opt_open(1);
        }
    }
    for (k = 0; k < 4u; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) {
            if (ui.opt) opt_turn(e);
            else param_turn(k, e);
        }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (ui.opt) opt_turn(e);
        else page_go(ui.page, (uint32_t)clamp((int32_t)ui.row + (e > 0 ? 1 : -1), 0, PAGE_ROWS[ui.page] - 1));
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.opt) opt_turn(e);
        else prog_go(set.prog + (e > 0 ? 1 : -1));
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (ui.opt) {
            ui.opt_row = (uint8_t)clamp((int32_t)ui.opt_row + (e > 0 ? 1 : -1), 0, NOPT - 1);
            if (ann_on()) { char t[24]; opt_text(ui.opt_row, t); app_say(OPT_NAME[ui.opt_row], t); }
        } else page_go((uint32_t)(((int32_t)ui.page + (e > 0 ? 1 : NPAGES - 1)) % NPAGES), 0);
    }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(1u << PAGE_BTN[ui.opt ? 0 : ui.page] | (ctl.freeze ? 1u << B_REC : 0u) | (ctl.hush ? 1u << B_ARP : 0u) |
                  (set.wander > 0.5f ? 1u << B_SEQ : 0u) | (edited ? 1u << B_SAVE : 0u) | (btn & (1u << B_PLAY)),
              keys);
}

/* --------------------------------------------------------------- drawing --- */
static uint16_t mix565(uint16_t a, uint16_t b, float t)
{
    int32_t q = (int32_t)(fm_clampf(t, 0, 1) * 256.0f);
    int32_t ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    ar += (((b >> 11) - ar) * q) >> 8;
    ag += ((((b >> 5) & 63) - ag) * q) >> 8;
    ab += (((b & 31) - ab) * q) >> 8;
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}

static void draw_header(void)
{
    int state = plat_usb_host_state();
    char t[32] = "";
    int32_t x;
    cv_begin(240, 32, C_BLACK);
    if (plat_ms() < ui.msg_until) {
        x = cv_text(8, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        text_cat(t, PROG_N[set.prog]);
        if (edited) text_cat(t, "*");
        cv_text(8, 6, &FONT_B, t, C_WHITE);
        t[0] = 0;
        text_cat(t, ui.opt ? "OPTIONS" : PAGE_NAME[ui.page]);
        if (!ui.opt && PAGE_ROWS[ui.page] > 1u) { text_cat(t, " "); int_cat(t, ui.row + 1); text_cat(t, "/2"); }
        cv_text(232 - text_w(&FONT_XS, t), 4, &FONT_XS, t, C_WHITE);
        t[0] = 0;
        if (state == USBH_OFF) text_cat(t, "USB: COMPUTER");
        else if (state == USBH_LOOKING) text_cat(t, "USB IN: LOOKING");
        else if (!ui.host_audio) text_cat(t, "USB IN: NO AUDIO");
        else if (ui.drop_rate) { text_cat(t, "MIC DROP "); int_cat(t, (int32_t)ui.drop_rate); }
        else text_cat(t, ui.pk_rate ? "MIC ON" : "MIC: NO DATA");
        cv_text(232 - text_w(&FONT_XS, t), 18, &FONT_XS, t, ui.host_audio && state == USBH_CONNECTED ? C_HI : C_GRAY);
    }
    cv_blit(0, 0);
}

static void circle(int32_t cx, int32_t cy, float r, uint16_t c)
{
    int32_t i, n = (int32_t)(r * 5.0f) + 12;
    for (i = 0; i < n; i++) {
        float a = (float)i * (FM_TWO_PI / (float)n);
        cv_pset(cx + (int32_t)(r * fm_cosf(a) + 64.5f) - 64, cy + (int32_t)(r * fm_sinf(a) + 64.5f) - 64, c);
    }
}
static int32_t meter_x(float db) { return (int32_t)(fm_clampf((db + 84.0f) / 84.0f, 0, 1) * 150.0f); }

/* the halo: its size the swell, a ring running out at every sound heard, the bells round it; beside it the ears */
static void draw_view(float dt)
{
    au_status_t st;
    char t[20] = "";
    int32_t i, cx = 40, cy = 40, x;
    float r;
    au_status(&st);
    if (st.onsets != ui.onsets) { ui.onsets = st.onsets; ui.ring = 0; }
    if (ui.ring < 1) ui.ring += dt * 1.6f;
    cv_begin(240, 80, C_BLACK);
    r = 9.0f + 15.0f * fm_clampf(st.swell, 0, 1);
    for (i = 0; i < 3; i++) circle(cx, cy, r - (float)i, mix565(C_DIM, C_HI, 0.3f + st.presence - 0.2f * (float)i));
    if (ui.ring < 1) circle(cx, cy, r + (38.0f - r) * ui.ring, mix565(C_WHITE, C_BLACK, ui.ring));
    for (i = 0; i < AU_BELLS; i++) {
        float a = (float)i * (FM_TWO_PI / AU_BELLS), lit = fm_sqrtf(st.bell[i] * 4.0f);
        int32_t bx = cx + (int32_t)(33.0f * fm_cosf(a) + 64.5f) - 64, by = cy + (int32_t)(33.0f * fm_sinf(a) + 64.5f) - 64;
        cv_rect(bx - 1, by - 1, 3, 3, mix565(C_LINE, C_WHITE, lit));
    }
    text_cat(t, NOTE_N[st.chord_pc]);
    cv_text(cx - text_w(&FONT_B, t) / 2, cy - 10, &FONT_B, t, C_WHITE);
    /* the room: its level over the floor (grey) and the threshold a sound has to pass (white) */
    x = 84;
    cv_text(x, 2, &FONT_XS, "ROOM", C_GRAY);
    t[0] = 0;
    text_cat(t, st.guarding ? "GUARD: MIC DOWN" : ctl.hush ? "HUSH" : ctl.freeze ? "FREEZE" : "");
    cv_text(234 - text_w(&FONT_XS, t), 2, &FONT_XS, t, C_WHITE);
    cv_rect(x, 18, 150, 10, C_LINE);
    cv_rect(x, 18, meter_x(st.in_db), 10, st.in_db > st.floor_db + st.thr_db ? C_HI : C_DIM);
    cv_rect(x + meter_x(st.floor_db), 16, 1, 14, C_GRAY);
    cv_rect(x + meter_x(st.floor_db + st.thr_db), 14, 2, 18, C_WHITE);
    cv_text(x, 36, &FONT_XS, "PRESENCE", C_GRAY);
    cv_rect(x + 64, 41, 86, 4, C_LINE);
    cv_rect(x + 64, 41, (int32_t)(86.0f * st.presence), 4, C_HI);
    cv_text(x, 50, &FONT_XS, "HEARD", C_GRAY);
    t[0] = 0;
    if (st.heard > 0) {
        int32_t m = (int32_t)(st.heard + 0.5f);
        text_cat(t, NOTE_N[m % 12]);
        int_cat(t, m / 12 - 1);
    } else text_cat(t, "-");
    cv_text(x + 64, 50, &FONT_XS, t, C_HI);
    cv_text(x, 64, &FONT_XS, "SCALE", C_GRAY);
    t[0] = 0;
    text_cat(t, NOTE_N[(int32_t)(set.s.key + 0.5f)]);
    text_cat(t, " ");
    text_cat(t, SCALE_N[(int32_t)(set.s.scale + 0.5f)]);
    cv_text(x + 64, 64, &FONT_XS, t, C_HI);
    cv_blit(0, 34);
}

static void draw_params(void)
{
    uint32_t k;
    char t[20];
    cv_begin(240, 70, C_BLACK);
    cv_rect(8, 0, 224, 1, C_LINE);
    for (k = 0; k < 4u; k++) {
        const pdef_t *d = &PD[ui.page][ui.row][k];
        int32_t x = 6 + (int32_t)k * 58;
        if (!d->v) continue;
        value_text(d, t);
        cv_text(x, 8, &FONT_XS, d->label, C_GRAY);
        cv_text(x, 26, text_w(&FONT_B, t) <= 55 ? &FONT_B : &FONT_XS, t, C_WHITE);
        cv_rect(x, 54, 52, 4, C_LINE);
        cv_rect(x, 54, 2 + (int32_t)(50.0f * (*d->v - d->min) / (d->max - d->min)), 4, C_HI);
    }
    cv_blit(0, 122);
    cv_begin(240, 40, C_BLACK);
    cv_text(8, 4, &FONT_XS, "REC FREEZE   ARP HUSH   SEQ WANDER", C_DIM);
    cv_text(8, 20, &FONT_XS, "PLAY BELL   HOLD HOME: INPUT", C_DIM);
    cv_blit(0, 196);
}

static void draw_options(void)
{
    uint32_t i, band;
    char t[24];
    for (band = 0; band < 2u; band++) {
        cv_begin(240, 80, C_BLACK);
        for (i = band * 4u; i < NOPT && i < band * 4u + 4u; i++) {
            int32_t y = (int32_t)(i - band * 4u) * 20;
            int on = i == ui.opt_row;
            if (on) cv_rect(4, y, 232, 18, C_LINE);
            opt_text(i, t);
            cv_text(10, y + 2, &FONT_XS, OPT_NAME[i], on ? C_WHITE : C_GRAY);
            cv_text(230 - text_w(&FONT_XS, t), y + 2, &FONT_XS, t, C_HI);
        }
        cv_blit(0, 38 + band * 80u);
    }
    cv_begin(240, 36, C_BLACK);
    cv_text(8, 2, &FONT_XS, "SELECT ROW   ANY KNOB VALUE   HOME BACK", C_DIM);
    cv_text(8, 18, &FONT_XS, "INTERFACE: THE CARD NEEDS ITS OWN POWER", C_DIM);
    cv_blit(0, 200);
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.ring = 1;
    ui.wander_at = plat_ms();
    ui.redraw = ui.redraw_params = 1;
}
void app_input_only(void) { input(); }

void app_frame(void)
{
    static uint32_t frame, last_head, view_at;
    uint32_t now = plat_ms();
    input();
    midi();
    host_messages();
    if (ann_on()) ann_tick(now);
    if (ctl.hush || set.wander < 0.5f) ui.wander_at = now;
    else if (now - ui.wander_at >= (uint32_t)set.every * 60000u) prog_go(set.prog + 1);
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
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (++frame % 3u == 0u) {            /* ~20 pictures a second */
        if (ui.opt) draw_options();
        else draw_view(fm_minf((float)(now - view_at) * 0.001f, 0.2f));
        view_at = now;
    }
    if (ui.redraw || now - last_head >= 500u) { ui.redraw = 0; last_head = now; draw_header(); }
    if (ui.redraw_params && !ui.opt) { ui.redraw_params = 0; draw_params(); }
}
