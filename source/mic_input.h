// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>

bool     mic_init(void);
void     mic_shutdown(void);
void     mic_poll(void);
bool     mic_is_open(void);
uint32_t mic_sample_rate(void);
