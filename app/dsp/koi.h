/* SPDX-License-Identifier: GPL-3.0-only */
/* KOI's engine: portable C, no hardware. The main loop writes au_ctl_t; the audio interrupt runs au_process and writes
 * au_status_t, which the screen reads. Every field is one aligned word, so neither side needs a lock. */
#pragma once
#include <stdint.h>

#define AU_SR 44117.647f                 /* the FM-1's own rate */
#define AU_MAX_BLOCK 256u
#define AU_LINES 8
#define AU_LINE_LEN 4736                 /* samples a reverb line */
#define AU_SHIM_LEN 4096
#define AU_RING 32768                    /* the voice lately: 0.74 s */
#define AU_ECHO 16384                    /* 0.74 s at half the rate */
#define AU_LOOP 122880                   /* 5.6 s at half the rate, 8-bit (mu-law) */
#define AU_STR_LEN 1024
#define AU_STRINGS 8
#define AU_SCALES 8
#define AU_EV 32
enum { V_PIXIE, V_STONE, V_SIREN, V_GHOST, V_TWINS, V_MOTH, V_LOON, V_AURORA, V_N };
enum { AM_UP, AM_DOWN, AM_UPDOWN, AM_ORDER, AM_RANDOM, AM_N };
enum { AD_4, AD_8, AD_8T, AD_16, AD_16T, AD_32, AD_N };
enum { AC_OFF, AC_MAJ, AC_MIN, AC_PENT, AC_N };
enum { IN_WATER, IN_STRINGS, IN_KALIMBA, IN_BELL, IN_GLASS, IN_BOWL, IN_MIST, IN_FLUTE, IN_WHALE, IN_RECORDER, IN_N };
#define AU_NOTES 64                      /* the note looper holds so many */
enum { SQ_OFF, SQ_WAIT, SQ_REC, SQ_PLAY };
enum { AU_SRC_BOTH, AU_SRC_L, AU_SRC_R };

typedef struct {
    float voice, depth, ripples, glow;   /* 0 .. 1: the pond; glow: the reverb's shimmer */
    float key, scale, tune, shift;       /* TONE: tune 0 .. 1 pulls the voice into the scale; shift in semitones */
    float body, flutter, time, size;     /* SHAPE: body -1 .. 1 (small .. huge); echo spacing 0 .. 1; the cave's size */
    float rain, drops, choir, loop;      /* RAIN and the levels */
    float gain_db, sense, guard, out_db, src;
    float arp_mode, tempo, arp_div, arp_oct;   /* AM_*; beats a minute; AD_*; octaves - 1 */
    float chord;                         /* AC_*: each note you sing rains this chord of it */
    float instr;                         /* IN_*: what the keys, the rain and the arpeggio play */
    float bars, drift, keep;             /* the note looper: 1 2 4 8 bars (0 .. 3), how freely it varies; the voice loop's memory, 1 for ever */
    float fall, answer;                  /* the chord after a sung note: AM_UP, AM_DOWN or AM_UPDOWN; how much the pond plays along: 0 not at all .. 1 */
    int32_t kind;                        /* V_* */
    int32_t mute, rec, play, arp, latch, seq;       /* rec: 1 all that sounds, 2 the voice alone, without the notes */
    uint32_t seq_clear;                  /* +1: its notes are forgotten */
    uint32_t clear_seq;                  /* +1: the loop is emptied */
    uint32_t ev_w;                       /* notes: ev[ev_w % AU_EV] = note | on << 8, then ev_w + 1 */
    uint32_t ev[AU_EV];
} au_ctl_t;

typedef struct {
    float in_db, thr_db, presence, level, out_peak;
    float heard, sung;                   /* the MIDI note heard now, and the koi's answer; 0 none */
    float root;                          /* the note the chord rain stands on (MIDI), 0 none yet */
    float arp_note;                      /* the arpeggio's note now, 0 none */
    float loop_pos, loop_len;            /* 0 .. 1; seconds, 0 no loop */
    int32_t onsets, guarding, layers, recording;
    float layer[6];                      /* how strong each layer still is, the oldest first */
    int32_t seq, seq_n;                  /* SQ_*; notes held */
    float seq_pos;                       /* 0 .. 1 */
    uint32_t seq_note[AU_NOTES];         /* where 0 .. 255 | note << 8 | sounding now << 16 | left out this time << 17 */
    uint32_t drop_n;                     /* droplets and plucks so far, and the last ones' notes */
    float drop_note[8];
    uint32_t drop_ans;                   /* a bit for each of those: the pond's own (an answer), not a key's nor the looper's */
} au_status_t;

typedef struct { int16_t *lines, *shim, *ring, *echo, *str; uint8_t *loop; } au_mem_t;
void au_init(const au_mem_t *m);
void au_lite(int32_t on);                /* 1: do less (the block before took too long) */
void au_process(const au_ctl_t *c, const int32_t *in, int32_t *out, uint32_t n);   /* stereo, 24-bit; in may be 0 */
void au_status(au_status_t *st);
