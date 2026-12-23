// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "pitch.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static PitchState gamepad;
static const char *s_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

void pitch_configure(PitchState *p, uint32_t sample_rate) {
    p->rate = sample_rate;
    int t;
    for (t = 0; t < PITCH_HALFTONES; t++) {
        float frequency = 440.0f * powf(2.0f, (float)(t - 33) / 12.0f);
        int d = (int)roundf((float)sample_rate / frequency);
        if (d < 1)
            d = 1;
        if (d >= PITCH_BUF_SIZE)
            d = PITCH_BUF_SIZE - 1;
        p->delay[t] = d;
    }
    memset(p->buf, 0, sizeof(p->buf));
    memset(p->present, 0, sizeof p->present);
    p->write = 0;
    p->sensitivity = 0;
}

void pitch_feed(PitchState *p, const int16_t *samples, int count) {
    int i;
    for (i = 0; i < count; i++) {
        unsigned at = (p->write++) & (PITCH_BUF_SIZE - 1);
        p->buf[at] = samples[i];
        p->present[at] = 1;
    }
}

// Missing USB slots consume time but supply no observations.
void pitch_gap(PitchState *p, unsigned count) {
    while (count--)
        p->present[(p->write++) & (PITCH_BUF_SIZE - 1)] = 0;
}

bool pitch_measure(const PitchState *p, int *out_tone, int *out_tone_abs, float *out_volume) {
    /* A microphone bias alone has zero difference at every lag. Remove the
       recent DC component before evaluating periodicity and reject flat input. */
    const int mask = PITCH_BUF_SIZE - 1;
    int observed = 0, sum = 0, low = 32767, high = -32768;
    for (unsigned n = 0; n < 1024; n++) {
        if (!p->present[(p->write - 1 - n) & mask]) continue;
        observed++;
        int v = p->buf[(p->write - 1 - n) & mask];
        sum += v;
        if (v < low)
            low = v;
        if (v > high)
            high = v;
    }
    float mean = observed ? (float)sum / observed : 0;
    /* Keep the raw meter independent of pitch sensitivity. */
    float peak = 0.0f;
    int i;
    for (i = 0; i < PITCH_BUF_SIZE; i++) {
        if (!p->present[i]) continue;
        float v = (float)p->buf[i] / 32768.0f;
        if (v < 0.0f)
            v = -v;
        if (v > peak)
            peak = v;
    }
    if (out_volume)
        *out_volume = peak;
    if (observed < 768 || peak * (1u << (p->sensitivity & 3)) < PITCH_THRESHOLD)
        return false;

    /* Compare only chronological pairs. Prefer the shortest strong period
       to avoid locking onto a multiple of the fundamental. */
    if ((high - low) * (1u << (p->sensitivity & 3)) < PITCH_THRESHOLD * 32768.0f)
        return false;
    float best = 0.30f;
    int best_t = -1;
    for (int t = PITCH_HALFTONES - 1; t >= 0; --t) {
        int lag = p->delay[t];
        int pairs = 0;
        float diff = 0, energy = 0;
        for (int n = 0; n < 1024; n += 2) {
            unsigned at = p->write - 1 - n;
            if (!p->present[at & mask] || !p->present[(at - lag) & mask]) continue;
            pairs++;
            float a = p->buf[at & mask] - mean, b = p->buf[(at - lag) & mask] - mean;
            diff += (a - b) * (a - b);
            energy += a * a + b * b;
        }
        if (pairs >= 320 && energy > 0 && diff < best * energy) {
            // A slow waveform also resembles itself at very short delays.
            // A real period must improve on its half-period. Without this
            // check even 50 Hz interference can win the highest pitch bin.
            int half_pairs = 0;
            float half_diff = 0;
            for (int n = 0; n < 1024; n += 2) {
                unsigned at = p->write - 1 - n;
                if (!p->present[at & mask] || !p->present[(at - lag / 2) & mask]) continue;
                half_pairs++;
                float d = p->buf[at & mask] - p->buf[(at - lag / 2) & mask];
                half_diff += d * d;
            }
            if (half_pairs < 320 || half_diff * pairs <= 1.5f * diff * half_pairs)
                continue;
            best = diff / energy;
            best_t = t;
            if (best < 0.012f)
                break;
        }
    }
    if (best_t < 0)
        return false;

    if (out_tone_abs)
        *out_tone_abs = best_t;
    if (out_tone)
        *out_tone = ((best_t % 12) + 12) % 12;
    return true;
}

const char *pitch_note_name(int tone) {
    tone = ((tone % 12) + 12) % 12;
    return s_names[tone];
}

void pitch_init(uint32_t rate) { pitch_configure(&gamepad, rate); }
void pitch_push(const int16_t *samples, int count) { pitch_feed(&gamepad, samples, count); }
bool pitch_analyze(int *tone, int *absolute, float *volume) {
    return pitch_measure(&gamepad, tone, absolute, volume);
}

// Refine only the accepted period, keeping the detector's voicing and note intact.
static float lag_cost(const PitchState *p, int lag) {
    float sum = 0;
    int pairs = 0;
    for (int n = 0; n < 1024; n += 2) {
        unsigned a = (p->write - 1 - n) & (PITCH_BUF_SIZE - 1),
                 b = (a - lag) & (PITCH_BUF_SIZE - 1);
        if (!p->present[a] || !p->present[b])
            continue;
        float d = p->buf[a] - p->buf[b];
        sum += d * d;
        pairs++;
    }
    return pairs >= 320 ? sum / pairs : -1;
}
float pitch_precise(const PitchState *p, int absolute) {
    if (absolute < 0 || absolute >= PITCH_HALFTONES || !p->rate)
        return absolute;
    int lag = p->delay[absolute], step = lag / 30 + 1;
    float l = lag_cost(p, lag - step), m = lag_cost(p, lag), r = lag_cost(p, lag + step);
    float curvature = l + r - 2 * m;
    if (l < 0 || m < 0 || r < 0 || curvature <= 0)
        return absolute;
    float delta = step * .5f * (l - r) / curvature;
    if (fabsf(delta) > step)
        return absolute;
    return 33 + 12 * log2f(p->rate / (440.f * (lag + delta)));
}
