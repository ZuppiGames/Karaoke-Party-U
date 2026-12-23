// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "monitor.h"
#include <math.h>
#include <string.h>
// The capture ring is read only here. Delay lines belong solely to TV audio.
typedef struct {
    float ring[1024], echo[4096], phase;
    unsigned pos;
    unsigned write, read;
    float fraction, drift;
    unsigned hole, length, repaired;
    float bridge[98];
    bool primed, tuning;
} Tap;
static Tap taps[4];
// A missed vsync can advance AX by 12 three-ms frames. Keep a further
// AX frame in reserve so the CPU never writes into the playing block.
enum { FILL_MAX = 1152, AX_LEAD = 1248 };
static unsigned delay_ms;
static unsigned starvation, vocal_max;
static float limiter = 1.f;
unsigned vocal_peak(void) {
    unsigned peak = vocal_max;
    vocal_max = 0;
    return peak;
}
void vocals_reset(void) {
    memset(taps, 0, sizeof taps);
    delay_ms = starvation = 0;
    limiter = 1.f;
}
static float grain(Tap *t, float phase) {
    float delay = 20 + phase * 768;
    unsigned k = delay;
    unsigned a = (t->write - 1 - k) & 1023;
    return t->ring[a] + (delay - k) * (t->ring[(a - 1) & 1023] - t->ring[a]);
}
static float shift(Tap *t, float value, float step) {
    t->ring[t->write++ & 1023] = value;
    t->phase += step;
    if (t->phase >= 1)
        t->phase--;
    if (t->phase < 0)
        t->phase++;
    float b = t->phase + .5f;
    if (b >= 1)
        b--;
    float mix = fabsf(t->phase * 2 - 1);
    return (1 - mix) * grain(t, t->phase) + mix * grain(t, b);
}
// Zeroing every lost USB packet modulates the voice at the request rate.
static float sample_at(Tap *t, const AudioInput *in, unsigned at) {
    const PitchState *p = &in->pitch;
    const unsigned mask = PITCH_BUF_SIZE - 1;
    if (p->present[at & mask]) return p->buf[at & mask];
    if (at - t->hole < t->length) return t->bridge[at - t->hole];
    unsigned end = at;
    while (end != p->write && end - at < 98 && !p->present[end & mask]) end++;
    if (end == p->write || !p->present[end & mask] || !p->present[(at - 1) & mask])
        return 0;
    t->hole = at;
    t->length = end - at;
    t->repaired++;
    // Blend adjacent pitch periods, or interpolate endpoints for unvoiced PCM.
    unsigned lag = in->valid && in->absolute >= 0 && in->absolute < PITCH_HALFTONES
                       ? p->delay[in->absolute] : 0;
    for (unsigned j = 0; j < t->length; ++j) {
        unsigned a = (at + j - lag) & mask, b = (at + j + lag) & mask;
        float mix = (j + 1.f) / (t->length + 1.f);
        if (lag < t->length || lag >= p->write - end || !p->present[a] || !p->present[b]) {
            a = (at - 1) & mask;
            b = end & mask;
        }
        t->bridge[j] = p->buf[a] + mix * (p->buf[b] - p->buf[a]);
    }
    return t->bridge[0];
}

unsigned monitor_repairs(void) {
    unsigned count = 0;
    for (int i = 0; i < 4; ++i) count += taps[i].repaired;
    return count;
}

void vocals_render(const UI *u, int16_t *out, unsigned n) {
    float bus[FILL_MAX] = {0};
    if (n > FILL_MAX)
        return;
    delay_ms = 0;
    for (int j = 0; j < u->singers; j++) {
        const GameplayState *v = u->game + j;
        if (v->input < 0)
            continue;
        const AudioInput *in = inputs + v->input;
        const PitchState *p = &in->pitch;
        Tap *t = taps + j;
        int gain = u->party.active.gain[v->owner];
        int bit = 1 << v->input;
        if ((u->muted & bit) || !gain || !in->available || !in->rate) {
            memset(t, 0, sizeof *t);
            continue;
        }
        float rate = in->rate / 32000.f;
        // Two 16 ms USB requests plus scheduling margin.
        unsigned delay = in->rate * (v->input ? 36u : 25u) / 1000u;
        if (!t->primed || p->write - t->read >= PITCH_BUF_SIZE) {
            t->read = p->write - delay;
            t->primed = true;
            t->fraction = t->drift = 0;
            t->length = 0;
        }
        // Follow clock drift slowly, without tracking individual packet jitter.
        float error = ((float)(p->write - t->read) - delay) / in->rate;
        t->drift += .025f * (error - t->drift);
        rate *= 1.f + fmaxf(-.006f, fminf(.006f, t->drift * .5f));
        // Estimate capture backlog plus the AX write lead at the first sample.
        unsigned ms = (p->write - t->read) * 1000u / in->rate + (AX_LEAD - n) / 32;
        if (ms > delay_ms) delay_ms = ms;
        bool tuning = (u->tune & bit) != 0;
        if (tuning && !t->tuning) {
            memset(t->ring, 0, sizeof t->ring);
            t->phase = 0;
        }
        t->tuning = tuning;
        float step = tuning ? (1 - exp2f(v->correction / 12.f)) / 768.f : 0;
        for (unsigned i = 0; i < n; i++) {
            if (t->read == p->write) {
                starvation++;
                t->primed = false;
                break;
            }
            float sample = sample_at(t, in, t->read);
            if (t->fraction && p->write - t->read > 1)
                sample += t->fraction * (sample_at(t, in, t->read + 1) - sample);
            if (tuning)
                sample = shift(t, sample, step);
            if (u->reverb & bit)
                sample += .34f * t->echo[(t->pos - 2269) & 4095] +
                          .23f * t->echo[(t->pos - 3271) & 4095];
            t->echo[t->pos++ & 4095] = sample;
            // 100% = +12 dB for USB. Keep the nearby GamePad mic at unity.
            bus[i] += sample * (gain * (v->input ? .04f : .01f));
            t->fraction += rate;
            unsigned advance = t->fraction;
            if (advance > p->write - t->read)
                advance = p->write - t->read;
            t->read += advance;
            t->fraction -= advance;
        }
    }
    // Instant attack and ~80 ms release at 32 kHz. Unlike the old soft
    // clipper, quiet samples pass at the requested gain. No look-ahead.
    for (unsigned i = 0; i < n; i++) {
        float x = bus[i] * (u->master * .01f);
        limiter += (1.f - limiter) * (1.f / 2560.f);
        if (fabsf(x) * limiter > VOCAL_LIMIT)
            limiter = VOCAL_LIMIT / fabsf(x);
        out[i] = (int16_t)(x * limiter);
        unsigned magnitude = out[i] < 0 ? -(int)out[i] : out[i];
        if (magnitude > vocal_max) vocal_max = magnitude;
    }
}
#ifdef ESPRESSO
#include "audio_ax.h"
#include <SDL.h>
#include <coreinit/cache.h>
#include <sndcore2/core.h>
#include <sndcore2/device.h>
#include <sndcore2/voice.h>
#include <whb/log.h>
static AXVoice *voice;
static int16_t pcm[4096] __attribute__((aligned(64)));
static unsigned last, underruns, stamp;
static bool reduced;
static int lastVolume;
unsigned monitor_underruns(void) { return underruns; }
unsigned monitor_starvation(void) { return starvation; }
void monitor_close(void) {
    if (voice) {
        AXSetVoiceState(voice, AX_VOICE_STATE_STOPPED);
        AXFreeVoice(voice);
        voice = NULL;
    }
}
void monitor_tick(UI *u, bool live) {
    if (!live || !u->master) {
        u->monitor_peak = u->monitor_delay = 0;
        monitor_close();
        if (reduced) {
            audio_volume(u->party.volume);
            reduced = false;
        }
        return;
    }
    unsigned now = SDL_GetTicks();
    if (!voice) {
        voice = AXAcquireVoice(20, NULL, NULL);
        if (!voice) {
            u->master = 0;
            strcpy(u->party.status, "TV monitor unavailable");
            return;
        }
        vocals_reset();
        memset(pcm, 0, sizeof pcm);
        DCFlushRange(pcm, sizeof pcm);
        AXVoiceOffsets off = {.dataType = AX_VOICE_FORMAT_LPCM16,
                              .loopingEnabled = AX_VOICE_LOOP_ENABLED,
                              .endOffset = 4095,
                              .data = pcm};
        AXVoiceBegin(voice);
        AXSetVoiceType(voice, AX_VOICE_TYPE_UNKNOWN);
        AXSetVoiceOffsets(voice, &off);
        AXSetVoiceSrcType(voice, AX_VOICE_SRC_TYPE_LINEAR);
        AXSetVoiceSrcRatio(voice, 32000.f / AXGetInputSamplesPerSec());
        AXVoiceVeData ve = {.volume = 0x8000};
        AXSetVoiceVe(voice, &ve);
        AXVoiceDeviceMixData mix[6] = {0};
        mix[0].bus[0].volume = mix[1].bus[0].volume = 0x8000;
        AXSetVoiceDeviceMix(voice, AX_DEVICE_TYPE_TV, 0, mix);
        memset(mix, 0, sizeof mix);
        AXSetVoiceDeviceMix(voice, AX_DEVICE_TYPE_DRC, 0, mix);
        AXSetVoiceState(voice, AX_VOICE_STATE_PLAYING);
        AXVoiceEnd(voice);
        last = 0;
        stamp = now;
        underruns = 0;
    }
    if (!reduced || lastVolume != u->party.volume) {
        lastVolume = u->party.volume;
        audio_volume(backing_level(lastVolume));
        reduced = true;
    }
    unsigned cursor = AXGetVoiceCurrentOffsetEx(voice, pcm) & 4095;
    unsigned n = (cursor - last) & 4095;
    if (n > FILL_MAX || now - stamp > 48) {
        underruns++;
        // A stalled frame also invalidates the old microphone cursors.
        for (int i = 0; i < 4; ++i) taps[i].primed = false;
        memset(pcm, 0, sizeof pcm);
        DCFlushRange(pcm, sizeof pcm);
        last = cursor;
        stamp = now;
        return;
    }
    if (!n)
        return;
    int16_t samples[FILL_MAX];
    vocals_render(u, samples, n);
    u->monitor_delay = delay_ms;
    u->monitor_peak = u->monitor_peak * 9 / 10;
    for (unsigned i = 0; i < n; i++)
        if ((unsigned)SDL_abs(samples[i]) > u->monitor_peak)
            u->monitor_peak = SDL_abs(samples[i]);
    unsigned start = (last + AX_LEAD) & 4095;
    for (unsigned i = 0; i < n; i++) {
        // Retire consumed audio so a long stall cannot replay old vocals.
        pcm[(last + i) & 4095] = 0;
        pcm[(start + i) & 4095] = samples[i];
    }
    DCFlushRange(pcm, sizeof pcm);
    last = cursor;
    stamp = now;
#ifdef ZUPPI_DIAGNOSTICS
    static unsigned report;
    if (now - report >= 1000) {
        report = now;
        WHBLogPrintf("TV monitor underruns=%u starved=%u", underruns, starvation);
    }
#endif
}
#endif
