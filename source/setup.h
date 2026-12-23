// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* The first-launch guide and the storage screens, drawn over the GamePad. */
#include "display_internal.h"

typedef enum { SETUP_OFF, SETUP_GUIDE, SETUP_STORAGE, SETUP_FOLDER, SETUP_ADDRESS } SetupScreen;
void setup_open(SetupScreen screen);
void setup_close(void);
bool setup_active(void);
const char *setup_title(void);
void setup_draw(const UI *u);
void setup_touch(UI *u, int x, int y);
void setup_buttons(UI *u, uint32_t trig);
