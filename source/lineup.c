// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "inputs.h"
#include "party.h"
#include "pad_layout.h"
#include <string.h>

// A queued cast always sings together. Cast.players is the legacy
// simultaneous/alternating switch, not the number of scoring lanes.
int lineup_size(const Cast *c) {
    int count = 0;
    for (int i = 0; i < MAX_SINGERS; i++)
        if (c->sources[i] >= 0)
            count++;
    return count;
}

static bool connected(int id) {
    return id >= 0 && id < INPUTS && inputs[id].rate && inputs[id].available && inputs[id].frames;
}

int lineup_limit(void) {
    int count = 0;
    for (int id = 0; id < INPUTS; id++)
        if (connected(id) && count < MAX_SINGERS)
            count++;
    return count;
}

int lineup_person(const Cast *c, int person) {
    for (int i = 0; i < MAX_SINGERS; i++)
        if (c->sources[i] >= 0 && c->name[i] == person)
            return i;
    return -1;
}

static int mic_owner(const Cast *c, int id) {
    for (int i = 0; i < MAX_SINGERS; i++)
        if (c->sources[i] == id)
            return i;
    return -1;
}

bool lineup_begin(Party *p, int song, int index) {
    if (p->editing || index >= p->count || index < -1)
        return false;
    if (index < 0 && (song < 0 || p->count >= PARTY_LIMIT))
        return false;
    p->editing = index < 0 ? -1 : index + 1;
    p->edit_song = index < 0 ? song : p->queue[index];
    p->edit_page = people_count > GUESTS ? 0 : -1;
    if (index >= 0)
        p->proposal = p->cast[index];
    else {
        p->proposal = (Cast){.sources = {-1, -1, -1, -1}, .players = 1};
        memcpy(p->proposal.color, p->draft.color, sizeof p->proposal.color);
    }
    return true;
}

static void drop(Cast *c, int row) {
    int count = lineup_size(c);
    for (int k = row; k < count - 1; k++) {
        c->name[k] = c->name[k + 1];
        c->difficulty[k] = c->difficulty[k + 1];
        c->sources[k] = c->sources[k + 1];
        c->gain[k] = c->gain[k + 1];
        c->sensitivity[k] = c->sensitivity[k + 1];
        c->handles[k] = c->handles[k + 1];
        c->channels[k] = c->channels[k + 1];
    }
    c->sources[count - 1] = -1;
    c->name[count - 1] = 0;
}

static void select_singer(Party *p, int person) {
    Cast *c = &p->proposal;
    int existing = lineup_person(c, person);
    if (existing >= 0) {
        drop(c, existing);
        return;
    }
    int row = lineup_size(c);
    if (row >= lineup_limit())
        return;
    const Profile *profile = &people[person];
    int preferred = profile->preferred;
    c->difficulty[row] = profile->difficulty;
    c->gain[row] = profile->gain;
    c->sensitivity[row] = profile->sensitivity;
    for (int i = 0; i < 4; i++) {
        if (p->draft.name[i] != person)
            continue;
        preferred = p->draft.sources[i];
        c->difficulty[row] = p->draft.difficulty[i];
        c->gain[row] = p->draft.gain[i];
        c->sensitivity[row] = p->draft.sensitivity[i];
    }
    // Prefer the assigned input, then USB channels, then the GamePad.
    for (int n = 0; n <= INPUTS; n++) {
        int id = n ? n % INPUTS : preferred;
        if (!connected(id) || mic_owner(c, id) >= 0)
            continue;
        c->name[row] = person;
        c->sources[row] = id;
        c->handles[row] = inputs[id].handle;
        c->channels[row] = inputs[id].channel;
        break;
    }
}

static void cycle_mic(Cast *c, int row) {
    int current = c->sources[row];
    for (int step = 1; step <= INPUTS; step++) {
        int id = (current + step) % INPUTS;
        if (!connected(id))
            continue;
        int other = mic_owner(c, id);
        if (other >= 0 && other != row) {
            c->sources[other] = current;
            c->handles[other] = c->handles[row];
            c->channels[other] = c->channels[row];
        }
        c->sources[row] = id;
        c->handles[row] = inputs[id].handle;
        c->channels[row] = inputs[id].channel;
        return;
    }
}

bool lineup_confirm(Party *p, const SongBrowser *b) {
    if (!p->editing || p->edit_song < 0 || p->edit_song >= b->count ||
        b->songs[p->edit_song].missing || !cast_ready(&p->proposal))
        return false;
    if (p->editing > 0) {
        int index = p->editing - 1;
        if (index >= p->count || p->queue[index] != p->edit_song)
            return false;
        p->cast[index] = p->proposal;
    } else {
        if (!queue_insert(p, p->edit_song, &p->proposal))
            return false;
        p->cursor = p->count - 1;
    }
    p->editing = 0;
    p->tab = 1;
    p->keyboard = 0;
    return true;
}

void lineup_touch(Party *p, const SongBrowser *b, int x, int y) {
    if (!p->editing)
        return;
    if (pad_hit(who_cancel(), x, y))
        p->editing = 0;
    else if (pad_hit(who_confirm(), x, y))
        lineup_confirm(p, b);
    else if (pad_hit(who_miis(), x, y))
        p->edit_page = 0;
    else if (pad_hit(who_guests(), x, y))
        p->edit_page = -1;
    else if (pad_hit(who_more(), x, y)) {
        if (people_count > GUESTS + 8 && p->edit_page >= 0)
            p->edit_page = (p->edit_page + 1) * 8 < people_count - GUESTS ? p->edit_page + 1 : 0;
    }
    for (int cell = 0; cell < 8; cell++)
        if (pad_hit(who_person(cell), x, y)) {
            int person = p->edit_page < 0 ? cell : GUESTS + p->edit_page * 8 + cell;
            if (person < people_count)
                select_singer(p, person);
            return;
        }
    for (int row = 0; row < lineup_size(&p->proposal); row++) {
        if (pad_hit(who_remove(row), x, y)) {
            drop(&p->proposal, row);
            return;
        }
        if (pad_hit(who_mic(row), x, y))
            cycle_mic(&p->proposal, row);
        else if (pad_hit(who_level(row), x, y))
            p->proposal.difficulty[row] = (p->proposal.difficulty[row] + 1) % 3;
    }
}
