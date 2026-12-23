// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "song_browser.h"
#include "song_parser.h"
#include "config.h"
#ifdef ESPRESSO
#include <vpad/input.h>
#endif
#include <sys/stat.h>
#include <errno.h>
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>

/* ---- header-only .txt scanner -------------------------------------------- */

static void s_trim_crlf(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n-1] == '\r' || s[n-1] == '\n')) s[--n] = '\0';
}

static void s_comma_to_dot(char *s) {
    for (; *s; s++) if (*s == ',') *s = '.';
}

static bool scan_song_header(const char *txt_path, SongEntry *e) {
    FILE *f = fopen(txt_path, "r");
    if (!f) return false;

    TextEncoding encoding = text_encoding(f);
    char bytes[512], raw[1536];
    bool got_title = false, got_artist = false, got_audio = false;

    while (fgets(bytes, sizeof(bytes), f)) {
        s_trim_crlf(bytes);
        text_utf8(raw, sizeof raw, bytes, encoding);
        if (!strncmp(raw, "\xEF\xBB\xBF", 3))
            memmove(raw, raw + 3, strlen(raw + 3) + 1);
        if (!raw[0]) continue;

        if (raw[0] != '#') break;   /* first note line = done with tags */

        const char *colon = strchr(raw + 1, ':');
        if (!colon) continue;

        int klen = (int)(colon - raw - 1);
        if (klen <= 0 || klen > 32) continue;

        char key[33];
        memcpy(key, raw + 1, klen);
        key[klen] = '\0';
        const char *val = colon + 1;

        if      (strcasecmp(key, "TITLE")  == 0) { text_utf8(e->title, sizeof e->title, val, TEXT_UTF8); got_title  = true; }
        else if (strcasecmp(key, "ARTIST") == 0) { text_utf8(e->artist, sizeof e->artist, val, TEXT_UTF8); got_artist = true; }
        else if (strcasecmp(key, "MP3")    == 0) { text_utf8(e->audio_file, sizeof e->audio_file, val, TEXT_UTF8); got_audio = true; }
        else if (strcasecmp(key, "AUDIO")  == 0) { text_utf8(e->audio_file, sizeof e->audio_file, val, TEXT_UTF8); got_audio = true; }
        else if (strcasecmp(key, "COVER")  == 0)   text_utf8(e->cover_file, sizeof e->cover_file, val, TEXT_UTF8);
        else if (strcasecmp(key, "BPM")    == 0) {
            char tmp[32]; strncpy(tmp, val, sizeof(tmp)-1); tmp[sizeof(tmp)-1]='\0';
            s_comma_to_dot(tmp); e->bpm = (float)atof(tmp);
        }
        else if (strcasecmp(key, "GAP")    == 0) {
            char tmp[32]; strncpy(tmp, val, sizeof(tmp)-1); tmp[sizeof(tmp)-1]='\0';
            s_comma_to_dot(tmp); e->gap_ms = (float)atof(tmp);
        }
    }

    if (ferror(f)) {
        fclose(f);
        return false;
    }
    fclose(f);

    /* Require at least TITLE or ARTIST to treat as a valid song */
    return got_title || got_artist || got_audio;
}

/* ---- init / free ---------------------------------------------------------- */

int browser_find(const SongBrowser *b, const char *key) {
    for (int i = 0; i < b->count; i++)
        if (!strcasecmp(b->songs[i].key, key))
            return i;
    return -1;
}

// Read small chart and cover files for same-size edits. Large media only needs
// a size and modification-time check, never decoding or hashing an entire MP3.
static bool fingerprint(const char *path, bool contents, uint32_t *sig) {
    struct stat st;
    if (stat(path, &st)) return false;
    *sig = crc32(*sig, (const Bytef *)&st.st_size, sizeof st.st_size);
    *sig = crc32(*sig, (const Bytef *)&st.st_mtime, sizeof st.st_mtime);
    if (!contents) return true;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)))
        *sig = crc32(*sig, buf, n);
    bool ok = !ferror(f);
    fclose(f);
    return ok;
}

// WUT maps FS_ERROR_END_OF_DIR to ENOENT. POSIX normally leaves errno zero.
static bool scan_folder(const char *dir, SongEntry *e) {
    DIR *sub = opendir(dir);
    if (!sub) return errno == ENOTDIR || errno == ENOENT;
    char chart[256] = "";
    bool ok = true;
    for (;;) {
        errno = 0;
        struct dirent *item = readdir(sub);
        if (!item) { ok = errno == 0 || errno == ENOENT; break; }
        const char *name = item->d_name;
        if (*name == '.') continue;
        const char *ext = strrchr(name, '.');
        if (!ext) continue;
        if (!strcasecmp(ext, ".txt") && strlen(name) < sizeof chart &&
            (!*chart || strcasecmp(name, chart) < 0))
            strcpy(chart, name);
        char path[1024];
        if (snprintf(path,sizeof path,"%s/%s",dir,name) >= (int)sizeof path) continue;
        uint32_t meta = crc32(0, (const Bytef *)name, strlen(name));
        if (!fingerprint(path, false, &meta)) { ok = false; break; }
        e->revision ^= meta;
    }
    closedir(sub);
    if (!ok || !*chart) return ok;
    if (snprintf(e->txt_path, sizeof e->txt_path, "%s/%s", dir, chart) >= (int)sizeof e->txt_path) {
        *e->txt_path = 0;
        return true;
    }
    if (!fingerprint(e->txt_path, true, &e->revision)) return false;
    if (!scan_song_header(e->txt_path, e)) { *e->txt_path = 0; return true; }
    if (*e->cover_file && !strchr(e->cover_file, '/') && !strchr(e->cover_file, '\\')) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, e->cover_file);
        struct stat st;
        if (!stat(path, &st) && st.st_size <= 1024 * 1024 &&
            !fingerprint(path, true, &e->revision)) return false;
    }
    return true;
}

bool browser_scan(SongBrowser *b, const char *root, ScanProgress progress) {
    memset(b, 0, sizeof *b);
    b->songs = calloc(BROWSER_MAX_SONGS + BROWSER_RESERVE, sizeof(SongEntry));
    if (!b->songs) return false;
    char base[512];
    config_songs_dir(base, sizeof base, root);
    DIR *d = opendir(base);
    if (!d) return errno == ENOENT;
    bool ok = true;
    int checked = 0;
    for (;;) {
        errno = 0;
        struct dirent *de = readdir(d);
        if (!de) { ok = errno == 0 || errno == ENOENT; break; }
        if (de->d_name[0] == '.') continue;
        if (progress && !progress(++checked)) { ok = false; break; }
        if (browser_find(b, de->d_name) >= 0) continue;
        SongEntry e = {0};
        if (strlen(de->d_name) >= sizeof e.key ||
            snprintf(e.dir_path,sizeof e.dir_path,"%s/%s",base,de->d_name) >= (int)sizeof e.dir_path)
            continue;
        struct stat st;
        if (stat(e.dir_path, &st)) { ok = false; break; }
        if (!S_ISDIR(st.st_mode)) continue;
        if (!scan_folder(e.dir_path, &e)) { ok = false; break; }
        if (!*e.txt_path) continue;
        if (b->count >= BROWSER_MAX_SONGS) { ok = false; break; }
        strcpy(e.key, de->d_name);
        if (!*e.title) snprintf(e.title, sizeof e.title, "%.127s", e.key);
        b->songs[b->count++] = e;
    }
    closedir(d);
    return ok;
}

bool browser_init(SongBrowser *b, const char *root) {
    return browser_scan(b, root, NULL);
}

void browser_free(SongBrowser *b) {
    for (int i = 0; i < b->count; ++i) free(b->songs[i].nas);
    free(b->songs);
    b->songs = NULL;
    b->count = b->selected = b->scroll_tv = b->scroll_drc = 0;
}

/* ---- input ---------------------------------------------------------------- */

#ifdef ESPRESSO
bool browser_input(SongBrowser *b, uint32_t trigger) {
    if (b->count == 0) return false;

    if (trigger & VPAD_BUTTON_UP) {
        if (b->selected > 0) b->selected--;
    }
    if (trigger & VPAD_BUTTON_DOWN) {
        if (b->selected < b->count - 1) b->selected++;
    }
    /* Page up/down */
    if (trigger & VPAD_BUTTON_L) {
        b->selected -= BROWSER_LIST_ROWS_TV;
        if (b->selected < 0) b->selected = 0;
    }
    if (trigger & VPAD_BUTTON_R) {
        b->selected += BROWSER_LIST_ROWS_TV;
        if (b->selected >= b->count) b->selected = b->count - 1;
    }

    /* Adjust TV scroll window */
    if (b->selected < b->scroll_tv)
        b->scroll_tv = b->selected;
    if (b->selected >= b->scroll_tv + BROWSER_LIST_ROWS_TV)
        b->scroll_tv = b->selected - BROWSER_LIST_ROWS_TV + 1;

    /* Adjust DRC scroll window */
    if (b->selected < b->scroll_drc)
        b->scroll_drc = b->selected;
    if (b->selected >= b->scroll_drc + BROWSER_LIST_ROWS_DRC)
        b->scroll_drc = b->selected - BROWSER_LIST_ROWS_DRC + 1;

    return (trigger & VPAD_BUTTON_A) != 0;
}

#endif
const SongEntry *browser_selected_entry(const SongBrowser *b) {
    if (!b->songs || b->count == 0) return NULL;
    return &b->songs[b->selected];
}
