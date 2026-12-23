// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "pad_kit.h"
#include "lang.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static SDL_Renderer *out;
static unsigned now;
static int press_x = -1, press_y = -1;
static unsigned press_at;

/* Rounded rectangles are rasterised once per size, white with soft edges, then
   tinted. That keeps a screen full of buttons to one draw call each. */
typedef struct {
    int w, h, radius, shaded;
    unsigned used;
    SDL_Texture *t;
} Shape;
/* Textures belong to one renderer, so the TV and the GamePad each keep a set. */
typedef struct {
    SDL_Renderer *owner;
    Shape shapes[96];
    SDL_Texture *icons[ICON_COUNT];
} Bank;
static Bank banks[2], *bank = banks;
#define shapes bank->shapes
#define icons bank->icons
static unsigned stamp;

void kit_begin(SDL_Renderer *renderer, unsigned tick) {
    out = renderer;
    now = tick;
    bank = banks[0].owner == renderer || !banks[0].owner ? banks : banks + 1;
    bank->owner = renderer;
    SDL_SetRenderDrawBlendMode(out, SDL_BLENDMODE_BLEND);
}
void kit_press(int x, int y, unsigned at) {
    press_x = x;
    press_y = y;
    press_at = at;
}
void kit_shutdown(void) {
    for (int k = 0; k < 2; k++) {
        bank = banks + k;
        for (unsigned i = 0; i < sizeof shapes / sizeof shapes[0]; i++)
            if (shapes[i].t)
                SDL_DestroyTexture(shapes[i].t);
        for (int i = 0; i < ICON_COUNT; i++)
            if (icons[i])
                SDL_DestroyTexture(icons[i]);
    }
    memset(banks, 0, sizeof banks);
    bank = banks;
}

static SDL_Texture *upload(SDL_Surface *s) {
    SDL_Texture *t = SDL_CreateTextureFromSurface(out, s);
    SDL_FreeSurface(s);
    if (t)
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

static SDL_Texture *shape(int w, int h, int radius, int shaded) {
    Shape *slot = shapes;
    for (unsigned i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        Shape *s = shapes + i;
        if (s->t && s->w == w && s->h == h && s->radius == radius && s->shaded == shaded) {
            s->used = ++stamp;
            return s->t;
        }
        if (s->used < slot->used)
            slot = s;
    }
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s)
        return NULL;
    for (int y = 0; y < h; y++) {
        Uint8 *p = (Uint8 *)s->pixels + y * s->pitch;
        /* A soft falloff toward the base, without a hard gloss line. */
        float v = (y + .5f) / h;
        int light = !shaded ? 255 : 255 - (int)(v * v * 22);
        for (int x = 0; x < w; x++, p += 4) {
            float dx = fmaxf(fmaxf(radius - (x + .5f), x + .5f - (w - radius)), 0);
            float dy = fmaxf(fmaxf(radius - (y + .5f), y + .5f - (h - radius)), 0);
            float cover = radius + .5f - sqrtf(dx * dx + dy * dy);
            p[0] = p[1] = p[2] = light;
            p[3] = cover >= 1 ? 255 : cover <= 0 ? 0 : (int)(cover * 255);
        }
    }
    if (slot->t)
        SDL_DestroyTexture(slot->t);
    *slot = (Shape){w, h, radius, shaded, ++stamp, upload(s)};
    return slot->t;
}

static void tint(SDL_Texture *t, unsigned colour, int alpha) {
    SDL_SetTextureColorMod(t, colour >> 16, colour >> 8, colour);
    SDL_SetTextureAlphaMod(t, alpha);
}

void kit_fill(int x, int y, int w, int h, unsigned c, int a) {
    SDL_Rect d = {x, y, w, h};
    SDL_SetRenderDrawColor(out, c >> 16, c >> 8, c, a);
    SDL_RenderFillRect(out, &d);
}

static void draw_shape(Rect r, int radius, int shaded, unsigned colour, int alpha) {
    if (r.w <= 0 || r.h <= 0)
        return;
    radius = SDL_min(radius, SDL_min(r.w, r.h) / 2);
    SDL_Texture *t = shape(r.w, r.h, radius, shaded);
    if (!t)
        return;
    tint(t, colour, alpha);
    SDL_Rect d = {r.x, r.y, r.w, r.h};
    SDL_RenderCopy(out, t, NULL, &d);
}
void kit_round(Rect r, int radius, unsigned colour, int alpha) { draw_shape(r, radius, 0, colour, alpha); }
void kit_shaded(Rect r, int radius, unsigned colour, int alpha) { draw_shape(r, radius, 1, colour, alpha); }

void kit_panel(Rect r, unsigned colour) {
    kit_round((Rect){r.x, r.y + 3, r.w, r.h}, 16, 0x2a6e9e, 34);
    kit_round(r, 16, EDGE, 255);
    kit_round((Rect){r.x + 2, r.y + 2, r.w - 4, r.h - 4}, 14, colour, 255);
}

/* Progress and level bars clip one pill, so any fill width stays rounded. */
void kit_bar(Rect r, int permille, unsigned colour) {
    kit_round(r, r.h / 2, 0xd3e7f6, 255);
    int w = r.w * SDL_clamp(permille, 0, 1000) / 1000;
    SDL_Texture *t = w > 0 ? shape(r.w, r.h, r.h / 2, 1) : NULL;
    if (!t)
        return;
    tint(t, colour, 255);
    SDL_Rect src = {0, 0, w, r.h}, dst = {r.x, r.y, w, r.h};
    SDL_RenderCopy(out, t, &src, &dst);
}

/* ---- Icons: tiny signed shapes on a unit square, 4x4 supersampled. ---- */
static bool disc(float x, float y, float cx, float cy, float r) {
    return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}
static bool rect(float x, float y, float x0, float y0, float x1, float y1) {
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}
static bool stroke(float x, float y, float ax, float ay, float bx, float by, float width) {
    float dx = bx - ax, dy = by - ay, t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    t = fminf(1, fmaxf(0, t));
    return disc(x, y, ax + t * dx, ay + t * dy, width / 2);
}
static bool triangle(float x, float y, float ax, float ay, float bx, float by, float cx, float cy) {
    float d1 = (x - bx) * (ay - by) - (ax - bx) * (y - by);
    float d2 = (x - cx) * (by - cy) - (bx - cx) * (y - cy);
    float d3 = (x - ax) * (cy - ay) - (cx - ax) * (y - ay);
    return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}
static bool inside(Icon icon, float x, float y) {
    float d = sqrtf((x - .5f) * (x - .5f) + (y - .5f) * (y - .5f));
    switch (icon) {
    case ICON_NOTE:
        return disc(x, y, .27f, .76f, .17f) || disc(x, y, .72f, .66f, .17f) ||
               stroke(x, y, .41f, .75f, .41f, .2f, .09f) || stroke(x, y, .86f, .65f, .86f, .1f, .09f) ||
               stroke(x, y, .41f, .23f, .86f, .13f, .16f);
    case ICON_QUEUE:
        for (int i = 0; i < 3; i++)
            if (disc(x, y, .16f, .24f + i * .26f, .09f) || stroke(x, y, .38f, .24f + i * .26f, .86f, .24f + i * .26f, .15f))
                return true;
        return false;
    case ICON_PEOPLE:
        return disc(x, y, .35f, .31f, .19f) || disc(x, y, .72f, .38f, .14f) ||
               (disc(x, y, .35f, .94f, .34f) && y < .9f) || (disc(x, y, .76f, .9f, .23f) && y < .9f && x > .68f);
    case ICON_SPEAKER:
        return rect(x, y, .08f, .36f, .28f, .64f) || triangle(x, y, .2f, .5f, .52f, .14f, .52f, .86f) ||
               (x > .6f && fabsf(y - .5f) < (x - .42f) && ((d > .17f && d < .25f) || (d > .34f && d < .43f)));
    case ICON_COG: {
        float a = atan2f(y - .5f, x - .5f);
        return d > .14f && (d < .33f || (d < .47f && cosf(a * 8) > .25f));
    }
    case ICON_SEARCH: {
        float e = sqrtf((x - .41f) * (x - .41f) + (y - .41f) * (y - .41f));
        return (e < .34f && e > .22f) || stroke(x, y, .64f, .64f, .86f, .86f, .16f);
    }
    case ICON_PLAY: return triangle(x, y, .24f, .12f, .88f, .5f, .24f, .88f);
    case ICON_PAUSE: return rect(x, y, .2f, .14f, .4f, .86f) || rect(x, y, .6f, .14f, .8f, .86f);
    case ICON_SKIP:
        return triangle(x, y, .06f, .18f, .46f, .5f, .06f, .82f) || triangle(x, y, .44f, .18f, .84f, .5f, .44f, .82f) ||
               rect(x, y, .82f, .18f, .95f, .82f);
    case ICON_STOP: return rect(x, y, .2f, .2f, .8f, .8f);
    case ICON_PLUS: return stroke(x, y, .5f, .16f, .5f, .84f, .18f) || stroke(x, y, .16f, .5f, .84f, .5f, .18f);
    case ICON_MINUS: return stroke(x, y, .16f, .5f, .84f, .5f, .18f);
    case ICON_CROSS: return stroke(x, y, .22f, .22f, .78f, .78f, .17f) || stroke(x, y, .78f, .22f, .22f, .78f, .17f);
    case ICON_REFRESH:
        return (d > .24f && d < .39f && !(x > .5f && y < .5f && y > .24f)) ||
               triangle(x, y, .56f, .34f, .96f, .34f, .76f, .6f);
    case ICON_UP: return stroke(x, y, .2f, .64f, .5f, .34f, .17f) || stroke(x, y, .5f, .34f, .8f, .64f, .17f);
    case ICON_DOWN: return stroke(x, y, .2f, .36f, .5f, .66f, .17f) || stroke(x, y, .5f, .66f, .8f, .36f, .17f);
    case ICON_BACK: return stroke(x, y, .64f, .2f, .34f, .5f, .17f) || stroke(x, y, .34f, .5f, .64f, .8f, .17f);
    case ICON_MIC: {
        float e = sqrtf((x - .5f) * (x - .5f) + (y - .46f) * (y - .46f));
        return stroke(x, y, .5f, .2f, .5f, .46f, .3f) || (e > .25f && e < .34f && y > .46f) ||
               stroke(x, y, .5f, .78f, .5f, .92f, .09f) || stroke(x, y, .33f, .93f, .67f, .93f, .09f);
    }
    case ICON_FACE: /* eyes and a smile, drawn over a coloured disc */
        return disc(x, y, .35f, .4f, .075f) || disc(x, y, .65f, .4f, .075f) || (d > .22f && d < .3f && y > .6f);
    case ICON_CHECK: return stroke(x, y, .18f, .52f, .4f, .74f, .17f) || stroke(x, y, .4f, .74f, .84f, .28f, .17f);
    case ICON_EXIT:
        return rect(x, y, .1f, .1f, .2f, .9f) || rect(x, y, .1f, .1f, .56f, .2f) || rect(x, y, .1f, .8f, .56f, .9f) ||
               stroke(x, y, .36f, .5f, .82f, .5f, .11f) || triangle(x, y, .68f, .3f, .94f, .5f, .68f, .7f);
    case ICON_HOME:
        return triangle(x, y, .04f, .52f, .5f, .08f, .96f, .52f) ||
               (rect(x, y, .2f, .46f, .8f, .9f) && !rect(x, y, .4f, .64f, .6f, .9f));
    default: return false;
    }
}

void kit_icon(Icon icon, int cx, int cy, int size, unsigned colour) {
    if (icon >= ICON_COUNT)
        return;
    if (!icons[icon]) {
        enum { N = 64 };
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, N, N, 32, SDL_PIXELFORMAT_RGBA32);
        if (!s)
            return;
        for (int y = 0; y < N; y++) {
            Uint8 *p = (Uint8 *)s->pixels + y * s->pitch;
            for (int x = 0; x < N; x++, p += 4) {
                int hits = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++)
                        hits += inside(icon, (x + (i + .5f) / 4) / N, (y + (j + .5f) / 4) / N);
                p[0] = p[1] = p[2] = 255;
                p[3] = hits * 255 / 16;
            }
        }
        icons[icon] = upload(s);
    }
    if (!icons[icon])
        return;
    tint(icons[icon], colour, 255);
    SDL_Rect d = {cx - size / 2, cy - size / 2, size, size};
    SDL_RenderCopy(out, icons[icon], NULL, &d);
}

/* Long names are shortened with an ellipsis instead of being squashed. */
static Item *fitted(const char *s, int size, int max, int *width) {
    Item *item = display_item(s, size);
    if (item->w > max * 9 / 8) {
        char cut[200];
        size_t n = (size_t)strlen(s) * max / item->w;
        n = SDL_min(n > 1 ? n - 1 : 1, sizeof cut - 4);
        while (n && ((unsigned char)s[n] & 0xc0) == 0x80)
            n--;
        while (n && s[n - 1] == ' ')
            n--;
        snprintf(cut, sizeof cut, "%.*s\xe2\x80\xa6", (int)n, s);
        item = display_item(cut, size);
    }
    *width = SDL_min(max, item->w);
    return item;
}

void kit_text(const char *s, int x, int cy, int size, int max, unsigned colour, int align) {
    if (!s || !*s || max <= 0)
        return;
    s = tr(s);
    int w;
    Item *item = fitted(s, size, max, &w);
    if (!item->t)
        return;
    if (align == ALIGN_CENTRE)
        x -= w / 2;
    else if (align == ALIGN_RIGHT)
        x -= w;
    SDL_SetTextureBlendMode(item->t, SDL_BLENDMODE_BLEND);
    tint(item->t, colour, 255);
    SDL_Rect d = {x, cy - item->h / 2, w, item->h};
    SDL_RenderCopy(out, item->t, NULL, &d);
}

void kit_button(Rect r, const char *label, int size, Icon icon, unsigned colour, unsigned ink) {
    bool down = now - press_at < 160 && pad_hit(r, press_x, press_y);
    int radius = SDL_min(16, r.h / 2);
    kit_round((Rect){r.x, r.y + 3, r.w, r.h}, radius, 0x1d5f8f, 52);
    if (down)
        r.y += 2;
    if (colour == WHITE_PANEL) {
        kit_round(r, radius, EDGE, 255);
        kit_shaded((Rect){r.x + 2, r.y + 2, r.w - 4, r.h - 4}, radius - 2, colour, 255);
    } else
        kit_shaded(r, radius, colour, 255);
    int cy = r.y + r.h / 2;
    if (!label || !*label) {
        kit_icon(icon, r.x + r.w / 2, cy, SDL_min(r.w, r.h) * 11 / 20, ink);
        return;
    }
    if (icon == NO_ICON) {
        kit_text(label, r.x + r.w / 2, cy, size, r.w - 14, ink, ALIGN_CENTRE);
        return;
    }
    label = tr(label);
    /* Longer translations get smaller type before they are cut short. */
    int room = r.w - (icon == NO_ICON ? 14 : size + 26);
    while (size > 12 && display_item(label, size)->w > room)
        size--;
    int glyph = size + 4, width;
    fitted(label, size, r.w - glyph - 22, &width);
    int x = r.x + (r.w - width - glyph - 8) / 2;
    kit_icon(icon, x + glyph / 2, cy, glyph, ink);
    kit_text(label, x + glyph + 8, cy, size, r.w - glyph - 22, ink, ALIGN_LEFT);
}

void kit_texture(SDL_Texture *t, Rect r, int alpha) {
    if (!t)
        return;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    tint(t, 0xffffff, alpha);
    SDL_Rect d = {r.x, r.y, r.w, r.h};
    SDL_RenderCopy(out, t, NULL, &d);
}

/* The account Mii face on a disc of the singer's colour; guests get a smiley. */
void kit_face(int person, unsigned colour, int cx, int cy, int size) {
    kit_round((Rect){cx - size / 2, cy - size / 2, size, size}, size / 2, colour, 255);
    Item *face = display_face(person);
    if (face->t) {
        int inner = size * 9 / 10;
        kit_texture(face->t, (Rect){cx - inner / 2, cy - inner / 2, inner, inner}, 255);
    } else
        kit_icon(ICON_FACE, cx, cy, size * 9 / 10, INK);
}
