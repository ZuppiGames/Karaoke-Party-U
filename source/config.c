// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "config.h"
#include "install.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Config config = {.lang = "en", .songs = "songs", .cache = 1024};
static char sd[256];

const char *config_root(void) { return sd; }
void config_app_dir(char *out, size_t n) { snprintf(out, n, "%s/" ZUPPI_APP_DIR, sd); }

/* A folder below the card root, with no way to climb out of it. */
static bool folder_ok(const char *s) {
    return *s && *s != '/' && !strstr(s, "..") && !strchr(s, '\\');
}

static void file(char *out, size_t n, const char *name) {
    snprintf(out, n, "%s/" ZUPPI_APP_DIR "/%s", sd, name);
}

void config_songs_dir(char *out, size_t n, const char *root) {
    snprintf(out, n, "%s/%s", root, config.songs);
}

void config_load(const char *root) {
    snprintf(sd, sizeof sd, "%s", root);
    char path[640], line[320];
    file(path, sizeof path, "setup.txt");
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *value = strchr(line, '=');
        if (!value) continue;
        *value++ = 0;
        if (!strcmp(line, "language") && strlen(value) < sizeof config.lang)
            strcpy(config.lang, value);
        else if (!strcmp(line, "songs") && strlen(value) < sizeof config.songs && folder_ok(value))
            strcpy(config.songs, value);
        else if (!strcmp(line, "server") && strlen(value) < sizeof config.url)
            strcpy(config.url, value);
        else if (!strcmp(line, "cache"))
            config.cache = (unsigned)strtoul(value, NULL, 10);
        else if (!strcmp(line, "welcomed"))
            config.welcomed = *value == '1';
    }
    if (f) fclose(f);
    /* nas.txt is what the library reads, and may have been written by hand. */
    file(path, sizeof path, "nas.txt");
    f = fopen(path, "r");
    if (f) {
        char url[200];
        unsigned mb;
        if (fscanf(f, "%199s %u", url, &mb) == 2) {
            strcpy(config.url, url);
            config.cache = mb;
            config.network = true;
        }
        fclose(f);
    }
    if (config.cache < 1 || config.cache > 32768) config.cache = 1024;
}

bool config_save(void) {
    char path[640];
    file(path, sizeof path, "setup.txt");
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "language=%s\nsongs=%s\nserver=%s\ncache=%u\nwelcomed=%d\n", config.lang, config.songs,
            config.url, config.cache, config.welcomed);
    bool ok = !fclose(f);
    file(path, sizeof path, "nas.txt");
    if (config.network && *config.url) {
        f = fopen(path, "w");
        if (!f) return false;
        fprintf(f, "%s %u\n", config.url, config.cache);
        ok = !fclose(f) && ok;
    } else
        remove(path);
    return ok;
}
