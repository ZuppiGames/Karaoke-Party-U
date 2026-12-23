// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "mic_input.h"
#include "inputs.h"
#include "pitch.h"
#include <coreinit/cache.h>
#include <mic/mic.h>
#include <string.h>

#define MIC_BUF_SAMPLES 0x4000

static int16_t s_raw_buf[MIC_BUF_SAMPLES] __attribute__((aligned(64)));
static MICWorkMemory s_work_mem;
static MICHandle s_handle = 0;
static bool s_open = false;

bool mic_init(void) {
    memset(s_raw_buf, 0, sizeof(s_raw_buf));
    s_work_mem.sampleMaxCount = MIC_BUF_SAMPLES;
    s_work_mem.sampleBuffer = s_raw_buf;

    MICError err = MIC_ERROR_OK;
    s_handle = MICInit(MIC_INSTANCE_0, 0, &s_work_mem, &err);
    if (err != MIC_ERROR_OK)
        return false;

    err = MICOpen(s_handle);
    if (err != MIC_ERROR_OK) {
        MICUninit(s_handle);
        return false;
    }

    input_reset(0, "GamePad", 32000);
    s_open = true;
    return true;
}

void mic_shutdown(void) {
    if (!s_open)
        return;
    MICClose(s_handle);
    MICUninit(s_handle);
    s_open = false;
}

void mic_poll(void) {
    if (!s_open)
        return;

    MICStatus status;
    inputs[0].available = false;
    if (MICGetStatus(s_handle, &status) != MIC_ERROR_OK)
        return;

    /* MICStatus reports samples from the read cursor. */
    int count = status.availableData, start = status.bufferPos;
    if (count <= 0 || count > MIC_BUF_SAMPLES || start < 0 || start >= MIC_BUF_SAMPLES)
        return;
    DCInvalidateRange(s_raw_buf, sizeof(s_raw_buf));
    inputs[0].available = true;
    inputs[0].frames += count;
    int first = MIC_BUF_SAMPLES - start;
    if (first > count)
        first = count;
    pitch_feed(&inputs[0].pitch, s_raw_buf + start, first);
    pitch_feed(&inputs[0].pitch, s_raw_buf, count - first);
    MICSetDataConsumed(s_handle, count);
}

bool mic_is_open(void) { return s_open; }

uint32_t mic_sample_rate(void) { return 32000u; }
