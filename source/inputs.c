// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "inputs.h"
#include <stdio.h>
#include <string.h>
AudioInput inputs[INPUTS];

// Count distinct capture lanes, not USB devices or turn-taking players.
int input_count(const int sources[MAX_SINGERS]) {
    int count = 0;
    for (int row = 0; row < MAX_SINGERS; row++) {
        int id = sources[row];
        if (id >= 0 && id < INPUTS && inputs[id].rate)
            count++;
    }
    return count;
}

int input_defaults(int sources[MAX_SINGERS]) {
    int n = 0;
    for (int i = 0; i < MAX_SINGERS; i++)
        sources[i] = -1;
    for (int i = 1; i < INPUTS && n < MAX_SINGERS; i++) {
        if (!inputs[i].rate || !inputs[i].handle)
            continue;
        int j = 0;
        while (j < n && (inputs[sources[j]].handle != inputs[i].handle ||
                         inputs[sources[j]].channel != inputs[i].channel))
            j++;
        if (j == n)
            sources[n++] = i;
    }
    if (!n && inputs[0].rate)
        sources[n++] = 0;
    return n;
}

// An interface handle identifies a connection, including when two units
// have identical descriptors. The channel is local to that interface.
void input_snapshot(InputRoute routes[INPUTS], const int sources[MAX_SINGERS]) {
    for (int i = 0; i < INPUTS; i++) {
        routes[i] =
            (InputRoute){inputs[i].handle, inputs[i].channel, inputs[i].pitch.sensitivity, -1};
        for (int row = 0; row < MAX_SINGERS; row++)
            if (sources[row] == i)
                routes[i].row = row;
    }
}
void input_restore(const InputRoute routes[INPUTS], int sources[MAX_SINGERS], bool manual) {
    bool known[INPUTS] = {false};
    for (int row = 0; row < MAX_SINGERS; row++)
        sources[row] = -1;
    if (manual && routes[0].row >= 0 && inputs[0].rate)
        sources[routes[0].row] = 0;
    for (int i = 1; i < INPUTS; i++) {
        if (!inputs[i].rate || !inputs[i].handle)
            continue;
        for (int k = 1; k < INPUTS; k++) {
            if (routes[k].handle != inputs[i].handle || routes[k].channel != inputs[i].channel)
                continue;
            inputs[i].pitch.sensitivity = routes[k].sensitivity;
            if (routes[k].row >= 0)
                sources[routes[k].row] = i;
            known[i] = true;
            break;
        }
    }
    if (manual)
        return;
    int row = 0;
    for (int i = 1; i < INPUTS; i++) {
        if (!inputs[i].rate || known[i])
            continue;
        while (row < MAX_SINGERS && sources[row] >= 0)
            row++;
        if (row < MAX_SINGERS)
            sources[row++] = i;
    }
    for (int i = 0; i < MAX_SINGERS; i++)
        if (sources[i] >= 0)
            return;
    if (inputs[0].rate)
        sources[0] = 0;
}
void input_reset(int id, const char *label, unsigned rate) {
    AudioInput *in = &inputs[id];
    memset(in, 0, sizeof *in);
    snprintf(in->label, sizeof in->label, "%s", label);
    in->rate = rate;
    // First-order DC blocker with a corner near 30 Hz, below the vocal range.
    in->smoothing = rate ? 188.49556f / (rate + 188.49556f) : 0;
    if (rate)
        pitch_configure(&in->pitch, rate);
}
// Decode interleaved USB Audio Class signed little-endian PCM per physical channel.
void input_pcm(int first, int channels, const unsigned char *bytes, unsigned size) {
    if (first < 1 || channels < 1 || channels > 2 || first + channels > INPUTS)
        return;
    for (int c = 0; c < channels; c++) {
        AudioInput *in = &inputs[first + c];
        if (!in->rate)
            continue;
        for (unsigned i = 0; i + channels * 2 <= size; i += channels * 2) {
            unsigned k = i + 2 * c;
            int16_t sample = (int16_t)(bytes[k] | ((unsigned)bytes[k + 1] << 8));
            unsigned magnitude = sample < 0 ? -(int)sample : sample;
            if (magnitude > in->usb_peak) in->usb_peak = magnitude;
            float ac = sample - in->bias;
            in->bias += in->smoothing * ac;
            int16_t centered = ac < -32768 ? -32768 : ac > 32767 ? 32767 : (int16_t)ac;
            pitch_feed(&in->pitch, &centered, 1);
            in->frames++;
            if (sample)
                in->nonzero++;
        }
    }
}
void input_analyze(int id) {
    AudioInput *in = &inputs[id];
    in->valid = in->available && pitch_measure(&in->pitch, &in->tone, &in->absolute, &in->peak);
    if (!in->available)
        in->peak = 0;
#ifdef ZUPPI_DIAGNOSTICS
    in->analyzed++;
    if (!in->available)
        in->offline++;
    else if (in->frames == in->previous_frames)
        in->repeated++;
    else if (in->valid)
        in->voiced++;
    else if (in->peak * (1u << (in->pitch.sensitivity & 3)) < PITCH_THRESHOLD)
        in->quiet++;
    else
        in->rejected++;
    in->previous_frames = in->frames;
#endif
}

// A queued assignment follows a physical handle/channel, never a newly
// enumerated device that happens to reuse the input array index.
void bind_cast(Cast *c) {
    for (int i = 0; i < 4; i++) {
        int id = c->sources[i];
        if (id < 0)
            continue;
        c->handles[i] = inputs[id].handle;
        c->channels[i] = inputs[id].channel;
    }
}
bool cast_ready(const Cast *c) {
    bool any = false;
    for (int i = 0; i < 4; i++) {
        int id = c->sources[i];
        if (id < 0)
            continue;
        if (id >= INPUTS || !inputs[id].rate || !inputs[id].available || !inputs[id].frames ||
            inputs[id].handle != c->handles[i] || inputs[id].channel != c->channels[i])
            return false;
        for (int j = 0; j < i; j++)
            if (c->sources[j] == id)
                return false;
        any = true;
        if (c->players == 2)
            break;
    }
    return any;
}
