// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* GamePad touch and navigation. Kept apart from main.c so the host tests can
   walk every path. Touches return the button they stand for, or 0. */
#include "display.h"
#include <stdint.h>

/* Matches the VPAD button bits (asserted in main.c). */
enum {
    PAD_A = 0x8000, PAD_B = 0x4000, PAD_X = 0x2000, PAD_Y = 0x1000,
    PAD_LEFT = 0x0800, PAD_RIGHT = 0x0400, PAD_UP = 0x0200, PAD_DOWN = 0x0100,
    PAD_ZL = 0x0080, PAD_ZR = 0x0040, PAD_PLUS = 0x0008, PAD_MINUS = 0x0004,
};

uint32_t pad_touch(UI *u, Screen state, int x, int y); /* native 854x480 */
/* Handles buttons owned by the current GamePad view and returns what is left
   for the game. */
uint32_t pad_buttons(UI *u, Screen state, uint32_t trig);

void pad_assign_input(UI *u, int row, int id);
void pad_apply_levels(const Cast *c);
void pad_refresh_inputs(UI *u);
