// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "scoring.h"
#include <math.h>
#include <string.h>

static int score_factor(NoteType t) {
    switch (t) {
        case NOTE_GOLDEN:     return 2;
        case NOTE_GOLDEN_RAP: return 2;
        case NOTE_FREESTYLE:  return 0;
        default:              return 1;
    }
}

void scoring_reset(PlayerScore *ps) {
    memset(ps, 0, sizeof(*ps));
}

int scoring_score_value(const Song *song) {
    int total = 0;
    int i;
    for (i = 0; i < song->note_count; i++) {
        const SongNote *n = &song->notes[i];
        int factor = score_factor(n->type);
        if (factor > 0)
            total += n->duration * factor;
    }
    return total;
}

bool scoring_beat(PlayerScore *ps, const SongNote *note,
                  int player_tone, bool tone_valid, int score_value) {
    return score_pitch(ps, note, player_tone, tone_valid, score_value, 0);
}
bool score_pitch(PlayerScore *ps, const SongNote *note, float player_tone, bool tone_valid,
                 int score_value, int mode) {
    if (!note || score_value <= 0) return false;

    int factor = score_factor(note->type);
    if (factor == 0) return false;  /* freestyle: skip */

    /* Tally scoreable beats for line bonus */
    if (score_value > 0)
        ps->line_total++;

    /* Determine hit */
    bool hit = false;
    if (note->type == NOTE_RAP || note->type == NOTE_GOLDEN_RAP) {
        hit = tone_valid;
    } else if (tone_valid) {
        /* Shortest signed pitch-class distance across the octave boundary. */
        hit = fabsf(remainderf(player_tone - note->pitch, 12.f)) <= tolerance(mode) + .00001f;
    }

    if (hit) {
        float per_beat = ((float)SCORING_MAX_NOTE_SCORE / (float)score_value)
                         * (float)factor;
        if (note->type == NOTE_GOLDEN || note->type == NOTE_GOLDEN_RAP)
            ps->score_golden += per_beat;
        else
            ps->score += per_beat;
        ps->line_hit++;
    }

    scoring_refresh(ps);
    return hit;
}

void scoring_end_line(PlayerScore *ps, int num_song_lines) {
    if (ps->line_total > 0 && num_song_lines > 0) {
        float bonus = (float)SCORING_MAX_LINE_BONUS
                    * ((float)ps->line_hit / (float)ps->line_total)
                    / (float)num_song_lines;
        ps->score_line += bonus;
    }
    ps->line_total = 0;
    ps->line_hit   = 0;
    scoring_refresh(ps);
}

void scoring_refresh(PlayerScore *ps) {
    int total = (int)roundf(ps->score + ps->score_golden + ps->score_line);
    if (total > SCORING_MAX_SCORE) total = SCORING_MAX_SCORE;
    if (total < 0) total = 0;
    ps->score_total = total;
}
