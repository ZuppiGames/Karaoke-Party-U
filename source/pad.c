// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* The GamePad screens, laid out natively at 854x480 (see pad_layout.h). */
#include "install.h"
#include "lang.h"
#include "setup.h"
#include "levels.h"
#include "monitor.h"
#include "pad_kit.h"
#include "pitch.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const unsigned lane[] = {0x2bb3f0, 0xff5d7e, 0x3fcf74, 0xffa52e, 0xb97cf5, 0xf2c511};
static unsigned tick;

/* Bytes in the first UTF-8 character. */
static int initial(const char *s) {
    int n = 1;
    while ((s[n] & 0xc0) == 0x80)
        n++;
    return n;
}
static bool is_live(Screen s) { return s == SING || s == PAUSE || s == READY; }
/* Gentle idle motion so the Miis feel alive. */
static int bob(int phase, int height) { return (int)(height * sinf(tick * .004f + phase * 1.7f)); }

static void background(void) {
    for (int y = 0; y < PAD_H; y += 8) {
        int t = y * 255 / PAD_H;
        kit_fill(0, y, PAD_W, 8, (unsigned)((255 - t * 56 / 255) << 16 | (255 - t * 20 / 255) << 8 | 255), 255);
    }
    static const int bubbles[][3] = {{60, 380, 150}, {690, 90, 210}, {330, 260, 90}, {770, 330, 120}, {180, 60, 70}};
    for (int i = 0; i < 5; i++) {
        int size = bubbles[i][2];
        kit_round((Rect){bubbles[i][0] - size / 2 + (int)(12 * sinf(tick * .0004f + i)),
                         bubbles[i][1] - size / 2 + (int)(10 * cosf(tick * .0005f + i * 2)), size, size},
                  size / 2, 0xffffff, 105);
    }
}

static void title_strip(const char *title, const char *subtitle) {
    kit_round((Rect){-16, -16, PAD_W + 32, 82}, 16, 0xffffff, 255);
    kit_fill(0, 66, PAD_W, 2, EDGE, 255);
    kit_texture(display_item("zuppi-icon256.png", 0)->t, (Rect){8, 6, 54, 54}, 255);
    kit_text(title, 76, subtitle ? 22 : 33, 26, 750, INK, ALIGN_LEFT);
    kit_text(subtitle, 76, 49, 16, 750, MUTED_INK, ALIGN_LEFT);
}

/* The four tabs and the cog never move or change meaning. */
static void navigation(const UI *u) {
    static const char *names[] = {"Library", "Queue", "Singers", "Audio"};
    static const Icon icons[] = {ICON_NOTE, ICON_QUEUE, ICON_PEOPLE, ICON_SPEAKER};
    const Party *p = &u->party;
    kit_round((Rect){-16, -16, PAD_W + 32, 82}, 16, 0xffffff, 255);
    kit_fill(0, 66, PAD_W, 2, EDGE, 255);
    kit_texture(display_item("zuppi-icon256.png", 0)->t, (Rect){6, 8, 54, 54}, 255);
    for (int i = 0; i < TAB_COUNT; i++) {
        bool on = !u->settings && p->tab == i;
        kit_button(nav_tab(i), names[i], 20, icons[i], on ? SKY : SKY_PALE, on ? 0xffffff : INK);
    }
    if (p->count) {
        char n[8];
        snprintf(n, sizeof n, "%d", p->count);
        Rect tab = nav_tab(TAB_QUEUE);
        kit_round((Rect){tab.x + tab.w - 30, tab.y - 4, 34, 24}, 12, CORAL, 255);
        kit_text(n, tab.x + tab.w - 13, tab.y + 8, 15, 30, 0xffffff, ALIGN_CENTRE);
    }
    kit_button(nav_cog(), NULL, 0, ICON_COG, u->settings ? SKY : SKY_PALE, u->settings ? 0xffffff : INK);
}

static void clock_text(char *out, size_t n, unsigned position, unsigned duration) {
    snprintf(out, n, "%u:%02u / %u:%02u", position / 60000, position / 1000 % 60, duration / 60000,
             duration / 1000 % 60);
}

static void now_playing(const UI *u, Screen state) {
    const Party *p = &u->party;
    const SongBrowser *b = u->library;
    bool live = is_live(state), results = state == RESULTS;
    const SongEntry *head = p->count ? b->songs + p->queue[0] : NULL;
    kit_round((Rect){-16, 395, PAD_W + 32, 110}, 20, EDGE, 255);
    kit_round((Rect){-16, 398, PAD_W + 32, 110}, 18, 0xffffff, 255);

    const Cast *cast = live || results ? &p->active : head ? &p->cast[0] : NULL;
    int people_shown = 0, ids[4], colours[4];
    if (live || results) {
        for (int i = 0; i < u->singers; i++) {
            ids[people_shown] = cast->name[u->game[i].owner];
            colours[people_shown++] = cast->color[u->game[i].owner];
        }
    } else if (cast) {
        for (int i = 0; i < 4; i++)
            if (cast->sources[i] >= 0) {
                ids[people_shown] = cast->name[i];
                colours[people_shown++] = cast->color[i];
            }
    }
    int text_x = 90;
    if (people_shown) {
        for (int i = 0; i < people_shown; i++)
            kit_face(ids[i], lane[colours[i]], 38 + i * 30, 438 + (state == SING ? bob(i, 5) : bob(i, 2)), 58);
        text_x = 78 + (people_shown - 1) * 30;
    } else {
        kit_round((Rect){10, 408, 62, 62}, 31, SKY_PALE, 255);
        kit_icon(ICON_NOTE, 41, 439, 34, SKY);
    }
    int room = bar_primary().x - text_x - 12;

    char title[300], line[320];
    const char *sub = line;
    unsigned sub_ink = MUTED_INK;
    line[0] = 0;
    if (live || results) {
        snprintf(title, sizeof title, "%s", u->game->song->title);
        char time[40];
        clock_text(time, sizeof time, u->position, u->duration);
        snprintf(line, sizeof line, "%s   %s",
                 tr(state == READY ? (u->ready_end ? "Get ready!" : "Check the microphones")
                    : state == PAUSE ? "Paused" : results ? "Great singing!" : "On stage"),
                 results ? u->game->song->artist : time);
    } else if (head) {
        snprintf(title, sizeof title, tr("Up next: %s"), head->title);
        snprintf(line, sizeof line, "%s", head->artist);
    } else {
        int pick = party_pick(p);
        snprintf(title, sizeof title, "%s", pick >= 0 ? b->songs[pick].title : tr("Pick a song"));
        snprintf(line, sizeof line, "%s", pick >= 0 ? b->songs[pick].artist : tr("Then sing your heart out"));
    }
    static char seen[sizeof p->status];
    static Uint32 since;
    if (strcmp(seen, p->status)) {
        memcpy(seen, p->status, sizeof seen);
        since = SDL_GetTicks();
    }
    if (*p->status && (strcmp(p->status, p->summary) || SDL_GetTicks() - since < 6000)) {
        sub = p->status;
        sub_ink = 0xc2571a;
    }
    kit_text(title, text_x, 421, 21, room, INK, ALIGN_LEFT);
    kit_text(sub, text_x, live && !*p->status ? 444 : 450, 15, room, sub_ink, ALIGN_LEFT);
    if (live)
        kit_bar((Rect){text_x, 458, room, 12}, u->duration ? (int)(1000ull * u->position / u->duration) : 0, SKY);

    const char *label = "Start";
    Icon icon = ICON_PLAY;
    unsigned colour = LEAF, ink = 0xffffff;
    if (state == SING) {
        label = "Pause";
        icon = ICON_PAUSE;
        colour = SUN;
        ink = INK;
    } else if (state == PAUSE)
        label = "Resume";
    else if (state == READY) {
        label = "Get ready";
        colour = GREY;
    } else if (results)
        label = "Next";
    else if (head && head->missing) {
        label = "Removed";
        colour = GREY;
    } else if (head && head->nas && !head->cached) {
        label = "Not on SD";
        colour = GREY;
    }
    kit_button(bar_primary(), label, 20, icon, colour, ink);
    kit_button(bar_skip(), "Skip", 18, ICON_SKIP, SKY_PALE, INK);
    if (live)
        kit_button(bar_stop(), "Stop", 18, ICON_STOP, CORAL, 0xffffff);
    else if (results)
        kit_button(bar_stop(), "Done", 18, ICON_CHECK, SKY_PALE, INK);
    else
        kit_button(bar_stop(), "Menu", 18, ICON_HOME, SKY_PALE, INK);
}

static const char *availability(const SongEntry *e, unsigned *colour) {
    *colour = SKY;
    if (e->missing) {
        *colour = CORAL;
        return "Removed";
    }
    if (!e->nas)
        return "";
    if (e->cached) {
        *colour = LEAF;
        return "On SD";
    }
    if (e->failed) {
        *colour = CORAL;
        return "Retry";
    }
    return "NAS";
}

static void song_list(const UI *u, bool queue) {
    const Party *p = &u->party;
    int cursor = queue ? p->cursor : p->selection, n = queue ? p->count : p->found;
    int base = cursor / LIST_ROWS * LIST_ROWS;
    for (int j = 0; j < LIST_ROWS && base + j < n; j++) {
        int i = base + j;
        const SongEntry *e = u->library->songs + (queue ? p->queue[i] : p->matches[i]);
        Rect r = list_row(j);
        bool on = i == cursor;
        kit_button(r, NULL, 0, NO_ICON, on ? 0xd6efff : WHITE_PANEL, INK);
        if (on)
            kit_round((Rect){r.x + 6, r.y + 9, 7, r.h - 18}, 3, SKY, 255);
        int x = r.x + 22;
        if (queue) {
            char number[16];
            snprintf(number, sizeof number, "%d", i + 1);
            kit_text(number, x + 10, r.y + 30, 22, 30, SKY, ALIGN_CENTRE);
            x += 32;
            const Cast *cast = &p->cast[i];
            for (int k = 0, shown = 0; k < 4; k++)
                if (cast->sources[k] >= 0) {
                    kit_face(cast->name[k], lane[cast->color[k]], x + 20 + shown * 26, r.y + 30, 42);
                    shown++;
                }
            x += 52 + (lineup_size(cast) - 1) * 26;
        }
        unsigned chip;
        const char *tag = availability(e, &chip);
        int right = r.x + r.w - (*tag ? 92 : 14);
        kit_text(e->title, x, r.y + 20, 20, right - x, INK, ALIGN_LEFT);
        char sub[260];
        snprintf(sub, sizeof sub, "%s", e->artist);
        if (queue) {
            const Cast *cast = &p->cast[i];
            sub[0] = 0;
            for (int k = 0; k < 4; k++)
                if (cast->players == 2 ? k < 2 : cast->sources[k] >= 0) {
                    size_t used = strlen(sub);
                    snprintf(sub + used, sizeof sub - used, "%s%s (%.*s)", used ? " / " : "",
                             tr(people[cast->name[k]].name), initial(tr(difficulty_name(cast->difficulty[k]))),
                             tr(difficulty_name(cast->difficulty[k])));
                }
        }
        kit_text(sub, x, r.y + 43, 15, right - x, MUTED_INK, ALIGN_LEFT);
        if (*tag) {
            kit_round((Rect){r.x + r.w - 82, r.y + 17, 72, 26}, 13, chip, 255);
            kit_text(tag, r.x + r.w - 46, r.y + 30, 14, 66, 0xffffff, ALIGN_CENTRE);
        }
    }
    if (!n) {
        Rect r = {8, 130, 498, 255};
        kit_panel(r, WHITE_PANEL);
        kit_icon(queue ? ICON_QUEUE : ICON_SEARCH, 257, 214, 70, EDGE);
        bool none = !queue && !u->library->count;
        kit_text(p->scan ? "Looking for songs..." : queue ? "The queue is empty" : none ? "No songs yet"
                 : "No songs match", 257, 280, 24, 470, INK, ALIGN_CENTRE);
        kit_text(queue ? "Add songs from the Library tab" : p->scan ? ""
                 : none ? "Settings: Songs and storage shows where to put them" : "Try another search", 257, 316, 17, 470,
                 MUTED_INK, ALIGN_CENTRE);
    }
    kit_button(list_up(), NULL, 0, ICON_UP, WHITE_PANEL, SKY);
    kit_button(list_down(), NULL, 0, ICON_DOWN, WHITE_PANEL, SKY);
}

/* Cover art slides in when the highlighted song changes. */
static void art(const UI *u, int id, int size, int y) {
    static int last = -1;
    static unsigned since;
    if (last != id) {
        last = id;
        since = tick;
    }
    int offset = 26 * (180 - (int)SDL_min(tick - since, 180u)) / 180;
    Rect panel = side_panel();
    Rect r = {panel.x + (panel.w - size) / 2 + offset, y, size, size};
    kit_round((Rect){r.x - 5, r.y - 5, r.w + 10, r.h + 10}, 12, EDGE, 255);
    Item *cover = display_cover(u->library->songs + id, id);
    kit_texture(cover ? cover->t : display_item("zuppi-icon256.png", 0)->t, r, 255);
}

static void keyboard(void) {
    static const char *commands[] = {"Clear", "Space", "Delete", "Done"};
    const char *keys = PAD_KEYS;
    for (int i = 0; i < KEY_COUNT; i++) {
        char key[2] = {keys[i], 0};
        kit_button(key_cap(i), key, 22, NO_ICON, WHITE_PANEL, INK);
    }
    for (int i = 0; i < 4; i++)
        kit_button(key_command(i), commands[i], 20, NO_ICON, i == 3 ? SKY : SKY_PALE, i == 3 ? 0xffffff : INK);
}

static void library(const UI *u, Screen state) {
    const Party *p = &u->party;
    Rect s = lib_search();
    kit_button(s, NULL, 0, NO_ICON, WHITE_PANEL, INK);
    kit_icon(ICON_SEARCH, s.x + 28, s.y + 23, 24, SKY);
    kit_text(*p->query ? p->query : "Search songs or artists", s.x + 52, s.y + 23, 19, s.w - 66,
             *p->query ? INK : MUTED_INK, ALIGN_LEFT);
    if (*p->query)
        kit_button(lib_clear(), NULL, 0, ICON_CROSS, SKY_PALE, INK);
    kit_button(lib_refresh(), NULL, 0, ICON_REFRESH, p->scan ? SKY : SKY_PALE, p->scan ? 0xffffff : INK);
    char text[80];
    if (p->scan)
        snprintf(text, sizeof text, "Refreshing songs...");
    else
        snprintf(text, sizeof text, tr(p->found == 1 ? "%d song" : "%d songs"), p->found);
    kit_text(text, 844, 90, 17, 290, INK, ALIGN_RIGHT);
    kit_text(p->network, 844, 112, 14, 290, MUTED_INK, ALIGN_RIGHT);

    if (p->keyboard) {
        keyboard();
        return;
    }
    song_list(u, false);
    kit_panel(side_panel(), WHITE_PANEL);
    int pick = party_pick(p);
    if (pick < 0)
        return;
    const SongEntry *e = u->library->songs + pick;
    art(u, pick, 138, 140);
    kit_text(e->title, 709, 295, 19, 256, INK, ALIGN_CENTRE);
    kit_text(e->artist, 709, 317, 15, 256, MUTED_INK, ALIGN_CENTRE);
    bool full = p->count == PARTY_LIMIT;
    kit_button(lib_add(), full ? "Queue full" : "Add to queue", 19, ICON_PLUS, full ? GREY : LEAF, 0xffffff);
    bool can_preview = !is_live(state) && state == BROWSE && u->preview;
    kit_button(lib_preview(), NULL, 0, u->preview_ms ? ICON_STOP : ICON_PLAY, SKY_PALE, can_preview ? SKY : GREY);
}

static void queue(const UI *u) {
    const Party *p = &u->party;
    char text[80];
    snprintf(text, sizeof text, tr(!p->count ? "Nothing queued yet" : p->count == 1 ? "Up next: %d song" : "Up next: %d songs"), p->count);
    kit_text(text, 16, 100, 22, 480, INK, ALIGN_LEFT);
    kit_text("Songs play from the top", 844, 100, 15, 300, MUTED_INK, ALIGN_RIGHT);
    song_list(u, true);
    kit_panel(side_panel(), WHITE_PANEL);
    if (!p->count) {
        kit_icon(ICON_NOTE, 709, 260, 90, EDGE);
        return;
    }
    int id = p->queue[p->cursor];
    art(u, id, 138, 142);
    kit_button(queue_edit(), "Edit singers", 18, ICON_PEOPLE, SKY, 0xffffff);
    kit_button(queue_up(), NULL, 0, ICON_UP, SKY_PALE, p->cursor > 0 ? INK : GREY);
    kit_button(queue_down(), NULL, 0, ICON_DOWN, SKY_PALE, p->cursor + 1 < p->count ? INK : GREY);
    kit_button(queue_drop(), NULL, 0, ICON_CROSS, CORAL, 0xffffff);
}

/* A labelled row of faces; returns the x after it. */
static int face_group(const char *heading, unsigned colour, const Cast *cast, int x) {
    Rect chip = {x, 82, 92, 28};
    kit_round(chip, 14, colour, 255);
    kit_text(heading, chip.x + 46, chip.y + 14, 14, 86, 0xffffff, ALIGN_CENTRE);
    x += 100;
    for (int i = 0; i < 4; i++)
        if (cast->sources[i] >= 0) {
            kit_face(cast->name[i], lane[cast->color[i]], x + 17, 96, 36);
            x += 40;
        }
    return x + 16;
}

static void meter(const UI *u, int row) {
    Rect r = singer_meter(row);
    int id = u->party.draft.sources[row];
    const AudioInput *in = id < 0 ? NULL : inputs + id;
    kit_button(r, NULL, 0, NO_ICON, WHITE_PANEL, INK);
    Rect bar = {r.x + 10, r.y + 25, r.w - 20, 7};
    char text[48];
    if (in && in->available) {
        /* The raw peak in dBFS. Sensitivity only moves the pitch gate marker. */
        int db = in->peak > 0 ? SDL_clamp((int)(20 * log10f(in->peak)), -72, 0) : -72;
        int gain = 1u << u->party.draft.sensitivity[row];
        int gate = (int)(20 * log10f(PITCH_THRESHOLD / gain));
        kit_bar(bar, (db + 72) * 1000 / 72, in->valid ? LEAF : SKY);
        kit_fill(bar.x + (gate + 72) * bar.w / 72, bar.y - 2, 3, bar.h + 4, SUN, 255);
        snprintf(text, sizeof text, tr("Gain %dx   %s"), gain, in->valid ? pitch_note_name(in->tone) : "");
    } else {
        kit_bar(bar, 0, SKY);
        snprintf(text, sizeof text, "%s", in ? "No signal" : "Mic off");
    }
    kit_text(text, r.x + r.w / 2, r.y + 11, 14, r.w - 16, MUTED_INK, ALIGN_CENTRE);
}

static void singers(const UI *u, Screen state) {
    const Party *p = &u->party;
    const Cast *draft = &p->draft;
    if (is_live(state)) {
        int x = face_group("ON STAGE", CORAL, &p->active, 12);
        if (p->count)
            face_group("UP NEXT", SKY, &p->cast[0], x);
    } else if (p->count)
        face_group("UP NEXT", SKY, &p->cast[0], 12);
    else {
        kit_text("Who's ready to sing?", 16, 90, 22, 600, INK, ALIGN_LEFT);
        kit_text("Tap a face to choose a Mii or guest", 16, 111, 14, 600, MUTED_INK, ALIGN_LEFT);
    }
    kit_button(singers_mode(), draft->players == 2 ? "Two turns" : "Sing together", 17, ICON_PEOPLE, SKY_PALE, INK);

    for (int i = 0; i < 4; i++) {
        Rect card = singer_card(i);
        int id = draft->sources[i], person = draft->name[i];
        unsigned colour = lane[draft->color[i]];
        kit_panel(card, WHITE_PANEL);
        kit_shaded(singer_colour(i), 16, colour, 255);
        char text[64];
        if (draft->players == 2 && i < 2)
            snprintf(text, sizeof text, tr("Player %d"), i + 1);
        else
            snprintf(text, sizeof text, tr("Singer %d"), i + 1);
        kit_text(text, card.x + 14, card.y + 20, 17, 120, 0xffffff, ALIGN_LEFT);
        kit_round((Rect){card.x + card.w - 36, card.y + 7, 26, 26}, 13, 0xffffff, 255);
        kit_icon(ICON_REFRESH, card.x + card.w - 23, card.y + 20, 20, colour);
        kit_face(person, colour, card.x + card.w / 2, 199 + (id >= 0 ? bob(i, 3) : 0), 68);
        kit_text(people[person].name, card.x + card.w / 2, 249, 19, card.w - 16, INK, ALIGN_CENTRE);
        kit_button(singer_level(i), difficulty_name(draft->difficulty[i]), 17, NO_ICON, SKY_PALE, INK);
        const char *mic = id < 0 ? "Mic off" : inputs[id].label;
        bool ok = id >= 0 && inputs[id].available;
        kit_button(singer_mic(i), mic, 15, ICON_MIC, ok ? SKY : WHITE_PANEL, ok ? 0xffffff : MUTED_INK);
        meter(u, i);
    }
}

/* Which singer a mixer card controls: the stage during a song, else the lineup. */
static bool mix_slot(const UI *u, Screen state, int i, const Cast **cast, int *row, int *id) {
    bool live = is_live(state);
    *cast = live ? &u->party.active : &u->party.draft;
    if (live && i >= u->singers)
        return false;
    *row = live ? u->game[i].owner : i;
    *id = live ? u->game[i].input : (*cast)->sources[i];
    return *id >= 0;
}

static void audio_detail(const UI *u, Screen state) {
    const Cast *cast;
    int row, id;
    if (!mix_slot(u, state, u->detail - 1, &cast, &row, &id))
        return;
    int bit = 1 << id;
    char text[80];
    kit_button(detail_back(), "Back", 19, ICON_BACK, SKY_PALE, INK);
    kit_face(cast->name[row], lane[cast->color[row]], 190, 101 + bob(row, 3), 58);
    kit_text(people[cast->name[row]].name, 230, 90, 24, 400, INK, ALIGN_LEFT);
    snprintf(text, sizeof text, "%s%s", tr(inputs[id].label), u->muted & bit ? tr("  (muted)") : "");
    kit_text(text, 230, 116, 15, 400, MUTED_INK, ALIGN_LEFT);

    Rect v = detail_volume();
    kit_panel(v, WHITE_PANEL);
    kit_text("Voice volume", v.x + v.w / 2, v.y + 24, 18, v.w - 20, MUTED_INK, ALIGN_CENTRE);
    snprintf(text, sizeof text, "%d%%", cast->gain[row]);
    kit_text(text, v.x + v.w / 2, v.y + 58, 32, v.w - 20, INK, ALIGN_CENTRE);
    kit_button(detail_down(), NULL, 0, ICON_MINUS, SKY, 0xffffff);
    kit_button(detail_up(), NULL, 0, ICON_PLUS, SKY, 0xffffff);
    kit_bar((Rect){v.x + 100, 255, 82, 12}, cast->gain[row] * 5, lane[cast->color[row]]);

    const char *names[] = {"Reverb", "Auto-Tune"};
    const char *notes[] = {"A roomy echo on this voice", "Nudges notes toward the tune"};
    for (int k = 0; k < 2; k++) {
        Rect r = k ? detail_tune() : detail_reverb();
        bool on = (k ? u->tune : u->reverb) & bit;
        kit_button(r, NULL, 0, NO_ICON, on ? LEAF : WHITE_PANEL, INK);
        kit_text(names[k], r.x + r.w / 2, r.y + 40, 26, r.w - 20, on ? 0xffffff : INK, ALIGN_CENTRE);
        kit_text(notes[k], r.x + r.w / 2, r.y + 74, 14, r.w - 24, on ? 0xffffff : MUTED_INK, ALIGN_CENTRE);
        Rect pill = {r.x + r.w / 2 - 54, r.y + 100, 108, 38};
        kit_round(pill, 19, on ? 0xffffff : GREY, 255);
        kit_text(on ? "On" : "Off", pill.x + 54, pill.y + 19, 19, 90, on ? LEAF : 0xffffff, ALIGN_CENTRE);
    }
    /* The space below is kept free for future vocal styles. */
}

static void audio(const UI *u, Screen state) {
    if (u->detail) {
        const Cast *cast;
        int row, id;
        if (mix_slot(u, state, u->detail - 1, &cast, &row, &id)) {
            audio_detail(u, state);
            return;
        }
    }
    const Party *p = &u->party;
    char text[80];
    kit_panel((Rect){8, 74, 420, 100}, WHITE_PANEL);
    kit_icon(ICON_NOTE, 34, 98, 24, SKY);
    kit_text("Music", 54, 98, 20, 200, INK, ALIGN_LEFT);
    snprintf(text, sizeof text, "%d%%", p->volume);
    kit_text(text, 414, 98, 22, 120, INK, ALIGN_RIGHT);
    kit_button(music_down(), NULL, 0, ICON_MINUS, SKY, 0xffffff);
    kit_button(music_up(), NULL, 0, ICON_PLUS, SKY, 0xffffff);
    kit_bar((Rect){106, 137, 224, 16}, p->volume * 10, SKY);

    kit_panel((Rect){434, 74, 412, 100}, WHITE_PANEL);
    kit_icon(ICON_MIC, 460, 98, 24, CORAL);
    kit_text("TV vocals", 480, 98, 20, 120, INK, ALIGN_LEFT);
    snprintf(text, sizeof text, "%d%%", u->master);
    kit_text(text, 672, 98, 22, 70, INK, ALIGN_RIGHT);
    kit_button(vocals_toggle(), u->master ? "Turn off" : "Turn on", 17, NO_ICON, u->master ? CORAL : LEAF, 0xffffff);
    kit_button(vocals_down(), NULL, 0, ICON_MINUS, SKY, 0xffffff);
    kit_button(vocals_up(), NULL, 0, ICON_PLUS, SKY, 0xffffff);
    kit_bar((Rect){528, 132, 224, 16}, u->master * 10, CORAL);
    kit_bar((Rect){528, 156, 224, 8}, (int)(u->monitor_peak * 1000ull / VOCAL_LIMIT), LEAF);

    for (int i = 0; i < 4; i++) {
        Rect card = audio_card(i);
        const Cast *cast;
        int row, id;
        bool used = mix_slot(u, state, i, &cast, &row, &id);
        kit_panel(card, used ? WHITE_PANEL : 0xeef5fb);
        int cx = card.x + card.w / 2;
        if (!used) {
            kit_icon(ICON_MIC, cx, 262, 54, EDGE);
            kit_text("No microphone", cx, 316, 16, card.w - 16, MUTED_INK, ALIGN_CENTRE);
            continue;
        }
        int bit = 1 << id;
        bool muted = u->muted & bit;
        kit_face(cast->name[row], muted ? GREY : lane[cast->color[row]], cx, 219 + (muted ? 0 : bob(i, 3)), 62);
        kit_text(people[cast->name[row]].name, cx, 264, 18, card.w - 16, INK, ALIGN_CENTRE);
        kit_button(audio_down(i), NULL, 0, ICON_MINUS, SKY_PALE, INK);
        kit_button(audio_up(i), NULL, 0, ICON_PLUS, SKY_PALE, INK);
        snprintf(text, sizeof text, "%d%%", cast->gain[row]);
        kit_text(text, cx, 305, 21, 70, muted ? MUTED_INK : INK, ALIGN_CENTRE);
        kit_button(audio_mute(i), muted ? "Unmute" : "Mute", 16, NO_ICON, muted ? CORAL : SKY_PALE,
                   muted ? 0xffffff : INK);
        bool effects = (u->reverb | u->tune) & bit;
        kit_button(audio_more(i), "Effects", 16, NO_ICON, effects ? LEAF : SKY, 0xffffff);
    }
}

static void setting_toggle(int row, const char *name, bool on, bool focus) {
    Rect r = setting_row(row);
    kit_button(r, NULL, 0, NO_ICON, focus ? 0xd6efff : WHITE_PANEL, INK);
    kit_text(name, r.x + 18, r.y + 24, 20, 280, INK, ALIGN_LEFT);
    Rect pill = {r.x + r.w - 92, r.y + 8, 78, 32};
    kit_round(pill, 16, on ? LEAF : GREY, 255);
    kit_round((Rect){pill.x + (on ? 49 : 3), pill.y + 3, 26, 26}, 13, 0xffffff, 255);
    kit_text(on ? "On" : "Off", pill.x + (on ? 24 : 54), pill.y + 16, 14, 40, 0xffffff, ALIGN_CENTRE);
}

static void setting_action(const UI *u, int row, const char *name, Icon icon, unsigned colour, unsigned ink) {
    Rect r = setting_row(row);
    if (u->row == row)
        kit_round((Rect){r.x - 4, r.y - 4, r.w + 8, r.h + 10}, 18, SUN, 255);
    kit_button(r, name, 17, icon, colour, ink);
}

static void settings(const UI *u, Screen state) {
    const Party *p = &u->party;
    bool live = is_live(state);
    for (int i = SET_PREVIEW; i <= SET_LABELS; i++)
        if (u->row == i) {
            Rect r = setting_row(i);
            kit_round((Rect){r.x - 4, r.y - 3, r.w + 8, r.h + 8}, 18, SUN, 255);
        }
    setting_toggle(SET_PREVIEW, "Song previews", u->preview, u->row == SET_PREVIEW);
    setting_toggle(SET_VIDEO, live ? "Video on the next song" : "Background video", u->video, u->row == SET_VIDEO);
    setting_toggle(SET_LABELS, "Note labels on TV", u->guide, u->row == SET_LABELS);

    char text[160];
    kit_panel((Rect){432, 76, 414, 124}, WHITE_PANEL);
    kit_text("Song library", 448, 100, 19, 250, INK, ALIGN_LEFT);
    snprintf(text, sizeof text, tr("%d songs   %s"), u->library->count, tr(*p->network ? p->network : "SD card"));
    if (*u->party.status && !strcmp(u->party.status, u->party.summary))
        snprintf(text, sizeof text, tr("%d songs   %s"), u->library->count, u->party.status);
    kit_text(text, 448, 126, 15, 380, MUTED_INK, ALIGN_LEFT);
    setting_action(u, SET_REFRESH, p->scan ? "Refreshing..." : "Refresh catalogue", ICON_REFRESH, SKY, 0xffffff);

    kit_panel((Rect){8, 238, 416, 150}, WHITE_PANEL);
    kit_text("Microphones", 24, 262, 19, 240, INK, ALIGN_LEFT);
    bool can_scan = !live && state != RESULTS;
    setting_action(u, SET_MICS, "Find mics", ICON_SEARCH, can_scan ? SKY : GREY, 0xffffff);
    for (int i = 0, shown = 0; i < INPUTS && shown < 5; i++) {
        if (!inputs[i].rate && !inputs[i].available)
            continue;
        int y = 296 + shown++ * 18;
        kit_round((Rect){24, y - 5, 10, 10}, 5, inputs[i].available ? LEAF : GREY, 255);
        kit_text(inputs[i].label, 42, y, 14, 250, INK, ALIGN_LEFT);
        snprintf(text, sizeof text, "%u kHz", (unsigned)inputs[i].rate / 1000);
        kit_text(text, 408, y, 14, 90, MUTED_INK, ALIGN_RIGHT);
    }

    kit_panel((Rect){432, 206, 414, 124}, WHITE_PANEL);
    kit_text("Setup", 448, 224, 19, 190, INK, ALIGN_LEFT);
    kit_text(ZUPPI_NAME " " ZUPPI_VERSION, 830, 224, 14, 200, MUTED_INK, ALIGN_RIGHT);
    setting_action(u, SET_STORAGE, "Songs and storage", ICON_SEARCH, SKY, 0xffffff);
    setting_action(u, SET_GUIDE, "Guide and language", ICON_PEOPLE, SKY, 0xffffff);
    snprintf(text, sizeof text, tr("Miis %d    Audio: late %u, starved %u"), people_count - GUESTS, u->late,
             u->starved);
    kit_text(text, 448, 296, 13, 388, MUTED_INK, ALIGN_LEFT);
    kit_text("Buttons: ZL/ZR tabs, X add, Y preview", 448, 316, 13, 388, MUTED_INK, ALIGN_LEFT);

    setting_action(u, SET_MENU, "Main menu", ICON_HOME, SKY_PALE, state == BROWSE ? INK : GREY);
    setting_action(u, SET_DONE, "Done", ICON_CHECK, LEAF, 0xffffff);
}

static void home(const UI *u) {
    static const char *titles[] = {"Sing", "Party", "Options", "Exit"};
    static const char *notes[] = {"Pick a song and go", "Take turns, compare", "Settings and mics", "Back to Wii U"};
    static const Icon icons[] = {ICON_NOTE, ICON_PEOPLE, ICON_COG, ICON_EXIT};
    static const unsigned colours[] = {0x2bb3f0, 0xff5d7e, 0x3fcf74, 0xffa52e};
    kit_texture(display_item("zuppi-icon256.png", 0)->t, (Rect){190, 40 + bob(0, 5), 132, 132}, 255);
    kit_text(ZUPPI_NAME, 340, 90, 46, 500, INK, ALIGN_LEFT);
    kit_text("Family karaoke", 344, 138, 24, 420, SKY, ALIGN_LEFT);
    for (int i = 0; i < 4; i++) {
        Rect r = home_tile(i);
        bool on = i == u->menu;
        if (on) {
            r.y -= 6 + bob(0, 3);
            kit_round((Rect){r.x - 6, r.y - 6, r.w + 12, r.h + 14}, 30, SUN, 255);
        }
        kit_button(r, NULL, 0, NO_ICON, WHITE_PANEL, INK);
        kit_round((Rect){r.x + 45, r.y + 18, 110, 110}, 55, colours[i], 255);
        kit_icon(icons[i], r.x + r.w / 2, r.y + 73, 60, 0xffffff);
        kit_text(titles[i], r.x + r.w / 2, r.y + 150, 28, r.w - 16, INK, ALIGN_CENTRE);
        kit_text(notes[i], r.x + r.w / 2, r.y + 178, 14, r.w - 16, MUTED_INK, ALIGN_CENTRE);
    }
    kit_text("Touch a tile, or use Left / Right and A", 427, 440, 17, 600, MUTED_INK, ALIGN_CENTRE);
}

static void who(const UI *u) {
    const Party *p = &u->party;
    const Cast *c = &p->proposal;
    const SongEntry *song = &u->library->songs[p->edit_song];
    int n = lineup_size(c), limit = lineup_limit();
    bool guests = p->edit_page < 0;
    char text[320];
    snprintf(text, sizeof text, "%s  -  %s", song->title, song->artist);
    title_strip("Who's singing?", text);
    snprintf(text, sizeof text, tr("%d of %d"), n, limit);
    kit_text(text, 840, 33, 20, 100, SKY, ALIGN_RIGHT);

    snprintf(text, sizeof text, tr("Miis (%d)"), people_count - GUESTS);
    kit_button(who_miis(), text, 18, NO_ICON, guests ? SKY_PALE : SKY, guests ? INK : 0xffffff);
    kit_button(who_guests(), "Guests", 18, NO_ICON, guests ? SKY : SKY_PALE, guests ? 0xffffff : INK);
    if (!guests && people_count > GUESTS + 8)
        kit_button(who_more(), (p->edit_page + 1) * 8 < people_count - GUESTS ? "More" : "Back", 16, NO_ICON, SKY_PALE, INK);
    kit_text("Difficulty", 596, 96, 15, 104, MUTED_INK, ALIGN_CENTRE);
    kit_text("Microphone", 720, 96, 15, 130, MUTED_INK, ALIGN_CENTRE);

    for (int k = 0; k < 8; k++) {
        int person = guests ? k : GUESTS + p->edit_page * 8 + k;
        if (person >= people_count)
            break;
        int row = lineup_person(c, person);
        Rect r = who_person(k);
        kit_button(r, NULL, 0, NO_ICON, row >= 0 ? 0xd9f6e4 : WHITE_PANEL, INK);
        unsigned colour = row >= 0 ? lane[c->color[row]] : SKY_PALE;
        kit_face(person, colour, r.x + 33, r.y + 32 + (row >= 0 ? bob(row, 2) : 0), 52);
        kit_text(people[person].name, r.x + 66, r.y + 21, 18, r.w - 72, INK, ALIGN_LEFT);
        if (row >= 0)
            snprintf(text, sizeof text, tr("Singer %d"), row + 1);
        else
            strcpy(text, n < limit ? "Tap to add" : "Full");
        kit_text(text, r.x + 66, r.y + 45, 14, r.w - 72, row >= 0 ? LEAF : MUTED_INK, ALIGN_LEFT);
    }
    for (int i = 0; i < 4; i++) {
        Rect r = who_slot(i);
        if (i >= n) {
            kit_round(r, 16, 0xffffff, 150);
            kit_text(i < limit ? "Choose a singer on the left" : "No microphone available", r.x + r.w / 2, r.y + 32,
                     17, r.w - 20, MUTED_INK, ALIGN_CENTRE);
            continue;
        }
        kit_panel(r, WHITE_PANEL);
        kit_round((Rect){r.x + 8, r.y + 10, 8, r.h - 20}, 4, lane[c->color[i]], 255);
        kit_text(people[c->name[i]].name, r.x + 28, r.y + 32, 21, 142, INK, ALIGN_LEFT);
        kit_button(who_level(i), difficulty_name(c->difficulty[i]), 17, NO_ICON, SKY_PALE, INK);
        int id = c->sources[i];
        const AudioInput *in = &inputs[id];
        bool ok = in->available && in->frames && c->handles[i] == in->handle && c->channels[i] == in->channel;
        char shortname[sizeof in->label];
        snprintf(shortname, sizeof shortname, "%s", in->label);
        if (!strncmp(in->label, "Microphone ", 11))
            snprintf(shortname, sizeof shortname, "Mic %s", in->label + 11);
        kit_button(who_mic(i), ok ? shortname : "Reconnect", 14, ICON_MIC, ok ? SKY : CORAL, 0xffffff);
        kit_button(who_remove(i), NULL, 0, ICON_CROSS, CORAL, 0xffffff);
    }
    bool valid = !song->missing && cast_ready(c);
    const char *help = song->missing ? "This song was removed"
                       : !limit ? "Connect a microphone"
                       : !n ? "Tap a Mii or guest to begin"
                       : !valid ? "Tap a mic to reassign"
                                : "Tap difficulty or mic to change";
    kit_button(who_cancel(), "Cancel", 20, ICON_BACK, SKY_PALE, INK);
    kit_text(help, 397, 440, 16, 370, MUTED_INK, ALIGN_CENTRE);
    kit_button(who_confirm(), p->editing > 0 ? "Save changes" : "Add to queue", 20, ICON_CHECK,
               valid ? LEAF : GREY, 0xffffff);
}

static void picker(const UI *u) {
    const Cast *cast = &u->party.draft;
    int row = u->picker - 1;
    char text[128];
    snprintf(text, sizeof text, tr("Choose singer %d"), row + 1);
    title_strip(text, NULL);
    kit_text(people[cast->name[row]].name, 840, 33, 20, 250, SKY, ALIGN_RIGHT);
    int miis = people_count - GUESTS, pages = SDL_max(1, (miis + PICK_CELLS - 1) / PICK_CELLS);
    if (pages > 1)
        snprintf(text, sizeof text, tr("Console Miis (%d)  -  %d/%d"), miis, u->mii_page + 1, pages);
    else
        snprintf(text, sizeof text, tr("Console Miis (%d)"), miis);
    kit_button(pick_miis(), text, 18, NO_ICON, u->guest_page ? SKY_PALE : SKY, u->guest_page ? INK : 0xffffff);
    kit_button(pick_guests(), "Guests", 18, NO_ICON, u->guest_page ? SKY : SKY_PALE, u->guest_page ? 0xffffff : INK);
    kit_button(pick_cancel(), "Cancel", 18, ICON_BACK, SKY_PALE, INK);
    int base = u->guest_page ? 0 : GUESTS + u->mii_page * PICK_CELLS;
    int count = u->guest_page ? GUESTS : SDL_min(PICK_CELLS, people_count - base);
    if (count <= 0)
        kit_text("No console Miis found. Choose Guests.", 427, 260, 22, 800, INK, ALIGN_CENTRE);
    for (int k = 0; k < count; k++) {
        int n = base + k;
        int owner = -1;
        for (int i = 0; i < 4; i++)
            if (cast->name[i] == n)
                owner = i;
        Rect r = pick_cell(k);
        kit_button(r, NULL, 0, NO_ICON, owner == row ? 0xd9f6e4 : WHITE_PANEL, INK);
        kit_face(n, owner >= 0 ? lane[cast->color[owner]] : SKY_PALE, r.x + 40, r.y + 35, 58);
        kit_text(people[n].name, r.x + 80, r.y + 23, 20, r.w - 90, INK, ALIGN_LEFT);
        if (owner < 0)
            strcpy(text, "Select");
        else if (owner == row)
            strcpy(text, "Selected");
        else
            snprintf(text, sizeof text, tr("Swap with singer %d"), owner + 1);
        kit_text(text, r.x + 80, r.y + 49, 14, r.w - 90, MUTED_INK, ALIGN_LEFT);
    }
    kit_text("Tap a name or face to choose", 427, 448, 17, 600, MUTED_INK, ALIGN_CENTRE);
}

static void parts(const UI *u) {
    title_strip("Choose your duet parts", u->duet->title);
    for (int i = 0; i < MAX_SINGERS; i++) {
        Rect a = part_button(i, 0);
        const Cast *cast = &u->party.active;
        unsigned colour = lane[cast->color[i]];
        kit_panel((Rect){8, a.y, 284, a.h}, WHITE_PANEL);
        kit_face(cast->name[i], colour, 44, a.y + 33, 54);
        kit_text(people[cast->name[i]].name, 80, a.y + 33, 21, 200, INK, ALIGN_LEFT);
        if (cast->sources[i] < 0) {
            kit_text("Not singing", 573, a.y + 33, 18, 300, MUTED_INK, ALIGN_CENTRE);
            continue;
        }
        for (int k = 0; k < 2; k++)
            kit_button(part_button(i, k), k ? u->duet->second->part : u->duet->part, 21,
                       u->part[i] == k ? ICON_CHECK : NO_ICON, u->part[i] == k ? colour : WHITE_PANEL,
                       u->part[i] == k ? 0xffffff : INK);
    }
    kit_button(parts_back(), "Back", 20, ICON_BACK, SKY_PALE, INK);
    kit_button(parts_start(), "Start duet", 20, ICON_PLAY, LEAF, 0xffffff);
}

static void message(const UI *u) {
    kit_panel((Rect){97, 110, 660, 270}, WHITE_PANEL);
    kit_texture(display_item("zuppi-icon256.png", 0)->t, (Rect){367, 138 + bob(0, 5), 120, 120}, 255);
    kit_text(u->message, 427, 315, 22, 620, INK, ALIGN_CENTRE);
}

void pad_draw(SDL_Renderer *renderer, Screen page, const UI *u) {
    tick = SDL_GetTicks();
    kit_begin(renderer, tick);
    kit_press(u->press_x, u->press_y, u->press_at);
    background();
    const Party *p = &u->party;
    if (setup_active())
        setup_draw(u);
    else if (p->editing && page != PARTS && page != MESSAGE)
        who(u);
    else if (u->picker)
        picker(u);
    else if (page == PARTS)
        parts(u);
    else if (page == HOME)
        home(u);
    else if (page == MESSAGE)
        message(u);
    else {
        navigation(u);
        if (u->settings)
            settings(u, page);
        else if (p->tab == TAB_LIBRARY)
            library(u, page);
        else if (p->tab == TAB_QUEUE)
            queue(u);
        else if (p->tab == TAB_SINGERS)
            singers(u, page);
        else
            audio(u, page);
        now_playing(u, page);
    }
}

void pad_shutdown(void) { kit_shutdown(); }
