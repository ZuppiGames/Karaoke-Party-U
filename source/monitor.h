// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "display.h"
#include "levels.h"
unsigned vocal_peak(void);
void vocals_render(const UI *u, int16_t *out, unsigned n);
void vocals_reset(void);
void monitor_tick(UI *u, bool live);
unsigned monitor_underruns(void);
unsigned monitor_repairs(void);
unsigned monitor_starvation(void);
void monitor_close(void);
