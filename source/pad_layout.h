// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* GamePad layout in native 854x480 pixels. Drawing (pad.c) and touch
   (pad_input.c, lineup.c, roster.c) both read these, so they cannot drift. */
#include <stdbool.h>

#define PAD_W 854
#define PAD_H 480

typedef struct {
    int x, y, w, h;
} Rect;

static inline bool pad_hit(Rect r, int x, int y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
#define RECT(name, x, y, w, h) \
    static inline Rect name(void) { return (Rect){x, y, w, h}; }
#define RECTS(name, x, y, w, h) \
    static inline Rect name(int i) { return (Rect){x, y, w, h}; }

/* Permanent navigation. */
enum { TAB_LIBRARY, TAB_QUEUE, TAB_SINGERS, TAB_AUDIO, TAB_COUNT };
RECTS(nav_tab, 66 + i * 180, 8, 174, 54)
RECT(nav_cog, 790, 8, 56, 54)

/* Now playing. */
RECT(bar_primary, 490, 404, 146, 66)
RECT(bar_skip, 646, 404, 96, 66)
RECT(bar_stop, 752, 404, 94, 66)

/* Library and queue share the list. */
#define LIST_ROWS 4
RECTS(list_row, 8, 130 + i * 65, 498, 60)
RECT(list_up, 512, 130, 54, 126)
RECT(list_down, 512, 261, 54, 129)
RECT(side_panel, 572, 130, 274, 260)

RECT(lib_search, 8, 78, 420, 46)
RECT(lib_clear, 434, 78, 46, 46)
RECT(lib_refresh, 486, 78, 46, 46)
RECT(lib_add, 580, 332, 196, 50)
RECT(lib_preview, 784, 332, 54, 50)

RECT(queue_edit, 580, 298, 258, 42)
RECT(queue_up, 580, 344, 82, 42)
RECT(queue_down, 668, 344, 82, 42)
RECT(queue_drop, 756, 344, 82, 42)

enum { KEY_COUNT = 40 };
#define PAD_KEYS "1234567890QWERTYUIOPASDFGHJKL.ZXCVBNM-'/"
RECTS(key_cap, 8 + i % 10 * 84, 132 + i / 10 * 51, 80, 47)
RECTS(key_command, 8 + i * 210, 338, 206, 48) /* clear, space, delete, done */

/* Singers. */
RECT(singers_mode, 650, 76, 196, 40)
RECTS(singer_card, 8 + i * 211, 122, 205, 266)
RECTS(singer_colour, 8 + i * 211, 122, 205, 40)
RECTS(singer_face, 16 + i * 211, 163, 189, 101)
RECTS(singer_level, 16 + i * 211, 264, 189, 36)
RECTS(singer_mic, 16 + i * 211, 304, 189, 36)
RECTS(singer_meter, 16 + i * 211, 344, 189, 36)

/* Audio. */
RECT(music_down, 20, 122, 72, 46)
RECT(music_up, 344, 122, 72, 46)
RECT(vocals_toggle, 690, 78, 146, 40)
RECT(vocals_down, 442, 122, 72, 46)
RECT(vocals_up, 766, 122, 72, 46)
RECTS(audio_card, 8 + i * 211, 180, 205, 208)
RECTS(audio_down, 16 + i * 211, 282, 54, 46)
RECTS(audio_up, 151 + i * 211, 282, 54, 46)
RECTS(audio_mute, 16 + i * 211, 334, 91, 46)
RECTS(audio_more, 114 + i * 211, 334, 91, 46)

RECT(detail_back, 8, 78, 124, 46)
RECT(detail_volume, 8, 140, 274, 160)
RECT(detail_down, 24, 232, 72, 56)
RECT(detail_up, 194, 232, 72, 56)
RECT(detail_reverb, 290, 140, 274, 160)
RECT(detail_tune, 572, 140, 274, 160)

/* Settings. Rows are also the D-pad focus order. */
enum { SET_PREVIEW, SET_VIDEO, SET_LABELS, SET_REFRESH, SET_MICS, SET_STORAGE, SET_GUIDE, SET_MENU, SET_DONE, SET_COUNT };
static inline Rect setting_row(int i) {
    switch (i) {
    case SET_PREVIEW:
    case SET_VIDEO:
    case SET_LABELS: return (Rect){8, 80 + i * 52, 416, 48};
    case SET_REFRESH: return (Rect){446, 148, 386, 44};
    case SET_MICS: return (Rect){276, 244, 140, 40};
    case SET_STORAGE: return (Rect){442, 238, 194, 42};
    case SET_GUIDE: return (Rect){642, 238, 194, 42};
    case SET_MENU: return (Rect){432, 340, 200, 48};
    default: return (Rect){646, 340, 200, 48};
    }
}

RECTS(home_tile, 12 + i * 210, 200, 200, 196)

/* Who's singing (queue add and edit). */
RECT(who_miis, 8, 74, 150, 44)
RECT(who_guests, 164, 74, 110, 44)
RECT(who_more, 280, 74, 74, 44)
RECTS(who_person, 8 + i % 2 * 176, 124 + i / 2 * 70, 170, 64)
RECTS(who_slot, 366, 124 + i * 70, 480, 64)
RECTS(who_level, 544, 128 + i * 70, 104, 56)
RECTS(who_mic, 653, 128 + i * 70, 134, 56)
RECTS(who_remove, 792, 128 + i * 70, 50, 56)
RECT(who_cancel, 8, 410, 190, 60)
RECT(who_confirm, 596, 410, 250, 60)

/* Singer picker. */
RECT(pick_miis, 8, 74, 272, 44)
RECT(pick_guests, 288, 74, 272, 44)
RECT(pick_cancel, 568, 74, 278, 44)
#define PICK_CELLS 12
RECTS(pick_cell, 8 + i % 3 * 282, 126 + i / 3 * 76, 274, 70)

/* Duet parts. */
static inline Rect part_button(int row, int part) { return (Rect){300 + part * 276, 90 + row * 76, 270, 66}; }
RECT(parts_back, 8, 404, 240, 64)
RECT(parts_start, 596, 404, 250, 64)

#undef RECT
#undef RECTS
