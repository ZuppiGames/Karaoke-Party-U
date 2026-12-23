// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PITCH_BUF_SIZE 4096
#define PITCH_HALFTONES 49
#define PITCH_THRESHOLD 0.05f

typedef struct {
    int16_t buf[PITCH_BUF_SIZE];
    uint8_t present[PITCH_BUF_SIZE];
    uint32_t write;
    unsigned sensitivity;
    unsigned rate;
    int delay[PITCH_HALFTONES];
} PitchState;
void pitch_configure(PitchState *p, uint32_t rate);
void pitch_gap(PitchState *p, unsigned count);
void pitch_feed(PitchState *p, const int16_t *samples, int count);
bool pitch_measure(const PitchState *p, int *tone, int *absolute, float *volume);
float pitch_precise(const PitchState *p, int absolute);
void pitch_init(uint32_t sample_rate);
void pitch_push(const int16_t *samples, int count);
bool pitch_analyze(int *out_tone, int *out_tone_abs, float *out_volume);
const char *pitch_note_name(int tone);
