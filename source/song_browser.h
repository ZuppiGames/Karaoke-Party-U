// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define BROWSER_MAX_SONGS       500
#define BROWSER_RESERVE 34 /* queued, playing and being edited */
struct NasSong;
#define BROWSER_LIST_ROWS_TV     22
#define BROWSER_LIST_ROWS_DRC    12

typedef struct {
    char  title[128];
    char  artist[128];
    char  audio_file[256];
    char  cover_file[128];
    char  dir_path[512];
    char  txt_path[512];
    char key[256]; /* folder identity survives catalogue reorder and TXT edits */
    uint32_t revision;
    struct NasSong *nas;
    bool missing, cached, failed, cover_cached, cover_failed;
    float bpm;
    float gap_ms;
} SongEntry;

typedef struct {
    SongEntry *songs;     /* malloc'd array, BROWSER_MAX_SONGS + BROWSER_RESERVE capacity */
    int        count;
    int        selected;
    int        scroll_tv;
    int        scroll_drc;
} SongBrowser;

/* Scan sd:/songs/ subdirectories for song .txt files.
 * sd_root is WHBGetSdCardMountPath() result. */
typedef bool (*ScanProgress)(int folders);
bool browser_scan(SongBrowser *b, const char *sd_root, ScanProgress progress);
int browser_find(const SongBrowser *b, const char *key);
bool browser_init(SongBrowser *b, const char *sd_root);
void browser_free(SongBrowser *b);

/* Process VPAD trigger flags. Returns true if A was pressed (song selected). */
bool browser_input(SongBrowser *b, uint32_t trigger);



/* Currently highlighted entry, or NULL if count==0. */
const SongEntry *browser_selected_entry(const SongBrowser *b);
