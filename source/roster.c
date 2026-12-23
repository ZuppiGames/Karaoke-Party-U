// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "install.h"
#include "roster.h"
#include "pad_layout.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

Profile people[PEOPLE] = {{.name = "Guest 1"}, {.name = "Guest 2"}, {.name = "Guest 3"},
                          {.name = "Guest 4"}, {.name = "Nova"},    {.name = "Echo"},
                          {.name = "Luna"},    {.name = "Rio"}};
int people_count = GUESTS;
static char folder[640];
void profile_open(const char *root) {
    snprintf(folder, sizeof folder, "%s/" ZUPPI_APP_DIR, root);
    for (int i = 0; i < people_count; i++)
        profile_load(i);
}
void profile_load(int i) {
    Profile *p = &people[i];
    p->gain = 100;
    p->preferred = -1;
    p->difficulty = p->sensitivity = 0;
    if (!p->id)
        return;
    char path[720];
    snprintf(path, sizeof path, "%s/%08x.prefs", folder, (unsigned)p->id);
    FILE *fp = fopen(path, "r");
    if (!fp)
        return;
    int d, s, g, m;
    char line[96], end;
    while (fgets(line, sizeof line, fp)) {
        if (sscanf(line, "%d %d %d %d %c", &d, &s, &g, &m, &end) != 5 || end != '!')
            continue;
        if (d >= 0 && d < 3 && s >= 0 && s < 4 && g >= 0 && g <= 200 && m >= -1 && m < 5) {
            p->difficulty = d;
            p->sensitivity = s;
            p->gain = g;
            p->preferred = m;
        }
    }
    fclose(fp);
}
bool profile_save(const Cast *c) {
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        Profile *p = people + c->name[i];
        if (!p->id)
            continue;
        if (p->difficulty == c->difficulty[i] && p->sensitivity == c->sensitivity[i] &&
            p->gain == c->gain[i] && p->preferred == c->sources[i])
            continue;
        char path[720];
        snprintf(path, sizeof path, "%s/%08x.prefs", folder, (unsigned)p->id);
        FILE *fp = fopen(path, "a");
        if (!fp) {
            ok = false;
            continue;
        }
        int n = fprintf(fp, "\n%d %d %d %d !\n", c->difficulty[i], c->sensitivity[i], c->gain[i],
                        c->sources[i]);
        if (fclose(fp) || n < 0) {
            ok = false;
            continue;
        }
        p->difficulty = c->difficulty[i];
        p->sensitivity = c->sensitivity[i];
        p->gain = c->gain[i];
        p->preferred = c->sources[i];
    }
    return ok;
}
// Cells of the GamePad singer picker (pad_layout.h).
int singer_hit(int x, int y, bool guests, int page) {
    int first = guests ? 0 : GUESTS + page * PICK_CELLS;
    int end = guests ? GUESTS : people_count < first + PICK_CELLS ? people_count : first + PICK_CELLS;
    for (int i = first; i < end; i++)
        if (pad_hit(pick_cell(i - first), x, y))
            return i;
    return -1;
}

void roster_remap(Cast *c, const Profile *old) {
    int next[4];
    bool used[PEOPLE] = {0};
    for (int i = 0; i < 4; i++) {
        int n = c->name[i];
        if (n >= GUESTS) { /* a deleted Mii's place goes to a spare guest */
            uint32_t id = old[n].id;
            for (n = GUESTS; n < people_count && people[n].id != id; n++) {}
            if (n == people_count)
                n = -1;
        }
        next[i] = n;
        if (n >= 0)
            used[n] = true;
    }
    for (int i = 0; i < 4; i++) {
        if (next[i] < 0) {
            int n = 0;
            while (used[n])
                n++;
            next[i] = n;
            used[n] = true;
        }
        c->name[i] = next[i];
    }
}

static void copy_person(Cast *c, int row, int person) {
    c->name[row] = person;
    c->difficulty[row] = people[person].difficulty;
    c->gain[row] = people[person].gain;
    c->sensitivity[row] = people[person].sensitivity;
}

// Swap people and their individual controls, keeping physical lanes in place.
bool singer_set(Cast *c, int row, int person) {
    if (row < 0 || row >= 4 || person < 0 || person >= people_count || c->name[row] == person)
        return false;
    for (int j = 0; j < 4; ++j) {
        if (c->name[j] != person) continue;
        int *fields[] = {c->name, c->gain, c->sensitivity, c->difficulty};
        for (int k = 0; k < 4; k++) {
            int tmp = fields[k][j];
            fields[k][j] = fields[k][row];
            fields[k][row] = tmp;
        }
        return true;
    }
    copy_person(c, row, person);
    return true;
}

// Store the next lineup independently of whichever queued item is performing.
// Persist account IDs, never account slot indices or Mii images.
bool lineup_save(const Cast *c) {
    char path[720], temp[720], backup[720];
    snprintf(path, sizeof path, "%s/lineup.txt", folder);
    snprintf(temp, sizeof temp, "%s/lineup.tmp", folder);
    snprintf(backup, sizeof backup, "%s/lineup.old", folder);
    FILE *f = fopen(temp, "w");
    if (!f) return false;
    for (int i = 0; i < 4; ++i) {
        int n = c->name[i];
        fprintf(f, "%08x %d\n", (unsigned)people[n].id, n < GUESTS ? n : i);
    }
    bool ok = !ferror(f);
    if (fclose(f) || !ok) return false;
    if (!access(path, F_OK)) {
        remove(backup);
        if (rename(path, backup)) return false;
    }
    if (!rename(temp, path)) return true;
    rename(backup, path);
    return false;
}

bool lineup_load(Cast *c) {
    for (int attempt = 0; attempt < 2; attempt++) {
        char path[720];
        snprintf(path, sizeof path, "%s/lineup.%s", folder, attempt ? "old" : "txt");
        FILE *f = fopen(path, "r");
        if (!f) continue;
        int assigned[4], count = 0;
        bool used[PEOPLE] = {0};
        for (int i = 0; i < 4; i++) {
            unsigned id;
            int n;
            if (fscanf(f, "%x %d", &id, &n) != 2 || n < 0 || n >= GUESTS) break;
            if (id) {
                for (n = GUESTS; n < people_count && people[n].id != id; n++) {}
                if (n == people_count) n = -1;
            }
            if (n >= 0 && used[n]) break;
            if (n >= 0) used[n] = true;
            assigned[count++] = n;
        }
        fclose(f);
        if (count != 4) continue;
        for (int i = 0; i < 4; i++) {
            int n = assigned[i];
            if (n < 0) {
                for (n = 0; used[n]; n++) {}
                used[n] = true;
            }
            copy_person(c, i, n);
        }
        return true;
    }
    return false;
}

unsigned chart_key(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    unsigned char buf[8192];
    size_t n;
    unsigned crc = 0;
    while ((n = fread(buf, 1, sizeof buf, f)))
        crc = crc32(crc, buf, n);
    if (ferror(f))
        crc = 0;
    fclose(f);
    return crc;
}
// Separate append-only ledgers by chart, part and difficulty. Each line ends
// with a sentinel so a torn final write cannot become a personal best.
static bool board(unsigned chart, int mode, uint32_t id, Standing *s) {
    char path[720], line[128];
    snprintf(path, sizeof path, "%s/%08x-%d.scores", folder, chart, mode);
    FILE *fp = fopen(path, "r");
    if (!fp)
        return errno == ENOENT;
    unsigned ids[256];
    int best[256] = {0}, count = 0;
    while (fgets(line, sizeof line, fp)) {
        unsigned who;
        int score;
        long long date;
        char mark;
        if (sscanf(line, "%x %d %lld %c", &who, &score, &date, &mark) != 4 || mark != '!' ||
            score < 0 || score > 10000)
            continue;
        int i = 0;
        while (i < count && ids[i] != who)
            i++;
        if (i == count) {
            if (count == 256) {
                fclose(fp);
                return false;
            }
            ids[count++] = who;
        }
        if (score > best[i])
            best[i] = score;
        if (who == id) {
            s->best = best[i];
            s->plays++;
        }
    }
    bool ok = !ferror(fp);
    fclose(fp);
    s->rank = 1;
    for (int i = 0; i < count; i++)
        if (best[i] > s->best)
            s->rank++;
    return ok;
}
bool record_scores(const Cast *c, const int scores[4], const unsigned charts[4], Standing out[4]) {
    memset(out, 0, sizeof(Standing) * 4);
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        uint32_t id = people[c->name[i]].id;
        if (!id || scores[i] < 0)
            continue;
        int d = c->difficulty[i];
        Standing old = {0};
        if (!charts[i] || !board(charts[i], d, id, &old)) {
            ok = false;
            continue;
        }
        char path[720];
        snprintf(path, sizeof path, "%s/%08x-%d.scores", folder, charts[i], d);
        FILE *fp = fopen(path, "a");
        if (!fp) {
            ok = false;
            continue;
        }
        int n = fprintf(fp, "\n%08x %d %lld !\n", (unsigned)id, scores[i], (long long)time(NULL));
        if (fclose(fp) || n < 0) {
            ok = false;
            continue;
        }
        out[i].record = !old.plays || scores[i] > old.best;
    }
    for (int i = 0; i < 4; i++) {
        uint32_t id = people[c->name[i]].id;
        if (id && scores[i] >= 0 && charts[i] && !board(charts[i], c->difficulty[i], id, out + i))
            ok = false;
    }
    return ok;
}
