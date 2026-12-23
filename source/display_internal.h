// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* Shared between the TV renderer (display.c) and the GamePad renderer (pad.c).
   During a GamePad frame the current renderer and texture cache are the pad's. */
#include "display.h"
#include <SDL.h>

typedef struct {
    char key[1024];
    int size, w, h;
    unsigned used;
    SDL_Texture *t;
} Item;

/* size 0 loads an image, otherwise renders text. */
Item *display_item(const char *key, int size);
/* Mii face on the renderer being drawn; .t is NULL when there is none. */
Item *display_face(int person);
/* An expression (MiiExpression), or the normal face if there is none. */
Item *display_mood(int person, int mood);
/* Starts or finishes loading artwork for a song. NULL until it is ready. */
Item *display_cover(const SongEntry *entry, int id);

/* The TV renderer's view of the same resources. */
Item *display_ready_cover(void);      /* art loaded for the song about to play */
Item *display_stage_cover(int id);    /* the selected song's art, if loaded */
void display_media(const UI *ui);     /* music video or still artwork */
/* One lyric line centred on (cx, cy), filling with colour as it is sung. */
void display_lyrics(const Song *song, int line, float beat, int cy, int size, unsigned colour, int slot, int cx,
                    int max);
void tv_draw(SDL_Renderer *renderer, Screen page, const UI *ui, unsigned now, unsigned since);

void pad_draw(SDL_Renderer *renderer, Screen page, const UI *ui);
void pad_shutdown(void);
