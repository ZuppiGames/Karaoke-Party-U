// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "pitch.h"
#include "roster.h"
#define MAX_SINGERS 4
#define INPUTS 5
typedef struct {
    PitchState pitch;
    uint32_t handle, channel;
    uint32_t rate, frames, nonzero, usb_peak;
    int tone, absolute;
    bool valid, available;
    float peak, bias, smoothing;
#ifdef ZUPPI_DIAGNOSTICS
    unsigned analyzed, repeated, offline, quiet, rejected, voiced, previous_frames;
#endif
    char label[48];
} AudioInput;
extern AudioInput inputs[INPUTS];
typedef struct {
    uint32_t handle, channel;
    unsigned sensitivity;
    int row;
} InputRoute;
void bind_cast(Cast *c);
bool cast_ready(const Cast *c);
int input_defaults(int sources[MAX_SINGERS]);
int input_count(const int sources[MAX_SINGERS]);
void input_snapshot(InputRoute routes[INPUTS], const int sources[MAX_SINGERS]);
void input_restore(const InputRoute routes[INPUTS], int sources[MAX_SINGERS], bool manual);
void input_reset(int id, const char *label, unsigned rate);
void input_pcm(int first, int channels, const unsigned char *bytes, unsigned size);
void input_analyze(int id);
