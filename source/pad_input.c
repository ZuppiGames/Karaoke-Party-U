// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "pad_input.h"
#include "audio_ax.h"
#include "levels.h"
#include "pad_layout.h"
#include "setup.h"
#include "usb.h"
#include <SDL.h>
#include <string.h>

void pad_apply_levels(const Cast *c) {
    for (int i = 0; i < 4; i++)
        if (c->sources[i] >= 0)
            inputs[c->sources[i]].pitch.sensitivity = c->sensitivity[i];
}

void pad_assign_input(UI *u, int row, int id) {
    Cast *c = &u->party.draft;
    for (int j = 0; j < 4; j++)
        if (j != row && id >= 0 && c->sources[j] == id)
            c->sources[j] = c->sources[row];
    c->sources[row] = id;
    u->manual_inputs = true;
    bind_cast(c);
}

void pad_refresh_inputs(UI *u) {
    InputRoute routes[INPUTS];
    input_snapshot(routes, u->party.draft.sources);
    u->party.usb = usb_scan();
    input_restore(routes, u->party.draft.sources, u->manual_inputs);
    bind_cast(&u->party.draft);
}

static bool is_live(Screen s) { return s == SING || s == PAUSE || s == READY; }

static void show_tab(UI *u, int tab) {
    u->party.tab = tab;
    u->party.keyboard = 0;
    u->settings = 0;
    u->detail = 0;
}

static void pick_touch(UI *u, int x, int y, bool live) {
    if (pad_hit(pick_miis(), x, y)) { /* a second tap turns the page */
        int pages = SDL_max(1, (people_count - GUESTS + PICK_CELLS - 1) / PICK_CELLS);
        u->mii_page = u->guest_page ? 0 : (u->mii_page + 1) % pages;
        u->guest_page = 0;
    }
    if (pad_hit(pick_guests(), x, y)) u->guest_page = 1;
    if (pad_hit(pick_cancel(), x, y)) u->picker = 0;
    int n = singer_hit(x, y, u->guest_page, u->mii_page);
    if (n < 0) return;
    Cast *c = &u->party.draft;
    int row = u->picker - 1;
    bool swapping = false;
    for (int j = 0; j < 4; ++j)
        if (c->name[j] == n) swapping = true;
    if (singer_set(c, row, n)) {
        int id = people[n].preferred;
        if (!swapping && id >= 0 && inputs[id].rate)
            pad_assign_input(u, row, id);
        if (!live) pad_apply_levels(c);
        if (!lineup_save(c)) strcpy(u->party.status, "Could not save singers");
    }
    u->picker = 0;
}

/* Settings actions shared by touch and the D-pad. */
static uint32_t activate_setting(UI *u, Screen state, int row) {
    u->row = row;
    switch (row) {
    case SET_PREVIEW: u->preview ^= 1; u->save_settings = true; break;
    case SET_VIDEO: u->video ^= 1; u->save_settings = true; break;
    case SET_LABELS: u->guide ^= 1; u->save_settings = true; break;
    case SET_REFRESH:
        if (!u->party.scan) u->party.refresh = 1;
        break;
    case SET_MICS:
        if (!is_live(state) && state != RESULTS) pad_refresh_inputs(u);
        break;
    case SET_MENU:
        u->settings = 0;
        u->go_home = true;
        break;
    case SET_STORAGE:
        if (!is_live(state) && state != RESULTS) setup_open(SETUP_STORAGE);
        break;
    case SET_GUIDE:
        if (!is_live(state) && state != RESULTS) setup_open(SETUP_GUIDE);
        break;
    case SET_DONE: u->settings = 0; break;
    }
    return 0;
}

static void touch_library(UI *u, Screen state, int x, int y, uint32_t *result) {
    Party *p = &u->party;
    if (pad_hit(lib_search(), x, y)) {
        p->keyboard = !p->keyboard;
    } else if (*p->query && pad_hit(lib_clear(), x, y)) {
        memset(p->query, 0, sizeof p->query);
        filter_library(p, u->library);
    } else if (pad_hit(lib_refresh(), x, y)) {
        if (!p->scan) p->refresh = 1;
    } else if (p->keyboard) {
        int len = strlen(p->query);
        bool typed = false;
        for (int k = 0; k < KEY_COUNT; k++)
            if (pad_hit(key_cap(k), x, y) && len < 32) {
                p->query[len] = PAD_KEYS[k];
                typed = true;
            }
        if (pad_hit(key_command(0), x, y)) {
            memset(p->query, 0, sizeof p->query);
            typed = true;
        } else if (pad_hit(key_command(1), x, y) && len < 32) {
            p->query[len] = ' ';
            typed = true;
        } else if (pad_hit(key_command(2), x, y) && len) {
            p->query[len - 1] = 0;
            typed = true;
        } else if (pad_hit(key_command(3), x, y))
            p->keyboard = 0;
        if (typed) filter_library(p, u->library);
    } else if (pad_hit(lib_add(), x, y)) {
        lineup_begin(p, party_pick(p), -1);
    } else if (pad_hit(lib_preview(), x, y)) {
        if (!is_live(state) && state == BROWSE)
            *result = PAD_Y;
    }
}

static void move_cursor(Party *p, int delta) {
    int n = p->tab == TAB_QUEUE ? p->count : p->found;
    int *cursor = p->tab == TAB_QUEUE ? &p->cursor : &p->selection;
    if (n)
        *cursor = SDL_clamp(*cursor + delta, 0, n - 1);
}

static void touch_list(Party *p, int x, int y) {
    if (pad_hit(list_up(), x, y)) move_cursor(p, -LIST_ROWS);
    if (pad_hit(list_down(), x, y)) move_cursor(p, LIST_ROWS);
    for (int j = 0; j < LIST_ROWS; j++)
        if (pad_hit(list_row(j), x, y)) {
            int *cursor = p->tab == TAB_QUEUE ? &p->cursor : &p->selection;
            int i = *cursor / LIST_ROWS * LIST_ROWS + j;
            if (i < (p->tab == TAB_QUEUE ? p->count : p->found))
                *cursor = i;
        }
}

static void touch_queue(Party *p, int x, int y) {
    if (!p->count) return;
    if (pad_hit(queue_edit(), x, y)) lineup_begin(p, -1, p->cursor);
    else if (pad_hit(queue_up(), x, y)) queue_move(p, -1);
    else if (pad_hit(queue_down(), x, y)) queue_move(p, 1);
    else if (pad_hit(queue_drop(), x, y)) queue_remove(p, p->cursor);
}

static void touch_singers(UI *u, bool live, int x, int y) {
    Cast *draft = &u->party.draft;
    bool changed = false;
    if (pad_hit(singers_mode(), x, y)) {
        draft->players = 3 - draft->players;
        changed = true;
    }
    for (int row = 0; row < 4; row++) {
        if (pad_hit(singer_colour(row), x, y))
            draft->color[row] = (draft->color[row] + 1) % 6;
        else if (pad_hit(singer_face(row), x, y)) {
            u->picker = row + 1;
            u->guest_page = people_count == GUESTS;
            u->mii_page = 0;
            return;
        } else if (pad_hit(singer_level(row), x, y))
            draft->difficulty[row] = (draft->difficulty[row] + 1) % 3;
        else if (pad_hit(singer_mic(row), x, y)) {
            int id = draft->sources[row];
            do {
                id = id == INPUTS - 1 ? -1 : id + 1;
            } while (id >= 0 && !inputs[id].rate);
            pad_assign_input(u, row, id);
        } else if (pad_hit(singer_meter(row), x, y))
            draft->sensitivity[row] = (draft->sensitivity[row] + 1) % 4;
        else
            continue;
        changed = true;
    }
    if (!changed) return;
    bind_cast(draft);
    if (!live) pad_apply_levels(draft);
}

/* The mixer edits the singers on stage during a song, else the lineup. */
static bool mix_slot(UI *u, bool live, int i, Cast **cast, int *row, int *id) {
    *cast = live ? &u->party.active : &u->party.draft;
    if (live && i >= u->singers) return false;
    *row = live ? u->game[i].owner : i;
    *id = live ? u->game[i].input : (*cast)->sources[i];
    return *id >= 0;
}

static void change_gain(UI *u, Cast *mix, int row, int step) {
    Cast *draft = &u->party.draft;
    mix->gain[row] = SDL_clamp(mix->gain[row] + step, 0, 200);
    if (draft->name[row] == mix->name[row])
        draft->gain[row] = mix->gain[row];
}

static void touch_audio(UI *u, Screen state, int x, int y) {
    Party *p = &u->party;
    bool live = is_live(state);
    Cast *mix;
    int row, id;
    if (u->detail) {
        if (pad_hit(detail_back(), x, y) || !mix_slot(u, live, u->detail - 1, &mix, &row, &id)) {
            u->detail = 0;
            return;
        }
        int bit = 1 << id;
        if (pad_hit(detail_down(), x, y)) change_gain(u, mix, row, -25);
        else if (pad_hit(detail_up(), x, y)) change_gain(u, mix, row, 25);
        else if (pad_hit(detail_reverb(), x, y)) u->reverb ^= bit;
        else if (pad_hit(detail_tune(), x, y)) u->tune ^= bit;
        return;
    }
    int volume = p->volume;
    if (pad_hit(music_down(), x, y)) p->volume = SDL_max(0, p->volume - 10);
    if (pad_hit(music_up(), x, y)) p->volume = SDL_min(100, p->volume + 10);
    if (p->volume != volume)
        audio_volume(u->master && state == SING ? backing_level(p->volume) : p->volume);
    if (pad_hit(vocals_toggle(), x, y)) u->master = u->master ? 0 : 20;
    if (pad_hit(vocals_down(), x, y)) u->master = SDL_max(0, u->master - 10);
    if (pad_hit(vocals_up(), x, y)) u->master = SDL_min(100, u->master + 10);
    for (int i = 0; i < 4; i++) {
        if (!mix_slot(u, live, i, &mix, &row, &id)) continue;
        if (pad_hit(audio_down(i), x, y)) change_gain(u, mix, row, -25);
        else if (pad_hit(audio_up(i), x, y)) change_gain(u, mix, row, 25);
        else if (pad_hit(audio_mute(i), x, y)) u->muted ^= 1 << id;
        else if (pad_hit(audio_more(i), x, y)) u->detail = i + 1;
    }
}

uint32_t pad_touch(UI *u, Screen state, int x, int y) {
    Party *p = &u->party;
    bool live = is_live(state);
    u->press_x = x;
    u->press_y = y;
    u->press_at = SDL_GetTicks();
    if (setup_active()) {
        setup_touch(u, x, y);
        return 0;
    }
    if (p->editing && state != PARTS && state != MESSAGE) {
        lineup_touch(p, u->library, x, y);
        return 0;
    }
    if (u->picker) {
        pick_touch(u, x, y, live);
        return 0;
    }
    if (state == PARTS) {
        if (pad_hit(parts_back(), x, y)) return PAD_B;
        if (pad_hit(parts_start(), x, y)) return PAD_A;
        for (int row = 0; row < MAX_SINGERS; row++)
            for (int part = 0; part < 2; part++)
                if (u->party.active.sources[row] >= 0 && pad_hit(part_button(row, part), x, y))
                    u->part[row] = part;
        return 0;
    }
    if (state == MESSAGE)
        return PAD_B;
    if (state == HOME) {
        for (int i = 0; i < 4; i++)
            if (pad_hit(home_tile(i), x, y)) {
                u->menu = i;
                return PAD_A;
            }
        return 0;
    }
    for (int i = 0; i < TAB_COUNT; i++)
        if (pad_hit(nav_tab(i), x, y)) {
            show_tab(u, i);
            return 0;
        }
    if (pad_hit(nav_cog(), x, y)) {
        u->settings = !u->settings;
        u->detail = 0;
        p->keyboard = 0;
        u->row = 0;
        return 0;
    }
    uint32_t result = 0;
    if (pad_hit(bar_primary(), x, y))
        result = live ? PAD_PLUS : PAD_A;
    else if (pad_hit(bar_skip(), x, y))
        result = PAD_MINUS;
    else if (pad_hit(bar_stop(), x, y))
        result = PAD_B;
    if (result) {
        /* Settings and effects views must not swallow the now-playing bar. */
        u->from_bar = true;
        return result;
    }
    if (u->settings) {
        for (int i = 0; i < SET_COUNT; i++)
            if (pad_hit(setting_row(i), x, y))
                return activate_setting(u, state, i);
    } else if (p->tab == TAB_LIBRARY) {
        if (!p->keyboard) touch_list(p, x, y);
        touch_library(u, state, x, y, &result);
    } else if (p->tab == TAB_QUEUE) {
        touch_list(p, x, y);
        touch_queue(p, x, y);
    } else if (p->tab == TAB_SINGERS)
        touch_singers(u, live, x, y);
    else
        touch_audio(u, state, x, y);
    return result;
}

uint32_t pad_buttons(UI *u, Screen state, uint32_t trig) {
    Party *p = &u->party;
    if (setup_active()) {
        u->from_bar = false;
        setup_buttons(u, trig);
        return 0;
    }
    if (u->from_bar) {
        u->from_bar = false;
        return trig;
    }
    if (p->editing && state != PARTS && state != MESSAGE) {
        if (trig & PAD_B) p->editing = 0;
        else if (trig & PAD_A) lineup_confirm(p, u->library);
        return 0;
    }
    if (u->picker) {
        if (trig & PAD_B) u->picker = 0;
        return 0;
    }
    if (state == HOME || state == PARTS || state == MESSAGE)
        return trig;
    int step = !!(trig & PAD_ZR) - !!(trig & PAD_ZL);
    if (step)
        show_tab(u, (p->tab + step + TAB_COUNT) % TAB_COUNT);
    trig &= ~(uint32_t)(PAD_ZL | PAD_ZR);
    /* Pause and skip keep working behind the settings and effects views. */
    uint32_t pass = trig & (PAD_PLUS | PAD_MINUS);
    if (u->settings) {
        if (trig & PAD_B) u->settings = 0;
        if (trig & PAD_UP) u->row = (u->row + SET_COUNT - 1) % SET_COUNT;
        if (trig & PAD_DOWN) u->row = (u->row + 1) % SET_COUNT;
        if (trig & (PAD_A | PAD_LEFT | PAD_RIGHT)) {
            /* Left and right only flip the switches, never leave the page. */
            if ((trig & PAD_A) || u->row <= SET_LABELS)
                activate_setting(u, state, u->row);
        }
        return pass;
    }
    if (u->detail && p->tab == TAB_AUDIO) {
        if (trig & PAD_B) u->detail = 0;
        return pass;
    }
    return trig;
}
