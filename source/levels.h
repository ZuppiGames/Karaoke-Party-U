// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <math.h>
#include <stdint.h>

// Full scale music leaves room for 20,000 counts of TV vocals.
enum { VOCAL_LIMIT = 20000 };
static inline int backing_level(int percent) { return percent * 35 / 100; }

// Measure active 100 ms windows once before AX starts. Ignore near silence
// and cap boosts at +12 dB. No in-song gain riding or changes to sample count.
static inline float level_music(int16_t *pcm, unsigned count, unsigned rate) {
    unsigned window = rate / 10, active = 0;
    double energy = 0;
    if (!window) return 1;
    for (unsigned start = 0; start < count;) {
        unsigned n = count - start < window ? count - start : window;
        uint64_t sum = 0;
        for (unsigned j = 0; j < n; j++) {
            int x = pcm[start + j];
            sum += (unsigned)(x * x);
        }
        if (sum > (uint64_t)n * 328 * 328) {
            energy += sum;
            active += n;
        }
        start += n;
    }
    if (!active) return 1;
    float gain = fminf(4.f, 4600.f / sqrtf((float)(energy / active)));
    for (unsigned i = 0; i < count; ++i) {
        float x = pcm[i] * gain;
        float over = fabsf(x) - 24576.f;
        if (over > 0)
            x = copysignf(24576.f + over / (1.f + over / 6144.f), x);
        pcm[i] = (int16_t)x;
    }
    return gain;
}
