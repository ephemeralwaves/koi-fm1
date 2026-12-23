/* SPDX-License-Identifier: GPL-3.0-only
 * A port of HALO's engine (Copyright 2026 Sven Trogus, GPL-3.0-or-later) to the M-VAVE FM-1. */
/* The engine's interface: portable C, no hardware. The main loop writes au_ctl_t; the audio interrupt runs au_process
 * and writes au_status_t, which the screen reads. Every field is one aligned word, so neither side needs a lock. */
#pragma once
#include <stdint.h>

#define AU_SR 44117.647f                 /* the FM-1's own rate */
#define AU_MAX_BLOCK 256u
#define AU_LINES 8
#define AU_LINE_LEN 4736                 /* samples a reverb line: HALO's longest at SIZE 100 %, plus MOD's sway */
#define AU_SHIM_LEN 4096
#define AU_HARM 6
#define AU_BELLS 14
#define AU_SCALES 10
enum { AU_SWELL, AU_CALM, AU_STEADY };
enum { AU_OPEN, AU_FIFTHS, AU_CLOSE, AU_CLUSTER, AU_VOICINGS };
enum { AU_SRC_BOTH, AU_SRC_L, AU_SRC_R };

typedef struct {                         /* a program: all floats (they glide; the switches are rounded) */
    float density, bell_decay, metal, pad, level, drift;
    float key, scale, octave, follow, glide, voicing, move;
    float mix, decay, damp, shimmer, size, mod, mic, width;
    float respond, rise, fall, idle;
} au_sound_t;
#define AU_SOUND_N (sizeof(au_sound_t) / sizeof(float))

typedef struct {
    au_sound_t s;
    float gain_db, sense, adapt, guard, keys_level, out_db, morph, src;
    int32_t freeze, hush, key_note, key_gate;
    uint32_t prog_seq;                   /* +1 a program change: the sound morphs over `morph` seconds */
    uint32_t strike_seq;                 /* +1 a bell asked by hand */
} au_ctl_t;

typedef struct {
    float in_db, floor_db, thr_db, presence, swell, bright, out_peak;
    float heard;                         /* the MIDI note heard lately, 0 none */
    float bell[AU_BELLS];                /* each bell's level now */
    int32_t chord_pc, onsets, guarding;
} au_status_t;

void au_init(int16_t *lines, int16_t *shim);        /* AU_LINES * AU_LINE_LEN and AU_SHIM_LEN samples */
void au_process(const au_ctl_t *c, const int32_t *in, int32_t *out, uint32_t n);   /* stereo, 24-bit; in may be 0 */
void au_status(au_status_t *st);
int au_scale_has(int scale, int pc);
