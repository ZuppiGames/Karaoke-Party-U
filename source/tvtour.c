// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* Developer build only (make TOUR=tv): draws every TV screen on the console from
   made-up game states over a real song, saves what was rendered under shots/ in
   the app folder, measures frame rate and TV render time, and exits. No audio
   plays and no score, profile or setting is written. The same file runs against
   any TV renderer, so two builds can be compared scene for scene. */
#ifdef ZUPPI_TVTOUR
#include "tour.h"
#include "install.h"
#include "inputs.h"
#include "library.h"
#include "video.h"
#include <SDL.h>
#include <gx2/event.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static Song song;
static GameplayState voices[4];
static UI scene;
static FILE *report;
static int video_entry = -1, long_entry = -1, long_line, video_line;
static char video_path[1100];
int tv_flat = -1;
static unsigned rating_age = 300;
static float video_gap;

static uint32_t at_beat(const BeatTimer *bt, float beat) {
    uint32_t low = 0, high = 3600000;
    while (low < high) {
        uint32_t mid = (low + high) / 2;
        if (beat_timer_get_beat(bt, mid) < beat)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}
static float line_start(const Song *s, int line) { return s->notes[s->lines[line].first_note].beat; }
static float line_end(const Song *s, int line) {
    const SongNote *n = s->notes + s->lines[line].first_note + s->lines[line].note_count - 1;
    return n->beat + n->duration;
}
static int line_letters(const Song *s, int line) {
    int n = 0;
    for (int i = 0; i < s->lines[line].note_count; i++)
        n += strlen(s->notes[s->lines[line].first_note + i].syllable);
    return n;
}
/* A line a little way in, with enough notes to fill the lane. */
static int busy_line(const Song *s) {
    int best = 0;
    for (int i = 0; i < s->line_count && i < 10; i++)
        if (s->lines[i].note_count > s->lines[best].note_count)
            best = i;
    return best;
}

/* Sung notes up to the current beat, as the detector would have left them. */
static void sing_along(UI *u, uint32_t position) {
    u->position = position;
    for (int i = 0; i < u->singers; i++) {
        GameplayState *g = voices + i;
        const Song *s = g->song;
        float beat = beat_timer_get_beat(&g->bt, position);
        int line = 0;
        while (line + 1 < s->line_count && beat >= line_start(s, line + 1))
            line++;
        g->current_line = line;
        g->trace_count = g->trace_next = 0;
        g->player_tone_valid = false;
        const SongLine *l = s->lines + line;
        for (int k = 0; k < l->note_count && g->trace_count < 64; k++) {
            const SongNote *n = s->notes + l->first_note + k;
            if (n->beat >= beat)
                break;
            int off = (k + i) % 5 == 3 ? 2 - i % 2 * 4 : 0; /* the odd miss */
            g->trace[g->trace_count].beat = n->beat;
            g->trace[g->trace_count].end = n->beat + n->duration < beat ? n->beat + n->duration : beat;
            g->trace[g->trace_count].pitch = n->pitch + off;
            g->trace_count++;
            g->player_display_pitch = n->pitch + off;
            g->player_tone_valid = true;
        }
        g->last_beat_hit = i != 2;
    }
}

static void cast(UI *u, int singers) {
    u->singers = singers;
    u->party.active = (Cast){.color = {0, 1, 2, 3}, .gain = {100, 100, 100, 100},
                             .difficulty = {0, 1, 2, 1}, .sources = {-1, -1, -1, -1}, .players = 1};
    for (int i = 0; i < 4; i++) {
        u->party.active.name[i] = people_count > GUESTS ? GUESTS + i % (people_count - GUESTS) : i;
        if (i < singers)
            u->party.active.sources[i] = i % INPUTS;
    }
    u->player = 0;
}

static void play(UI *u, const Song *s, int singers) {
    static const int scores[] = {8720, 6240, 4380, 2650};
    cast(u, singers);
    for (int i = 0; i < singers; i++) {
        voices[i] = (GameplayState){.song = s, .owner = i, .input = i % INPUTS,
                                    .difficulty = u->party.active.difficulty[i],
                                    .rating = 4 - i,
                                    .score = {.score_total = scores[i], .score = scores[i] * .78f,
                                              .score_golden = scores[i] * .12f, .score_line = scores[i] * .1f}};
        beat_timer_init(&voices[i].bt, s->bpm, s->gap_ms);
        u->stats[i] = (Standing){.best = i ? scores[i] + 540 : scores[i], .rank = i + 1, .plays = 7 + i,
                                 .record = i == 0};
    }
}

/* Draw one scene for ms milliseconds. span > 0 lets the song advance. */
static void run(Screen page, UI *u, uint32_t from, uint32_t span, unsigned ms) {
    Uint32 start = SDL_GetTicks(), now = start;
    do {
        uint32_t position = span ? from + (now - start) % span : from;
        if (page == SING || page == PAUSE)
            sing_along(u, position);
        for (int i = 0; i < u->singers && (page == SING || page == PAUSE); i++)
            voices[i].rating_ms = position - rating_age;
        if (page == READY && u->ready_end)
            u->ready_end = start + 7000;
        u->party.deadline = now + 8000;
        display_running();
        draw(page, u);
        now = SDL_GetTicks();
    } while (now - start < ms);
}

static void shot(Screen page, UI *u, const char *name, uint32_t position, unsigned settle) {
    run(page, u, position, 0, settle);
    tv_shot_name = name;
    run(page, u, position, 0, 80);
}

/* Frame rate with vsync, then CPU and CPU+GPU time of the TV pass alone. */
static void measure(Screen page, UI *u, const char *name, uint32_t from, uint32_t span) {
    run(page, u, from, 0, 500);
    unsigned frames = 0;
    Uint32 start = SDL_GetTicks();
    Uint64 worst = 0, last = SDL_GetPerformanceCounter();
    tv_ticks = 0;
    do {
        uint32_t position = from + (SDL_GetTicks() - start) % (span ? span : 1);
        if (page == SING)
            sing_along(u, position);
        if (page == READY && u->ready_end)
            u->ready_end = start + 7000;
        display_running();
        draw(page, u);
        Uint64 t = SDL_GetPerformanceCounter();
        if (t - last > worst)
            worst = t - last;
        last = t;
        frames++;
    } while (SDL_GetTicks() - start < 6000);
    double unit = 1000. / SDL_GetPerformanceFrequency();
    double fps = frames * 1000. / (SDL_GetTicks() - start), cpu = tv_ticks * unit / frames;
    /* Frame rate when the TV pass is drawn two and three times shows headroom. */
    double load[2];
    for (int k = 0; k < 2; k++) {
        tv_passes = k + 2;
        unsigned n = 0;
        Uint32 began = SDL_GetTicks();
        do {
            if (page == SING)
                sing_along(u, from + (SDL_GetTicks() - began) % (span ? span : 1));
            display_running();
            draw(page, u);
            n++;
        } while (SDL_GetTicks() - began < 3000);
        load[k] = n * 1000. / (SDL_GetTicks() - began);
    }
    tv_passes = 1;
    if (report) {
        fprintf(report, "%-14s fps=%.1f worst_ms=%.1f tv_cpu_ms=%.2f fps_x2=%.1f fps_x3=%.1f media=%s\n", name, fps,
                worst * unit, cpu, load[0], load[1], media_status());
        fflush(report);
    }
}

static void prepared(const SongEntry *e, const char *root, const Song *s) {
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", e->dir_path, s->video_file);
    if (!video_open(path, s->video_gap))
        snprintf(path, sizeof path, "%s/" ZUPPI_VIDEO_DIR "/%08x.mpg", root, chart_key(e->txt_path));
    if (video_open(path, s->video_gap)) {
        snprintf(video_path, sizeof video_path, "%s", path);
        video_gap = s->video_gap;
    }
    video_close();
}

/* Pick the first song with a playable video and the one with the longest line. */
static void survey(UI *u, const char *root) {
    int longest = 0;
    char err[256];
    for (int i = 0; i < u->party.found; i++) {
        int id = u->party.matches[i];
        const SongEntry *e = u->library->songs + id;
        Song s;
        if (!library_ready(e) || !song_parse(e->txt_path, &s, err, sizeof err))
            continue;
        if (!s.second) {
            for (int line = 0; line < s.line_count; line++)
                if (line_letters(&s, line) > longest) {
                    longest = line_letters(&s, line);
                    long_entry = id;
                    long_line = line;
                }
            if (video_entry < 0 && *s.video_file) {
                prepared(e, root, &s);
                if (*video_path)
                    video_entry = id;
            }
        }
        song_free(&s);
    }
}

static bool load(const UI *u, int id) {
    char err[256];
    const SongEntry *e = u->library->songs + id;
    song_free(&song);
    if (!song_parse(e->txt_path, &song, err, sizeof err))
        return false;
    background_load(e->dir_path, &song);
    ready_art(e);
    return true;
}

/* The decoder only catches up in small steps, so walk it to the start. */
static uint32_t video_start(uint32_t position) {
    if (!video_open(video_path, video_gap))
        return position;
    for (uint32_t ms = 0; ms < position; ms += 40)
        video_draw(ms);
    return position;
}

void tv_tour(const UI *live, const char *root) {
    scene = *live;
    UI *u = &scene;
    u->game = voices;
    u->video = u->guide = 1;
    u->party.keyboard = u->party.editing = u->picker = u->settings = u->detail = 0;
    u->party.status[0] = 0;
    char path[900];
    snprintf(path, sizeof path, "%s/" ZUPPI_APP_DIR "/shots", root);
    mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/" ZUPPI_APP_DIR "/shots/tv-perf.txt", root);
    report = fopen(path, "w");
    for (int i = 0; i < INPUTS; i++)
        if (!inputs[i].label[0])
            snprintf(inputs[i].label, sizeof inputs[i].label, "Microphone %d", i);
    survey(u, root);
    int first = u->party.matches[u->party.selection];
    if (long_entry < 0)
        long_entry = first;
    if (video_entry < 0)
        video_entry = long_entry;
    u->party.count = 0;
    u->party.tab = 0;
    u->singers = 0;

    u->menu = 0;
    shot(HOME, u, "tv-01-menu", 0, 2500);
    measure(HOME, u, "menu", 0, 0);
    shot(BROWSE, u, "tv-02-choose", 0, 2500);
    cast(u, 2);
    for (int i = 0; i < 3 && i < u->party.found; i++) {
        u->party.queue[i] = u->party.matches[(u->party.selection + i) % u->party.found];
        u->party.cast[i] = u->party.active;
    }
    u->party.cast[1].sources[2] = 2;
    u->party.count = u->party.found < 3 ? u->party.found : 3;
    shot(BROWSE, u, "tv-03-choose-queued", 0, 1500);
    measure(BROWSE, u, "choose", 0, 0);
    u->party.tab = 2;
    shot(BROWSE, u, "tv-04-waiting", 0, 1200);
    u->party.tab = 0;
    u->message = "Loading song...";
    shot(MESSAGE, u, "tv-05-loading", 0, 800);

    load(u, video_entry);
    play(u, &song, 1);
    u->ready_end = 1;
    shot(READY, u, "tv-07-countdown-1", 0, 900);
    play(u, &song, 4);
    shot(READY, u, "tv-08-countdown-4", 0, 900);
    measure(READY, u, "countdown-4", 0, 0);
    u->ready_end = 0;
    shot(READY, u, "tv-09-countdown-wait", 0, 700);

    video_line = busy_line(&song);
    BeatTimer bt;
    beat_timer_init(&bt, song.bpm, song.gap_ms);
    uint32_t mid = at_beat(&bt, line_start(&song, video_line) +
                                    (line_end(&song, video_line) - line_start(&song, video_line)) * .65f);
    static const char *names[] = {"tv-10-live-1-video", "tv-11-live-2-video", "tv-12-live-3-video",
                                  "tv-13-live-4-video"};
    u->playing_video = 1;
    u->duration = 214000;
    for (int n = 1; n <= 4; n++) {
        play(u, &song, n);
        video_start(mid);
        shot(SING, u, names[n - 1], mid, 900);
    }
    for (int n = 1; n <= 4; n += 3) {
        play(u, &song, n);
        video_start(mid);
        measure(SING, u, n == 1 ? "live-1-video" : "live-4-video", mid, 12000);
    }
    play(u, &song, 2);
    video_start(mid);
    for (int phrase = 1; phrase <= 3; phrase++) {
        voices[0].rated_line = voices[1].rated_line = phrase;
        run(SING, u, mid, 0, 150);
    }
    rating_age = 2000;
    shot(SING, u, "tv-24-live-2-streak", mid, 400);
    rating_age = 300;
    play(u, &song, 4);
    tv_flat = 245;
    shot(SING, u, "tv-25-live-4-bright", mid, 400);
    tv_flat = 0;
    shot(SING, u, "tv-26-live-4-dark", mid, 400);
    tv_flat = -1;
    video_close();
    u->playing_video = 0;
    play(u, &song, 1);
    shot(SING, u, "tv-14-live-1-still", mid, 900);
    play(u, &song, 4);
    shot(SING, u, "tv-15-live-4-still", mid, 900);
    measure(SING, u, "live-4-still", mid, 3000);
    shot(PAUSE, u, "tv-17-paused", mid, 900);

    if (load(u, long_entry)) {
        BeatTimer lt;
        beat_timer_init(&lt, song.bpm, song.gap_ms);
        uint32_t at = at_beat(&lt, line_start(&song, long_line) +
                                       (line_end(&song, long_line) - line_start(&song, long_line)) * .6f);
        play(u, &song, 4);
        shot(SING, u, "tv-16-live-4-long", at, 900);
        play(u, &song, 1);
        shot(SING, u, "tv-23-live-1-long", at, 900);
        play(u, &song, 3);
        shot(SING, u, "tv-27-live-3-long", at, 900);
    }

    u->party.count = 0;
    play(u, &song, 1);
    shot(RESULTS, u, "tv-18-results-1", 0, 3800);
    play(u, &song, 2);
    shot(RESULTS, u, "tv-19-results-2", 0, 3800);
    play(u, &song, 4);
    shot(RESULTS, u, "tv-20-results-4", 0, 3800);
    measure(RESULTS, u, "results-4", 0, 0);
    play(u, &song, 1);
    u->party.active.players = 2;
    u->player = 1;
    u->first = 7310;
    voices[0].owner = 1;
    u->stats[1] = u->stats[0];
    shot(RESULTS, u, "tv-21-results-turns", 0, 3800);
    play(u, &song, 2);
    u->party.count = 1;
    u->party.queue[0] = first;
    u->party.cast[0] = u->party.active;
    shot(RESULTS, u, "tv-22-results-next", 0, 3800);

    static Song duet; /* a shallow stand-in: the parts screen reads two names */
    duet = song;
    duet.second = &song;
    snprintf(duet.part, sizeof duet.part, "Melody");
    u->duet = &duet;
    u->party.count = 0;
    cast(u, 2);
    shot(PARTS, u, "tv-06-parts", 0, 900);
    if (report)
        fclose(report);
    video_close();
    background_clear();
    song_free(&song);
}
#endif
