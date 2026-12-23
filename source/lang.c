// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRIES 400
static struct {
    char *from, *to;
} table[ENTRIES];
static int count;

/* The printf conversions in order, so a bad translation cannot crash the game. */
static void shape(const char *s, char *out, size_t n) {
    size_t used = 0;
    for (; *s; s++) {
        if (*s != '%') continue;
        if (s[1] == '%') {
            s++;
            continue;
        }
        while (s[1] && strchr("-+ #0123456789.*lhz", s[1])) {
            if (s[1] == '*' && used + 1 < n) out[used++] = '*';
            s++;
        }
        if (s[1] && used + 1 < n) out[used++] = s[1];
    }
    out[used] = 0;
}

static int order(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

void lang_load(const char *app_dir, const char *code) {
    while (count) free(table[--count].from);
    if (!strcmp(code, "en")) return;
    char path[800], line[600];
    snprintf(path, sizeof path, "%s/lang/%s.txt", app_dir, code);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    while (count < ENTRIES && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (line[0] == '#' || !tab || !tab[1]) continue;
        *tab = 0;
        char a[16], b[16];
        shape(line, a, sizeof a);
        shape(tab + 1, b, sizeof b);
        if (strcmp(a, b)) continue;
        size_t first = tab - line + 1, second = strlen(tab + 1) + 1;
        char *copy = malloc(first + second);
        if (!copy) break;
        memcpy(copy, line, first);
        memcpy(copy + first, tab + 1, second);
        table[count].from = copy;
        table[count++].to = copy + first;
    }
    fclose(f);
    qsort(table, count, sizeof *table, order);
}

const char *tr(const char *english) {
    if (!count || !english) return english;
    int low = 0, high = count - 1;
    while (low <= high) {
        int mid = (low + high) / 2, c = strcmp(english, table[mid].from);
        if (!c) return table[mid].to;
        if (c < 0) high = mid - 1;
        else low = mid + 1;
    }
    /* Prefix rules, for messages that end in a file name or a number. */
    static char joined[4][320];
    static int next;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(table[i].from);
        if (n < 2 || table[i].from[n - 1] != '*' || strncmp(english, table[i].from, n - 1)) continue;
        char *out = joined[next++ & 3];
        int head = (int)strcspn(table[i].to, "*");
        snprintf(out, sizeof joined[0], "%.*s%s", head, table[i].to, english + n - 1);
        return out;
    }
    return english;
}
