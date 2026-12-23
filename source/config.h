// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* What the player chose on the setup screens, kept in the app folder. */
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char lang[8];
    char songs[256]; /* relative to the SD card root */
    char url[200];   /* network library, http://address[:port][/path] */
    unsigned cache;  /* MiB */
    bool network, welcomed;
} Config;
extern Config config;

void config_load(const char *root);
bool config_save(void); /* also writes or removes nas.txt */
void config_songs_dir(char *out, size_t n, const char *root);
const char *config_root(void);
void config_app_dir(char *out, size_t n);
