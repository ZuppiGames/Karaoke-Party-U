// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* Native shapes, icons and text for the GamePad. No image files. */
#include "display_internal.h"
#include "pad_layout.h"

#define INK 0x17355c
#define MUTED_INK 0x5d7896
#define WHITE_PANEL 0xffffff
#define SKY 0x17a3e8
#define SKY_PALE 0xe3f4ff
#define EDGE 0xbfdcf2
#define LEAF 0x2fb865
#define SUN 0xffc52e
#define CORAL 0xee5a6f
#define GREY 0xaebdcc

typedef enum {
    ICON_NOTE, ICON_QUEUE, ICON_PEOPLE, ICON_SPEAKER, ICON_COG, ICON_SEARCH, ICON_PLAY, ICON_PAUSE,
    ICON_SKIP, ICON_STOP, ICON_PLUS, ICON_MINUS, ICON_CROSS, ICON_REFRESH, ICON_UP, ICON_DOWN,
    ICON_BACK, ICON_MIC, ICON_FACE, ICON_CHECK, ICON_EXIT, ICON_HOME, ICON_COUNT
} Icon;

enum { ALIGN_LEFT, ALIGN_CENTRE, ALIGN_RIGHT };

void kit_begin(SDL_Renderer *renderer, unsigned now);
void kit_shutdown(void);
void kit_press(int x, int y, unsigned at); /* last touch, for button feedback */

void kit_fill(int x, int y, int w, int h, unsigned colour, int alpha);
void kit_round(Rect r, int radius, unsigned colour, int alpha);
void kit_shaded(Rect r, int radius, unsigned colour, int alpha);
void kit_panel(Rect r, unsigned colour);
void kit_bar(Rect r, int permille, unsigned colour);
void kit_icon(Icon icon, int cx, int cy, int size, unsigned colour);
void kit_text(const char *s, int x, int cy, int size, int max, unsigned colour, int align);
/* A raised, rounded button with an optional icon left of its label. */
void kit_button(Rect r, const char *label, int size, Icon icon, unsigned colour, unsigned ink);
#define NO_ICON ICON_COUNT
void kit_face(int person, unsigned colour, int cx, int cy, int size);
void kit_texture(SDL_Texture *texture, Rect r, int alpha);
