// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>

#define SONG_MAX_TEMPOS 64

/* A "B beat bpm" line: the tempo from that beat on. */
typedef struct {
    float beat;
    float bpm;
} SongTempo;

typedef struct {
    float bpm;
    float gap_ms;
    const SongTempo *tempo;
    int tempos;
} BeatTimer;

void     beat_timer_init(BeatTimer *bt, float bpm, float gap_ms);
void     beat_timer_tempo(BeatTimer *bt, const SongTempo *tempo, int count);
float    beat_timer_get_beat(const BeatTimer *bt, uint32_t position_ms);
uint32_t beat_timer_beat_to_ms(const BeatTimer *bt, float beat);
