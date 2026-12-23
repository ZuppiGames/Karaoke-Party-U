// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdint.h>
#include <stdbool.h>

bool     audio_init(void);
void     audio_shutdown(void);

/* Load a 16-bit PCM WAV (mono or stereo; stereo is mixed to mono). */
bool     audio_load(const char *path, char *errmsg, int errmsg_len);
void     audio_free(void);

int audio_tv_peak(void);
int audio_music_gain(void);
void audio_volume(int percent);
void audio_play(void);
void     audio_stop(void);
bool     audio_is_playing(void);

/* Current playback position in milliseconds (source sample rate). */
uint32_t audio_get_position_ms(void);

/* Total duration in milliseconds. */
uint32_t audio_get_duration_ms(void);
