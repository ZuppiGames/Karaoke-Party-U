// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "beat_timer.h"
#include "scoring.h"
#include "song_parser.h"
#include <stdbool.h>
#include <stdint.h>

/* Note bar display parameters */
#define NB_TV_ROWS 10
#define NB_TV_COLS 90 /* note content columns on TV */
#define NB_DRC_ROWS 8
#define NB_DRC_COLS 44       /* note content columns on DRC */
#define NB_BEATS_SHOWN 20.0f /* total beats in scrolling window */
#define NB_PAST_BEATS 4.0f   /* beats to show behind cursor */

typedef struct {
    const Song *song;
    int score_value;
    BeatTimer bt;
    PlayerScore score;

    int current_line;     /* active lyric line index (-1 = before first) */
    int last_scored_beat; /* last beat that was scored (-1 = none yet) */

    /* Current frame mic / pitch data */
    int player_tone;          /* 0-11, octave-relative */
    int player_tone_abs;      /* 0-48 CAMDF halftone index */
    int player_display_pitch; /* pitch in song coord system (for note bar) */
    float player_volume;
    bool player_tone_valid;
    bool last_beat_hit;

    struct {
        float beat, end;
        int pitch;
        bool join_previous;
    } trace[384];
    int trace_count, trace_next;
    uint32_t trace_ms, trace_frames;
    bool trace_open;
    int input, owner, difficulty;
    float measured, correction;
    int rated_line, rating;
    uint32_t rating_ms;
    bool finished;
} GameplayState;

/* Prepare gameplay for a freshly-parsed song. */
void gameplay_init(GameplayState *gs, const Song *song);

/* Advance state for current audio position. Call once per frame. */
void gameplay_update(GameplayState *gs, uint32_t pos_ms);
