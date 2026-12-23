// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "beat_timer.h"

void beat_timer_init(BeatTimer *bt, float bpm, float gap_ms) {
    bt->bpm    = bpm;
    bt->gap_ms = gap_ms;
    bt->tempo = 0;
    bt->tempos = 0;
}

/* The changes must be in rising beat order, as the parser guarantees. */
void beat_timer_tempo(BeatTimer *bt, const SongTempo *tempo, int count) {
    bt->tempo = tempo;
    bt->tempos = count;
}

/* Four chart ticks per quarter note (USong.pas). */
float beat_timer_get_beat(const BeatTimer *bt, uint32_t position_ms) {
    float t = (float)position_ms - bt->gap_ms;
    if (t < 0.0f) return -1.0f;
    float beat = 0, bpm = bt->bpm;
    for (int i = 0; i < bt->tempos; i++) {
        float span = (bt->tempo[i].beat - beat) * 15000.0f / bpm;
        if (t < span) break;
        t -= span;
        beat = bt->tempo[i].beat;
        bpm = bt->tempo[i].bpm;
    }
    return beat + t * bpm / 15000.0f;
}

uint32_t beat_timer_beat_to_ms(const BeatTimer *bt, float beat) {
    if (beat < 0.0f || bt->bpm <= 0.0f) return 0;
    float ms = bt->gap_ms, from = 0, bpm = bt->bpm;
    for (int i = 0; i < bt->tempos && bt->tempo[i].beat < beat; i++) {
        ms += (bt->tempo[i].beat - from) * 15000.0f / bpm;
        from = bt->tempo[i].beat;
        bpm = bt->tempo[i].bpm;
    }
    ms += (beat - from) * 15000.0f / bpm;
    return ms > 0 ? (uint32_t)(ms + 0.5f) : 0;
}
