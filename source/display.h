// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "gameplay.h"
#include "inputs.h"
#include "party.h"
#include "song_browser.h"
typedef enum { HOME, PLAYERS, SETTINGS, BROWSE, SING, RESULTS, PAUSE, MESSAGE, PARTS, READY } Screen;
typedef struct {
    Party party;
    bool manual_inputs;
    const Song *duet;
    int part[MAX_SINGERS];
    Standing stats[4];
    unsigned ready_end, chart;
    int picker, guest_page; /* one-based row while the GamePad picker is open */
    int mii_page;
    int playing_video;
    int master, reverb, tune, muted; // effects and mute are input bit masks
    int settings, detail; /* GamePad settings page; one-based singer effects page */
    bool save_settings, go_home, from_bar, tour_done;
    int press_x, press_y;
    unsigned press_at, late, starved, repaired;
    unsigned monitor_peak, monitor_delay;
    int menu, row, singers, player, first, preview, video,
        guide;
    const char *message;
    const SongBrowser *library;
    const GameplayState *game;
    unsigned position, duration, preview_ms;
} UI;
const char *media_status(void);
void ready_art(const SongEntry *entry);
/* The order of the pictures the console keeps for an account. */
enum { FACE_NORMAL, FACE_HAPPY, FACE_SAD, FACE_MOODS };
void avatar_clear(void);
void avatar_load(int person, int mood, const void *tga, unsigned bytes);
/* A Mii Maker Mii with no console picture. */
void avatar_record(int person, const unsigned char *mii);
void avatar_step(void);
bool display_init(const char *root);
void display_shutdown(void);
bool display_running(void);
void draw(Screen page, const UI *ui);
void background_load(const char *folder, const Song *song);
void background_clear(void);
bool video_pixels(void *rgba, int w, int h);
