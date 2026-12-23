// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "song_browser.h"
#include "roster.h"
#define PARTY_LIMIT 32
typedef struct {
    Cast draft, cast[PARTY_LIMIT], active;
    // Isolated transaction. 0 closed, -1 new song, positive one-based queue row.
    int editing, edit_song, edit_page;
    Cast proposal;
    int queue[PARTY_LIMIT], count, cursor, tab, volume, playing;
    int matches[BROWSER_MAX_SONGS], found, selection;
    char query[33];
    int refresh, generation;
    char status[112], network[32];
    char summary[112]; /* the status after a manual refresh */
    int keyboard, scan, usb;
    unsigned deadline;
} Party;
void filter_library(Party *p, const SongBrowser *b);
bool lineup_begin(Party *p, int song, int index);
int lineup_size(const Cast *c);
int lineup_limit(void);
int lineup_person(const Cast *c, int id);
bool lineup_confirm(Party *p, const SongBrowser *b);
void lineup_touch(Party *p, const SongBrowser *b, int x, int y);
int queue_insert(Party *p, int song, const Cast *cast);
int queue_add(Party *p, int song);
int queue_remove(Party *p, int index);
bool ready_tick(unsigned *end, unsigned now, bool microphones);
void queue_move(Party *p, int delta);
int party_pick(const Party *p);
