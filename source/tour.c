// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* Developer build only (make TOUR=1): drives the GamePad through every view on
   the console using the real touch handler, saves what the console rendered to
   the app folder under shots/, plays part of one song and exits. It uses the
   real handlers, so anything they save (singer profiles) is really saved. */
#ifdef ZUPPI_TOUR
#include "tour.h"
#include "library.h"
#include "pad_input.h"
#include "pad_layout.h"
#include <SDL.h>

const char *tour_shot_name;

typedef enum { TAP, PRESS, SHOT, PICK_SONG, WAIT_SING, END } Kind;
typedef struct {
    Kind kind;
    int a, b; /* tap position or button */
    const char *name;
    unsigned ms;
} Step;

#define AT(r) TAP, (r).x + (r).w / 2, (r).y + (r).h / 2, NULL, 700
#define SNAP(n) {SHOT, 0, 0, n, 900}

uint32_t tour_step(UI *u, Screen state) {
    static unsigned index, due, ready;
    Rect lib = nav_tab(TAB_LIBRARY), que = nav_tab(TAB_QUEUE), sing = nav_tab(TAB_SINGERS),
         aud = nav_tab(TAB_AUDIO), cog = nav_cog(), search = lib_search(), done = key_command(3),
         add = lib_add(), p0 = who_person(0), p1 = who_person(1), confirm = who_confirm(), face = singer_face(0),
         cancel = pick_cancel(), more = audio_more(0), back = detail_back(), primary = bar_primary(),
         stop = bar_stop();
    Step steps[] = {
        {AT(lib)}, SNAP("01-library"),
        {AT(search)}, SNAP("02-search"), {AT(done)},
        {PICK_SONG, 0, 0, NULL, 500}, {AT(add)}, {AT(p0)}, {AT(p1)}, SNAP("14-who"), {AT(confirm)},
        SNAP("04-queue"),
        {AT(sing)}, SNAP("05-singers"), {AT(face)}, SNAP("15-picker"), {AT(cancel)},
        {AT(aud)}, SNAP("07-audio"), {AT(more)}, SNAP("08-effects"), {AT(back)},
        {AT(cog)}, SNAP("09-settings"), {AT(cog)},
        {PRESS, PAD_ZL, 0, NULL, 700}, {PRESS, PAD_ZR, 0, NULL, 700},
        {AT(primary)}, SNAP("17-countdown"),
        {WAIT_SING, 0, 0, NULL, 3000},
        {AT(sing)}, SNAP("06-singers-live"),
        {AT(lib)}, SNAP("18-library-live"),
        {AT(que)}, SNAP("19-queue-live"),
        {AT(aud)}, SNAP("20-audio-live"),
        {PRESS, PAD_PLUS, 0, NULL, 900}, SNAP("10-paused"),
        {AT(stop)}, {AT(stop)}, SNAP("12-menu"),
        {END, 0, 0, NULL, 500},
    };
    unsigned now = SDL_GetTicks();
    if (!ready) {
        if (state != BROWSE || u->party.scan || !u->party.found)
            return 0;
        ready = 1;
        due = now + 2500;
    }
    if ((int)(now - due) < 0 || index >= sizeof steps / sizeof steps[0])
        return 0;
    Step *s = steps + index;
    if (s->kind == WAIT_SING && state != SING) {
        if (state != READY) /* the song could not start: finish the tour */
            index++;
        return 0;
    }
    index++;
    due = now + s->ms;
    if (s->kind == TAP)
        return pad_touch(u, state, s->a, s->b);
    if (s->kind == PRESS)
        return (uint32_t)s->a;
    if (s->kind == SHOT)
        tour_shot_name = s->name;
    if (s->kind == PICK_SONG)
        for (int i = 0; i < u->party.found; i++)
            if (library_ready(u->library->songs + u->party.matches[i])) {
                u->party.selection = i;
                break;
            }
    if (s->kind == END)
        u->tour_done = true;
    return 0;
}
#endif
