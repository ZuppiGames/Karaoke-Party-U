// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "install.h"
#include "display.h"
#include "display_internal.h"
#include "install.h"
#include "tour.h"
#include "config.h"
#include "lang.h"
#include "setup.h"
#include <sys/stat.h>
#include "levels.h"
#include "pitch.h"
#include "video.h"
#include <SDL.h>
#include <SDL_image.h>
#include <dirent.h>
#include <strings.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define WHITE 0xffffff
#define ICE 0xbdeaff
static SDL_Renderer *r, *pad, *tv;
static SDL_Window *padwin;
static SDL_Window *win;
static SDL_Texture *movie;
static SDL_Texture *backdrop;
static SDL_Rect crop;
static TTF_Font *font;
static void *font_data;
/* Japanese, for that language and for song names DejaVu cannot show. */
static TTF_Font *wide;
static void *wide_data;

static bool needs_wide(const char *s) {
    /* UTF-8 lead bytes from U+3000 up to U+9FFF, and the full-width forms. */
    for (const unsigned char *c = (const unsigned char *)s; *c; c++)
        if ((*c >= 0xE3 && *c <= 0xE9) || (*c == 0xEF && c[1] >= 0xBC))
            return true;
    return false;
}
static char dir[640];
static unsigned tick, changed;
static int last = -1;

static Item layers[2][180];
static Item *cache = layers[0];
static unsigned stamp;
static Item *get(const char *key, int size) {
    int lo = size ? 40 : (strchr(key, '/') ? 32 : 0), hi = size ? 180 : (lo ? 40 : 32);
    Item *p = cache + lo;
    for (int i = lo; i < hi; i++) {
        Item *q = cache + i;
        if (q->size == size && q->used && !strcmp(q->key, key)) {
            q->used = ++stamp;
            return q;
        }
        if (q->used < p->used)
            p = q;
    }
    if (p->t)
        SDL_DestroyTexture(p->t);
    *p = (Item){.size = size, .used = ++stamp};
    snprintf(p->key, sizeof p->key, "%s", key);
    SDL_Surface *s = NULL;
    if (size) {
        TTF_Font *face = wide && needs_wide(key) ? wide : font;
        TTF_SetFontSize(face, size);
        s = TTF_RenderUTF8_Blended(face, key, (SDL_Color){255, 255, 255, 255});
    } else {
        char path[1200];
        snprintf(path, sizeof path, "%s%s", lo ? "" : dir, key);
        s = IMG_Load(path);
        /* Blue.ini colourized layers encode the colour mask in the strongest channel. */
        if (s && (!strncmp(key, "[sing]notes", 11) || !strcmp(key, "[sing]scoreBg.png") ||
                  !strcmp(key, "[score]box.png") || !strcmp(key, "[main]songSelection1.png"))) {
            SDL_Surface *mask = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
            if (mask) {
                SDL_FreeSurface(s);
                s = mask;
                for (int y = 0; y < s->h; y++) {
                    Uint8 *q = (Uint8 *)s->pixels + y * s->pitch;
                    for (int x = 0; x < s->w; x++, q += 4) {
                        int value = SDL_max(q[0], SDL_max(q[1], q[2]));
                        q[0] = q[1] = q[2] = value;
                    }
                }
            }
        }
        if (s && lo && (s->w > 320 || s->h > 320)) {
            SDL_Surface *small =
                SDL_CreateRGBSurfaceWithFormat(0, 320, 320, 32, SDL_PIXELFORMAT_RGBA32);
            if (small) {
                SDL_BlitScaled(s, NULL, small, NULL);
                SDL_FreeSurface(s);
                s = small;
            }
        }
    }
    if (s) {
        p->w = s->w;
        p->h = s->h;
        p->t = SDL_CreateTextureFromSurface(r, s);
        SDL_FreeSurface(s);
    }
    return p;
}
static void blit(Item *p, int x, int y, int w, int h, unsigned color, int alpha) {
    if (!p->t || w <= 0 || !h)
        return;
    SDL_Rect d = {x + 133, y, w, abs(h)};
    SDL_SetTextureBlendMode(p->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(p->t, color >> 16, color >> 8, color);
    SDL_SetTextureAlphaMod(p->t, alpha);
    SDL_RenderCopyEx(r, p->t, NULL, &d, 0, NULL, h < 0 ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE);
}
#define pic(key, ...) blit(get(key, 0), __VA_ARGS__)
static void box(int x, int y, int w, int h, unsigned c, int a) {
    SDL_Rect d = {x + 133, y, w, h};
    SDL_SetRenderDrawColor(r, c >> 16, c >> 8, c, a);
    SDL_RenderFillRect(r, &d);
}
bool display_init(const char *root) {
    snprintf(dir, sizeof dir, "%s/" ZUPPI_APP_DIR "/", root);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_VIDEO) < 0 || TTF_Init() < 0)
        return false;
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
#ifdef CAPTURE
    win = SDL_CreateWindow("Zuppi", 0, 0, 1280, 720, 0);
#else
    win = SDL_CreateWindow("Zuppi", 0, 0, 1280, 720,
                           SDL_WINDOW_WIIU_TV_ONLY | SDL_WINDOW_WIIU_PREVENT_SWAP);
#endif
    if (!win)
        return false;
#ifdef CAPTURE
    r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
#else
    r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r)
        r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
#endif
    if (!r)
        return false;
    tv = r;
#ifdef CAPTURE
    padwin = SDL_CreateWindow("Controller", 0, 0, 854, 480, 0);
    if (padwin)
        pad = SDL_CreateRenderer(padwin, -1, SDL_RENDERER_SOFTWARE);
#else
    padwin = SDL_CreateWindow("Controller", 0, 0, 854, 480, SDL_WINDOW_WIIU_GAMEPAD_ONLY);
    if (padwin)
        pad = SDL_CreateRenderer(padwin, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
#endif
    if (!pad)
        return false;
    SDL_SetRenderDrawBlendMode(pad, SDL_BLENDMODE_BLEND);
    SDL_RenderSetLogicalSize(pad, 854, 480);
    SDL_RenderSetLogicalSize(r, 1066, 600);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    char path[800];
    snprintf(path, sizeof path, "%sDejaVuSans-Bold.ttf", dir);
    // FreeType seeks repeatedly on glyph and size changes. Keep the small
    // theme font in memory until TTF_CloseFont releases its RWops.
    size_t bytes = 0;
    font_data = SDL_LoadFile(path, &bytes);
    if (font_data) {
        SDL_RWops *stream = SDL_RWFromConstMem(font_data, (int)bytes);
        if (stream)
            font = TTF_OpenFontRW(stream, 1, 24);
    }
    if (!font)
        font = TTF_OpenFont(path, 24);
    snprintf(path, sizeof path, "%sjapanese.ttf", dir);
    wide_data = SDL_LoadFile(path, &bytes);
    if (wide_data)
        wide = TTF_OpenFontRW(SDL_RWFromConstMem(wide_data, (int)bytes), 1, 24);
    config_load(root);
    char app[640];
    config_app_dir(app, sizeof app);
    lang_load(app, config.lang);
#ifndef CAPTURE
    if (!config.welcomed)
        setup_open(SETUP_GUIDE);
#endif
    return font && get("zuppi-stage.png", 0)->t;
}
bool display_running(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_QUIT)
            return false;
#ifndef CAPTURE
        else if (e.type == SDL_APP_WILLENTERBACKGROUND)
            power_session(false);
        else if (e.type == SDL_APP_DIDENTERFOREGROUND)
            power_session(true);
#endif
    return true;
}
static Item avatars[FACE_MOODS][2][PEOPLE], coverReady;
Item *display_item(const char *key, int size) { return get(key, size); }
Item *display_face(int person) { return &avatars[0][r == pad][person]; }
Item *display_mood(int person, int mood) {
    return avatars[mood][r == pad][person].t ? &avatars[mood][r == pad][person] : display_face(person);
}
static void face_set(int person, int mood, SDL_Surface *face) {
    for (int j = 0; j < 2; j++) {
        Item *a = &avatars[mood][j][person];
        if (a->t)
            SDL_DestroyTexture(a->t);
        a->t = face ? SDL_CreateTextureFromSurface(j ? pad : tv, face) : NULL;
    }
}
void avatar_clear(void) {
    for (int mood = 0; mood < FACE_MOODS; mood++)
        for (int i = 0; i < PEOPLE; i++)
            face_set(i, mood, NULL);
}
void avatar_load(int person, int mood, const void *bytes, unsigned n) {
    SDL_Surface *face = IMG_LoadTyped_RW(SDL_RWFromConstMem(bytes, n), 1, "TGA");
    if (!face)
        return;
    face_set(person, mood, face);
    SDL_FreeSurface(face);
}

/* Only Miis with a console account have a picture the console supplies.
   Other Mii Maker Miis show the face icon. */
void avatar_record(int person, const unsigned char *mii) {
    (void)person;
    (void)mii;
}
void avatar_step(void) {}
void ready_art(const SongEntry *e) {
    if (coverReady.t)
        SDL_DestroyTexture(coverReady.t);
    coverReady.t = NULL;
    if (e && *e->cover_file) {
        char path[800];
        snprintf(path, sizeof path, "%s/%s", e->dir_path, e->cover_file);
        SDL_Surface *surface = IMG_Load(path);
        if (surface) {
            SDL_Surface *thumb =
                SDL_CreateRGBSurfaceWithFormat(0, 256, 256, 32, SDL_PIXELFORMAT_RGBA32);
            if (thumb && !SDL_BlitScaled(surface, NULL, thumb, NULL))
                coverReady.t = SDL_CreateTextureFromSurface(tv, thumb);
            SDL_FreeSurface(thumb);
            SDL_FreeSurface(surface);
        }
    }
}
static void art_shutdown(void);
void display_shutdown(void) {
    background_clear();
    art_shutdown();
    ready_art(NULL);
    pad_shutdown();
    avatar_clear();
    for (int j = 0; j < 2; j++)
        for (unsigned i = 0; i < 180; i++)
            if (layers[j][i].t)
                SDL_DestroyTexture(layers[j][i].t);
    if (pad)
        SDL_DestroyRenderer(pad);
    if (padwin)
        SDL_DestroyWindow(padwin);
    if (movie)
        SDL_DestroyTexture(movie);
    if (font)
        TTF_CloseFont(font);
    if (wide)
        TTF_CloseFont(wide);
    SDL_free(wide_data);
    wide = NULL;
    wide_data = NULL;
    SDL_free(font_data);
    if (r)
        SDL_DestroyRenderer(r);
    if (win)
        SDL_DestroyWindow(win);
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
}
static const char *art_kind = "stage";
static bool showing_video;
const char *media_status(void) { return showing_video ? "video" : art_kind; }

void background_clear(void) {
    art_kind = "stage";
    showing_video = false;
    if (backdrop)
        SDL_DestroyTexture(backdrop);
    backdrop = NULL;
}

static bool load_backdrop(const char *folder, const char *file) {
    const char *ext = strrchr(file, '.');
    if (!ext || (strcasecmp(ext, ".jpg") && strcasecmp(ext, ".jpeg") && strcasecmp(ext, ".png") && strcasecmp(ext, ".webp")))
        return false;
    char path[1024];
    if (*file == '/' || strchr(file, ':') || strchr(file, '\\') || strstr(file, "../") ||
        snprintf(path, sizeof path, "%s/%s", folder, file) >= (int)sizeof path)
        return false;
    SDL_Surface *src = IMG_Load(path);
    if (!src)
        return false;

    // Centre-crop to the TV aspect. Limit resident texture memory to one 720p frame.
    int w = SDL_min(src->w, (int)((int64_t)src->h * 16 / 9));
    int h = SDL_min(src->h, (int)((int64_t)src->w * 9 / 16));
    w = SDL_max(1, w);
    h = SDL_max(1, h);
    SDL_Rect area = {(src->w - w) / 2, (src->h - h) / 2, w, h};
    crop = (SDL_Rect){0, 0, SDL_min(w, 1280), SDL_min(h, 720)};
    SDL_Surface *scaled = SDL_CreateRGBSurfaceWithFormat(0, crop.w, crop.h, 32, SDL_PIXELFORMAT_RGBA32);
    if (scaled) {
        SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
        if (SDL_BlitScaled(src, &area, scaled, NULL) == 0)
            backdrop = SDL_CreateTextureFromSurface(tv, scaled);
        SDL_FreeSurface(scaled);
    }
    SDL_FreeSurface(src);
    if (!backdrop)
        return false;
    SDL_SetTextureBlendMode(backdrop, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(backdrop, 155, 155, 155);
    return true;
}

// Resolve once before starting the audio clock. Never consult the cover cache.
void background_load(const char *folder, const Song *song) {
    background_clear();
    if (load_backdrop(folder, song->background_file)) {
        art_kind = "chart";
        return;
    }
    DIR *d = opendir(folder);
    struct dirent *entry;
    while (d && !backdrop && (entry = readdir(d))) {
        const char *name = entry->d_name;
        if (*name == '.' || !strcasecmp(name, song->cover_file) ||
            !strcasecmp(name, song->background_file))
            continue;
        for (const char *tag = strchr(name, '['); tag; tag = strchr(tag + 1, '[')) {
            if (!strncasecmp(tag, "[BG]", 4)) {
                load_backdrop(folder, name);
                break;
            }
        }
    }
    if (d) closedir(d);
    if (backdrop) art_kind = "BG";
    else if (load_backdrop(folder, song->cover_file)) art_kind = "cover";
}

bool video_pixels(void *rgba, int w, int h) {
    if (!movie)
        movie = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, 352, 288);
    if (!movie)
        return false;
    SDL_Rect src = {0, 0, w, h};
    if (rgba) {
        // The Wii U SDL partial update path flushes from the end of the copy
        // when the decoder and GPU row strides differ. Lock the surface directly.
        void *dst;
        int stride;
        if (SDL_LockTexture(movie, &src, &dst, &stride)) return false;
        for (int y = 0; y < h; ++y)
            memcpy((Uint8 *)dst + y * stride, (Uint8 *)rgba + y * w * 4, w * 4);
        SDL_UnlockTexture(movie);
        SDL_SetTextureBlendMode(movie, SDL_BLENDMODE_NONE);
    }
    SDL_SetTextureColorMod(movie, 125, 125, 125);
    return SDL_RenderCopy(r, movie, &src, NULL) == 0;
}
/* Draws the first `shown` pixels of a window into a line of text, fading the
   edges where the line carries on. */
static void text_window(Item *p, int from, int shown, int window, int x, int y, float scale, bool before,
                        bool after) {
    const int fade = 56, step = 8;
    for (int at = 0; at < shown;) {
        int edge = before && at < fade ? at : after && at >= window - fade ? window - at - step : fade;
        int width = edge < fade ? step
                    : after     ? SDL_max(step, window - fade - at)
                                : shown - at;
        width = SDL_min(width, shown - at);
        SDL_SetTextureAlphaMod(p->t, edge >= fade ? 255 : SDL_max(edge, 0) * 255 / fade);
        SDL_Rect src = {from + at, 0, width, p->h};
        SDL_Rect dst = {x + (int)(at * scale), y, (int)((at + width) * scale) - (int)(at * scale),
                        (int)(p->h * scale)};
        SDL_RenderCopy(r, p->t, &src, &dst);
        at += width;
    }
}
void display_lyrics(const Song *s, int line, float beat, int cy, int size, unsigned color, int slot, int cx, int maxWidth) {
    if (line < 0 || line >= s->line_count)
        return;
    const SongLine *l = s->lines + line;
    /* Build prefix widths once per line, including the font's kerning. */
    typedef struct {
        char words[1024];
        int widths[1025];
    } Layout;
    static Layout layouts[MAX_SINGERS];
    static int sizes[MAX_SINGERS];
    Layout *layout = &layouts[slot];
    if (sizes[slot] != size) {
        sizes[slot] = size;
        layout->words[0] = 0;
    }
    char text[1024] = {0};
    int used = 0, progress = 0;
    for (int i = 0; i < l->note_count; i++) {
        SongNote *n = s->notes + l->first_note + i;
        int len = strlen(n->syllable);
        if (used + len >= sizeof text)
            break;
        memcpy(text + used, n->syllable, len + 1);
        used += len;
    }
    if (strcmp(layout->words, text)) {
        strcpy(layout->words, text);
        memset(layout->widths, 0, sizeof layout->widths);
    }
    int offset = 0;
    for (int i = 0; i < l->note_count; i++) {
        SongNote *n = s->notes + l->first_note + i;
        int next = offset + strlen(n->syllable);
        if (next > used || beat < n->beat)
            break;
        if (next && !layout->widths[next]) {
            TTF_SetFontSize(font, size);
            char saved = text[next];
            text[next] = 0;
            TTF_SizeUTF8(font, text, &layout->widths[next], NULL);
            text[next] = saved;
        }
        int before = layout->widths[offset], after = layout->widths[next];
        progress = before + (int)((after - before) * fminf(1, (beat - n->beat) / n->duration));
        offset = next;
    }
    if (!used)
        return;
    Item *p = get(text, size);
    if (!p->t || !p->w)
        return;
    /* A long line shrinks a little; past that it scrolls with the singing
       (or, for the line to come, shrinks a little further and fades out). */
    bool active = beat > -1e7f;
    float scale = fminf(1, maxWidth / (float)p->w);
    scale = fmaxf(scale, active ? .9f : .75f);
    int window = SDL_min(p->w, (int)(maxWidth / scale));
    int from = active ? SDL_clamp(progress - window * 2 / 5, 0, p->w - window) : 0;
    int w = (int)(window * scale), h = (int)(p->h * scale);
    int x = cx - w / 2, y = cy - h / 2;
    bool before = from > 0, after = from + window < p->w;
    SDL_SetTextureBlendMode(p->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(p->t, 0, 0, 0);
    text_window(p, from, window, window, x + 2, y + 2, scale, before, after);
    SDL_SetTextureColorMod(p->t, 255, 255, 255);
    text_window(p, from, window, window, x, y, scale, before, after);
    if (progress > from) {
        int lit = SDL_min(progress - from, window);
        SDL_SetTextureColorMod(p->t, color >> 16, color >> 8, color);
        text_window(p, from, lit, window, x, y, scale, before, after);
        /* The bouncing ball marks where the singing has reached. */
        int bounce = (int)(5 * fabsf(sinf(beat * 3.14159265f / 2)));
        SDL_Rect dot = {x + (int)(lit * scale) - 8, y - 8 - bounce, 16, 16};
        Item *ball = get("[sing]LyricsBall.png", 0);
        if (ball->t)
            SDL_RenderCopy(r, ball->t, NULL, &dot);
    }
    SDL_SetTextureAlphaMod(p->t, 255);
}
Item *display_ready_cover(void) { return &coverReady; }
void display_media(const UI *u) {
#ifdef ZUPPI_TVTOUR
    if (tv_flat >= 0) {
        SDL_SetRenderDrawColor(r, tv_flat, tv_flat, tv_flat, 255);
        SDL_RenderFillRect(r, NULL);
        return;
    }
#endif
    showing_video = u->playing_video && video_draw(u->position);
    if (!showing_video && backdrop)
        SDL_RenderCopy(r, backdrop, &crop, NULL);
}
/* The decoder thread owns the surface until ready. Only the main thread
   creates GX2 textures, and a superseded selection never replaces current art. */
static struct {
    SDL_Thread *thread;
    SDL_atomic_t ready;
    char path[900];
    SDL_Surface *pixels;
    Item item, stageCover;
    int requested, loaded;
} art = {.requested = -1, .loaded = -1};

static int decode_cover(void *unused) {
    (void)unused;
    SDL_Surface *s = IMG_Load(art.path);
    if (s && (s->w > 288 || s->h > 288)) {
        SDL_Surface *small =
            SDL_CreateRGBSurfaceWithFormat(0, 288, 288, 32, SDL_PIXELFORMAT_RGBA32);
        if (small && SDL_BlitScaled(s, NULL, small, NULL) < 0) {
            SDL_FreeSurface(small);
            small = NULL;
        }
        SDL_FreeSurface(s);
        s = small;
    }
    art.pixels = s;
    SDL_AtomicSet(&art.ready, 1);
    return 0;
}
static void art_shutdown(void) {
    if (art.thread)
        SDL_WaitThread(art.thread, NULL);
    SDL_FreeSurface(art.pixels);
    if (art.item.t)
        SDL_DestroyTexture(art.item.t);
    if (art.stageCover.t)
        SDL_DestroyTexture(art.stageCover.t);
}
Item *display_cover(const SongEntry *e, int id) {
    if (art.thread && SDL_AtomicGet(&art.ready)) {
        SDL_WaitThread(art.thread, NULL);
        art.thread = NULL;
        if (art.item.t)
            SDL_DestroyTexture(art.item.t);
        art.item.t = art.pixels ? SDL_CreateTextureFromSurface(pad, art.pixels) : NULL;
        if (art.stageCover.t)
            SDL_DestroyTexture(art.stageCover.t);
        art.stageCover.t = art.pixels ? SDL_CreateTextureFromSurface(tv, art.pixels) : NULL;
        SDL_FreeSurface(art.pixels);
        art.pixels = NULL;
        art.loaded = art.requested;
    }
    if (!art.thread && art.loaded != id) {
        art.requested = id;
        if (!e->missing && (!e->nas || e->cover_cached) && e->cover_file[0])
            snprintf(art.path, sizeof art.path, "%s/%s", e->dir_path, e->cover_file);
        else
            snprintf(art.path, sizeof art.path, "%szuppi-icon256.png", dir);
        SDL_AtomicSet(&art.ready, 0);
        art.thread = SDL_CreateThreadWithStackSize(decode_cover, "cover", 256 * 1024, NULL);
        if (!art.thread)
            art.requested = -1;
    }
    return art.loaded == id && art.item.t ? &art.item : NULL;
}
Item *display_stage_cover(int id) { return art.loaded == id && art.stageCover.t ? &art.stageCover : NULL; }
#ifdef ZUPPI_TOUR
#include <gx2/event.h>
static SDL_Texture *tour_frame;
/* The Wii U SDL2 readback steps through the colour buffer in pixels where it
   means bytes, so only every fourth row it returns is a real one: row 4n is
   screen row n. Draw off screen, then read the frame back a quarter at a time. */
static void tour_save(void) {
    SDL_Surface *part = SDL_CreateRGBSurfaceWithFormat(0, 854, 480, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *full = SDL_CreateRGBSurfaceWithFormat(0, 854, 480, 32, SDL_PIXELFORMAT_RGBA32);
    char file[900];
    bool ok = part && full;
    SDL_SetRenderTarget(pad, NULL);
    for (int k = 0; ok && k < 4; k++) {
        SDL_Rect from = {0, k * 120, 854, 120}, to = {0, 0, 854, 120};
        SDL_RenderCopy(pad, tour_frame, &from, &to);
        SDL_RenderFlush(pad);
        GX2DrawDone(); /* the readback does not wait for the GPU */
        ok = !SDL_RenderReadPixels(pad, NULL, part->format->format, part->pixels, part->pitch);
        for (int n = 0; ok && n < 120; n++)
            memcpy((Uint8 *)full->pixels + (k * 120 + n) * full->pitch,
                   (Uint8 *)part->pixels + 4 * n * part->pitch, 854 * 4);
    }
    SDL_RenderCopy(pad, tour_frame, NULL, NULL);
    snprintf(file, sizeof file, "%sshots", dir);
    mkdir(file, 0777);
    snprintf(file, sizeof file, "%sshots/%s.png", dir, tour_shot_name);
    if (ok)
        IMG_SavePNG(full, file);
    SDL_FreeSurface(part);
    SDL_FreeSurface(full);
    SDL_DestroyTexture(tour_frame);
    tour_frame = NULL;
    tour_shot_name = NULL;
}
#endif

#ifdef ZUPPI_TVTOUR
#include <gx2/event.h>
const char *tv_shot_name;
unsigned long long tv_ticks;
int tv_passes = 1;
static SDL_Texture *tv_frame;
/* Same colour buffer readback workaround as the GamePad tour. */
static void tv_save(void) {
    SDL_Surface *part = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *full = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_RGBA32);
    char file[900];
    bool ok = part && full;
    SDL_SetRenderTarget(tv, NULL);
    SDL_RenderSetLogicalSize(tv, 1280, 720);
    SDL_SetTextureBlendMode(tv_frame, SDL_BLENDMODE_NONE);
    for (int k = 0; ok && k < 4; k++) {
        SDL_Rect from = {0, k * 180, 1280, 180}, to = {0, 0, 1280, 180};
        SDL_RenderCopy(tv, tv_frame, &from, &to);
        SDL_RenderFlush(tv);
        GX2DrawDone();
        ok = !SDL_RenderReadPixels(tv, NULL, part->format->format, part->pixels, part->pitch);
        for (int n = 0; ok && n < 180; n++)
            memcpy((Uint8 *)full->pixels + (k * 180 + n) * full->pitch,
                   (Uint8 *)part->pixels + 4 * n * part->pitch, 1280 * 4);
    }
    SDL_RenderCopy(tv, tv_frame, NULL, NULL);
    snprintf(file, sizeof file, "%sshots/%s.png", dir, tv_shot_name);
    if (ok)
        IMG_SavePNG(full, file);
    SDL_RenderSetLogicalSize(tv, 1066, 600);
    SDL_FreeSurface(part);
    SDL_FreeSurface(full);
    SDL_DestroyTexture(tv_frame);
    tv_frame = NULL;
    tv_shot_name = NULL;
}
#endif

static void present(Screen page, int controller) {
#ifdef CAPTURE
    int w = controller ? 854 : 1280, h = controller ? 480 : 720;
    SDL_Surface *shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    char path[80];
    snprintf(path, sizeof path, "/tmp/%d%s.png", page, controller ? "-pad" : "");
    if (SDL_RenderReadPixels(r, NULL, shot->format->format, shot->pixels, shot->pitch) ||
        IMG_SavePNG(shot, path))
        abort();
    SDL_FreeSurface(shot);
#else
    (void)page;
    (void)controller;
#endif
#ifdef ZUPPI_TOUR
    if (controller && tour_frame)
        tour_save();
#endif
#ifdef ZUPPI_TVTOUR
    if (!controller && tv_frame)
        tv_save();
#endif
    SDL_RenderPresent(r);
}
/* Karaoke without video or artwork still has the theme's stage behind it. */
static void tv_frame_draw(Screen page, const UI *u) {
    SDL_SetRenderDrawColor(r, 7, 29, 66, 255);
    if (page == SING || page == PAUSE)
        pic("zuppi-stage.png", -161 + (int)(26 * sin(tick * .00038)),
            -16 + (int)(15 * cos(tick * .00046)), 1122, 632, WHITE, 255);
    tv_draw(r, page, u, tick, tick - changed);
}
void draw(Screen page, const UI *u) {
    static int generation;
    if (generation != u->party.generation) {
        generation = u->party.generation;
        art.loaded = art.requested = -1;
    }
    tick = SDL_GetTicks();
    if (last != (int)page) {
        changed = tick;
        last = page;
    }
    for (int i = 0; i < 2; i++) {
        r = i ? pad : tv;
        cache = layers[i];
#ifdef ZUPPI_TVTOUR
        Uint64 before = SDL_GetPerformanceCounter();
        if (!i && tv_shot_name) {
            tv_frame = SDL_CreateTexture(tv, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
            if (tv_frame) {
                SDL_SetRenderTarget(tv, tv_frame);
                SDL_RenderSetLogicalSize(tv, 1066, 600);
            }
        }
#endif
        SDL_SetRenderDrawColor(r, 7, 29, 66, 255);
        SDL_RenderClear(r);
        if (!i) {
            tv_frame_draw(page, u);
#ifdef ZUPPI_TVTOUR
            for (int pass = 1; pass < tv_passes; pass++)
                tv_frame_draw(page, u);
#endif
        } else
        {
#ifdef ZUPPI_TOUR
            if (tour_shot_name && !tour_frame) {
                tour_frame = SDL_CreateTexture(pad, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 854, 480);
                if (tour_frame)
                    SDL_SetRenderTarget(pad, tour_frame);
            }
#endif
            pad_draw(r, page, u);
        }
        if (page != MESSAGE && tick - changed < 200) {
            if (!i && (page == SING || page == PAUSE))
                box(-133, 0, 1066, 600, 0x001234, 115 - (tick - changed) * 115 / 200);
            else {
                SDL_SetRenderDrawColor(r, 255, 255, 255, 150 - (tick - changed) * 150 / 200);
                SDL_RenderFillRect(r, NULL);
            }
        }
#ifdef ZUPPI_TVTOUR
        if (!i) {
            tv_ticks += SDL_GetPerformanceCounter() - before;
        }
#endif
        present(page, i);
    }
    r = tv;
    cache = layers[0];
}
