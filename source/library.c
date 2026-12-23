// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "library.h"
#include "lang.h"
#include "nas.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

// A single low-priority producer. Only the render thread publishes a new list,
// touches queue indices or grants permission to evict a cached directory.
static struct {
    SDL_Thread *thread;
    SDL_atomic_t done, cancel, progress, request, interrupt;
    const char *root;
    SongBrowser *visible, pending;
    Nas nas, next;
    int map[BROWSER_MAX_SONGS + BROWSER_RESERVE];
    int added, updated, removed, id;
    bool scan, manual, ok, cover;
    char victim[512], pin[512];
    FetchResult result;
} job;
bool library_ready(const SongEntry *e) { return !e->missing && (!e->nas || e->cached); }
void library_pin(const SongEntry *e) {
    snprintf(job.pin, sizeof job.pin, "%s", e ? e->dir_path : "");
}
static bool cancelled(void) {
    return SDL_AtomicGet(&job.cancel) != 0 || SDL_AtomicGet(&job.interrupt) != 0;
}
static bool folder(int n) {
    SDL_AtomicSet(&job.progress, n);
    return !cancelled();
}
static void progress(unsigned n) {
    if (!job.scan)
        SDL_AtomicSet(&job.progress, n);
}
static bool reserve(const char *dir) {
    strcpy(job.victim, dir);
    SDL_AtomicSet(&job.request, 1);
    while (!cancelled() && SDL_AtomicGet(&job.request) == 1)
        SDL_Delay(4);
    return !cancelled() && SDL_AtomicGet(&job.request) == 2;
}
static void eviction(Party *p, SongBrowser *b) {
    bool allow = strcmp(job.pin, job.victim) != 0;
    for (int i = 0; i < p->count; i++)
        if (!strcmp(b->songs[p->queue[i]].dir_path, job.victim))
            allow = false;
    if (allow)
        for (int i = 0; i < b->count; i++) {
            SongEntry *e = &b->songs[i];
            if (strcmp(e->dir_path, job.victim))
                continue;
            e->cached = e->cover_cached = false;
            e->cover_failed = true;
            p->generation++;
        }
    SDL_AtomicSet(&job.request, allow ? 2 : 3);
}
static void compare(void) {
    SongBrowser *old = job.visible, *fresh = &job.pending;
    job.added = fresh->count;
    job.removed = job.updated = 0;
    for (int i = 0; i < old->count; i++) {
        SongEntry *e = old->songs + i;
        int j = job.map[i] = browser_find(fresh, e->key);
        if (e->missing)
            continue;
        if (j < 0) {
            job.removed++;
            continue;
        }
        job.added--;
        SongEntry *f = fresh->songs + j;
        if (e->revision != f->revision || strcmp(e->dir_path, f->dir_path))
            job.updated++;
    }
}
static int run(void *unused) {
    (void)unused;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    TransferHooks hooks = {cancelled, progress, reserve};
    if (job.scan) {
        job.ok = browser_scan(&job.pending, job.root, folder) &&
                 nas_catalogue(&job.next, &job.pending, job.root, job.manual, &hooks);
        if (job.ok)
            compare();
    } else
        job.result = nas_fetch(&job.nas, job.visible->songs + job.id, job.cover, &hooks);
    SDL_AtomicSet(&job.done, 1);
    return 0;
}
// Keep deleted queue entries visible and removable, never redirect them to a
// different song. At most 32 queue slots plus the current and proposed songs are retained.
static int remap(int i) {
    if (i < 0)
        return -1;
    if (job.map[i] < 0) {
        SongEntry *e = job.pending.songs + job.pending.count;
        *e = job.visible->songs[i];
        e->nas = NULL;
        e->missing = true;
        job.map[i] = job.pending.count++;
    }
    return job.map[i];
}
static void publish(Party *p, SongBrowser *b) {
    int pick = party_pick(p), id = pick < 0 ? -1 : job.map[pick], pos = p->selection;
    for (int i = 0; i < p->count; i++)
        p->queue[i] = remap(p->queue[i]);
    p->playing = remap(p->playing);
    if (p->editing) p->edit_song = remap(p->edit_song);
    browser_free(b);
    *b = job.pending;
    job.pending = (SongBrowser){0};
    job.nas = job.next;
    filter_library(p, b);
    if (p->found)
        p->selection = SDL_min(pos, p->found - 1);
    for (int i = 0; i < p->found; i++)
        if (p->matches[i] == id)
            p->selection = i;
    p->generation++;
    if (job.manual) {
        snprintf(p->status, sizeof p->status, tr("%d added   %d updated   %d removed"), job.added,
                 job.updated, job.removed);
        strcpy(p->summary, p->status);
    } else {
        p->status[0] = 0;
        if (job.nas.state == NAS_CACHED)
            p->refresh = 1;
    }
}
static void finish(Party *p, SongBrowser *b) {
    SDL_WaitThread(job.thread, NULL);
    job.thread = NULL;
    if (job.scan) {
        p->scan = 0;
        if (job.ok)
            publish(p, b);
        else {
            browser_free(&job.pending);
            strcpy(p->status, "Scan failed - check SD or library size");
        }
    } else if (!cancelled()) {
        SongEntry *e = b->songs + job.id;
        if (job.result == FETCH_OK) {
            if (!job.cover)
                e->cached = true;
            e->cover_cached = true;
            p->generation++;
            job.nas.state = NAS_ONLINE;
        } else {
            if (job.cover)
                e->cover_failed = true;
            else
                e->failed = true;
            if (job.result == FETCH_NETWORK)
                job.nas.state = NAS_OFFLINE;
            if (!job.cover)
                strcpy(p->status, job.result == FETCH_FULL ? "Cache full - check queue or limit"
                                                           : "Download failed - Refresh to retry");
        }
    }
    const char *labels[] = {"", "NAS online", "NAS offline", "Check NAS", "NAS cached"};
    strcpy(p->network, labels[job.nas.state]);
}
static int candidate(Party *p, SongBrowser *b) {
    if (job.nas.state != NAS_ONLINE)
        return -1;
    for (int i = 0; i < p->count; i++) {
        int id = p->queue[i];
        SongEntry *e = b->songs + id;
        if (e->nas && !e->cached && !e->failed) {
            job.cover = false;
            return id;
        }
    }
    int id = p->tab == 1 && p->count ? p->queue[p->cursor] : party_pick(p);
    if (id >= 0) {
        SongEntry *e = b->songs + id;
        if (e->nas && *e->cover_file && !e->cover_cached && !e->cover_failed && !e->failed) {
            job.cover = true;
            return id;
        }
    }
    return -1;
}
void library_tick(Party *p, SongBrowser *b, const char *root, bool can_publish) {
    if (job.thread) {
        if (!job.scan && p->refresh)
            SDL_AtomicSet(&job.interrupt, 1);
        if (SDL_AtomicGet(&job.request) == 1)
            eviction(p, b);
        if (!SDL_AtomicGet(&job.done) || !can_publish) {
            int n = SDL_AtomicGet(&job.progress);
            if (job.scan)
                snprintf(p->status, sizeof p->status, tr("Scanning   %d folders"), n);
            else
                snprintf(p->network, sizeof p->network, "%s %d%%", tr(job.cover ? "Cover" : "Caching"),
                         n);
            return;
        }
        finish(p, b);
    }
    job.scan = p->scan || p->refresh;
    if (!job.scan && (job.id = candidate(p, b)) < 0)
        return;
    job.root = root;
    job.visible = b;
    job.manual = p->refresh;
    p->refresh = 0;
    p->scan = job.scan;
    SDL_AtomicSet(&job.request, 0);
    SDL_AtomicSet(&job.interrupt, 0);
    SDL_AtomicSet(&job.progress, 0);
    SDL_AtomicSet(&job.done, 0);
    job.thread = SDL_CreateThreadWithStackSize(run, "library", 512 * 1024, NULL);
    if (!job.thread) {
        if (!job.scan)
            b->songs[job.id].failed = true;
        p->scan = 0;
        strcpy(p->status, "Library worker unavailable");
    }
}
void library_stop(void) {
    SDL_AtomicSet(&job.cancel, 1);
    if (job.thread)
        SDL_WaitThread(job.thread, NULL);
    browser_free(&job.pending);
    nas_shutdown();
    memset(&job, 0, sizeof job);
}
