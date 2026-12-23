// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "song_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>

static const unsigned short cp1252[128] = {
    0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
    0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178,
    0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
    0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
    0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
    0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
    0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
    0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
    0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
    0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
    0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF};
static const unsigned short cp1250[128] = {
    0x20AC, 0xFFFD, 0x201A, 0xFFFD, 0x201E, 0x2026, 0x2020, 0x2021,
    0xFFFD, 0x2030, 0x0160, 0x2039, 0x015A, 0x0164, 0x017D, 0x0179,
    0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0xFFFD, 0x2122, 0x0161, 0x203A, 0x015B, 0x0165, 0x017E, 0x017A,
    0x00A0, 0x02C7, 0x02D8, 0x0141, 0x00A4, 0x0104, 0x00A6, 0x00A7,
    0x00A8, 0x00A9, 0x015E, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x017B,
    0x00B0, 0x00B1, 0x02DB, 0x0142, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
    0x00B8, 0x0105, 0x015F, 0x00BB, 0x013D, 0x02DD, 0x013E, 0x017C,
    0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7,
    0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
    0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7,
    0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
    0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
    0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
    0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7,
    0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9};

/* Bytes in the UTF-8 character starting at s, or 0 if it is not one. */
static int utf8_size(const unsigned char *s) {
    if (s[0] < 0x80) return 1;
    int n = s[0] >= 0xC2 && s[0] <= 0xDF ? 2 : (s[0] & 0xF0) == 0xE0 ? 3
          : s[0] >= 0xF0 && s[0] <= 0xF4 ? 4 : 0;
    for (int i = 1; i < n; i++)
        if ((s[i] & 0xC0) != 0x80) return 0;
    return n;
}

TextEncoding text_encoding(FILE *f) {
    char line[1024];
    TextEncoding found = TEXT_UTF8;
    bool first = true, declared = false;
    while (!declared && fgets(line, sizeof line, f)) {
        if (first && !strncmp(line, "\xEF\xBB\xBF", 3)) break;
        first = false;
        if (!strncasecmp(line, "#ENCODING:", 10)) {
            found = strstr(line, "1250") ? TEXT_CP1250
                  : strstr(line, "1252") ? TEXT_CP1252 : TEXT_UTF8;
            declared = true;
            continue;
        }
        for (const unsigned char *s = (const unsigned char *)line; *s;) {
            int n = utf8_size(s);
            /* A character split by a long line is not evidence. */
            if (!n && strlen((const char *)s) >= 4) found = TEXT_CP1252;
            s += n ? n : 1;
        }
    }
    rewind(f);
    return found;
}

void text_utf8(char *out, size_t size, const char *in, TextEncoding from) {
    size_t used = 0;
    for (const unsigned char *s = (const unsigned char *)in; *s;) {
        unsigned char buf[4];
        int n, step = 1;
        if (from == TEXT_UTF8 || *s < 0x80) {
            n = utf8_size(s);
            if (!n) n = 1;
            memcpy(buf, s, n);
            step = n;
        } else {
            unsigned c = (from == TEXT_CP1250 ? cp1250 : cp1252)[*s - 0x80];
            if (c < 0x800) {
                buf[0] = 0xC0 | c >> 6;
                buf[1] = 0x80 | (c & 63);
                n = 2;
            } else {
                buf[0] = 0xE0 | c >> 12;
                buf[1] = 0x80 | (c >> 6 & 63);
                buf[2] = 0x80 | (c & 63);
                n = 3;
            }
        }
        if (used + n >= size) break;
        memcpy(out + used, buf, n);
        used += n;
        s += step;
    }
    if (size) out[used] = '\0';
}

static void trim_crlf(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len-1] == '\r' || s[len-1] == '\n'))
        s[--len] = '\0';
}

static void comma_to_dot(char *s) {
    for (; *s; s++)
        if (*s == ',') *s = '.';
}

static void parse_tag(const char *line, char *key, int key_len, char *val, int val_len) {
    const char *colon = strchr(line + 1, ':');
    if (!colon) { key[0] = '\0'; val[0] = '\0'; return; }
    int klen = (int)(colon - line - 1);
    if (klen >= key_len) klen = key_len - 1;
    memcpy(key, line + 1, klen);
    key[klen] = '\0';
    strncpy(val, colon + 1, val_len - 1);
    val[val_len - 1] = '\0';
}

static bool parse_part(const char *path, Song *song, char *errmsg, int errmsg_len,
                       int part, bool *duet) {
    memset(song, 0, sizeof(*song));

    FILE *f = fopen(path, "r");
    if (!f) {
        snprintf(errmsg, errmsg_len, "Cannot open: %s", path);
        return false;
    }

    song->notes = (SongNote *)malloc(SONG_MAX_NOTES * sizeof(SongNote));
    song->lines = (SongLine *)malloc(SONG_MAX_LINES * sizeof(SongLine));
    if (!song->notes || !song->lines) {
        free(song->notes);
        free(song->lines);
        song->notes = NULL;
        song->lines = NULL;
        fclose(f);
        snprintf(errmsg, errmsg_len, "Out of memory");
        return false;
    }

    TextEncoding encoding = text_encoding(f);
    char bytes[1024], raw[3072];
    bool relative = false;
    long offset = 0;
    bool in_line = false;
    int track = 1;
    snprintf(song->part, sizeof song->part, "Part %d", part);

    while (fgets(bytes, sizeof(bytes), f)) {
        trim_crlf(bytes);
        text_utf8(raw, sizeof raw, bytes, encoding);
        if (!strncmp(raw, "\xEF\xBB\xBF", 3))
            memmove(raw, raw + 3, strlen(raw + 3) + 1);
        if (!raw[0]) continue;

        if (raw[0] == 'P') {
            char *end;
            long marker = strtol(raw + 1, &end, 10);
            while (isspace((unsigned char)*end)) ++end;
            if (*end || marker < 1 || marker > 3) goto invalid;
            if (marker != 1) *duet = true;
            track = marker;
            continue;
        }
        if (raw[0] != '#' && raw[0] != 'E' && raw[0] != 'B' && track != part && track != 3) continue;
        if (raw[0] == '#') {
            char key[64], val[256];
            parse_tag(raw, key, sizeof(key), val, sizeof(val));

            if (!strcasecmp(key, "RELATIVE"))
                relative = !strcasecmp(val, "yes");
            else if (!strcasecmp(key, part == 1 ? "P1" : "P2") ||
                !strcasecmp(key, part == 1 ? "DUETSINGERP1" : "DUETSINGERP2"))
                snprintf(song->part, sizeof song->part, "%s", val);
            else if (strcasecmp(key, "TITLE")  == 0) snprintf(song->title, SONG_MAX_TAG, "%s", val);
            else if (strcasecmp(key, "ARTIST") == 0) snprintf(song->artist, SONG_MAX_TAG, "%s", val);
            else if (strcasecmp(key, "MP3")    == 0) snprintf(song->audio_file, SONG_MAX_TAG, "%s", val);
            else if (strcasecmp(key, "AUDIO")  == 0) snprintf(song->audio_file, SONG_MAX_TAG, "%s", val);
            else if (!strcasecmp(key, "BACKGROUND"))
                snprintf(song->background_file, sizeof song->background_file, "%s", val);
            else if (!strcasecmp(key, "VIDEO"))
                snprintf(song->video_file, sizeof(song->video_file), "%s", val);
            else if (!strcasecmp(key, "VIDEOGAP")) {
                comma_to_dot(val);
                song->video_gap = strtof(val, NULL);
            }
            else if (strcasecmp(key, "COVER")  == 0) snprintf(song->cover_file, SONG_MAX_TAG, "%s", val);
            else if (strcasecmp(key, "BPM")    == 0) {
                char tmp[64]; strncpy(tmp, val, sizeof(tmp) - 1); tmp[sizeof(tmp)-1] = '\0';
                comma_to_dot(tmp);
                song->bpm = (float)atof(tmp);
            }
            else if (strcasecmp(key, "GAP")    == 0) {
                char tmp[64]; strncpy(tmp, val, sizeof(tmp) - 1); tmp[sizeof(tmp)-1] = '\0';
                comma_to_dot(tmp);
                song->gap_ms = (float)atof(tmp);
            }

        } else if (raw[0] == ':' || raw[0] == '*' || raw[0] == 'F' ||
                   raw[0] == 'R' || raw[0] == 'G') {

            if (song->note_count >= SONG_MAX_NOTES || song->line_count >= SONG_MAX_LINES)
                goto invalid;

            SongNote *n = &song->notes[song->note_count];
            switch (raw[0]) {
                case ':': n->type = NOTE_NORMAL;     break;
                case '*': n->type = NOTE_GOLDEN;     break;
                case 'F': n->type = NOTE_FREESTYLE;  break;
                case 'R': n->type = NOTE_RAP;        break;
                default:  n->type = NOTE_GOLDEN_RAP; break;
            }

            /* Format: TYPE BEAT DURATION PITCH SYLLABLE */
            char *p = raw + 1;
            int *fields[] = { &n->beat, &n->duration, &n->pitch };
            const long limits[] = { 1000000, 60000, 1024 };
            for (int i = 0; i < 3; ++i) {
                char *end;
                long v = strtol(p, &end, 10);
                if (end == p || v < -limits[i] || v > limits[i]) goto invalid;
                *fields[i] = (int)v;
                p = end;
            }
            if (n->duration < 0) goto invalid;
            if (!n->duration) n->type = NOTE_FREESTYLE;
            if (labs(n->beat + offset) > 1000000) goto invalid;
            n->beat += offset;
            if (*p == ' ') p++;   /* one space before syllable text */
            text_utf8(n->syllable, sizeof n->syllable, p, TEXT_UTF8);

            if (!in_line && song->line_count < SONG_MAX_LINES) {
                song->lines[song->line_count].first_note = song->note_count;
                song->lines[song->line_count].note_count = 0;
                in_line = true;
            }
            if (in_line)
                song->lines[song->line_count].note_count++;
            song->note_count++;

        } else if (raw[0] == 'B') {
            char *end, *rest;
            double beat = strtod(raw + 1, &end);
            comma_to_dot(end);
            double bpm = strtod(end, &rest);
            beat += offset;
            if (end == raw + 1 || rest == end || song->tempos >= SONG_MAX_TEMPOS ||
                !(beat >= 0 && beat <= 1000000) || !(bpm > 0 && bpm <= 2000) ||
                (song->tempos && beat <= song->tempo[song->tempos - 1].beat))
                goto invalid;
            song->tempo[song->tempos++] = (SongTempo){(float)beat, (float)bpm};
        } else if (raw[0] == '-') {
            if (relative) {
                /* "- show advance": the next line counts from "advance". */
                char *end, *rest;
                long advance = strtol(raw + 1, &end, 10);
                long second = strtol(end, &rest, 10);
                if (rest != end) advance = second;
                if (labs(advance) > 1000000 || labs(offset + advance) > 1000000) goto invalid;
                offset += advance;
            }
            if (in_line) {
                song->line_count++;
                in_line = false;
            }
        } else if (raw[0] == 'E') {
            if (in_line) {
                song->line_count++;
                in_line = false;
            }
            break;
        }
    }

    if (in_line) song->line_count++;
    fclose(f);

    if (song->note_count == 0) {
        snprintf(errmsg, errmsg_len, "No notes found in %s", path);
        song_free(song);
        return false;
    }
    if (!isfinite(song->gap_ms) || fabsf(song->gap_ms) > 3600000 ||
        !(song->bpm > 0 && song->bpm <= 2000)) {
        snprintf(errmsg, errmsg_len, "Invalid BPM in %s", path);
        song_free(song);
        return false;
    }

    /* Calculate score_value for scoring system */
    {
        int sv = 0;
        for (int i = 0; i < song->note_count; i++) {
            const SongNote *n = &song->notes[i];
            if (n->type == NOTE_FREESTYLE) continue;
            int factor = (n->type == NOTE_GOLDEN || n->type == NOTE_GOLDEN_RAP) ? 2 : 1;
            sv += n->duration * factor;
        }
        song->score_value = sv ? sv : 1; /* avoid division-by-zero in scoring */
    }

    return true;
invalid:
    fclose(f);
    song_free(song);
    snprintf(errmsg, errmsg_len, "Invalid or oversized chart");
    return false;
}

// Read the second track only for duets. Each part owns its lines, notes
// and score denominator. Audio/video are opened once by the caller.
bool song_parse(const char *path, Song *song, char *errmsg, int errmsg_len) {
    bool duet = false;
    if (!parse_part(path, song, errmsg, errmsg_len, 1, &duet)) return false;
    if (!duet) {
        song->part[0] = 0;
        return true;
    }
    song->second = calloc(1, sizeof *song->second);
    if (!song->second)
        snprintf(errmsg, errmsg_len, "Out of memory for duet");
    else if (parse_part(path, song->second, errmsg, errmsg_len, 2, &duet))
        return true;
    song_free(song);
    return false;
}

void song_free(Song *song) {
    if (!song) return;
    if (song->second) {
        song_free(song->second);
        free(song->second);
        song->second = NULL;
    }
    free(song->notes);
    free(song->lines);
    song->notes = NULL;
    song->lines = NULL;
    song->note_count = 0;
    song->line_count = 0;
}

int song_get_active_line(const Song *song, float beat) {
    if (!song || song->line_count == 0) return -1;
    int result = -1;
    for (int i = 0; i < song->line_count; i++) {
        const SongLine *sl = &song->lines[i];
        if (sl->note_count == 0) continue;
        if (beat >= (float)song->notes[sl->first_note].beat)
            result = i;
    }
    return result;
}

int song_get_active_note(const Song *song, int line_idx, float beat) {
    if (!song || line_idx < 0 || line_idx >= song->line_count) return -1;
    const SongLine *sl = &song->lines[line_idx];
    for (int i = 0; i < sl->note_count; i++) {
        const SongNote *n = &song->notes[sl->first_note + i];
        if (beat >= (float)n->beat && beat < (float)(n->beat + n->duration))
            return sl->first_note + i;
    }
    return -1;
}
