// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "party.h"
#include <string.h>
#include <strings.h>
static int contains(const char *s, const char *q) {
    size_t n = strlen(q);
    if (!n)
        return 1;
    for (; *s; s++)
        if (!strncasecmp(s, q, n))
            return 1;
    return 0;
}
void filter_library(Party *p, const SongBrowser *b) {
    p->found = p->selection = 0;
    for (int i = 0; i < b->count; i++) {
        const SongEntry *e = b->songs + i;
        if (e->missing) continue;
        if (contains(e->title, p->query) || contains(e->artist, p->query))
            p->matches[p->found++] = i;
    }
}
int party_pick(const Party *p) {
    return p->selection >= 0 && p->selection < p->found ? p->matches[p->selection] : -1;
}
int queue_add(Party *p, int song) {
    return queue_insert(p, song, &p->draft);
}
int queue_insert(Party *p, int song, const Cast *cast) {
    if (song < 0 || p->count >= PARTY_LIMIT)
        return 0;
    p->cast[p->count] = *cast;
    p->queue[p->count++] = song;
    return 1;
}
int queue_remove(Party *p, int index) {
    if (index < 0 || index >= p->count)
        return -1;
    int id = p->queue[index];
    if (p->editing == index + 1) p->editing = 0;
    else if (p->editing > index + 1) p->editing--;
    --p->count;
    memmove(p->cast + index, p->cast + index + 1, (p->count - index) * sizeof(Cast));
    memmove(p->queue + index, p->queue + index + 1, (p->count - index) * sizeof(int));
    if (p->cursor >= p->count)
        p->cursor = p->count ? p->count - 1 : 0;
    return id;
}
bool ready_tick(unsigned *end, unsigned now, bool microphones) {
    if (!microphones) {
        *end = 0;
        return false;
    }
    if (!*end) {
        *end = now + 10000;
        if (!*end)
            *end = 1;
    }
    return (int32_t)(now - *end) >= 0;
}
void queue_move(Party *p, int delta) {
    int next = p->cursor + delta;
    if (next < 0 || next >= p->count)
        return;
    Cast saved = p->cast[next];
    p->cast[next] = p->cast[p->cursor];
    p->cast[p->cursor] = saved;
    int temp = p->queue[next];
    p->queue[next] = p->queue[p->cursor];
    p->queue[p->cursor] = temp;
    p->cursor = next;
}
