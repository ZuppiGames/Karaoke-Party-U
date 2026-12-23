// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "display.h"
#include <stdint.h>

#ifdef ZUPPI_TOUR
/* Returns the button the current step stands for, or 0. */
uint32_t tour_step(UI *u, Screen state);
extern const char *tour_shot_name; /* set when the next GamePad frame is wanted */
#endif

#ifdef ZUPPI_TVTOUR
void tv_tour(const UI *live, const char *root);
extern const char *tv_shot_name; /* set when the next TV frame is wanted */
extern unsigned long long tv_ticks; /* time spent drawing the TV pass */
extern int tv_passes, tv_flat;            /* draw the TV this many times to find headroom */
#endif
