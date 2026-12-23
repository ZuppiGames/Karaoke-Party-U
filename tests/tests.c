#include "beat_timer.h"
#include "inputs.h"
#include "gameplay.h"
#include "party.h"
#include "pitch.h"
#include "scoring.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static bool parse_text(const char *chart, Song *song) {
    char error[128];
    FILE *f = fopen("/tmp/zuppi-chart.txt", "wb");
    assert(f);
    fputs(chart, f);
    fclose(f);
    return song_parse("/tmp/zuppi-chart.txt", song, error, sizeof error);
}

static void chart_formats(void) {
    Song s;
    /* Code pages: declared, detected, and UTF-8 left alone. */
    assert(parse_text("#TITLE:Caf\xE9 \x80\n#BPM:120\n: 0 4 0 \xFC\nE\n", &s));
    assert(!strcmp(s.title, "Caf\xC3\xA9 \xE2\x82\xAC") && !strcmp(s.notes[0].syllable, "\xC3\xBC"));
    song_free(&s);
    assert(parse_text("#ENCODING:CP1250\n#TITLE:\xB9\n#BPM:120\n: 0 4 0 a\nE\n", &s));
    assert(!strcmp(s.title, "\xC4\x85"));
    song_free(&s);
    assert(parse_text("#TITLE:Caf\xC3\xA9\n#BPM:120\n: 0 4 0 a\nE\n", &s));
    assert(!strcmp(s.title, "Caf\xC3\xA9"));
    song_free(&s);
    char cut[4];
    text_utf8(cut, sizeof cut, "ab\xC3\xA9", TEXT_UTF8);
    assert(!strcmp(cut, "ab"));
    /* Relative charts: each line counts from the previous break. */
    assert(parse_text("#BPM:120\n#RELATIVE:yes\n: 0 4 0 a\n- 8 10\n: 2 4 0 b\n- 9\n: 1 0 0 c\nE\n", &s));
    assert(s.note_count == 3 && s.notes[1].beat == 12 && s.notes[2].beat == 20);
    assert(s.notes[2].type == NOTE_FREESTYLE && s.line_count == 3);
    song_free(&s);
    /* A tempo change: 16 beats at 120 BPM last 2 s, then beats double. */
    assert(parse_text("#BPM:120\n#GAP:1000\n: 0 4 0 a\nB 16 240\n: 20 4 0 b\nE\n", &s));
    BeatTimer bt;
    beat_timer_init(&bt, s.bpm, s.gap_ms);
    beat_timer_tempo(&bt, s.tempo, s.tempos);
    assert(s.tempos == 1 && fabsf(beat_timer_get_beat(&bt, 3000) - 16) < .01f);
    assert(fabsf(beat_timer_get_beat(&bt, 4000) - 32) < .01f);
    assert(beat_timer_beat_to_ms(&bt, 32) == 4000 && beat_timer_beat_to_ms(&bt, 8) == 2000);
    song_free(&s);
    assert(!parse_text("#BPM:120\n: 0 -1 0 a\nE\n", &s));
}

int main(void) {
    chart_formats();
    Party party = {.query = "abc"};
    SongEntry songs[] = {{.artist = "XAbC"}, {.title = "other"}, {.title = "abc "}};
    SongBrowser library = {.songs = songs, .count = 3};
    filter_library(&party, &library);
    assert(party.found == 2 && party_pick(&party) == 0);
    assert(queue_add(&party, 0) && queue_add(&party, 2));
    queue_move(&party, 1);
    assert(queue_remove(&party, 0) == 2 && party.cursor == 0);
    assert(queue_remove(&party, 0) == 0 && queue_remove(&party, 0) == -1);
    // Byte-order and channel separation only. No capture or pitch source.
    const unsigned char words[] = {1, 2, 3, 0xff, 4};
    input_reset(1, "left", 48000);
    input_reset(2, "right", 48000);
    input_pcm(1, 2, words, sizeof words);
    assert(inputs[1].frames == 1 && inputs[2].frames == 1);
    assert(inputs[1].pitch.buf[0] == 513 && inputs[2].pitch.buf[0] == -253);
    // Independent constant offsets must settle without producing a tone.
    const unsigned char offsets[] = {0, 48, 0, 224};
    for (int i = 0; i < 8192; ++i)
        input_pcm(1, 2, offsets, sizeof offsets);
    for (int ch = 1; ch <= 2; ++ch) {
        inputs[ch].available = true;
        input_analyze(ch);
        assert(!inputs[ch].valid && inputs[ch].peak < .001f);
    }
    assert(inputs[1].bias > 12000 && inputs[2].bias < -8000);
    // Reordered handles, two channels on one adapter and two identical mono units.
    InputRoute routes[INPUTS];
    int rows[MAX_SINGERS] = {2, 1, 3, 4};
    for (int i = 0; i < INPUTS; i++)
        input_reset(i, "", 48000);
    inputs[1].handle = inputs[2].handle = 30;
    inputs[2].channel = 1;
    inputs[3].handle = 40;
    inputs[4].handle = 50;
    inputs[3].pitch.sensitivity = 2;
    input_snapshot(routes, rows);
    inputs[3].handle = 50;
    inputs[4].handle = 40;
    input_restore(routes, rows, false);
    assert(rows[0] == 2 && rows[1] == 1 && rows[2] == 4 && rows[3] == 3);
    assert(inputs[4].pitch.sensitivity == 2 && inputs[3].pitch.sensitivity == 0);
    rows[0] = 0;
    rows[1] = -1;
    input_snapshot(routes, rows);
    inputs[4].handle = 60;
    input_restore(routes, rows, true);
    assert(rows[0] == 0 && rows[1] == -1 && rows[2] == -1 && rows[3] == 3);
    // Identical mono mics, then identical dual-channel adapters in reversed scan order.
    for (int i = 0; i < INPUTS; ++i)
        input_reset(i, "same model", i < 3 ? 48000 : 0);
    inputs[1].handle = 11;
    inputs[2].handle = 22;
    assert(input_defaults(rows) == 2 && input_count(rows) == 2);
    assert(rows[0] == 1 && rows[1] == 2 && rows[2] == -1 && rows[3] == -1);
    for (int i = 1; i < INPUTS; ++i) {
        input_reset(i, "same adapter", 48000);
        inputs[i].handle = i <= 2 ? 11 : 22;
        inputs[i].channel = (i - 1) % 2;
        inputs[i].pitch.sensitivity = i - 1;
    }
    assert(input_defaults(rows) == 4 && input_count(rows) == 4);
    input_pcm(1, 2, words, 4);
    const unsigned char other[] = {8, 0, 9, 0};
    input_pcm(3, 2, other, 4);
    assert(inputs[1].pitch.buf[0] == 513 && inputs[2].pitch.buf[0] == -253);
    assert(inputs[3].pitch.buf[0] == 8 && inputs[4].pitch.buf[0] == 9);
    input_snapshot(routes, rows);
    for (int i = 1; i < INPUTS; i++)
        inputs[i].handle = i <= 2 ? 22 : 11;
    input_restore(routes, rows, true);
    for (int i = 0; i < 4; i++) {
        assert(rows[i] == (i + 2) % 4 + 1);
        assert(inputs[rows[i]].pitch.sensitivity == (unsigned)i);
    }
    SongNote held = {.duration = 200, .pitch = 24};
    SongLine line = {.note_count = 1};
    Song chart = {.bpm = 120, .notes = &held, .lines = &line, .note_count = 1,
                  .line_count = 1, .score_value = 200};
    GameplayState voice;
    gameplay_init(&voice, &chart);
    voice.input = 1;
    inputs[1].valid = true;
    inputs[1].tone = 0;
    for (int ms = 0; ms <= 8000; ms += 16) {
        inputs[1].frames += 768;
        gameplay_update(&voice, ms);
    }
    assert(voice.trace_count == 1 && voice.trace[0].end == 64);
    int before = voice.score.score_total;
    inputs[1].valid = false;
    gameplay_update(&voice, 8016);
    inputs[1].valid = true;
    gameplay_update(&voice, 8032);
    assert(voice.trace_count == 2 && voice.trace[1].beat > voice.trace[0].end);
    gameplay_update(&voice, 8050);
    assert(voice.trace[1].end == voice.trace[1].beat);
    inputs[1].frames += 768;
    gameplay_update(&voice, 8110);
    assert(voice.trace_count == 3);
    inputs[1].valid = false;
    gameplay_update(&voice, 8125);
    assert(voice.score.score_total == before && !voice.last_beat_hit);
    inputs[1].valid = true;
    for (int i = 0; i < 400; i++) {
        inputs[1].frames += 768;
        inputs[1].tone = i % 2;
        gameplay_update(&voice, 8141 + i * 16);
        int idx = (voice.trace_next + 383) % 384;
        assert(voice.trace[idx].join_previous == (i != 0));
    }
    assert(voice.trace_count == 384);
    BeatTimer timer;
    beat_timer_init(&timer, 120, 250);
    assert(beat_timer_get_beat(&timer, 249) < 0);
    assert(beat_timer_get_beat(&timer, 750) == 4);
    assert(beat_timer_beat_to_ms(&timer, 8) == 1250);
    FILE *f = fopen("/tmp/test.txt", "w");
    assert(f);
    fputs("\xef\xbb\xbf#TITLE:Test\n#BPM:120,5\n#COVER:cover.jpg\n#Background:Scene [BG].JPEG\n#AUDIO:test.wav\n: 0 1 9 Hi\n- 2\n* 4 1 9 there",
          f);
    fclose(f);
    Song s;
    char error[128];
    assert(song_parse("/tmp/test.txt", &s, error, sizeof(error)));
    assert(!strcmp(s.title, "Test") && s.bpm == 120.5 && s.line_count == 2);
    assert(!strcmp(s.background_file, "Scene [BG].JPEG") && !strcmp(s.cover_file, "cover.jpg"));
    assert(song_get_active_note(&s, 0, 1) == -1);
    PlayerScore p = {0};
    for (int i = 0; i < 2; i++) {
        assert(scoring_beat(&p, s.notes + i, 21, true, scoring_score_value(&s)));
        scoring_end_line(&p, 2);
    }
    assert(p.score_total == 10000);
    s.notes[0].type = NOTE_RAP;
    assert(!scoring_beat(&p, s.notes, 0, false, 1));
    song_free(&s);
    for (int rate = 32000; rate <= 48000; rate += 16000) {
        pitch_init(rate);
        int tone;
        assert(!pitch_analyze(&tone, NULL, NULL));
        // The USB test showed spurious upper-limit locks. Reject sub-range
        // interference and still accept a genuine top-of-range note.
        int16_t hum[4096];
        for (int i = 0; i < 4096; ++i)
            hum[i] = 9000 * sin(6.283185307 * 50 * i / rate);
        pitch_push(hum, 4096);
        assert(!pitch_analyze(&tone, NULL, NULL));
        for (int t = 0; t <= 48; t++) {
            int16_t pcm[4300];
            double hz = 440 * pow(2, (t - 33) / 12.0);
            for (int i = 0; i < 4300; i++)
                pcm[i] = 12000 * sin(6.283185307 * hz * i / rate);
            if (rate == 48000) {
                PitchState gaps;
                pitch_configure(&gaps, rate);
                for (int i = 0; i + 768 <= 4300; i += 768) {
                    pitch_gap(&gaps, 48);
                    pitch_feed(&gaps, pcm + i + 48, 720);
                }
                assert(pitch_measure(&gaps, &tone, NULL, NULL) && tone == t % 12);
                pitch_gap(&gaps, 1024);
                assert(!pitch_measure(&gaps, &tone, NULL, NULL));
            }
            pitch_push(pcm, 4300);
            assert(pitch_analyze(&tone, NULL, NULL) && tone == t % 12);
        }
    }
    PitchState quiet;
    pitch_configure(&quiet, 48000);
    int16_t soft[4096];
    for (int i = 0; i < 4096; i++)
        soft[i] = 600 * sin(6.283185307 * 220 * i / 48000);
    pitch_feed(&quiet, soft, 4096);
    int detected;
    assert(!pitch_measure(&quiet, &detected, NULL, NULL));
    quiet.sensitivity = 2;
    assert(pitch_measure(&quiet, &detected, NULL, NULL) && detected == 9);
    for (int i = 0; i < 4096; i++)
        soft[i] = 4096;
    pitch_feed(&quiet, soft, 4096);
    assert(!pitch_measure(&quiet, &detected, NULL, NULL));
    for (int i = 0; i < 4096; i++)
        soft[i] = 4096 + 600 * sin(6.283185307 * 220 * i / 48000);
    pitch_feed(&quiet, soft, 4096);
    assert(pitch_measure(&quiet, &detected, NULL, NULL) && detected == 9);
    Song duet;
    assert(song_parse("duet.txt", &duet, error, sizeof error) && duet.second);
    assert(!strcmp(duet.part, "Melody") && !strcmp(duet.second->part, "Harmony"));
    assert(duet.note_count == 8 && duet.second->note_count == 7);
    assert(duet.line_count == 2 && duet.second->line_count == 2);
    GameplayState pair[2];
    for (int i = 0; i < 2; i++) {
        gameplay_init(pair + i, i ? duet.second : &duet);
        pair[i].input = i + 1;
        inputs[i + 1].tone = 0;
        inputs[i + 1].valid = true;
        gameplay_update(pair + i, 2000);
    }
    assert(pair[0].last_beat_hit && !pair[1].last_beat_hit);
    assert(pair[0].score.score_total > 0 && !pair[1].score.score_total);
    assert(!strcmp(duet.notes[0].syllable, "Do ") && !strcmp(duet.second->notes[0].syllable, "Mi "));
    song_free(&duet);
    song_free(&duet);
    f = fopen("/tmp/test.txt", "w");
    assert(f);
    fputs("#TITLE:Parts\n#BPM:120\n#P1:Lead\n#P2:Echo\n"
          "P 1\n: 0 4 0 One\n- 5\nP 2\n* 0 4 5 Two\n- 5\n"
          "P3\n: 8 4 9 Both\nE\n", f);
    fclose(f);
    assert(song_parse("/tmp/test.txt", &duet, error, sizeof error) && duet.second);
    assert(!strcmp(duet.part, "Lead") && !strcmp(duet.second->part, "Echo"));
    assert(duet.score_value == 8 && duet.second->score_value == 12);
    assert(duet.second->notes[1].pitch == 9 && duet.notes[1].pitch == 9);
    song_free(&duet);
    f = fopen("/tmp/test.txt", "w");
    assert(f);
    fputs("#BPM:120\nP1\n: 0 4 4 Test\nP2\nE\n", f);
    fclose(f);
    assert(!song_parse("/tmp/test.txt", &duet, error, sizeof error));
    assert(!duet.notes && !duet.lines && !duet.second);
    puts("Library, queue, PCM, clock, TXT, duet routing, scoring, trails, silence, 98 clean and 49 gapped pitches passed");
}
