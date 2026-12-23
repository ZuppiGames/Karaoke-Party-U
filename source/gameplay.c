// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "gameplay.h"
#include "inputs.h"
#include "pitch.h"
#include "scoring.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int nearest_note_pitch(const Song *song, float current_beat) {
    int best_pitch = 24;
    float best_dist = 1e9f;
    for (int i = 0; i < song->note_count; i++) {
        const SongNote *n = &song->notes[i];
        if (n->type == NOTE_FREESTYLE)
            continue;
        float mid = (float)n->beat + (float)n->duration * 0.5f;
        float dist = fabsf(mid - current_beat);
        if (dist < best_dist) {
            best_dist = dist;
            best_pitch = n->pitch;
        }
    }
    return best_pitch;
}

void gameplay_init(GameplayState *gs, const Song *song) {
    memset(gs, 0, sizeof(*gs));
    gs->song = song;
    gs->score_value = scoring_score_value(song);
    beat_timer_init(&gs->bt, song->bpm, song->gap_ms);
    beat_timer_tempo(&gs->bt, song->tempo, song->tempos);
    scoring_reset(&gs->score);
    gs->rated_line = -1;
    gs->current_line = -1;
    gs->last_scored_beat = -1;
    gs->player_tone = -1;
    gs->player_display_pitch = nearest_note_pitch(song, 0.0f);
    gs->finished = false;
}

// Snapshot the same beat counts used by the line bonus, without consuming them.
static void rate_phrase(GameplayState *gs, uint32_t ms) {
    int total = gs->score.line_total, hits = gs->score.line_hit;
    if (!total || gs->rated_line == gs->current_line) return;
    gs->rated_line = gs->current_line;
    gs->rating_ms = ms;
    gs->rating = hits * 10 >= total * 9 ? 4 : hits * 5 >= total * 3 ? 3 : hits ? 2 : 1;
}

void gameplay_update(GameplayState *gs, uint32_t pos_ms) {
    const AudioInput *in = gs->input >= 0 ? inputs + gs->input : NULL;
    gs->player_tone_valid = in && in->valid;
    gs->player_tone = in ? in->tone : -1;
    gs->player_tone_abs = in ? in->absolute : -1;
    gs->measured = in && in->valid && in->pitch.rate ? pitch_precise(&in->pitch, in->absolute)
                                                     : gs->player_tone;
    gs->correction = 0;
    gs->player_volume = in ? in->peak : 0;
    float beat = beat_timer_get_beat(&gs->bt, pos_ms);

    if (gs->player_tone_valid && gs->player_tone >= 0) {
        int center = nearest_note_pitch(gs->song, beat);
        int chroma_c = ((center % 12) + 12) % 12;
        int diff = gs->player_tone - chroma_c;
        while (diff > 6)
            diff -= 12;
        while (diff < -6)
            diff += 12;
        gs->player_display_pitch = center + diff;
    } else {
        gs->player_display_pitch = nearest_note_pitch(gs->song, beat);
    }

    int new_line = song_get_active_line(gs->song, beat);
    if (new_line != gs->current_line && gs->current_line >= 0) {
        rate_phrase(gs, pos_ms);
        scoring_end_line(&gs->score, gs->song->line_count);
    }
    if (new_line != gs->current_line) {
        gs->trace_count = gs->trace_next = 0;
        gs->trace_open = false;
    }
    gs->current_line = new_line;
    // Store observed spans in chart time. Never extend through an invalid
    // frame, line change, backwards clock or a gap longer than two frames.
    if (!gs->player_tone_valid || new_line < 0) {
        gs->trace_open = false;
    } else if (!gs->trace_open || gs->trace_frames != in->frames) {
        gs->trace_frames = in->frames;
        int capacity = sizeof gs->trace / sizeof gs->trace[0];
        int last = (gs->trace_next + capacity - 1) % capacity;
        bool adjacent = gs->trace_open && pos_ms - gs->trace_ms <= 40;
        if (adjacent && gs->trace[last].pitch == gs->player_display_pitch) {
            gs->trace[last].end = beat;
        } else {
            float start = beat;
            bool join = adjacent && fabsf(gs->trace[last].pitch - gs->player_display_pitch) <= 1;
            gs->trace[gs->trace_next].join_previous = join;
            if (join) {
                start = (gs->trace[last].end + beat) * .5f;
                gs->trace[last].end = start;
            }
            gs->trace[gs->trace_next].beat = start;
            gs->trace[gs->trace_next].end = beat;
            gs->trace[gs->trace_next].pitch = gs->player_display_pitch;
            gs->trace_next = (gs->trace_next + 1) % capacity;
            if (gs->trace_count < capacity)
                gs->trace_count++;
        }
        gs->trace_ms = pos_ms;
        gs->trace_open = true;
    }

    int active = song_get_active_note(gs->song, new_line, beat);
    if (active >= 0 && gs->player_tone_valid) {
        const SongNote *target = gs->song->notes + active;
        float distance = remainderf(target->pitch - gs->measured, 12.f);
        if ((target->type == NOTE_NORMAL || target->type == NOTE_GOLDEN) && fabsf(distance) <= 2)
            gs->correction = distance;
    }
    int beat_int = (int)beat;
    int b;
    for (b = gs->last_scored_beat + 1; b <= beat_int; b++) {
        int li = song_get_active_line(gs->song, (float)b);
        int ni = song_get_active_note(gs->song, li, (float)b);
        if (ni >= 0 && gs->score_value > 0) {
            const SongNote *note = &gs->song->notes[ni];
            gs->last_beat_hit = score_pitch(&gs->score, note, gs->measured, gs->player_tone_valid,
                                            gs->score_value, gs->difficulty);
        } else {
            gs->last_beat_hit = false;
        }
    }
    if (new_line >= 0 && new_line != gs->rated_line) {
        const SongLine *line = gs->song->lines + new_line;
        const SongNote *end = gs->song->notes + line->first_note + line->note_count - 1;
        if (beat >= end->beat + end->duration) rate_phrase(gs, pos_ms);
    }
    if (beat_int > gs->last_scored_beat)
        gs->last_scored_beat = beat_int;
}
