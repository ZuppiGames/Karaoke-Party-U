// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "video.h"
#include "display.h"
#ifdef ZUPPI_DIAGNOSTICS
#include <whb/log.h>
#endif
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

static plm_t *movie;
static double offset, next_frame;
static uint32_t pixels[352 * 288];
static unsigned width, height, pending;

void video_close(void) {
    if (movie)
        plm_destroy(movie);
    movie = NULL;
    width = height = pending = 0;
}

bool video_open(const char *path, float gap) {
    video_close();
    // PL_MPEG accepts MPEG program streams only. Do not scan a whole
    // AVI/MP4 container for start codes during song loading.
    FILE *input = fopen(path, "rb");
    if (!input) return false;
    unsigned char header[12];
    size_t n = fread(header, 1, sizeof header, input);
    if (n < 12 || memcmp(header, "\x00\x00\x01\xba", 4) ||
        (header[4] & 0xf0) != 0x20 || !isfinite(gap)) {
        fclose(input);
        return false;
    }
    rewind(input);
    movie = plm_create_with_file(input, 1);
    if (!movie)
        return false;
    plm_set_audio_enabled(movie, 0);
    // USDX uses video position = audio position + VIDEOGAP (seconds).
    // PL_MPEG writes RGB only. Leave alpha opaque on every upload.
    memset(pixels, 255, sizeof pixels);
    offset = gap;
    next_frame = 0;
    if (!plm_has_headers(movie) || !(plm_get_framerate(movie) > 0) || plm_get_width(movie) > 352 ||
        plm_get_height(movie) > 288 || !plm_get_width(movie) || !plm_get_height(movie)) {
        video_close();
        return false;
    }
    // Seek before AX starts. Never scan for a keyframe during playback.
    if (offset > .08) {
        plm_frame_t *frame = plm_seek_frame(movie, offset, 1);
        if (!frame || frame->width > 352 || frame->height > 288 ||
            fabs(frame->time - offset) > .12) {
            video_close();
            return false;
        }
        pending = 1;
        width = frame->width;
        height = frame->height;
        plm_frame_to_rgba(frame, (uint8_t *)pixels, width * 4);
        next_frame = frame->time + 1.0 / plm_get_framerate(movie);
    }
    return true;
}

bool video_draw(uint32_t ms) {
    double target = ms * .001 + offset;
    if (!movie || target < 0)
        return false;
    /* Bound catch-up work so a slow SD read can't monopolize the game loop. */
    if (target - next_frame > .5) {
        video_close();
        return false;
    }
    int dirty = width && pending;
    for (int i = 0; i < 2 && next_frame <= target; ++i) {
        plm_frame_t *frame = plm_decode_video(movie);
        if (!frame || frame->width > 352 || frame->height > 288) {
            video_close();
            return false;
        }
        dirty = 1;
        width = frame->width;
        height = frame->height;
        plm_frame_to_rgba(frame, (uint8_t *)pixels, width * 4);
        next_frame = frame->time + 1.0 / plm_get_framerate(movie);
    }
#ifdef ZUPPI_DIAGNOSTICS
    static int last_second = -1;
    if (width && last_second != (int)(ms / 1000)) {
        last_second = ms / 1000;
        WHBLogPrintf("Zuppi video %ux%u audio_ms=%u video_ms=%d gap_ms=%d", width, height, ms,
                     (int)((next_frame - 1.0 / plm_get_framerate(movie)) * 1000), (int)(offset * 1000));
    }
#endif
    if (!width || !video_pixels(dirty ? pixels : NULL, width, height)) {
        video_close();
        return false;
    }
    pending = 0;
    return true;
}
