// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include "party.h"
void library_tick(Party *p, SongBrowser *b, const char *root, bool publish);
void library_stop(void);
void library_pin(const SongEntry *e);
bool library_ready(const SongEntry *e);
