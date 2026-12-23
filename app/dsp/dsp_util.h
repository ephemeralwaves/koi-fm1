/* SPDX-License-Identifier: GPL-3.0-only */
/* The few functions HALO takes from the VIBE SDK, written anew on fm1-base's fastmath.h. sine is in turns. */
#pragma once
#include "fastmath.h"

#define SIN_N 1024
static float sin_t[SIN_N + 1];
/* for the tables, as it starts (in the FM-1's flash with them): x from 0 to 2 pi, right to the last bits of a float */
static __attribute__((noinline)) float boot_sin(float x)
{
    float q;
    if (x > FM_PI) x -= FM_TWO_PI;
    if (x > 0.5f * FM_PI) x = FM_PI - x;
    if (x < -0.5f * FM_PI) x = -FM_PI - x;
    q = x * x;
    return x * (1 + q * (-1.0f / 6 + q * (1.0f / 120 + q * (-1.0f / 5040 + q * (1.0f / 362880 - q * (1.0f / 39916800))))));
}
static void sin_init(void)
{
    int i;
    for (i = 0; i <= SIN_N; i++)
        sin_t[i] = boot_sin((float)i * (FM_TWO_PI / SIN_N));
}
static inline float sin1(float turns)    /* interpolated; |turns| < 1e6 */
{
    float x = turns * SIN_N, f;
    int32_t i = (int32_t)x;
    if ((float)i > x)
        i--;
    f = x - (float)i;
    i &= SIN_N - 1;
    return sin_t[i] + (sin_t[i + 1] - sin_t[i]) * f;
}
static inline float sinp(float turns)    /* the same for 0 <= turns < 1, where most of the work is */
{
    const float x = turns * SIN_N;
    const int32_t i = (int32_t)x;
    return sin_t[i] + (sin_t[i + 1] - sin_t[i]) * (x - (float)i);
}
static inline float sat(float x)         /* tanh, within 2.5 % */
{
    float q;
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    q = x * x;
    return x * (27.0f + q) / (27.0f + 9.0f * q);
}
/* (one copy each: the engine's RAM is 32 KB, and these run a few times a block) */
#ifdef __clang__
#define ONCE static __attribute__((noinline, unused, minsize))   /* (small rather than fast) */
#else
#define ONCE static __attribute__((noinline, unused))
#endif
ONCE float pole(float seconds, float rate) { return 1.0f - fm_expf(-1.0f / (seconds * rate)); }
ONCE float pole_hz(float hz) { return 1.0f - fm_expf(-FM_TWO_PI * hz / AU_SR); }
ONCE float mtof(float m) { return 440.0f * fm_exp2f((m - 69.0f) * (1.0f / 12.0f)); }
ONCE float db2lin(float db) { return fm_exp2f(db * 0.16609640f); }
static inline float lin2db(float x) { return x < 1e-9f ? -180.0f : 6.0205999f * fm_log2f(x); }
static inline float noise(uint32_t *s)   /* -1 .. 1 */
{
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}
static inline float saw(float ph, float dt)   /* band-limited (polyBLEP) */
{
    float v = 2.0f * ph - 1.0f, t;
    if (ph < dt) { t = ph / dt; v -= t + t - t * t - 1.0f; }
    else if (ph > 1.0f - dt) { t = (ph - 1.0f) / dt; v -= t * t + t + t + 1.0f; }
    return v;
}
static inline float rnd01(uint32_t *s) { return 0.5f + 0.5f * noise(s); }
/* a state-variable band-pass (trapezoidal) */
typedef struct { float a, b; } svf_t;
typedef struct { float a1, a2, a3; } svfc_t;
ONCE void svf_set(svfc_t *c, float hz, float q)
{
    float g = fm_tanf(FM_PI * hz / AU_SR);
    c->a1 = 1.0f / (1.0f + g * (g + 1.0f / q));
    c->a2 = g * c->a1;
    c->a3 = g * c->a2;
}
static inline float svf_bp(svf_t *s, const svfc_t *c, float x)
{
    float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3;
    s->a = 2.0f * v1 - s->a;
    s->b = 2.0f * v2 - s->b;
    return v1;
}
