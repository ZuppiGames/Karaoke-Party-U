// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "setup.h"
#include "config.h"
#include "inputs.h"
#include "lang.h"
#include "nas.h"
#include "pad_input.h"
#include "pad_kit.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define GUIDE_PAGES 5
#define FOLDERS 200
#define ROWS 4

static SetupScreen screen, back_to;
static int page, listed, top, shift;
static char folder[256], typed[200], note[96];
static char names[FOLDERS][64];

static const struct {
    const char *code, *name;
} languages[] = {{"en", "English"},    {"de", "Deutsch"},  {"fr", "Fran\xc3\xa7" "ais"},
                 {"es", "Espa\xc3\xb1ol"}, {"it", "Italiano"}, {"pt", "Portugu\xc3\xaas (BR)"},
                 {"nl", "Nederlands"}, {"pl", "Polski"},   {"ja", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e"}};
#define LANGUAGES (int)(sizeof languages / sizeof *languages)

static const char *keys[] = {"1234567890", "qwertyuiop", "asdfghjkl.", "zxcvbnm:/-"};

static Rect language_cell(int i) { return (Rect){62 + i % 3 * 248, 150 + i / 3 * 66, 234, 56}; }
static Rect choice(int i) { return (Rect){197, 250 + i * 70, 460, 58}; }
static Rect back_button(void) { return (Rect){8, 410, 200, 60}; }
static Rect next_button(void) { return (Rect){646, 410, 200, 60}; }
static Rect row_button(int i) { return (Rect){446, 92 + i * 74, 390, 52}; }
static Rect folder_row(int i) { return (Rect){8, 130 + i * 65, 770, 58}; }
static Rect folder_up(void) { return (Rect){790, 130, 56, 123}; }
static Rect folder_down(void) { return (Rect){790, 260, 56, 123}; }
static Rect address_key(int i) { return (Rect){8 + i % 10 * 84, 132 + i / 10 * 52, 80, 48}; }
static Rect address_command(int i) { return (Rect){8 + i * 210, 344, 206, 52}; }

bool setup_active(void) { return screen != SETUP_OFF; }
void setup_close(void) { screen = SETUP_OFF; }

void setup_open(SetupScreen to) {
    screen = to;
    page = 0;
    note[0] = 0;
}

const char *setup_title(void) {
    return screen == SETUP_GUIDE ? "Getting started" : "Storage and network";
}

static int by_name(const void *a, const void *b) { return strcasecmp(a, b); }

static void list_folders(void) {
    char path[600];
    snprintf(path, sizeof path, "%s/%s", config_root(), folder);
    listed = top = 0;
    DIR *d = opendir(path);
    if (!d) return;
    struct dirent *e;
    while (listed < FOLDERS && (e = readdir(d))) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof names[0]) continue;
        char child[900];
        struct stat st;
        snprintf(child, sizeof child, "%s/%s", path, e->d_name);
        if (!stat(child, &st) && S_ISDIR(st.st_mode)) strcpy(names[listed++], e->d_name);
    }
    closedir(d);
    qsort(names, listed, sizeof names[0], by_name);
}

static void save(UI *u, bool rescan) {
    if (!config_save()) snprintf(note, sizeof note, "%s", "Could not save settings");
    if (rescan) u->party.refresh = 1;
}

/* ---- Drawing ---- */

static void mascot(int cx, int cy, int size) {
    kit_texture(display_item("zuppi-icon256.png", 0)->t, (Rect){cx - size / 2, cy - size / 2, size, size}, 255);
}

static void heading(const char *title) {
    kit_round((Rect){-16, -16, PAD_W + 32, 82}, 16, 0xffffff, 255);
    kit_fill(0, 66, PAD_W, 2, EDGE, 255);
    mascot(36, 34, 54);
    kit_text(title, 76, 33, 26, 750, INK, ALIGN_LEFT);
}

static void line(const char *text, int y, int size, unsigned colour) {
    kit_text(text, PAD_W / 2, y, size, 800, colour, ALIGN_CENTRE);
}

static void guide(const UI *u) {
    static const char *titles[GUIDE_PAGES] = {"Choose your language", "Welcome!", "Your songs",
                                              "Microphones", "Ready to sing"};
    heading(titles[page]);
    if (page == 0) {
        for (int i = 0; i < LANGUAGES; i++) {
            bool on = !strcmp(config.lang, languages[i].code);
            kit_button(language_cell(i), languages[i].name, 21, on ? ICON_CHECK : NO_ICON,
                       on ? SKY : WHITE_PANEL, on ? 0xffffff : INK);
        }
    } else if (page == 1) {
        mascot(PAD_W / 2, 170, 150);
        line("Hi! I am your microphone mascot.", 286, 26, INK);
        line("Sing along to your own songs, alone or together.", 326, 20, MUTED_INK);
        line("This game comes without songs.", 360, 20, MUTED_INK);
    } else if (page == 2) {
        char text[320];
        line("Put one folder per song, with its chart and music, in:", 108, 20, INK);
        snprintf(text, sizeof text, "SD:/%s", config.songs);
        line(text, 150, 28, SKY);
        snprintf(text, sizeof text, tr("Songs found: %d"), u->library->count);
        line(u->party.scan ? "Looking for songs..." : text, 200, 18, MUTED_INK);
        kit_button(choice(0), "Choose another folder", 21, ICON_SEARCH, SKY, 0xffffff);
        kit_button(choice(1), "Network library (optional)", 21, ICON_REFRESH, SKY_PALE, INK);
    } else if (page == 3) {
        int found = 0;
        for (int i = 1; i < INPUTS; i++) found += inputs[i].available;
        char text[96];
        kit_icon(ICON_MIC, PAD_W / 2, 140, 90, CORAL);
        line("Plug USB microphones into the console.", 214, 22, INK);
        line("The GamePad microphone also works.", 248, 18, MUTED_INK);
        snprintf(text, sizeof text, tr("USB microphone inputs: %d"), found);
        line(text, 290, 22, found ? LEAF : MUTED_INK);
        kit_button(choice(1), "Find mics", 21, ICON_SEARCH, SKY, 0xffffff);
    } else {
        mascot(PAD_W / 2, 170, 150);
        line("Pick a song, choose your singers and press Start.", 290, 22, INK);
        line("You can open this guide again from Settings.", 328, 18, MUTED_INK);
    }
    if (page)
        kit_button(back_button(), "Back", 20, ICON_BACK, SKY_PALE, INK);
    else
        kit_button(back_button(), "Skip", 20, ICON_SKIP, SKY_PALE, INK);
    kit_button(next_button(), page == GUIDE_PAGES - 1 ? "Let's sing!" : "Next", 20, ICON_CHECK, LEAF, 0xffffff);
    char count[16];
    snprintf(count, sizeof count, "%d / %d", page + 1, GUIDE_PAGES);
    line(count, 440, 17, MUTED_INK);
}

static void storage(const UI *u) {
    heading("Storage and network");
    char text[320];
    kit_panel((Rect){8, 84, 424, 68}, WHITE_PANEL);
    kit_text("Songs folder", 22, 104, 16, 396, MUTED_INK, ALIGN_LEFT);
    snprintf(text, sizeof text, "SD:/%s", config.songs);
    kit_text(text, 22, 132, 20, 396, INK, ALIGN_LEFT);
    kit_button(row_button(0), "Choose folder", 19, ICON_SEARCH, SKY, 0xffffff);

    kit_panel((Rect){8, 158, 424, 68}, WHITE_PANEL);
    kit_text("Network library", 22, 178, 16, 396, MUTED_INK, ALIGN_LEFT);
    kit_text(config.network ? "On" : "Off", 22, 206, 20, 396, config.network ? LEAF : INK, ALIGN_LEFT);
    kit_button(row_button(1), config.network ? "Turn off" : "Turn on", 19, NO_ICON,
               config.network ? CORAL : LEAF, 0xffffff);

    kit_panel((Rect){8, 232, 424, 68}, WHITE_PANEL);
    kit_text("Server address", 22, 252, 16, 396, MUTED_INK, ALIGN_LEFT);
    kit_text(*config.url ? config.url : "Not set", 22, 280, 18, 396, INK, ALIGN_LEFT);
    kit_button(row_button(2), "Change address", 19, ICON_REFRESH, SKY, 0xffffff);

    kit_panel((Rect){8, 306, 424, 68}, WHITE_PANEL);
    kit_text("Download space on SD", 22, 326, 16, 396, MUTED_INK, ALIGN_LEFT);
    snprintf(text, sizeof text, "%u MB", config.cache);
    kit_text(text, 22, 354, 20, 396, INK, ALIGN_LEFT);
    kit_button(row_button(3), "Change size", 19, ICON_PLUS, SKY_PALE, INK);

    kit_text(*note ? note : config.network ? "Use only a home network you trust." : u->party.network, 427, 394,
             15, 830, *note ? CORAL : MUTED_INK, ALIGN_CENTRE);
    kit_button(back_button(), "Back", 20, ICON_BACK, SKY_PALE, INK);
}

static void folders(void) {
    heading("Choose your songs folder");
    char text[320];
    snprintf(text, sizeof text, "SD:/%s", folder);
    kit_text(text, 16, 100, 22, 820, INK, ALIGN_LEFT);
    for (int i = 0; i < ROWS && top + i < listed; i++)
        kit_button(folder_row(i), names[top + i], 20, NO_ICON, WHITE_PANEL, INK);
    if (!listed) line("No folders in here", 250, 22, MUTED_INK);
    kit_button(folder_up(), NULL, 0, ICON_UP, WHITE_PANEL, SKY);
    kit_button(folder_down(), NULL, 0, ICON_DOWN, WHITE_PANEL, SKY);
    kit_button(back_button(), "Back", 20, ICON_BACK, SKY_PALE, INK);
    if (*folder)
        kit_button(next_button(), "Use this folder", 20, ICON_CHECK, LEAF, 0xffffff);
}

static void address(void) {
    heading("Server address");
    char text[240];
    snprintf(text, sizeof text, "%s_", typed);
    kit_panel((Rect){8, 76, 838, 46}, WHITE_PANEL);
    kit_text(text, 22, 99, 22, 810, INK, ALIGN_LEFT);
    for (int i = 0; i < 40; i++) {
        char key[2] = {keys[i / 10][i % 10], 0};
        if (shift && key[0] >= 'a' && key[0] <= 'z') key[0] -= 32;
        kit_button(address_key(i), key, 22, NO_ICON, WHITE_PANEL, INK);
    }
    static const char *commands[] = {"Clear", "Shift", "Delete", "Done"};
    for (int i = 0; i < 4; i++)
        kit_button(address_command(i), commands[i], 20, NO_ICON, i == 3 ? LEAF : SKY_PALE,
                   i == 3 ? 0xffffff : INK);
    kit_text(*note ? note : "Example: http://address:8080/music (home network only)", 530, 440, 16, 620,
             *note ? CORAL : MUTED_INK, ALIGN_CENTRE);
    kit_button(back_button(), "Back", 20, ICON_BACK, SKY_PALE, INK);
}

void setup_draw(const UI *u) {
    if (screen == SETUP_GUIDE) guide(u);
    else if (screen == SETUP_STORAGE) storage(u);
    else if (screen == SETUP_FOLDER) folders();
    else address();
}

/* ---- Input ---- */

static void leave(UI *u) {
    config.welcomed = true;
    save(u, false);
    screen = SETUP_OFF;
}

static void step(UI *u, int by) {
    if (screen == SETUP_GUIDE) {
        if ((by < 0 && !page) || page + by >= GUIDE_PAGES) leave(u);
        else page += by;
    } else if (screen == SETUP_STORAGE) {
        /* Back to the guide page it was opened from, if any. */
        screen = back_to == SETUP_GUIDE ? SETUP_GUIDE : SETUP_OFF;
        back_to = SETUP_OFF;
    } else
        screen = SETUP_STORAGE;
    note[0] = 0;
}

static void open_folders(void) {
    strcpy(folder, config.songs);
    list_folders();
    screen = SETUP_FOLDER;
}

static void touch_folders(UI *u, int x, int y) {
    if (pad_hit(back_button(), x, y)) {
        char *slash = strrchr(folder, '/');
        if (!*folder) screen = back_to == SETUP_GUIDE ? SETUP_GUIDE : SETUP_STORAGE;
        else {
            *(slash ? slash : folder) = 0;
            list_folders();
        }
    } else if (*folder && pad_hit(next_button(), x, y)) {
        strcpy(config.songs, folder);
        save(u, true);
        screen = back_to == SETUP_GUIDE ? SETUP_GUIDE : SETUP_STORAGE;
    } else if (pad_hit(folder_up(), x, y))
        top = top >= ROWS ? top - ROWS : 0;
    else if (pad_hit(folder_down(), x, y)) {
        if (top + ROWS < listed) top += ROWS;
    } else
        for (int i = 0; i < ROWS && top + i < listed; i++)
            if (pad_hit(folder_row(i), x, y)) {
                size_t n = strlen(folder);
                if (n + strlen(names[top + i]) + 2 <= sizeof folder) {
                    snprintf(folder + n, sizeof folder - n, "%s%s", n ? "/" : "", names[top + i]);
                    list_folders();
                }
                return;
            }
}

static void touch_address(UI *u, int x, int y) {
    size_t n = strlen(typed);
    for (int i = 0; i < 40; i++)
        if (pad_hit(address_key(i), x, y) && n + 1 < sizeof typed) {
            char c = keys[i / 10][i % 10];
            typed[n] = shift && c >= 'a' && c <= 'z' ? c - 32 : c;
            typed[n + 1] = 0;
            note[0] = 0;
        }
    if (pad_hit(address_command(0), x, y)) strcpy(typed, "http://");
    else if (pad_hit(address_command(1), x, y)) shift = !shift;
    else if (pad_hit(address_command(2), x, y) && n) typed[n - 1] = 0;
    else if (pad_hit(address_command(3), x, y)) {
        if (nas_url_ok(typed)) {
            strcpy(config.url, typed);
            config.network = true;
            save(u, true);
            step(u, -1);
        } else
            snprintf(note, sizeof note, "%s", "Use http:// and a home network address");
    } else if (pad_hit(back_button(), x, y))
        step(u, -1);
}

void setup_touch(UI *u, int x, int y) {
    if (screen == SETUP_FOLDER) {
        touch_folders(u, x, y);
    } else if (screen == SETUP_ADDRESS) {
        touch_address(u, x, y);
    } else if (screen == SETUP_STORAGE) {
        if (pad_hit(back_button(), x, y)) step(u, -1);
        else if (pad_hit(row_button(0), x, y)) open_folders();
        else if (pad_hit(row_button(1), x, y) || pad_hit(row_button(2), x, y)) {
            if (pad_hit(row_button(1), x, y) && (config.network || *config.url)) {
                config.network = !config.network;
                save(u, true);
            } else {
                strcpy(typed, *config.url ? config.url : "http://");
                note[0] = 0;
                screen = SETUP_ADDRESS;
            }
        } else if (pad_hit(row_button(3), x, y)) {
            config.cache = config.cache >= 8192 ? 256 : config.cache * 2;
            save(u, true);
        }
    } else if (screen == SETUP_GUIDE) {
        if (pad_hit(next_button(), x, y)) step(u, 1);
        else if (pad_hit(back_button(), x, y)) step(u, -1);
        else if (page == 0) {
            for (int i = 0; i < LANGUAGES; i++)
                if (pad_hit(language_cell(i), x, y)) {
                    char dir[640];
                    config_app_dir(dir, sizeof dir);
                    snprintf(config.lang, sizeof config.lang, "%s", languages[i].code);
                    lang_load(dir, config.lang);
                }
        } else if (page == 2) {
            if (pad_hit(choice(0), x, y)) {
                back_to = SETUP_GUIDE;
                open_folders();
            } else if (pad_hit(choice(1), x, y)) {
                back_to = SETUP_GUIDE;
                screen = SETUP_STORAGE;
            }
        } else if (page == 3 && pad_hit(choice(1), x, y))
            pad_refresh_inputs(u);
    }
}

void setup_buttons(UI *u, uint32_t trig) {
    if (trig & PAD_B) step(u, -1);
    else if ((trig & PAD_A) && screen == SETUP_GUIDE) step(u, 1);
}
