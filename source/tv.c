// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* The TV screens, on a 1066x600 canvas, in the GamePad's visual language:
   white panels on sky blue between songs, dark glass over the video while
   singing. Presentation only: nothing here feeds back into the game. */
#include "install.h"
#include "lang.h"
#include "setup.h"
#include "levels.h"
#include "display.h"
#include "pad_kit.h"
#include "pitch.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define W 1066
#define H 600
#define NIGHT 0x061a38
#define ICE 0xbdeaff
#define GOLD 0xffdc50

static const unsigned lane[] = {0x2bb3f0, 0xff5d7e, 0x3fcf74, 0xffa52e, 0xb97cf5, 0xf2c511};
static const char *ratings[] = {"Tone deaf",   "Amateur",     "Wannabe",   "Hopeful",
                                "Rising star", "Lead singer", "Superstar", "Megastar"};
static const char *phrases[] = {"", "Miss", "Poor", "Good!", "Excellent!"};
static const unsigned phrase_ink[] = {0, 0xee5a6f, 0xf08a24, 0x17a96b, 0xe0a100};

static SDL_Renderer *out;
static unsigned tick, age;
static int streak[MAX_SINGERS];

static float ease(unsigned after, unsigned length) {
    if (age <= after)
        return 0;
    float t = age - after >= length ? 1.f : (age - after) / (float)length;
    return 1 - (1 - t) * (1 - t) * (1 - t);
}
static int bob(int phase, int height) { return (int)(height * sinf(tick * .0042f + phase * 1.7f)); }
static unsigned lighten(unsigned c, int percent) {
    unsigned r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    r += (255 - r) * percent / 100;
    g += (255 - g) * percent / 100;
    b += (255 - b) * percent / 100;
    return r << 16 | g << 8 | b;
}
static unsigned shade(unsigned c, int percent) {
    return (c >> 16 & 255) * percent / 100 << 16 | (c >> 8 & 255) * percent / 100 << 8 | (c & 255) * percent / 100;
}
static void texture(const char *key, int x, int y, int w, int h, unsigned colour, int alpha) {
    Item *p = display_item(key, 0);
    if (!p->t || w <= 0 || h <= 0)
        return;
    SDL_Rect d = {x, y, w, h};
    SDL_SetTextureBlendMode(p->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(p->t, colour >> 16, colour >> 8, colour);
    SDL_SetTextureAlphaMod(p->t, alpha);
    SDL_RenderCopy(out, p->t, NULL, &d);
}
/* Scaled text for pops and count-ups; kit_text covers everything static. */
static void pop_text(const char *s, int cx, int cy, int size, float scale, unsigned colour, int alpha) {
    Item *p = display_item(tr(s), size);
    if (!p->t)
        return;
    int w = (int)(p->w * scale), h = (int)(p->h * scale);
    SDL_Rect d = {cx - w / 2, cy - h / 2, w, h};
    SDL_SetTextureBlendMode(p->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(p->t, colour >> 16, colour >> 8, colour);
    SDL_SetTextureAlphaMod(p->t, alpha);
    SDL_RenderCopy(out, p->t, NULL, &d);
}
/* Scores are never cut short: they shrink to fit instead. */
static void number(const char *s, int cx, int cy, int size, int max, unsigned colour) {
    Item *p = display_item(tr(s), size);
    pop_text(s, cx, cy, size, p->w > max ? max / (float)p->w : 1, colour, 255);
}
static void shadow_text(const char *s, int x, int cy, int size, int max, unsigned colour, int align) {
    kit_text(s, x + 1, cy + 2, size, max, 0x02101f, align);
    kit_text(s, x, cy, size, max, colour, align);
}
static void star(int cx, int cy, int size, unsigned frame) {
    Item *p = display_item("[effect]goldenNoteStar.png", 0);
    if (!p->t)
        return;
    SDL_Rect src = {(int)(frame % 16) * 64, 0, 64, 64}, dst = {cx - size / 2, cy - size / 2, size, size};
    SDL_SetTextureBlendMode(p->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(p->t, 255, 255, 255);
    SDL_SetTextureAlphaMod(p->t, 255);
    SDL_RenderCopy(out, p->t, &src, &dst);
}

/* A Mii on a disc of the singer's colour, able to tilt as it dances. */
static void mii_mood(int person, int mood, unsigned colour, int cx, int cy, int size, double angle) {
    kit_round((Rect){cx - size / 2, cy - size / 2, size, size}, size / 2, colour, 255);
    Item *face = display_mood(person, mood);
    int inner = size * 9 / 10;
    if (!face->t) {
        kit_icon(ICON_FACE, cx, cy, inner, INK);
        return;
    }
    SDL_Rect d = {cx - inner / 2, cy - inner / 2, inner, inner};
    SDL_SetTextureBlendMode(face->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(face->t, 255, 255, 255);
    SDL_SetTextureAlphaMod(face->t, 255);
    SDL_RenderCopyEx(out, face->t, NULL, &d, angle, NULL, SDL_FLIP_NONE);
}

static void mii(int person, unsigned colour, int cx, int cy, int size, double angle) {
    mii_mood(person, FACE_NORMAL, colour, cx, cy, size, angle);
}

/* ---- Between songs ---- */
static void sky(void) {
    for (int y = 0; y < H; y += 10) {
        int t = y * 255 / H;
        kit_fill(0, y, W, 10, (unsigned)((255 - t * 62 / 255) << 16 | (255 - t * 22 / 255) << 8 | 255), 255);
    }
    static const int bubbles[][3] = {{80, 480, 190}, {880, 100, 260}, {420, 330, 120}, {990, 430, 150}, {230, 60, 90}};
    for (int i = 0; i < 5; i++) {
        int size = bubbles[i][2];
        kit_round((Rect){bubbles[i][0] - size / 2 + (int)(18 * sinf(tick * .0004f + i)),
                         bubbles[i][1] - size / 2 + (int)(14 * cosf(tick * .0005f + i * 2)), size, size},
                  size / 2, 0xffffff, 105);
    }
}
static void brand(int cx, int cy, int icon, int size) {
    Item *name = display_item(ZUPPI_NAME, size);
    int w = icon + 20 + name->w, x = cx - w / 2;
    texture("zuppi-icon256.png", x, cy - icon / 2 + bob(0, 4), icon, icon, 0xffffff, 255);
    kit_text(ZUPPI_NAME, x + icon + 20, cy, size, 700, INK, ALIGN_LEFT);
}
static void header(const char *title, const char *note) {
    kit_round((Rect){-16, -16, W + 32, 90}, 16, 0xffffff, 255);
    kit_fill(0, 74, W, 3, EDGE, 255);
    texture("zuppi-icon256.png", 20, 8, 60, 60, 0xffffff, 255);
    kit_text(title, 96, 38, 34, 620, INK, ALIGN_LEFT);
    kit_text(note, W - 24, 38, 22, 320, MUTED_INK, ALIGN_RIGHT);
}
/* The family, waiting along the bottom of the screen. */
static void crowd(int cy, int size) {
    int n = SDL_min(people_count - GUESTS, 7);
    for (int i = 0; i < n; i++) {
        int x = W / 2 + (2 * i - (n - 1)) * (size + 26) / 2;
        int hop = (int)(9 * fabsf(sinf(tick * .0031f + i * 1.3f)));
        mii(GUESTS + i, lane[i % 4], x, cy - hop, size, 6 * sinf(tick * .0026f + i));
        kit_text(people[GUESTS + i].name, x, cy + size / 2 + 14, 17, size + 20, INK, ALIGN_CENTRE);
    }
}

static const char *queue_state(const SongEntry *e) {
    return e->missing ? "Unavailable" : e->nas && !e->cached ? "Waiting for SD" : NULL;
}
static int cast_faces(const Cast *c, int x, int cy, int size) {
    for (int i = 0; i < 4; i++)
        if (c->sources[i] >= 0) {
            mii(c->name[i], lane[c->color[i]], x + size / 2, cy, size, 0);
            x += size * 4 / 5;
        }
    return x + size / 5;
}
static void queue_list(const UI *u, Rect r, int first, int rows) {
    const Party *p = &u->party;
    kit_panel(r, WHITE_PANEL);
    kit_text("Up next", r.x + 22, r.y + 26, 24, 200, SKY, ALIGN_LEFT);
    char text[64];
    if (p->count > first + rows) {
        snprintf(text, sizeof text, tr("+%d more"), p->count - first - rows);
        kit_text(text, r.x + r.w - 22, r.y + 26, 19, 160, MUTED_INK, ALIGN_RIGHT);
    }
    if (p->count <= first) {
        kit_text("Nothing else queued", r.x + r.w / 2, r.y + r.h / 2, 24, r.w - 40, INK, ALIGN_CENTRE);
        kit_text("Add songs on the GamePad", r.x + r.w / 2, r.y + r.h / 2 + 34, 19, r.w - 40, MUTED_INK,
                 ALIGN_CENTRE);
        return;
    }
    for (int i = first; i < p->count && i < first + rows; i++) {
        const SongEntry *e = u->library->songs + p->queue[i];
        int y = r.y + 48 + (i - first) * 62;
        kit_round((Rect){r.x + 12, y, r.w - 24, 56}, 14, SKY_PALE, 255);
        snprintf(text, sizeof text, "%d", i + 1);
        kit_text(text, r.x + 34, y + 28, 24, 40, SKY, ALIGN_CENTRE);
        int x = cast_faces(p->cast + i, r.x + 58, y + 28, 44) + 6;
        const char *state = queue_state(e);
        kit_text(e->title, x, y + 17, 22, r.x + r.w - 26 - x, INK, ALIGN_LEFT);
        kit_text(state ? state : e->artist, x, y + 42, 16, r.x + r.w - 26 - x, state ? CORAL : MUTED_INK,
                 ALIGN_LEFT);
    }
}

static void home(const UI *u) {
    static const char *names[] = {"Sing", "Party", "Options", "Exit"};
    static const char *notes[] = {"Pick a song and go", "Take turns, compare", "Settings and mics", "Back to Wii U"};
    static const Icon icons[] = {ICON_NOTE, ICON_PEOPLE, ICON_COG, ICON_EXIT};
    sky();
    brand(W / 2, 96, 132, 76);
    for (int i = 0; i < 4; i++) {
        float in = ease(i * 70, 360);
        bool on = u->menu == i;
        Rect r = {61 + i * 241, 196 + (int)((1 - in) * 60) - (on ? 12 + bob(0, 3) : 0), 221, 228};
        if (on)
            kit_round((Rect){r.x - 7, r.y - 7, r.w + 14, r.h + 14}, 24, SUN, 255);
        kit_panel(r, WHITE_PANEL);
        kit_round((Rect){r.x + 55, r.y + 22, 112, 112}, 56, lane[i], 255);
        kit_icon(icons[i], r.x + 111, r.y + 78, 68, 0xffffff);
        kit_text(names[i], r.x + 111, r.y + 166, 40, 200, INK, ALIGN_CENTRE);
        kit_text(notes[i], r.x + 111, r.y + 204, 18, 205, MUTED_INK, ALIGN_CENTRE);
    }
    crowd(492, 76);
    kit_text("Choose on the GamePad", W / 2, 580, 20, 600, MUTED_INK, ALIGN_CENTRE);
}

/* The chosen song, large, with whoever is up next beside it. */
static void choose(const UI *u) {
    const Party *p = &u->party;
    int id = party_pick(p);
    const SongEntry *song = u->library->songs + id;
    static int previous = -1;
    static unsigned since;
    if (id != previous) {
        previous = id;
        since = tick;
    }
    float phase = 1.f - SDL_min(tick - since, 240u) / 240.f;
    int slide = (int)(30 * phase * phase);
    char text[64];
    sky();
    snprintf(text, sizeof text, tr("%d songs"), p->found);
    header("Choose your song", text);

    Rect art = {40, 100 + slide, 390, 390};
    kit_panel(art, WHITE_PANEL);
    Item *cover = display_stage_cover(id);
    if (cover)
        kit_texture(cover->t, (Rect){art.x + 15, art.y + 15, 360, 360}, 255);
    else
        texture("zuppi-icon256.png", art.x + 15, art.y + 15, 360, 360, 0xffffff, 255);

    kit_text(song->title, 460, 130, 46, 576, INK, ALIGN_LEFT);
    kit_text(song->artist, 460, 180, 28, 576, MUTED_INK, ALIGN_LEFT);
    queue_list(u, (Rect){460, 218, 576, 250}, 0, 3);

    for (int d = -1; d <= 1; d += 2) {
        int index = p->selection + d;
        if (index < 0 || index >= p->found)
            continue;
        const SongEntry *side = u->library->songs + p->matches[index];
        Rect chip = {d < 0 ? 40 : 543, 504, 483, 76};
        kit_round(chip, 20, 0xffffff, 215);
        kit_icon(d < 0 ? ICON_UP : ICON_DOWN, chip.x + 30, chip.y + 38, 30, SKY);
        kit_text(side->title, chip.x + 56, chip.y + 26, 24, 405, INK, ALIGN_LEFT);
        kit_text(side->artist, chip.x + 56, chip.y + 55, 19, 405, MUTED_INK, ALIGN_LEFT);
    }
}

/* The library is out of view: show who is coming up, or invite everyone in. */
static void waiting(const UI *u) {
    const Party *p = &u->party;
    sky();
    if (!p->count) {
        brand(W / 2, 180, 170, 92);
        kit_text("Choose a song on the GamePad", W / 2, 330, 32, 900, INK, ALIGN_CENTRE);
        crowd(450, 100);
        return;
    }
    const SongEntry *e = u->library->songs + p->queue[0];
    const Cast *c = p->cast;
    header("Coming up", queue_state(e) ? queue_state(e) : "Start on the GamePad");
    kit_text(e->title, W / 2, 122, 48, 980, INK, ALIGN_CENTRE);
    kit_text(e->artist, W / 2, 170, 28, 980, MUTED_INK, ALIGN_CENTRE);
    int n = 0, at = 0;
    for (int i = 0; i < 4; i++)
        n += c->sources[i] >= 0;
    for (int i = 0; i < 4; i++)
        if (c->sources[i] >= 0) {
            int x = W / 2 + (2 * at++ - (n - 1)) * 85;
            mii(c->name[i], lane[c->color[i]], x, 262 + bob(i, 7), 120, bob(i + 2, 5));
            kit_text(people[c->name[i]].name, x, 342, 24, 160, INK, ALIGN_CENTRE);
        }
    queue_list(u, (Rect){183, 372, 700, 214}, 1, 2);
}

/* Two lines when a long error will not fit on one. */
static void wrapped(const char *s, int cy, int size, int max) {
    s = tr(s);
    Item *whole = display_item(s, size);
    size_t len = strlen(s), cut = len / 2;
    if (whole->w <= max || len >= 256) {
        kit_text(s, W / 2, cy, size, max, INK, ALIGN_CENTRE);
        return;
    }
    while (cut && s[cut] != ' ')
        cut--;
    /* Text without spaces breaks between characters. */
    if (!cut)
        for (cut = len / 2; cut && (s[cut] & 0xc0) == 0x80;)
            cut--;
    char first[256];
    snprintf(first, sizeof first, "%.*s", (int)cut, s);
    kit_text(first, W / 2, cy - 18, size, max, INK, ALIGN_CENTRE);
    kit_text(s + cut + (s[cut] == ' '), W / 2, cy + 18, size, max, INK, ALIGN_CENTRE);
}
static void message(const UI *u, Screen page) {
    sky();
    Rect card = {153, 90, 760, 420};
    kit_panel(card, WHITE_PANEL);
    texture("zuppi-icon256.png", 443, 130 + bob(0, 8), 180, 180, 0xffffff, 255);
    if (page == PARTS) {
        kit_text(u->duet->title, W / 2, 358, 40, 700, INK, ALIGN_CENTRE);
        kit_text("Choose duet parts on the GamePad", W / 2, 408, 26, 700, MUTED_INK, ALIGN_CENTRE);
    } else
        wrapped(u->message, 374, 30, 700);
    for (int i = 0; i < 3; i++)
        kit_round((Rect){503 + i * 24, 456 - (int)(8 * fabsf(sinf(tick * .005f - i * .7f))), 14, 14}, 7, lane[i], 255);
}

static void countdown(const UI *u) {
    const Cast *cast = &u->party.active;
    const Song *song = u->game->song;
    int ms = u->ready_end ? SDL_clamp((int)(u->ready_end - tick), 0, 10000) : 0;
    sky();
    kit_round((Rect){-16, -16, W + 32, 128}, 16, 0xffffff, 255);
    kit_fill(0, 112, W, 3, EDGE, 255);
    kit_text(song->title, W / 2, 42, 46, 1000, INK, ALIGN_CENTRE);
    kit_text(song->artist, W / 2, 88, 26, 1000, MUTED_INK, ALIGN_CENTRE);

    float in = ease(0, 420);
    Rect art = {32 - (int)((1 - in) * 120), 140, 326, 326};
    kit_panel(art, WHITE_PANEL);
    Item *cover = display_ready_cover();
    if (cover->t)
        kit_texture(cover->t, (Rect){art.x + 13, art.y + 13, 300, 300}, 255);
    else
        texture("zuppi-icon256.png", art.x + 13, art.y + 13, 300, 300, 0xffffff, 255);

    int n = u->singers, width = n == 1 ? 300 : (660 - (n - 1) * 12) / n;
    int left = 376 + (660 - n * width - (n - 1) * 12) / 2;
    for (int i = 0; i < n; i++) {
        const GameplayState *g = u->game + i;
        int id = g->owner, person = cast->name[id];
        unsigned colour = lane[cast->color[id]];
        Rect card = {left + i * (width + 12), 140 + (int)((1 - ease(80 + i * 90, 380)) * 80), width, 326};
        int cx = card.x + width / 2;
        kit_panel(card, WHITE_PANEL);
        kit_shaded((Rect){card.x, card.y, width, 46}, 16, colour, 255);
        kit_text(difficulty_name(g->difficulty), cx, card.y + 23, 24, width - 12, 0xffffff, ALIGN_CENTRE);
        int size = SDL_min(width - 26, 140);
        mii(person, colour, cx, card.y + 138 + bob(i, 6), size, bob(i + 3, 5));
        kit_text(people[person].name, cx, card.y + 244, 30, width - 14, INK, ALIGN_CENTRE);
        kit_round((Rect){card.x + 10, card.y + 272, width - 20, 40}, 20, SKY_PALE, 255);
        const char *mic = g->input >= 0 ? inputs[g->input].label : "Off";
        char shorter[sizeof inputs[0].label];
        if (width < 190 && !strncmp(mic, "Microphone ", 11)) {
            snprintf(shorter, sizeof shorter, "Mic %s", mic + 11);
            mic = shorter;
        }
        kit_text(mic, cx, card.y + 292, 20, width - 30, INK, ALIGN_CENTRE);
    }

    if (u->ready_end) {
        char text[12];
        snprintf(text, sizeof text, "%d", (ms + 999) / 1000);
        kit_text("Get ready!", 430, 526, 38, 300, INK, ALIGN_RIGHT);
        kit_round((Rect){481, 474, 104, 104}, 52, SUN, 255);
        kit_round((Rect){489, 482, 88, 88}, 44, 0xffffff, 255);
        pop_text(text, 533, 526, 52, 1 + .35f * SDL_max(0, ms % 1000 - 750) / 250.f, INK, 255);
        kit_text("Warm up those voices", 636, 526, 24, 400, MUTED_INK, ALIGN_LEFT);
    } else {
        kit_round((Rect){283, 494, 500, 64}, 32, 0xffffff, 255);
        kit_icon(ICON_MIC, 330, 526, 36, CORAL);
        kit_text("Waiting for microphones", 556, 526, 28, 400, INK, ALIGN_CENTRE);
    }
    kit_bar((Rect){32, 584, 1002, 10}, ms / 10, SKY);
}

/* ---- Singing ---- */

/* Consecutive Good or Excellent phrases, counted only for the display. */
static void follow(const UI *u) {
    static const Song *song;
    static unsigned last;
    static int line[MAX_SINGERS];
    static uint32_t at[MAX_SINGERS];
    if (u->game->song != song || u->position + 2000 < last) {
        song = u->game->song;
        for (int i = 0; i < MAX_SINGERS; i++)
            streak[i] = 0, line[i] = -1, at[i] = 0;
    }
    last = u->position;
    for (int i = 0; i < u->singers; i++) {
        const GameplayState *g = u->game + i;
        if (g->rating && (g->rated_line != line[i] || g->rating_ms < at[i])) {
            streak[i] = g->rating >= 3 ? streak[i] + 1 : 0;
            line[i] = g->rated_line;
        }
        at[i] = g->rating_ms;
    }
}

/* The Mii keeps time with the song and leaps for a well sung phrase. */
static void dancer(const UI *u, const GameplayState *g, int cx, int cy, int size) {
    unsigned since = u->position - g->rating_ms;
    int rating = since < 1150 ? g->rating : 0;
    float phase = u->position * g->song->bpm * (3.14159265f / 60000.f) + g->owner;
    int lift = rating >= 4 ? 11 : rating == 3 ? 8 : g->last_beat_hit ? 5 : 2;
    int dx = (int)(lift * .6f * sinf(phase)), dy = (int)(lift * fabsf(cosf(phase)));
    int mood = rating >= 3 ? FACE_HAPPY : rating ? FACE_SAD : FACE_NORMAL;
    mii_mood(u->party.active.name[g->owner], mood, lane[u->party.active.color[g->owner]], cx + dx, cy - dy, size,
             sinf(phase) * lift * 1.4);
}
static void burst(const UI *u, const GameplayState *g, int cx, int cy, int radius) {
    unsigned since = u->position - g->rating_ms;
    if (g->rating < 4 || since >= 800)
        return;
    float t = since / 800.f;
    for (int i = 0; i < 8; i++) {
        float a = i * .785f + .4f, d = radius * (.6f + t * .7f);
        star(cx + (int)(cosf(a) * d), cy + (int)(sinf(a) * d), 34 - (int)(t * 18), tick / 55 + i);
    }
}
/* The phrase rating, or between ratings the streak, part or difficulty. */
static void verdict(const UI *u, const GameplayState *g, int slot, Rect r) {
    unsigned since = u->position - g->rating_ms;
    int rating = since < 1150 ? g->rating : 0;
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    char text[48];
    if (rating) {
        float pulse = since < 240 ? sinf(since * .01309f) : 0;
        kit_round(r, r.h / 2, phrase_ink[rating], 255);
        pop_text(phrases[rating], cx, cy, r.h * 2 / 3, 1 + .22f * pulse, 0xffffff, 255);
    } else if (streak[slot] >= 2) {
        kit_round(r, r.h / 2, SUN, 255);
        snprintf(text, sizeof text, tr("%d in a row!"), streak[slot]);
        kit_text(text, cx, cy, r.h * 2 / 3, r.w - 12, INK, ALIGN_CENTRE);
    } else {
        kit_round(r, r.h / 2, SKY_PALE, 255);
        kit_text(*g->song->part ? g->song->part : difficulty_name(g->difficulty), cx, cy, r.h * 2 / 3, r.w - 12,
                 MUTED_INK, ALIGN_CENTRE);
    }
}

/* Pitch bars for one singer. The mapping from beats and pitches to the screen
   is unchanged; only the panel behind it is new. */
static void grid(const UI *u, const GameplayState *g, int left, int width, int top, int h) {
    bool multi = u->singers > 1;
    const Song *s = g->song;
    float beat = beat_timer_get_beat(&g->bt, u->position);
    int line = SDL_max(g->current_line, 0);
    unsigned c = lane[u->party.active.color[g->owner]];
    int rightEdge = left + width;
    int center = top + h / 2;
    const SongLine *l = s->lines + line;
    SongNote *first = s->notes + l->first_note, *end = first + l->note_count - 1;
    if (beat > end->beat + end->duration && line + 1 < s->line_count) {
        l = s->lines + (++line);
        first = s->notes + l->first_note;
        end = first + l->note_count - 1;
    }
    float unit = (width - 62.f) / (end->beat + end->duration - first->beat + 2);
    int low = first->pitch, high = low;
    for (SongNote *n = first; n <= end; n++) {
        low = SDL_min(low, n->pitch);
        high = SDL_max(high, n->pitch);
    }
    float dy = fminf(h / 18.f, (h - 26.f) / (high - low + 2));
    int mid = (high + low) / 2;
    int bubble = SDL_max(4, (int)roundf(2 * dy * tolerance(g->difficulty)));
    kit_round((Rect){left, top, width, h}, 14, NIGHT, 212);
    kit_fill(left + 12, top, width - 24, 1, 0xffffff, 75);
    kit_fill(left + 12, top + h - 1, width - 24, 1, 0xffffff, 75);
    for (int i = -4; i <= 4; i++)
        kit_fill(left + 4, center + i * h / 9, width - 8, 1, 0xffffff, 48);
    int cursor = left + 31 + (beat - first->beat + 1) * unit;
    for (SongNote *n = first; n <= end; n++) {
        int bar = n->type == NOTE_NORMAL || n->type == NOTE_GOLDEN
                      ? bubble : SDL_clamp(h / 11, 8, 15);
        int x = left + 31 + (n->beat - first->beat + 1) * unit,
            w = SDL_max(6, (int)(n->duration * unit) - 2), y = center - bar / 2 - (n->pitch - mid) * dy;
        unsigned tint = n->type == NOTE_GOLDEN || n->type == NOTE_GOLDEN_RAP ? GOLD
                        : n->type == NOTE_FREESTYLE                          ? ICE
                                                                             : multi ? shade(c, 72) : c;
        /* a pale rim lifts an unsung note off the lane */
        texture("[sing]notesBgMid.png", x - 2, y - 2, w + 4, bar + 4, 0xffffff, 70);
        texture("[sing]notesBgMid.png", x, y, w, bar, tint, 255);
        texture("[sing]notesBgLeft.png", x - 5, y, 6, bar, tint, 255);
        texture("[sing]notesBgRight.png", x + w - 1, y, 6, bar, tint, 255);
        if (tint == GOLD)
            star(x + 10, y + 5, 36, tick / 55);
        if (u->guide)
            kit_text(pitch_note_name(n->pitch), x + w / 2, y - (h < 120 ? 6 : 10), h < 120 ? 10 : 15, 44,
                     0xffffff, ALIGN_CENTRE);
    }
    if (line == g->current_line) {
        for (int i = 0; i < g->trace_count; i++) {
            int x = left + 31 + (g->trace[i].beat - first->beat + 1) * unit;
            int y = center - (g->trace[i].pitch - mid) * dy;
            int right = left + 31 + (g->trace[i].end - first->beat + 1) * unit;
            if (right >= left && x < rightEdge && y >= top + 3 && y <= top + h - 4) {
                unsigned ink = multi ? c : 0xffffff;
                int capacity = sizeof g->trace / sizeof g->trace[0];
                if (x >= left && g->trace[i].join_previous && i != g->trace_next) {
                    int prev = (i + capacity - 1) % capacity;
                    int py = center - (g->trace[prev].pitch - mid) * dy;
                    if (py >= top + 3 && py <= top + h - 4)
                        kit_fill(x - 1, SDL_min(py, y), 3, SDL_abs(py - y) + 1, ink, 215);
                }
                x = SDL_max(x, left);
                kit_fill(x, y - 3, SDL_min(right, rightEdge - 1) - x + 1, 6, ink, 215);
            }
        }
        if (cursor >= left && cursor < rightEdge) {
            kit_fill(cursor, top + 3, 2, h - 6, 0xffffff, 140);
            if (g->player_tone_valid) {
                int y = center - (g->player_display_pitch - mid) * dy;
                int by = SDL_clamp(y - 13, top, top + h - 26);
                if (g->last_beat_hit) { /* a glow while the note is being hit */
                    kit_round((Rect){cursor - 22, by - 9, 44, 44}, 22, SUN, 80);
                    kit_round((Rect){cursor - 17, by - 4, 34, 34}, 17, SUN, 110);
                    for (int i = 0; i < 3; i++) {
                        unsigned t = (tick + i * 170) % 510;
                        star(cursor - 12 - (int)(t / 12), by + 13 + (i - 1) * (int)(t / 30), 22 - (int)(t / 34),
                             tick / 60 + i * 5);
                    }
                }
                texture("[sing]LyricsBall.png", cursor - 13, by, 26, 26, g->last_beat_hit ? GOLD : c, 255);
            }
        }
    }
}

static void score_card(const UI *u, const GameplayState *g, int slot, Rect r) {
    int id = g->owner, person = u->party.active.name[id];
    unsigned colour = lane[u->party.active.color[id]];
    char score[24];
    snprintf(score, sizeof score, "%05d", g->score.score_total);
    kit_round((Rect){r.x, r.y + 3, r.w, r.h}, 16, 0x000000, 70);
    kit_round(r, 16, colour, 255);
    Rect body = {r.x + 4, r.y + 32, r.w - 8, r.h - 36};
    kit_round(body, 13, 0xffffff, 250);
    kit_text(people[person].name, r.x + r.w / 2, r.y + 17, 22, r.w - 16, 0xffffff, ALIGN_CENTRE);
    if (r.h >= 210) { /* one or two singers: room for a big face */
        int face = 108;
        dancer(u, g, r.x + r.w / 2, body.y + 66, face);
        kit_text(score, r.x + r.w / 2, body.y + 146, 48, r.w - 20, INK, ALIGN_CENTRE);
        verdict(u, g, slot, (Rect){r.x + 16, r.y + r.h - 50, r.w - 32, 36});
        burst(u, g, r.x + r.w / 2, body.y + 66, face / 2 + 14);
    } else if (r.h >= 150) { /* three singers: the score gets a row of its own */
        dancer(u, g, r.x + r.w / 2, body.y + 33, 54);
        number(score, r.x + r.w / 2, body.y + 82, 36, r.w - 20, INK);
        verdict(u, g, slot, (Rect){r.x + 12, r.y + r.h - 32, r.w - 24, 25});
        burst(u, g, r.x + r.w / 2, body.y + 33, 36);
    } else {
        int face = 48, cy = body.y + (body.h - 30) / 2 + 1;
        dancer(u, g, r.x + 10 + face / 2, cy, face);
        number(score, r.x + 62 + (r.w - 68) / 2, cy, 32, r.w - 74, INK);
        verdict(u, g, slot, (Rect){r.x + 12, r.y + r.h - 32, r.w - 24, 24});
        burst(u, g, r.x + 10 + face / 2, cy, face / 2 + 8);
    }
}

static void clock_text(const UI *u, char *out_text, size_t n) {
    snprintf(out_text, n, "%u:%02u / %u:%02u", u->position / 60000, u->position / 1000 % 60, u->duration / 60000,
             u->duration / 1000 % 60);
}

static void sing(const UI *u) {
    const GameplayState *g = u->game;
    const Song *s = g->song;
    char text[600], time[40];
    follow(u);
    display_media(u);
    snprintf(text, sizeof text, "%s  -  %s", s->artist, s->title);
    kit_round((Rect){10, 6, 1046, 34}, 17, NIGHT, 190);
    shadow_text(text, W / 2, 23, 22, 760, 0xffffff, ALIGN_CENTRE);
    clock_text(u, time, sizeof time);
    kit_text(time, 1036, 23, 18, 140, ICE, ALIGN_RIGHT);
    unsigned first = lane[u->party.active.color[g->owner]];

    if (u->singers > 1) {
        int stride = 532 / u->singers;
        int words = u->singers == 2 ? 64 : u->singers == 3 ? 54 : 45;
        int size = u->singers == 2 ? 38 : u->singers == 3 ? 34 : 31;
        for (int i = 0; i < u->singers; i++) {
            const GameplayState *v = g + i;
            int top = 46 + stride * i, field = stride - words - 8;
            unsigned colour = lane[u->party.active.color[v->owner]];
            grid(u, v, 199, 832, top, field);
            score_card(u, v, i, (Rect){10, top, 180, stride - 6});
            kit_round((Rect){199, top + field + 3, 832, words - 2}, 14, 0x030c1f, 228);
            kit_round((Rect){199, top + field + 9, 6, words - 14}, 3, colour, 255);
            int line = SDL_max(v->current_line, 0);
            display_lyrics(v->song, line, beat_timer_get_beat(&v->bt, u->position), top + field + 2 + words / 2,
                           size, lighten(colour, 18), i, 615, 800);
        }
    } else {
        Rect face = {24, 50, 318, 116}, points = {724, 50, 318, 116};
        kit_round(face, 20, first, 255);
        kit_round((Rect){face.x + 4, face.y + 4, face.w - 8, face.h - 8}, 17, 0xffffff, 250);
        dancer(u, g, face.x + 62, face.y + 58, 92);
        kit_text(people[u->party.active.name[g->owner]].name, face.x + 122, face.y + 40, 32, 180, INK, ALIGN_LEFT);
        verdict(u, g, 0, (Rect){face.x + 122, face.y + 66, 180, 34});
        burst(u, g, face.x + 62, face.y + 58, 60);
        kit_round(points, 20, first, 255);
        kit_round((Rect){points.x + 4, points.y + 4, points.w - 8, points.h - 8}, 17, 0xffffff, 250);
        kit_text("Score", points.x + points.w / 2, points.y + 27, 20, 200, MUTED_INK, ALIGN_CENTRE);
        snprintf(text, sizeof text, "%05d", g->score.score_total);
        kit_text(text, points.x + points.w / 2, points.y + 74, 62, 290, INK, ALIGN_CENTRE);
        grid(u, g, 68, 930, 175, 255);
        kit_round((Rect){24, 446, 1018, 126}, 22, 0x030c1f, 228);
        int line = SDL_max(g->current_line, 0);
        float beat = beat_timer_get_beat(&g->bt, u->position);
        display_lyrics(s, line, beat, 489, 46, lighten(first, 18), 0, W / 2, 976);
        display_lyrics(s, line + 1, -1e8, 544, 27, 0, 1, W / 2, 976);
    }
    kit_bar((Rect){10, 583, 1046, 11}, u->duration ? (int)(1000ull * u->position / u->duration) : 0, first);
}

/* ---- Results ---- */
static int level(int total) {
    static const int limits[] = {2010, 4010, 5010, 6010, 7510, 8510, 9010};
    int n = 0;
    while (n < 7 && total >= limits[n])
        n++;
    return n;
}
static void confetti(void) {
    for (int i = 0; i < 70; i++) {
        unsigned seed = i * 2654435761u;
        int x = (int)(seed % W) + (int)(14 * sinf(tick * .002f + i));
        int y = (int)((seed / 7 % 640 + tick * (40 + seed % 50) / 1000) % 640) - 20;
        bool wide = (tick / 180 + i) & 1;
        kit_fill(x, y, wide ? 10 : 5, wide ? 6 : 11, lane[i % 6], 210);
    }
}
static void standing_text(const UI *u, int id, char *best, size_t a, char *rank, size_t b) {
    const Standing *s = u->stats + id;
    const char *mode = difficulty_name(u->party.active.difficulty[id]);
    if (s->rank) {
        snprintf(best, a, "%s %d", tr(s->record ? "New best!" : "Best"), s->best);
        snprintf(rank, b, tr("%s  -  Rank %d  -  %d plays"), tr(mode), s->rank, s->plays);
    } else {
        snprintf(best, a, "%s", people[u->party.active.name[id]].id ? "Score unavailable" : "Guest session");
        snprintf(rank, b, "%s", mode);
    }
}
static void breakdown(const PlayerScore *s, int x, int y, int w) {
    const char *names[] = {"Notes", "Golden notes", "Line bonus"};
    float values[] = {s->score, s->score_golden, s->score_line};
    char text[24];
    for (int i = 0; i < 3; i++) {
        kit_text(names[i], x, y + i * 25, 18, w - 70, MUTED_INK, ALIGN_LEFT);
        snprintf(text, sizeof text, "%.0f", values[i]);
        kit_text(text, x + w, y + i * 25, 18, 66, INK, ALIGN_RIGHT);
    }
}

static void results(const UI *u) {
    int n = u->singers;
    bool queued = u->party.count > 0;
    char text[600], best[64], rank[96];
    sky();
    confetti();
    kit_round((Rect){-16, -16, W + 32, 110}, 16, 0xffffff, 255);
    kit_fill(0, 94, W, 3, EDGE, 255);
    texture("zuppi-icon256.png", 22, 14, 68, 68, 0xffffff, 255);
    kit_text("Results", W / 2, 36, 48, 500, INK, ALIGN_CENTRE);
    kit_text(u->game->song->title, W / 2, 75, 24, 800, MUTED_INK, ALIGN_CENTRE);

    int width = n == 1 ? 700 : n == 2 ? 400 : n == 3 ? 320 : 246;
    int left = (W - n * width - (n - 1) * 14) / 2;
    for (int i = 0; i < n; i++) {
        const GameplayState *g = u->game + i;
        const PlayerScore *s = &g->score;
        int id = g->owner, person = u->party.active.name[id];
        unsigned colour = lane[u->party.active.color[id]];
        int total = s->score_total, grade = level(total);
        float count = ease(250 + i * 180, 1300), in = ease(i * 130, 420);
        bool done = count >= 1;
        Rect card = {left + i * (width + 14), 108 + (int)((1 - in) * 500), width, n == 1 ? 400 : 450};
        int cx = n == 1 ? card.x + 170 : card.x + width / 2;
        kit_panel(card, WHITE_PANEL);
        kit_shaded((Rect){card.x, card.y, width, 48}, 16, colour, 255);
        kit_text(people[person].name, card.x + width / 2, card.y + 25, 30, width - 80, 0xffffff, ALIGN_CENTRE);

        /* Everyone jumps for joy, out of step with each other. */
        float beat = tick * .0058f + i * 1.9f;
        int jump = (int)(16 * fabsf(sinf(beat)));
        int face = n == 1 ? 180 : 112, cy = card.y + (n == 1 ? 176 : 122);
        /* everyone is pleased to have sung */
        mii_mood(person, done ? FACE_HAPPY : FACE_NORMAL, colour, cx, cy - jump, face, 9 * sinf(beat * .5f));

        if (n > 1) {
            int place = 1;
            for (int j = 0; j < n; j++)
                place += u->game[j].score.score_total > total;
            static const char *places[] = {"1st", "2nd", "3rd", "4th"};
            if (done) {
                kit_round((Rect){card.x + 8, card.y + 58, 52, 52}, 26, place == 1 ? SUN : SKY_PALE, 255);
                kit_text(places[place - 1], card.x + 34, card.y + 84, 21, 48, INK, ALIGN_CENTRE);
                if (place == 1)
                    for (int k = 0; k < 3; k++)
                        star(card.x + width - 34 - k * 4, card.y + 76 + k * 30, 30 - k * 5, tick / 60 + k * 4);
            }
        }

        int mx = n == 1 ? card.x + 510 : cx;
        snprintf(text, sizeof text, "%05d", (int)(total * count));
        kit_text(text, mx, card.y + (n == 1 ? 98 : 212), n == 1 ? 76 : 50, width - 24, INK, ALIGN_CENTRE);
        kit_bar((Rect){mx - (n == 1 ? 150 : width / 2 - 18), card.y + (n == 1 ? 144 : 244), n == 1 ? 300 : width - 36, 14},
                (int)(total * count) / 10, colour);
        breakdown(s, n == 1 ? mx - 150 : card.x + 22, card.y + (n == 1 ? 186 : 308), n == 1 ? 300 : width - 44);

        if (done) {
            float pop = 1.f - ease(1550 + i * 180, 300);
            if (n == 1) {
                snprintf(text, sizeof text, "[score]rating_%d.png", grade);
                texture(text, cx - 160, card.y + 310, 66, 66, 0xffffff, 255);
                pop_text(ratings[grade], cx + 30, card.y + 343, 34, 1 + .5f * pop, 0xd58a00, 255);
            } else
                pop_text(ratings[grade], cx, card.y + 280, 31, 1 + .5f * pop, 0xd58a00, 255);
        }
        standing_text(u, id, best, sizeof best, rank, sizeof rank);
        bool record = u->stats[id].rank && u->stats[id].record;
        if (n == 1) {
            if (record && done)
                kit_round((Rect){mx - 130, card.y + 264, 260, 40}, 20, SUN, 255);
            if (done || !record)
                kit_text(best, mx, card.y + 284, 26, 300, INK, ALIGN_CENTRE);
            kit_text(rank, mx, card.y + 328, 19, 320, MUTED_INK, ALIGN_CENTRE);
        } else {
            if (done || !record) {
                kit_round((Rect){card.x + 12, card.y + 380, width - 24, 34}, 17, record ? SUN : SKY_PALE, 255);
                kit_text(best, cx, card.y + 397, 21, width - 36, INK, ALIGN_CENTRE);
            }
            kit_text(rank, cx, card.y + 430, n > 3 ? 14 : 16, width - 12, MUTED_INK, ALIGN_CENTRE);
        }
    }

    if (u->party.active.players == 2 && u->player) {
        snprintf(text, sizeof text, "%s  %d     vs     %s  %d", tr(people[u->party.active.name[0]].name), u->first,
                 tr(people[u->party.active.name[1]].name), u->game->score.score_total);
        kit_round((Rect){233, 516, 600, 40}, 20, 0xffffff, 255);
        kit_text(text, W / 2, 536, 26, 570, INK, ALIGN_CENTRE);
    }
    if (u->party.active.players == 2 && !u->player) {
        snprintf(text, sizeof text, tr("Next turn:  %s"), tr(people[u->party.active.name[1]].name));
        kit_round((Rect){233, 556, 600, 38}, 19, SUN, 255);
        kit_text(text, W / 2, 575, 26, 570, INK, ALIGN_CENTRE);
    } else if (queued) {
        const SongEntry *e = u->library->songs + u->party.queue[0];
        const char *state = queue_state(e);
        int seconds = SDL_clamp((int)(u->party.deadline - tick + 999) / 1000, 0, 8);
        kit_round((Rect){-16, 566, W + 32, 60}, 16, 0xffffff, 255);
        int x = cast_faces(u->party.cast, 24, 583, 30) + 10;
        snprintf(text, sizeof text, "%s:  %s  -  %s", tr(state ? state : "Up next"), e->title, e->artist);
        kit_text(text, x, 583, 22, 860 - x, INK, ALIGN_LEFT);
        if (!state && u->party.editing != 1) {
            snprintf(text, sizeof text, tr("Starting in %d"), seconds);
            kit_text(text, W - 24, 583, 22, 180, SKY, ALIGN_RIGHT);
        }
    }
}

void tv_draw(SDL_Renderer *renderer, Screen page, const UI *u, unsigned now, unsigned since) {
    out = renderer;
    tick = now;
    age = since;
    kit_begin(renderer, now);
    kit_press(-1, -1, 0);
    if (setup_active()) {
        sky();
        brand(W / 2, 200, 170, 80);
        kit_text(setup_title(), W / 2, 370, 34, 900, INK, ALIGN_CENTRE);
        kit_text("Follow the steps on the GamePad", W / 2, 424, 24, 900, MUTED_INK, ALIGN_CENTRE);
    } else if (page == READY)
        countdown(u);
    else if (page == SING || page == PAUSE) {
        sing(u);
        if (page == PAUSE) {
            kit_fill(0, 0, W, H, 0x001022, 150);
            Rect card = {303, 196, 460, 208};
            kit_panel(card, WHITE_PANEL);
            kit_icon(ICON_PAUSE, W / 2, 254, 66, SKY);
            kit_text("Paused", W / 2, 326, 52, 400, INK, ALIGN_CENTRE);
            kit_text("Press A on the GamePad to carry on", W / 2, 374, 21, 430, MUTED_INK, ALIGN_CENTRE);
        }
    } else if (page == RESULTS)
        results(u);
    else if (page == HOME)
        home(u);
    else if (page == MESSAGE || page == PARTS)
        message(u, page);
    else if (u->party.tab == 0 && party_pick(&u->party) >= 0)
        choose(u);
    else
        waiting(u);
}
