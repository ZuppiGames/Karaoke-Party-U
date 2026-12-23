// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>
bool video_open(const char *path, float gap);
void video_close(void);
bool video_draw(uint32_t ms);
