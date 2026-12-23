// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdbool.h>
#include "song_parser.h"

#define SCORING_MAX_SCORE      10000
#define SCORING_MAX_NOTE_SCORE  9000
#define SCORING_MAX_LINE_BONUS  1000

typedef struct {
    float score;          /* normal + rap notes */
    float score_golden;   /* golden + golden-rap notes */
    float score_line;     /* accumulated line bonuses */
    int   score_total;    /* round(score + score_golden + score_line), clamped */
    int   line_total;     /* scoreable beats seen in current line */
    int   line_hit;       /* correctly-sung beats in current line */
} PlayerScore;

// Scoring uses continuous raw semitones. Display and rap detection stay quantized.
static inline float tolerance(int mode) { return mode == 2 ? .5f : mode == 1 ? 1.f : 2.f; }
static inline const char *difficulty_name(int mode) {
    return mode == 2 ? "Hard" : mode == 1 ? "Medium" : "Easy";
}
bool score_pitch(PlayerScore *ps, const SongNote *note, float tone, bool valid, int value,
                 int mode);
void scoring_reset(PlayerScore *ps);
int  scoring_score_value(const Song *song);
bool scoring_beat(PlayerScore *ps, const SongNote *note,
                  int player_tone, bool tone_valid, int score_value);
void scoring_end_line(PlayerScore *ps, int num_song_lines);
void scoring_refresh(PlayerScore *ps);
