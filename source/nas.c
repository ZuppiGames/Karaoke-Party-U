// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
// Static, trusted LAN HTTP library. The game only ever opens local media.
#include "install.h"
#include "nas.h"
#include "song_parser.h"
#include <ctype.h>
#include <curl/curl.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#define INDEX_LIMIT (2 * 1024 * 1024)
#define FILES 8
typedef struct {
    char name[256];
    unsigned long bytes;
    uint32_t crc;
} Asset;
typedef struct NasSong {
    int count, cover;
    Asset assets[FILES];
} NasSong;

static bool initialized;
void nas_shutdown(void) {
    if (initialized)
        curl_global_cleanup();
    initialized = false;
}

static bool safe_name(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= 256 || *s == '.' || s[n - 1] == '.' || s[n - 1] == ' ' ||
        strpbrk(s, "/\\:*?\"<>|"))
        return false;
    for (; *s; ++s)
        if ((unsigned char)*s < 32)
            return false;
    return true;
}
static bool version_name(const char *s) {
    return strlen(s) == 64 && strspn(s, "0123456789abcdef") == 64;
}
bool nas_url_ok(const char *url) {
    unsigned a, b, c, d;
    int n = 0;
    if (sscanf(url, "http://%3u.%3u.%3u.%3u%n", &a, &b, &c, &d, &n) != 4 || a > 255 || b > 255 ||
        c > 255 || d > 255)
        return false;
    if (!(a == 10 || (a == 192 && b == 168) || (a == 172 && b >= 16 && b <= 31)
#ifdef NAS_TEST
          || a == 127
#endif
          ))
        return false;
    char ip[64];
    snprintf(ip, sizeof ip, "http://%u.%u.%u.%u", a, b, c, d);
    if (strncmp(ip, url, n))
        return false;
    const char *tail = url + n;
    if (*tail == ':') {
        char *end;
        long port = strtol(tail + 1, &end, 10);
        if (port < 1 || port > 65535 || !isdigit((unsigned char)tail[1]))
            return false;
        tail = end;
    }
    return (!*tail || *tail == '/') && !strpbrk(tail, "\\@?# \t\r\n");
}

typedef struct {
    FILE *fp;
    const TransferHooks *hooks;
    uint64_t bytes, max;
    uint32_t crc;
    bool write_error;
} Sink;
static size_t receive_data(char *data, size_t size, size_t count, void *user) {
    Sink *s = user;
    size_t n = size * count;
    if (s->hooks->cancelled() || n > s->max - s->bytes)
        return 0;
    if (fwrite(data, 1, n, s->fp) != n) {
        s->write_error = true;
        return 0;
    }
    s->crc = crc32(s->crc, (const Bytef *)data, n);
    s->bytes += n;
    s->hooks->progress((unsigned)(s->bytes * 100 / s->max));
    return n;
}
static int cancel_transfer(void *user, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return ((Sink *)user)->hooks->cancelled();
}
static FetchResult download(const Nas *nas, const char *folder, const Asset *asset,
                            const char *path, const TransferHooks *hooks) {
    if (!initialized)
        initialized = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    if (!initialized)
        return FETCH_NETWORK;
    CURL *curl = curl_easy_init();
    if (!curl)
        return FETCH_IO;
    char url[2048];
    FetchResult result = FETCH_IO;
    char *a = curl_easy_escape(curl, folder, 0);
    char *b = curl_easy_escape(curl, asset ? asset->name : "songs.tsv", 0);
    if (!a || !b)
        goto done;
    int len = snprintf(url, sizeof url, "%s/%s%s%s", nas->base, a, *folder ? "/" : "", b);
    if (len < 0 || len >= (int)sizeof url)
        goto done;
    Sink sink = {
        .fp = fopen(path, "wb"), .hooks = hooks, .max = asset ? asset->bytes : INDEX_LIMIT};
    if (!sink.fp)
        goto done;
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_PROXY, "");
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2200L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, asset ? 900L : 12L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 512L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 8L);
    curl_easy_setopt(curl, CURLOPT_MAX_RECV_SPEED_LARGE, (curl_off_t)(1024 * 1024));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive_data);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, cancel_transfer);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &sink);
    CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (fclose(sink.fp) || sink.write_error)
        result = FETCH_IO;
    else if (rc || status >= 500)
        result = FETCH_NETWORK;
    else if (status != 200)
        result = FETCH_INVALID;
    else if (asset && (sink.bytes != asset->bytes || sink.crc != asset->crc))
        result = FETCH_INVALID;
    else
        result = FETCH_OK;
    if (result != FETCH_OK)
        remove(path);
done:
    curl_free(a);
    curl_free(b);
    curl_easy_cleanup(curl);
    return result;
}

static bool sized(const char *dir, const Asset *file) {
    char path[800];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", dir, file->name);
    return !stat(path, &st) && S_ISREG(st.st_mode) && (uint64_t)st.st_size == file->bytes;
}
bool nas_local(const SongEntry *e) {
    if (e->missing)
        return false;
    if (!e->nas)
        return true;
    char path[600];
    snprintf(path, sizeof path, "%s/.ready", e->dir_path);
    if (access(path, F_OK))
        return false;
    for (int i = 0; i < e->nas->count; i++)
        if (!sized(e->dir_path, &e->nas->assets[i]))
            return false;
    return true;
}

static bool parse_row(char *line, const Nas *nas, SongBrowser *b) {
    char *state = NULL, *ver = strtok_r(line, "\t", &state);
    char *folder = strtok_r(NULL, "\t", &state), *title = strtok_r(NULL, "\t", &state);
    char *artist = strtok_r(NULL, "\t", &state), *cover = strtok_r(NULL, "\t", &state);
    if (!ver || !version_name(ver) || !folder || !safe_name(folder) || !title || !artist ||
        !cover || strlen(cover) >= 128)
        return false;
    NasSong info = {.cover = -1};
    for (char *item = strtok_r(NULL, "\t", &state); item; item = strtok_r(NULL, "\t", &state)) {
        if (info.count >= FILES)
            return false;
        char *bytes = strchr(item, '|');
        if (!bytes)
            return false;
        *bytes++ = 0;
        if (!safe_name(item) || !isdigit((unsigned char)*bytes))
            return false;
        for (int j = 0; j < info.count; j++)
            if (!strcasecmp(item, info.assets[j].name))
                return false;
        Asset *f = &info.assets[info.count];
        char *end;
        f->bytes = strtoul(bytes, &end, 10);
        if (!f->bytes || f->bytes > 512UL * 1024 * 1024 || *end != '|')
            return false;
        char *hex = end + 1;
        if (strlen(hex) != 8 || strspn(hex, "0123456789abcdef") != 8)
            return false;
        f->crc = strtoul(hex, NULL, 16);
        strcpy(f->name, item);
        if (!strcasecmp(item, cover))
            info.cover = info.count;
        info.count++;
    }
    if (info.count < 2 || (!strcmp(cover, "-") ? info.cover >= 0 : info.cover < 2))
        return false;
    const char *ext = strrchr(info.assets[0].name, '.');
    if (!ext || strcasecmp(ext, ".txt") || info.assets[0].bytes > 2 * 1024 * 1024)
        return false;
    if (browser_find(b, folder) >= 0)
        return true;
    if (b->count >= BROWSER_MAX_SONGS)
        return false;
    SongEntry *e = &b->songs[b->count];
    memset(e, 0, sizeof *e);
    snprintf(e->dir_path, sizeof e->dir_path, "%s/%s", nas->cache, ver);
    if (snprintf(e->txt_path, sizeof e->txt_path, "%s/%s", e->dir_path, info.assets[0].name) >=
        (int)sizeof e->txt_path)
        return false;
    e->nas = malloc(sizeof info);
    if (!e->nas)
        return false;
    *e->nas = info;
    strcpy(e->key, folder);
    snprintf(e->title, sizeof e->title, "%.127s", title);
    snprintf(e->artist, sizeof e->artist, "%.127s", artist);
    strcpy(e->audio_file, info.assets[1].name);
    if (info.cover >= 0) {
        strcpy(e->cover_file, info.assets[info.cover].name);
        e->cover_cached = sized(e->dir_path, &info.assets[info.cover]);
    }
    e->revision = crc32(0, (const Bytef *)ver, 64);
    e->cached = nas_local(e);
    b->count++;
    return true;
}

static void rollback(SongBrowser *b, int start) {
    while (b->count > start)
        free(b->songs[--b->count].nas);
}
static bool read_index(const char *file, const Nas *nas, SongBrowser *b,
                       const TransferHooks *hooks) {
    FILE *fp = fopen(file, "rb");
    if (!fp)
        return false;
    int start = b->count, rows = 0, total = 0;
    char line[4096];
    bool ok = fgets(line, sizeof line, fp) && sscanf(line, "ZUPPI1\t%d", &total) == 1 &&
              total >= 0 && total <= BROWSER_MAX_SONGS;
    while (ok && fgets(line, sizeof line, fp)) {
        if (!strchr(line, '\n') || hooks->cancelled()) {
            ok = false;
            break;
        }
        line[strcspn(line, "\r\n")] = 0;
        ok = parse_row(line, nas, b);
        rows++;
    }
    ok = ok && !ferror(fp) && rows == total;
    fclose(fp);
    if (!ok)
        rollback(b, start);
    return ok;
}

bool nas_catalogue(Nas *nas, SongBrowser *b, const char *root, bool refresh,
                   const TransferHooks *hooks) {
    memset(nas, 0, sizeof *nas);
    char path[512];
    snprintf(path, sizeof path, "%s/" ZUPPI_APP_DIR "/nas.txt", root);
    FILE *fp = fopen(path, "r");
    if (!fp)
        return errno == ENOENT;
    unsigned mb = 0;
    int fields = fscanf(fp, "%319s %u", nas->base, &mb);
    fclose(fp);
    nas->state = NAS_INVALID;
    if (fields != 2 || mb < 1 || mb > 32768 || !nas_url_ok(nas->base))
        return true;
    size_t n = strlen(nas->base);
    while (n && nas->base[n - 1] == '/')
        nas->base[--n] = 0;
    nas->limit = (uint64_t)mb * 1024 * 1024;
    if (snprintf(nas->cache, sizeof nas->cache, "%s/" ZUPPI_CACHE_DIR, root) >=
        (int)sizeof nas->cache)
        return false;
    if (mkdir(nas->cache, 0777) && errno != EEXIST)
        return false;
    snprintf(nas->index, sizeof nas->index, "%s/%08lx.tsv", nas->cache,
             (unsigned long)crc32(0, (const Bytef *)nas->base, n));
    char tmp[512], old[512];
    snprintf(tmp, sizeof tmp, "%s.tmp", nas->index);
    snprintf(old, sizeof old, "%s.old", nas->index);
    if (access(nas->index, F_OK) == -1 && !access(old, F_OK))
        rename(old, nas->index);
    nas->state = NAS_CACHED;
    if (refresh || access(nas->index, F_OK)) {
        FetchResult rc = download(nas, "", NULL, tmp, hooks);
        int start = b->count;
        if (rc == FETCH_OK && read_index(tmp, nas, b, hooks)) {
            remove(old);
            if ((!rename(nas->index, old) || errno == ENOENT) && !rename(tmp, nas->index)) {
                remove(old);
                nas->state = NAS_ONLINE;
                return true;
            }
            rollback(b, start);
            rename(old, nas->index);
        }
        remove(tmp);
        nas->state = rc == FETCH_NETWORK ? NAS_OFFLINE : NAS_INVALID;
    }
    if (access(nas->index, F_OK))
        return true;
    return read_index(nas->index, nas, b, hooks);
}

/* Only remove files listed in our own cache inventory. */
typedef struct {
    char name[65];
    time_t stamp;
    uint64_t bytes;
} Victim;
static int oldest(const void *a, const void *b) {
    time_t x = ((const Victim *)a)->stamp, y = ((const Victim *)b)->stamp;
    return (x > y) - (x < y);
}
static bool inventory(const char *dir, Victim *v, bool erase) {
    char path[800], line[260], owner[600];
    snprintf(owner, sizeof owner, "%s/.zuppi", dir);
    struct stat st;
    if (stat(owner, &st))
        return false;
    v->stamp = st.st_mtime;
    FILE *fp = fopen(owner, "rb");
    if (!fp)
        return false;
    bool ok = fgets(line, sizeof line, fp) && !strcmp(line, "ZUPPI1\n");
    while (ok && fgets(line, sizeof line, fp)) {
        if (!strchr(line, '\n')) {
            ok = false;
            break;
        }
        line[strcspn(line, "\n")] = 0;
        if (!safe_name(line)) {
            ok = false;
            break;
        }
        snprintf(path, sizeof path, "%s/%s", dir, line);
        if (!stat(path, &st)) {
            v->bytes += st.st_size;
            if (erase && remove(path))
                ok = false;
        }
    }
    if (ferror(fp))
        ok = false;
    fclose(fp);
    if (ok && erase) {
        snprintf(path, sizeof path, "%s/.ready", dir);
        remove(path);
        snprintf(path, sizeof path, "%s/.part", dir);
        remove(path);
        remove(owner);
        rmdir(dir);
    }
    return ok;
}
static FetchResult room(const Nas *n, const SongEntry *e, uint64_t extra, bool cover,
                        const TransferHooks *h) {
    if (extra > n->limit)
        return FETCH_FULL;
    DIR *d = opendir(n->cache);
    if (!d)
        return FETCH_IO;
    Victim *list = NULL;
    size_t count = 0;
    uint64_t total = extra;
    char dir[512];
    struct dirent *de;
    while (!h->cancelled() && (de = readdir(d))) {
        if (!version_name(de->d_name))
            continue;
        snprintf(dir, sizeof dir, "%s/%.64s", n->cache, de->d_name);
        Victim v = {0};
        if (!inventory(dir, &v, false))
            continue;
        total += v.bytes;
        if (!strcmp(dir, e->dir_path))
            continue;
        Victim *more = realloc(list, (count + 1) * sizeof *list);
        if (!more) {
            free(list);
            closedir(d);
            return FETCH_IO;
        }
        list = more;
        strcpy(v.name, de->d_name);
        list[count++] = v;
    }
    closedir(d);
    if (cover && total > n->limit) {
        free(list);
        return FETCH_FULL;
    }
    if (total > n->limit && count)
        qsort(list, count, sizeof *list, oldest);
    for (size_t i = 0; i < count && total > n->limit && !h->cancelled(); i++) {
        snprintf(dir, sizeof dir, "%s/%s", n->cache, list[i].name);
        Victim v = {0};
        if (h->reserve(dir) && inventory(dir, &v, true))
            total -= list[i].bytes;
    }
    free(list);
    return total <= n->limit ? FETCH_OK : FETCH_FULL;
}
FetchResult nas_fetch(const Nas *n, const SongEntry *e, bool cover, const TransferHooks *h) {
    const NasSong *m = e->nas;
    char path[800], tmp[600];
    if (!m || (cover && m->cover < 0))
        return FETCH_INVALID;
    snprintf(path, sizeof path, "%s/.zuppi", e->dir_path);
    if (!mkdir(e->dir_path, 0777)) {
        FILE *f = fopen(path, "wb");
        if (!f)
            return FETCH_IO;
        fprintf(f, "ZUPPI1\n");
        for (int i = 0; i < m->count; i++)
            fprintf(f, "%s\n", m->assets[i].name);
        bool err = ferror(f);
        if (fclose(f) || err)
            return FETCH_IO;
    } else {
        Victim v = {0};
        if (errno != EEXIST || !inventory(e->dir_path, &v, false))
            return FETCH_IO;
    }
    uint64_t extra = 0, total = 0;
    for (int i = 0; i < m->count; i++) {
        if (cover && i != m->cover)
            continue;
        total += m->assets[i].bytes;
        if (!sized(e->dir_path, &m->assets[i]))
            extra += m->assets[i].bytes;
    }
    if (total > n->limit)
        return FETCH_FULL;
    FetchResult rc = room(n, e, extra, cover, h);
    if (rc != FETCH_OK)
        return rc;
    snprintf(tmp, sizeof tmp, "%s/.part", e->dir_path);
    for (int i = 0; i < m->count; i++) {
        const Asset *a = &m->assets[i];
        if ((cover && i != m->cover) || sized(e->dir_path, a))
            continue;
        if (h->cancelled())
            return FETCH_IO;
        rc = download(n, e->key, a, tmp, h);
        if (rc != FETCH_OK)
            return rc;
        snprintf(path, sizeof path, "%s/%s", e->dir_path, a->name);
        remove(path);
        if (rename(tmp, path))
            return FETCH_IO;
    }
    if (cover)
        return FETCH_OK;
    Song *s = calloc(1, sizeof *s);
    if (!s)
        return FETCH_IO;
    char error[128];
    bool ok = song_parse(e->txt_path, s, error, sizeof error) &&
              !strcasecmp(s->audio_file, e->audio_file);
    const char *refs[] = {s->video_file, s->background_file, s->cover_file};
    for (int j = 0; j < 3 && ok; j++) {
        if (!*refs[j])
            continue;
        ok = false;
        for (int i = 2; i < m->count; i++)
            if (!strcasecmp(refs[j], m->assets[i].name))
                ok = true;
    }
    song_free(s);
    free(s);
    if (!ok)
        return FETCH_INVALID;
    snprintf(path, sizeof path, "%s/.ready", e->dir_path);
    FILE *f = fopen(path, "wb");
    if (!f || fclose(f))
        return FETCH_IO;
    return nas_local(e) ? FETCH_OK : FETCH_IO;
}
