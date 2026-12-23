// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "beat_timer.h"

/* Charts are read as UTF-8. Older ones are Windows code pages. */
typedef enum { TEXT_UTF8, TEXT_CP1252, TEXT_CP1250 } TextEncoding;
/* Looks through the whole chart and leaves the file at its start. */
TextEncoding text_encoding(FILE *f);
/* Converts to UTF-8, never cutting a character in half. */
void text_utf8(char *out, size_t size, const char *in, TextEncoding from);

#define SONG_MAX_TAG      256
#define SONG_MAX_SYLLABLE  64
#define SONG_MAX_NOTES   8192
#define SONG_MAX_LINES    512

typedef enum {
    NOTE_NORMAL     = 0,
    NOTE_GOLDEN     = 1,
    NOTE_FREESTYLE  = 2,
    NOTE_RAP        = 3,
    NOTE_GOLDEN_RAP = 4,
} NoteType;

typedef struct {
    NoteType type;
    int      beat;
    int      duration;
    int      pitch;
    char     syllable[SONG_MAX_SYLLABLE];
} SongNote;

typedef struct {
    int first_note;
    int note_count;
} SongLine;

typedef struct Song {
    struct Song *second;
    char part[SONG_MAX_TAG];
    char    title[SONG_MAX_TAG];
    char    artist[SONG_MAX_TAG];
    char    audio_file[SONG_MAX_TAG];
    char    cover_file[SONG_MAX_TAG];
    char background_file[SONG_MAX_TAG];
    char video_file[SONG_MAX_TAG];
    float video_gap;
    float   bpm;
    float   gap_ms;
    SongTempo tempo[SONG_MAX_TEMPOS];
    int     tempos;
    int     note_count;
    int     line_count;
    int     score_value;   /* sum(duration × factor) for all non-freestyle notes */
    SongNote *notes;
    SongLine *lines;
} Song;

bool song_parse(const char *path, Song *song, char *errmsg, int errmsg_len);
void song_free(Song *song);

/* Returns index of the active (current or most recent) line for a given beat.
 * Returns -1 if beat is before all notes. */
int song_get_active_line(const Song *song, float beat);

/* Returns absolute note index of the note being sung at the given beat
 * within the given line, or -1 if no note is active. */
int song_get_active_note(const Song *song, int line_idx, float beat);
