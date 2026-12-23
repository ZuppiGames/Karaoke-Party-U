// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.

#include <SDL.h>
#include <vpad/input.h>
#include <whb/sdcard.h>

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "install.h"
#include "audio_ax.h"
#include "display.h"
#include "gameplay.h"
#include "library.h"
#include "mic_input.h"
#include "monitor.h"
#include "pad_input.h"
#include "pad_layout.h"
#include "tour.h"
#include "scoring.h"
#include "song_browser.h"
#include "song_parser.h"
#include "usb.h"
#include "video.h"

/* ---- helpers ------------------------------------------------------------ */

static int next_song(Party *p, const SongBrowser *b) {
    int id = p->count ? p->queue[0] : party_pick(p);
    if (id < 0) return -1;
    if (!library_ready(&b->songs[id])) {
        if (!p->count) lineup_begin(p, id, -1);
        return -1;
    }
    const Cast *chosen = p->count ? p->cast : &p->draft;
    if (!cast_ready(chosen)) {
        strcpy(p->status, p->count ? "Check mics in Queue / Edit" : "Check microphones on Singers");
        return -1;
    }
    if (!strcmp(p->status, "Check microphones on Singers") || !strcmp(p->status, "Check mics in Queue / Edit"))
        p->status[0] = 0;
    p->active = *chosen;
    return p->count ? queue_remove(p, 0) : id;
}
static void assign_defaults(UI *u) {
    input_defaults(u->party.draft.sources);
    bind_cast(&u->party.draft);
    // players selects one simultaneous round or two alternating turns.
    u->party.draft.players = 1;
    u->player = 0;
}
static void move_cursor(Party *p, int delta) {
    int n = p->tab == TAB_QUEUE ? p->count : p->found;
    int *cursor = p->tab == TAB_QUEUE ? &p->cursor : &p->selection;
    if (n)
        *cursor = SDL_clamp(*cursor + delta, 0, n - 1);
}
_Static_assert((int)PAD_A == (int)VPAD_BUTTON_A &&
                   (int)PAD_B == (int)VPAD_BUTTON_B &&
                   (int)PAD_X == (int)VPAD_BUTTON_X &&
                   (int)PAD_Y == (int)VPAD_BUTTON_Y &&
                   (int)PAD_LEFT == (int)VPAD_BUTTON_LEFT &&
                   (int)PAD_RIGHT == (int)VPAD_BUTTON_RIGHT &&
                   (int)PAD_UP == (int)VPAD_BUTTON_UP &&
                   (int)PAD_DOWN == (int)VPAD_BUTTON_DOWN &&
                   (int)PAD_ZL == (int)VPAD_BUTTON_ZL &&
                   (int)PAD_ZR == (int)VPAD_BUTTON_ZR &&
                   (int)PAD_PLUS == (int)VPAD_BUTTON_PLUS &&
                   (int)PAD_MINUS == (int)VPAD_BUTTON_MINUS,
               "pad_input.h button bits");

static uint32_t read_vpad_trigger(UI *u, Screen state) {
    static bool held;
    VPADStatus vpad;
    VPADReadError err;
    int32_t count = VPADRead(VPAD_CHAN_0, &vpad, 1, &err);
    if (count > 0 && (err == VPAD_READ_SUCCESS || err == VPAD_READ_NO_SAMPLES)) {
        if (!vpad.tpNormal.touched)
            held = false;
        else if (!held && !vpad.tpNormal.validity) {
            VPADTouchData pt;
            VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_854X480, &pt, &vpad.tpNormal);
            held = true;
            return pad_touch(u, state, pt.x, pt.y);
        }
        return vpad.trigger;
    }
    return 0;
}

static void build_audio_path(const char *txt_path, const char *audio_file, char *out, int out_len) {
    const char *slash = strrchr(txt_path, '/');
    if (!slash) {
        strncpy(out, audio_file, out_len - 1);
        out[out_len - 1] = '\0';
        return;
    }
    int dir_len = (int)(slash - txt_path) + 1;
    if (dir_len >= out_len) {
        out[0] = '\0';
        return;
    }
    memcpy(out, txt_path, dir_len);
    strncpy(out + dir_len, audio_file, out_len - dir_len - 1);
    out[out_len - 1] = '\0';
}

static bool resolve_audio(const char *txt_path, const char *audio_file, char *resolved,
                          int res_len) {
    build_audio_path(txt_path, audio_file, resolved, res_len);
    FILE *probe = fopen(resolved, "rb");
    if (probe) {
        fclose(probe);
        return true;
    }

    /* .wav fallback */
    build_audio_path(txt_path, audio_file, resolved, res_len);
    char *dot = strrchr(resolved, '.');
    if (dot) {
        size_t avail = res_len - (size_t)(dot - resolved) - 1;
        strncpy(dot, ".wav", avail);
        resolved[res_len - 1] = '\0';
        probe = fopen(resolved, "rb");
        if (probe) {
            fclose(probe);
            return true;
        }
    }
    return false;
}

#ifdef ZUPPI_DIAGNOSTICS
#include <coreinit/time.h>
#include <malloc.h>
#include <whb/log.h>
#include <whb/log_udp.h>

static char logPath[768];
static void sdLog(const char *message) {
    // Close each record so FTP can read it while the app is running.
    static unsigned records;
    if (strstr(message, "Zuppi packet") || strstr(message, "Zuppi PCM") ||
        strstr(message, "Zuppi P1 ") || strstr(message, "Zuppi P2 ") ||
        strstr(message, "Zuppi P3 ") || strstr(message, "Zuppi P4 "))
        return;
    if (records++ >= 600)
        return;
    FILE *log = fopen(logPath, records == 1 ? "w" : "a");
    if (log) {
        fprintf(log, "%s%s", message, strchr(message, '\n') ? "" : "\n");
        fclose(log);
    }
}

static void telemetry(Screen screen, const GameplayState *gs, int singers) {
    static OSTime start;
    static unsigned frames;
    OSTime now = OSGetTime();
    if (!start)
        start = now;
    ++frames;
    unsigned elapsed = OSTicksToMilliseconds(now - start);
    if (elapsed < 1000)
        return;
    // WUT reserves MEM2 for newlib at startup. Measure libc allocations
    // instead of reporting the empty parent heap as system memory.
    usb_report();
    if (screen == SING)
        for (int i = 0; i < singers; i++)
            WHBLogPrintf("Zuppi P%d input=%d score=%d runs=%d open=%d", gs[i].owner + 1, gs[i].input,
                         gs[i].score.score_total, gs[i].trace_count, gs[i].trace_open);
    struct mallinfo heap = mallinfo();
    unsigned fps10 = frames * 10000 / elapsed;
    WHBLogPrintf("Zuppi screen=%d fps=%u.%u malloc_used_KiB=%u arena_KiB=%u AX=%d ms=%u/%u "
                 "mic=%d Hz=%u peak_pct=%d pitch=%d",
                 screen, fps10 / 10, fps10 % 10, (unsigned)(heap.uordblks / 1024),
                 (unsigned)(heap.arena / 1024), audio_is_playing(), audio_get_position_ms(),
                 audio_get_duration_ms(), mic_is_open(), mic_sample_rate(),
                 screen == SING ? (int)(gs->player_volume * 100) : -1,
                 screen == SING && gs->player_tone_valid ? gs->player_tone : -1);
    frames = 0;
    start = now;
}
#endif

#ifndef ZUPPI_DIAGNOSTICS
// Release builds use bounded local summaries only. Keep the last session across restarts.
static char familyLog[768];
static void begin_log(const char *root) {
    char previous[768];
    snprintf(familyLog,sizeof familyLog,"%s/" ZUPPI_APP_DIR "/diagnostics.log",root);
    snprintf(previous,sizeof previous,"%s/" ZUPPI_APP_DIR "/previous.log",root);
    FILE *old=fopen(familyLog,"r");
    if(old){
        fclose(old);
        remove(previous);
        if(rename(familyLog,previous)) { familyLog[0]=0; return; }
    }
    FILE *f=fopen(familyLog,"w");
    if(f){ fputs(ZUPPI_NAME " " ZUPPI_VERSION " startup\n",f); fclose(f); }
}
static void family_sample(int state,const UI *u) {
    static uint32_t start, frames, records;
    static int last=-2, generation=-1;
    uint32_t now=SDL_GetTicks(), elapsed=now-start;
    if(!*familyLog || records>=1024)return;
    ++frames;
    if(state==last && elapsed<15000 &&
       (generation==u->party.generation || elapsed<2000))return;
    unsigned mask=0, selected=0, onstage=0;
    for (int i=0; i<4; i++) {
        if (people[u->party.draft.name[i]].id) selected |= 1u << i;
        if (people[u->party.active.name[i]].id) onstage |= 1u << i;
    }
    for(int i=0;i<INPUTS;i++) if(inputs[i].available)mask|=1u<<i;
    unsigned fps=last>=0&&elapsed ? frames*10000u/elapsed : 0;
    FILE *f=fopen(familyLog,"a");
    if(f){
        fprintf(f,"%u state=%d fps=%u.%u songs=%d %s queue=%d accounts=%d inputs=%x singers=%d AX=%d ms=%u monitor=%d late=%u starved=%u miiRows=%x castMiis=%x peak=%u bufferMs=%u tune=%x reverb=%x muted=%x media=%s repaired=%u usb=%u,%u,%u,%u vocal=%u tv=%d musicGainPct=%d\n",
                now,state,fps/10,fps%10,u->library->count,u->party.network,u->party.count,
                people_count-GUESTS,mask,u->singers,audio_is_playing(),audio_get_position_ms(),
                u->master,monitor_underruns(),monitor_starvation(),selected,onstage,
                u->monitor_peak,u->monitor_delay,u->tune,u->reverb,u->muted,media_status(),monitor_repairs(),
                inputs[1].usb_peak,inputs[2].usb_peak,inputs[3].usb_peak,inputs[4].usb_peak,
                vocal_peak(),audio_tv_peak(),audio_music_gain());
        for (int id=1; id<INPUTS; ++id) inputs[id].usb_peak=0;
        fclose(f);
    }
    records++; start=now; frames=0; last=state; generation=u->party.generation;
}
#endif

/* Re-reads the console's Miis, keeping every cast on the same people. */
static const FaceSink face_sink = {avatar_load, avatar_record};
static void refresh_miis(UI *u) {
    static Profile found[PEOPLE], old[PEOPLE];
    int count = accounts_read(found + GUESTS, NULL);
    if (count < 0)
        return;
    bool same = GUESTS + count == people_count;
    for (int i = GUESTS; i < people_count && same; i++)
        same = found[i].id == people[i].id && found[i].look == people[i].look &&
               !strcmp(found[i].name, people[i].name);
    if (same)
        return;
    memcpy(old, people, sizeof old);
    avatar_clear();
    people_count = GUESTS + accounts_read(people + GUESTS, &face_sink);
    for (int i = GUESTS; i < people_count; i++)
        profile_load(i);
    Party *p = &u->party;
    roster_remap(&p->draft, old);
    roster_remap(&p->active, old);
    roster_remap(&p->proposal, old);
    for (int i = 0; i < p->count; i++)
        roster_remap(&p->cast[i], old);
    u->mii_page = 0;
}

int main(void) {
    if (!WHBMountSdCard())
        return 1;
    const char *root = WHBGetSdCardMountPath();
#ifndef ZUPPI_DIAGNOSTICS
    begin_log(root);
#endif
#ifdef ZUPPI_DIAGNOSTICS
    snprintf(logPath, sizeof logPath, "%s/" ZUPPI_APP_DIR "/diagnostics.log", root);
    WHBAddLogHandler(sdLog);
    WHBLogPrintf("Zuppi SD mounted at %s", root);
    BOOL udp = WHBLogUdpInit();
    WHBLogPrintf("UDP initialized=%d; starting SDL", udp);
#endif
    if (!display_init(root)) {
#ifdef ZUPPI_DIAGNOSTICS
        WHBLogPrintf("Display initialization failed: %s", SDL_GetError());
        if (udp)
            WHBLogUdpDeinit();
        WHBRemoveLogHandler(sdLog);
#endif
        display_shutdown();
        WHBUnmountSdCard();
        return 1;
    }
#ifdef ZUPPI_DIAGNOSTICS
    WHBLogPrintf("SDL ready; starting AX");
#endif
    audio_init();
#ifdef ZUPPI_DIAGNOSTICS
    WHBLogPrintf("AX ready; opening GamePad mic");
#endif
    mic_init();
    int usb = usb_scan();
#ifdef ZUPPI_DIAGNOSTICS
    WHBLogPrintf("Microphone open=%d; first draw", mic_is_open());
#endif
    SongBrowser b = {0};
    Song song = {0};
    static GameplayState voices[4];
    UI u = {.party = {.volume = 100, .playing = -1, .scan = 1, .usb = usb},
            .library = &b,
            .game = voices,
            .party.draft.players = 1,
            .party.draft.color = {0, 1, 2, 3},
            .party.draft.gain = {100, 100, 100, 100},
            .party.draft.name = {0, 1, 2, 3},
            .video = 1,
            .guide = 1,
            .preview = 1,
            .press_x = -1,
            .message = "Finding songs..."};
    char prefs[640];
    snprintf(prefs, sizeof prefs, "%s/" ZUPPI_APP_DIR "/preferences.txt", root);
    people_count = GUESTS + accounts_read(people + GUESTS, &face_sink);
    profile_open(root);
    power_session(true);
    assign_defaults(&u);
    if (lineup_load(&u.party.draft)) {
        for (int i = 0; i < 4; i++) {
            int id = people[u.party.draft.name[i]].preferred;
            if (id >= 0 && inputs[id].rate && u.party.draft.sources[i] >= 0)
                pad_assign_input(&u, i, id);
        }
        pad_apply_levels(&u.party.draft);
    }
#ifdef ZUPPI_DIAGNOSTICS
    WHBLogPrintf("Zuppi simultaneous=%d", input_count(u.party.draft.sources));
    for (int row = 0; row < MAX_SINGERS; row++) {
        int id = u.party.draft.sources[row];
        if (id >= 0)
            WHBLogPrintf("Zuppi route P%d input=%d handle=%x channel=%u", row + 1, id,
                         inputs[id].handle, inputs[id].channel);
    }
#endif
    FILE *settings = fopen(prefs, "r");
    if (settings) {
        unsigned flags;
        if (fscanf(settings, "%u", &flags) == 1 && flags < 8) {
            u.preview = flags & 1;
            u.video = (flags >> 1) & 1;
            u.guide = (flags >> 2) & 1;
        }
        fclose(settings);
    }
    draw(MESSAGE, &u);
    Party *p = &u.party;
    Screen state = BROWSE;
    int next = -1;
    char errmsg[256] = {0}, audio_path[1024];
    bool previewing = false;
    while (display_running()) {
#ifdef ZUPPI_DIAGNOSTICS
        bool scanning = p->scan;
#endif
        library_tick(p, &b, root, state != PARTS);
#ifdef ZUPPI_TVTOUR
        if (!p->scan && p->found && SDL_GetTicks() > 6000) {
            tv_tour(&u, root);
            break;
        }
#endif
#ifdef ZUPPI_DIAGNOSTICS
        if (scanning && !p->scan)
            WHBLogPrintf("Zuppi library=%d usb_audio=%d %s %s", p->found, p->usb, p->status, p->network);
#endif
        if ((state == BROWSE || state == RESULTS) && !previewing && usb_changed()) {
            pad_refresh_inputs(&u);
        }
        uint32_t trig = read_vpad_trigger(&u, state);
#ifdef ZUPPI_TOUR
        trig |= tour_step(&u, state);
        if (u.tour_done)
            break;
#endif
        trig = pad_buttons(&u, state, trig);
        if (u.go_home) {
            u.go_home = false;
            /* The menu only replaces the library; a song keeps playing. */
            if (state == BROWSE)
                state = HOME;
        }
        if (u.save_settings) {
            u.save_settings = false;
            FILE *f = fopen(prefs, "w");
            if (f) {
                fprintf(f, "%d\n", u.preview + 2 * u.video + 4 * u.guide);
                fclose(f);
            } else
                strcpy(p->status, "Could not save settings");
        }
        bool a = trig & VPAD_BUTTON_A, back = trig & VPAD_BUTTON_B;
        int dx = !!(trig & VPAD_BUTTON_RIGHT) - !!(trig & VPAD_BUTTON_LEFT);
        int dy = !!(trig & VPAD_BUTTON_DOWN) - !!(trig & VPAD_BUTTON_UP);
        usb_poll();
        mic_poll();
        input_analyze(0);
        bind_cast(&p->draft);
        if (state == BROWSE || state == SING || state == PAUSE || state == READY ||
            state == RESULTS) {
            if (p->tab < TAB_SINGERS)
                move_cursor(p, dy + dx + 4 * (!!(trig & VPAD_BUTTON_R) - !!(trig & VPAD_BUTTON_L)));
            if (trig & VPAD_BUTTON_X)
                lineup_begin(p, party_pick(p), -1);
            if (trig & VPAD_BUTTON_MINUS) {
                if (p->count) {
                    next = next_song(p, &b);
                    if (next < 0) goto render;
                    u.player = 0;
                    goto load_song;
                }
                if (state == SING || state == PAUSE || state == READY)
                    goto leave;
            }
            if (back && p->keyboard) {
                p->keyboard = 0;
                back = false;
            }
        }
        if (previewing && (trig & VPAD_BUTTON_Y)) {
            audio_free();
            library_pin(NULL);
            previewing = false;
            trig &= ~VPAD_BUTTON_Y;
        }
        if (previewing && (trig || !audio_is_playing() || audio_get_position_ms() >= 20000)) {
            audio_free();
            library_pin(NULL);
            previewing = false;
            if (trig & VPAD_BUTTON_Y)
                trig = 0;
        }
        if (state == PARTS) {
            if (back) goto leave;
            if (a) goto load_song;
        } else if (state == HOME) {
            u.menu = (u.menu + dx + dy + 4) % 4;
            if (back || (a && u.menu == 3))
                break;
            if (a) {
                /* Sing opens the library, Party the singers, Options the settings. */
                state = BROWSE;
                u.row = 0;
                u.settings = u.menu == 2;
                u.detail = 0;
                p->keyboard = 0;
                if (u.menu < 2) {
                    u.party.draft.players = u.menu + 1;
                    p->tab = u.menu ? TAB_SINGERS : TAB_LIBRARY;
                }
            }
        } else if (state == BROWSE) {
            if (back)
                state = HOME;
            else if (a && (p->count || party_pick(p) >= 0)) {
                next = next_song(p, &b);
                if (next >= 0) goto load_song;
            } else if (u.preview && (trig & VPAD_BUTTON_Y) && party_pick(p) >= 0) {
                const SongEntry *e = b.songs + party_pick(p);
                if (!library_ready(e)) goto render;
                u.message = "Loading preview...";
                draw(MESSAGE, &u);
                if (resolve_audio(e->txt_path, e->audio_file, audio_path, sizeof audio_path) &&
                    audio_load(audio_path, errmsg, sizeof errmsg)) {
                    audio_volume(p->volume);
                    audio_play();
                    library_pin(e);
                    previewing = true;
                } else {
                    snprintf(errmsg, sizeof errmsg, "Preview unavailable. Press B to return.");
                    state = MESSAGE;
                }
            }
        } else if (state == READY) {
            if (back)
                goto leave;
            if (ready_tick(&u.ready_end, SDL_GetTicks(), cast_ready(&p->active))) {
                audio_play();
                state = SING;
            }
        } else if (state == SING) {
            if (!audio_is_playing()) {
                for (int i = 0; i < u.singers; i++) {
                    scoring_end_line(&voices[i].score, voices[i].song->line_count);
                    scoring_refresh(&voices[i].score);
                }
                monitor_tick(&u, false);
                video_close();
                background_clear();
                audio_free();
                int scores[4] = {-1, -1, -1, -1};
                unsigned charts[4] = {0};
                for (int i = 0; i < u.singers; i++) {
                    int owner = voices[i].owner;
                    scores[owner] = voices[i].score.score_total;
                    charts[owner] = u.chart ^ (voices[i].song == song.second ? 0x98765432u : 0u);
                }
                if (!record_scores(&p->active, scores, charts, u.stats))
                    strcpy(p->status, "SD history write failed");
                state = RESULTS;
                p->deadline = SDL_GetTicks() + 8000;
            } else {
                u.position = audio_get_position_ms();
                for (int i = 0; i < u.singers; i++)
                    gameplay_update(&voices[i], u.position);
                if (trig & VPAD_BUTTON_PLUS) {
                    audio_stop();
                    state = PAUSE;
                }
                if (back)
                    goto leave;
            }
        } else if (state == PAUSE) {
            if (back)
                goto leave;
            if (a || (trig & VPAD_BUTTON_PLUS)) {
                audio_play();
                state = SING;
            }
        } else if (state == RESULTS) {
            if (back)
                goto leave;
            if (a || (p->count && p->editing != 1 && SDL_TICKS_PASSED(SDL_GetTicks(), p->deadline))) {
                if (u.party.active.players == 2 && !u.player) {
                    if (p->playing < 0 || !library_ready(&b.songs[p->playing])) goto leave;
                    u.first = voices[0].score.score_total;
                    u.player = 1;
                    next = p->playing;
                } else {
                    if (u.party.active.players == 2)
                        u.player = 0;
                    next = next_song(p, &b);
                    if (next < 0) goto render;
                }
                goto load_song;
            }
        } else if (back)
            goto leave;
        goto render;
    leave:
        u.picker = 0;
        u.detail = 0;
        monitor_tick(&u, false);
        pad_apply_levels(&p->draft);
        p->playing = -1;
        library_pin(NULL);
        video_close();
        background_clear();
        audio_free();
        song_free(&song);
        if (u.party.active.players == 2)
            u.player = 0;
        state = BROWSE;
        goto render;
    load_song : {
        u.picker = 0;
        u.detail = 0;
        if (next < 0 || next >= b.count)
            goto leave;
        if (!library_ready(b.songs + next)) goto render;
        monitor_tick(&u, false);
        library_pin(b.songs + next);
        p->playing = next;
        p->keyboard = 0;
        previewing = false;
        const SongEntry *e = b.songs + next;
        video_close();
        background_clear();
        audio_free();
        bool assigned = state == PARTS;
        if (!assigned) {
            ready_art(e);
            song_free(&song);
            u.chart = chart_key(e->txt_path);
            if (!profile_save(&p->active))
                strcpy(p->status, "SD profile write failed");
        }
        pad_apply_levels(&p->active);
        u.message = "Loading song...";
        draw(MESSAGE, &u);
        do {
            if (!assigned && !song_parse(e->txt_path, &song, errmsg, sizeof(errmsg))) {
                state = MESSAGE;
                break;
            }

            if (!assigned && song.second) {
                u.duet = &song;
                int active = 0;
                for (int i = 0; i < MAX_SINGERS; i++)
                    if (u.party.active.sources[i] >= 0)
                        u.part[i] = active++ % 2;
                state = PARTS;
                goto render;
            }
            if (!resolve_audio(e->txt_path, song.audio_file, audio_path, sizeof(audio_path))) {
                snprintf(errmsg, sizeof(errmsg),
                         "Audio not found: %.190s  (place mp3/wav in song folder)",
                         song.audio_file);
                song_free(&song);
                state = MESSAGE;
                break;
            }

#ifdef ZUPPI_DIAGNOSTICS
            OSTime loadStart = OSGetTime();
#endif
            if (!audio_load(audio_path, errmsg, sizeof(errmsg))) {
                song_free(&song);
                state = MESSAGE;
                break;
            }

            background_load(e->dir_path, &song);
            u.playing_video = u.video;
            if (u.playing_video && song.video_file[0]) {
                char path[1024];
                build_audio_path(e->txt_path, song.video_file, path, sizeof(path));
                if (!video_open(path, song.video_gap) && !e->nas && u.chart) {
                    snprintf(path, sizeof path, "%s/" ZUPPI_VIDEO_DIR "/%08x.mpg", root, u.chart);
                    video_open(path, song.video_gap);
                }
            }
#ifdef ZUPPI_DIAGNOSTICS
            WHBLogPrintf("Zuppi media load ms=%u",
                         (unsigned)OSTicksToMilliseconds(OSGetTime() - loadStart));
#endif
            u.singers = 0;
            for (int i = 0; i < 4; i++)
                if (u.party.active.sources[i] >= 0) {
                    GameplayState *v = voices + u.singers++;
                    gameplay_init(v, song.second && u.part[i] ? song.second : &song);
                    v->input = u.party.active.sources[i];
#ifdef ZUPPI_DIAGNOSTICS
                    WHBLogPrintf("Zuppi voice row=%d input=%d track=%d notes=%d lines=%d", i + 1,
                                 v->input, v->song == &song ? 1 : 2, v->song->note_count,
                                 v->song->line_count);
#endif
                    v->owner = u.party.active.players == 2 ? u.player : i;
                    v->difficulty = p->active.difficulty[v->owner];
                    if (u.party.active.players == 2) {
                        inputs[v->input].pitch.sensitivity = p->active.sensitivity[v->owner];
                        break;
                    }
                }
            if (!u.singers) {
                gameplay_init(voices, &song);
                voices[0].input = -1;
                u.singers = 1;
            }
            if (u.party.active.players == 1)
                u.player = voices[0].owner;
            audio_volume(p->volume);
            u.ready_end = 0;
            u.position = 0;
            u.duration = audio_get_duration_ms();
            state = READY;
        } while (0);
    }
    render:
        {
            static bool choosing;
            bool now = u.picker || p->editing;
            if (now && !choosing && state != SING && state != PAUSE && state != READY)
                refresh_miis(&u);
            choosing = now;
        }
        monitor_tick(&u, state == SING);
        if (state == MESSAGE)
            u.message = errmsg;
        u.preview_ms = previewing ? audio_get_position_ms() : 0;
        u.late = monitor_underruns();
        u.starved = monitor_starvation();
        u.repaired = monitor_repairs();
        draw(state, &u);
        if (state != SING && state != PAUSE && state != READY)
            avatar_step();
#ifdef ZUPPI_DIAGNOSTICS
        telemetry(state, voices, u.singers);
#else
        family_sample(state,&u);
#endif
    }
#ifndef ZUPPI_DIAGNOSTICS
    family_sample(-1,&u);
#endif
    monitor_close();
    power_session(false);
#ifndef ZUPPI_TVTOUR
    profile_save(&p->draft);
#endif
    usb_shutdown();
    video_close();
#ifdef ZUPPI_DIAGNOSTICS
    WHBLogPrintf("Zuppi exiting");
    if (udp)
        WHBLogUdpDeinit();
    WHBRemoveLogHandler(sdLog);
#endif
    audio_shutdown();
    mic_shutdown();
    song_free(&song);
    library_stop();
    browser_free(&b);
    display_shutdown();
    WHBUnmountSdCard();
    return 0;
}
