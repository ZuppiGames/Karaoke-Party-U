// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "song_browser.h"

typedef enum { NAS_DISABLED, NAS_ONLINE, NAS_OFFLINE, NAS_INVALID, NAS_CACHED } NasState;
typedef enum { FETCH_OK, FETCH_IO, FETCH_FULL, FETCH_NETWORK, FETCH_INVALID } FetchResult;
typedef struct {
    char base[320], cache[384], index[448];
    uint64_t limit;
    NasState state;
} Nas;
typedef struct {
    bool (*cancelled)(void);
    void (*progress)(unsigned percent);
    bool (*reserve)(const char *directory);
} TransferHooks;

bool nas_catalogue(Nas *nas, SongBrowser *songs, const char *root, bool refresh,
                   const TransferHooks *hooks);
FetchResult nas_fetch(const Nas *nas, const SongEntry *song, bool cover_only,
                      const TransferHooks *hooks);
bool nas_local(const SongEntry *song);
void nas_shutdown(void);
/* True for a plain http:// address on a private home network. */
bool nas_url_ok(const char *url);
