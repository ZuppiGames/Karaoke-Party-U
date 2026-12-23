// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "audio_ax.h"
#include "levels.h"
#include <sndcore2/core.h>
#include <sndcore2/voice.h>
#include <sndcore2/device.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/cache.h>
#include <mpg123.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>

// AX supplies planar signed 32-bit channels. Observe the final TV bus only.
// No recording, allocation, file I/O or changes to AX samples in the callback.
typedef struct {
    int32_t **data;
    uint16_t channels, samples, devices, outputs;
} TvFrame;
static int tv_peak = -1;
static bool metering;
static float music_gain = 1.f;
int audio_music_gain(void) { return (int)(music_gain * 100.f + .5f); }
int audio_tv_peak(void) { return __atomic_exchange_n(&tv_peak, -1, __ATOMIC_RELAXED); }
static void meter_tv(void *frame) {
    const TvFrame *f = frame;
    if (!f || !f->data || f->channels < 2 || f->channels > 6 ||
        (f->samples != 96 && f->samples != 144) || f->devices != 1) return;
    int peak = 0;
    for (int ch = 0; ch < 2; ++ch) {
        const int32_t *p = f->data[ch];
        if (!p) return;
        for (unsigned i = 0; i < f->samples; ++i) {
            int x = p[i];
            if (x == INT32_MIN) x = -INT32_MAX;
            if (x < 0) x = -x;
            if (x > peak) peak = x;
        }
    }
    if (peak > __atomic_load_n(&tv_peak, __ATOMIC_RELAXED))
        __atomic_store_n(&tv_peak, peak, __ATOMIC_RELAXED);
}

static AXVoice *s_voice       = NULL;
static void    *s_pcm_buf     = NULL;
static uint32_t s_pcm_samples = 0;
static uint32_t s_sample_rate = 0;
static bool     s_ax_init     = false;
static bool     s_mpg_init    = false;

/* ---- helpers ------------------------------------------------------------ */

/* WAV is little-endian on disk; PPC is big-endian. WAV path only. */
static uint16_t le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t swap16(uint16_t v) {
    return (uint16_t)((v >> 8) | (v << 8));
}

/* ---- AX voice setup ----------------------------------------------------- */
/*
 * Called by both load paths after s_pcm_buf / s_pcm_samples / s_sample_rate
 * are populated with big-endian mono samples and DCFlushRange has been called.
 */
static bool setup_ax_voice(char *errmsg, int errmsg_len) {
    s_voice = AXAcquireVoice(31, NULL, NULL);
    if (!s_voice) {
        snprintf(errmsg, errmsg_len, "AXAcquireVoice failed");
        return false;
    }

    AXVoiceBegin(s_voice);

    AXSetVoiceType(s_voice, AX_VOICE_TYPE_UNKNOWN);

    AXVoiceOffsets offsets;
    memset(&offsets, 0, sizeof(offsets));
    offsets.dataType       = AX_VOICE_FORMAT_LPCM16;
    offsets.loopingEnabled = AX_VOICE_LOOP_DISABLED;
    offsets.loopOffset     = 0;
    offsets.endOffset      = s_pcm_samples - 1;
    offsets.currentOffset  = 0;
    offsets.data           = s_pcm_buf;
    AXSetVoiceOffsets(s_voice, &offsets);

    AXSetVoiceSrcType(s_voice, AX_VOICE_SRC_TYPE_LINEAR);
    float ax_rate = (float)AXGetInputSamplesPerSec();
    AXSetVoiceSrcRatio(s_voice, (float)s_sample_rate / ax_rate);

    AXVoiceVeData ve = { .volume = 0x8000, .delta = 0 };
    AXSetVoiceVe(s_voice, &ve);

    /* Mix mono voice to TV stereo (FL+FR) and DRC stereo. */
    AXVoiceDeviceMixData tv_mix[6];
    memset(tv_mix, 0, sizeof(tv_mix));
    tv_mix[0].bus[0].volume = 0x8000;
    tv_mix[1].bus[0].volume = 0x8000;
    AXSetVoiceDeviceMix(s_voice, AX_DEVICE_TYPE_TV, 0, tv_mix);

    AXVoiceDeviceMixData drc_mix[4];
    memset(drc_mix, 0, sizeof(drc_mix));
    drc_mix[0].bus[0].volume = 0x8000;
    drc_mix[1].bus[0].volume = 0x8000;
    AXSetVoiceDeviceMix(s_voice, AX_DEVICE_TYPE_DRC, 0, drc_mix);

    AXSetVoiceState(s_voice, AX_VOICE_STATE_STOPPED);

    AXVoiceEnd(s_voice);
    return true;
}

/* ---- MP3 loader --------------------------------------------------------- */
/*
 * ppc-mpg123 is compiled for PPC (big-endian host).
 * MPG123_ENC_SIGNED_16 without MPG123_FORCE_ENDIAN â†’ native byte order = BE.
 * AX LPCM16 expects big-endian samples â†’ no swap needed.
 *
 * The decoded output is stereo s16 BE. We mix L+R to mono in the same pass.
 */
static mpg123_ssize_t mp3_read(void *fp, void *out, size_t size) {
    size_t n = fread(out, 1, size, fp);
    return !n && ferror((FILE *)fp) ? -1 : (mpg123_ssize_t)n;
}

static off_t mp3_seek(void *fp, off_t offset, int origin) {
    return fseek(fp, offset, origin) ? (off_t)-1 : (off_t)ftell(fp);
}

static bool audio_decode_mp3(FILE *input, char *errmsg, int errmsg_len);

static bool audio_load_mp3(const char *path, char *errmsg, int errmsg_len) {
    FILE *input = fopen(path, "rb");
    if (!input) {
        snprintf(errmsg, errmsg_len, "Cannot open MP3: %s", path);
        return false;
    }
    // Amortize devoptab transactions across many MPEG frames.
    setvbuf(input, NULL, _IOFBF, 128 * 1024);
    bool ok = audio_decode_mp3(input, errmsg, errmsg_len);
    fclose(input);
    return ok;
}

static bool audio_decode_mp3(FILE *input, char *errmsg, int errmsg_len) {
    int mgerr = MPG123_OK;
    mpg123_handle *mh = mpg123_new(NULL, &mgerr);
    if (!mh) {
        snprintf(errmsg, errmsg_len, "mpg123_new: %s", mpg123_plain_strerror(mgerr));
        return false;
    }

    if (mpg123_replace_reader_handle(mh, mp3_read, mp3_seek, NULL) != MPG123_OK ||
        mpg123_open_handle(mh, input) != MPG123_OK) {
        snprintf(errmsg, errmsg_len, "Cannot open MP3: %s", mpg123_strerror(mh));
        mpg123_delete(mh);
        return false;
    }

    /* Detect format from the file (reads first frame header internally). */
    long rate = 44100; int channels = 2, enc = 0;
    if (mpg123_getformat(mh, &rate, &channels, &enc) != MPG123_OK) {
        snprintf(errmsg, errmsg_len, "mpg123_getformat failed: %s", mpg123_strerror(mh));
        mpg123_delete(mh);
        return false;
    }

    /* Lock format: native-endian (BE on PPC) stereo/mono s16 at detected rate. */
    mpg123_format_none(mh);
    if (mpg123_format(mh, rate, channels, MPG123_ENC_SIGNED_16) != MPG123_OK) {
        snprintf(errmsg, errmsg_len, "mpg123_format failed");
        mpg123_delete(mh);
        return false;
    }

    /* Estimate total mono samples; over-allocate to avoid reallocing. */
    off_t len_frames = mpg123_length(mh);
    uint32_t est_mono;
    if (len_frames > 0 && len_frames < rate * 720)
        est_mono = (uint32_t)((uint64_t)(len_frames + len_frames / 8));
    else
        est_mono = (uint32_t)((uint64_t)rate * 720); /* 12-minute safety cap */

    int16_t *pcm_buf = (int16_t *)MEMAllocFromDefaultHeapEx(est_mono * 2, 0x40);
    if (!pcm_buf) {
        snprintf(errmsg, errmsg_len, "Out of memory for PCM (%u mono samples)", est_mono);
        mpg123_delete(mh);
        return false;
    }

    /* Decode loop â€” 8 KB per chunk, mix stereo to mono in-place. */
    uint8_t raw[8192];
    uint32_t mono_out = 0;
    int ret;
    do {
        size_t done = 0;
        ret = mpg123_read(mh, raw, sizeof(raw), &done);

        if (ret == MPG123_NEW_FORMAT) {
            /* Format negotiated; re-read actuals (shouldn't change if locked). */
            int nc, ne; long nr;
            mpg123_getformat(mh, &nr, &nc, &ne);
            channels = nc;
            rate     = (int)nr;
            if (done == 0) continue;
        } else if (ret != MPG123_OK && ret != MPG123_DONE) {
            break; /* error or end */
        }

        uint32_t frames = (uint32_t)(done / ((uint32_t)channels * 2u));
        if (frames > est_mono - mono_out) { ret = MPG123_ERR; break; }
        const int16_t *src = (const int16_t *)(void *)raw;

        for (uint32_t f = 0; f < frames && mono_out < est_mono; f++) {
            if (channels == 2) {
                /* Samples are already BE on PPC; arithmetic still works in native int. */
                int32_t l = src[f * 2];
                int32_t r = src[f * 2 + 1];
                pcm_buf[mono_out++] = (int16_t)((l + r) >> 1);
            } else {
                pcm_buf[mono_out++] = src[f];
            }
        }
    } while (ret == MPG123_OK || ret == MPG123_NEW_FORMAT);

    mpg123_delete(mh);

    if (mono_out == 0 || ret != MPG123_DONE) {
        MEMFreeToDefaultHeap(pcm_buf);
        snprintf(errmsg, errmsg_len, "MP3 incomplete or too long");
        return false;
    }

    music_gain = level_music(pcm_buf, mono_out, rate);
    DCFlushRange(pcm_buf, mono_out * 2);

    s_pcm_buf     = pcm_buf;
    s_pcm_samples = mono_out;
    s_sample_rate = (uint32_t)rate;

    return setup_ax_voice(errmsg, errmsg_len);
}

/* ---- WAV loader (dev fallback) ------------------------------------------ */
/*
 * WAV stores samples little-endian; AX needs big-endian. swap16() applied here.
 */
static bool audio_load_wav(const char *path, char *errmsg, int errmsg_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(errmsg, errmsg_len, "Cannot open WAV: %s", path);
        return false;
    }

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (file_size < 44) {
        fclose(f);
        snprintf(errmsg, errmsg_len, "File too small: %s", path);
        return false;
    }

    uint8_t *file_data = (uint8_t *)malloc((size_t)file_size);
    if (!file_data) {
        fclose(f);
        snprintf(errmsg, errmsg_len, "OOM reading WAV");
        return false;
    }
    if (fread(file_data, 1, (size_t)file_size, f) != (size_t)file_size) {
        free(file_data);
        fclose(f);
        snprintf(errmsg, errmsg_len, "WAV read failed");
        return false;
    }
    fclose(f);

    if (memcmp(file_data, "RIFF", 4) != 0 || memcmp(file_data + 8, "WAVE", 4) != 0) {
        free(file_data);
        snprintf(errmsg, errmsg_len, "Not a RIFF WAV: %s", path);
        return false;
    }

    uint16_t channels = 0, bits = 0;
    uint32_t sample_rate = 0;
    const uint8_t *pcm_start = NULL;
    uint32_t pcm_size = 0;

    const uint8_t *p   = file_data + 12;
    const uint8_t *end = file_data + file_size;

    while (end - p >= 8) {
        uint32_t chunk_size = le32(p + 4);
        if (chunk_size > (size_t)(end - p - 8)) break;
        if (memcmp(p, "fmt ", 4) == 0) {
            if (chunk_size < 16) break;
            uint16_t fmt = le16(p + 8);
            if (fmt != 1) {
                free(file_data);
                snprintf(errmsg, errmsg_len, "WAV must be PCM (got fmt %u)", fmt);
                return false;
            }
            channels    = le16(p + 10);
            sample_rate = le32(p + 12);
            bits        = le16(p + 22);
            if (bits != 16) {
                free(file_data);
                snprintf(errmsg, errmsg_len, "WAV must be 16-bit (got %u-bit)", bits);
                return false;
            }
        } else if (memcmp(p, "data", 4) == 0) {
            pcm_start = p + 8;
            pcm_size  = chunk_size;
            break;
        }
        uint32_t step = 8 + ((chunk_size + 1u) & ~1u);
        if (step > (size_t)(end - p)) break;
        p += step;
    }

    if (!pcm_start || !sample_rate || !channels || channels > 2 || pcm_size < 2u * channels) {
        free(file_data);
        snprintf(errmsg, errmsg_len, "WAV missing fmt/data: %s", path);
        return false;
    }

    uint32_t sample_count;
    int16_t *dst;

    if (channels == 1) {
        sample_count = pcm_size / 2;
        dst = (int16_t *)MEMAllocFromDefaultHeapEx(sample_count * 2, 0x40);
        if (!dst) { free(file_data); snprintf(errmsg, errmsg_len, "OOM for WAV buf"); return false; }
        const int16_t *src = (const int16_t *)(const void *)pcm_start;
        for (uint32_t i = 0; i < sample_count; i++)
            dst[i] = (int16_t)swap16((uint16_t)src[i]);
    } else {
        sample_count = pcm_size / 4;
        dst = (int16_t *)MEMAllocFromDefaultHeapEx(sample_count * 2, 0x40);
        if (!dst) { free(file_data); snprintf(errmsg, errmsg_len, "OOM for WAV buf"); return false; }
        const int16_t *src = (const int16_t *)(const void *)pcm_start;
        for (uint32_t i = 0; i < sample_count; i++) {
            int32_t l = (int16_t)swap16((uint16_t)src[i * 2]);
            int32_t r = (int16_t)swap16((uint16_t)src[i * 2 + 1]);
            dst[i] = (int16_t)((l + r) >> 1);
        }
    }

    free(file_data);
    music_gain = level_music(dst, sample_count, sample_rate);
    DCFlushRange(dst, sample_count * 2);

    s_pcm_buf     = dst;
    s_pcm_samples = sample_count;
    s_sample_rate = sample_rate;

    return setup_ax_voice(errmsg, errmsg_len);
}

/* ---- public API --------------------------------------------------------- */

bool audio_init(void) {
    AXInitParams params;
    memset(&params, 0, sizeof(params));
    params.renderer = AX_INIT_RENDERER_32KHZ;
    params.pipeline = AX_INIT_PIPELINE_SINGLE;
    AXInitWithParams(&params);
    s_ax_init = true;
    AXDeviceFinalMixCallback previous = NULL;
    if (AXGetDeviceFinalMixCallback(AX_DEVICE_TYPE_TV, &previous) == 0 && !previous)
        metering = AXRegisterDeviceFinalMixCallback(AX_DEVICE_TYPE_TV, meter_tv) == 0;

    mpg123_init();
    s_mpg_init = true;
    return true;
}

void audio_shutdown(void) {
    audio_free();
    if (s_mpg_init) {
        mpg123_exit();
        s_mpg_init = false;
    }
    if (s_ax_init) {
        if (metering) AXRegisterDeviceFinalMixCallback(AX_DEVICE_TYPE_TV, NULL);
        AXQuit();
        s_ax_init = false;
    }
}

bool audio_load(const char *path, char *errmsg, int errmsg_len) {
    audio_free();

    /* Dispatch by extension â€” .mp3 first, .wav as fallback. */
    size_t plen = strlen(path);
    bool is_mp3 = (plen > 4 && strcasecmp(path + plen - 4, ".mp3") == 0);
    bool is_wav = (plen > 4 && strcasecmp(path + plen - 4, ".wav") == 0);

    if (is_mp3) return audio_load_mp3(path, errmsg, errmsg_len);
    if (is_wav) return audio_load_wav(path, errmsg, errmsg_len);

    /* Unknown extension â€” try MP3 first, then WAV. */
    char tmp[256];
    if (audio_load_mp3(path, tmp, sizeof(tmp))) return true;
    return audio_load_wav(path, errmsg, errmsg_len);
}

void audio_free(void) {
    if (s_voice) {
        AXSetVoiceState(s_voice, AX_VOICE_STATE_STOPPED);
        AXFreeVoice(s_voice);
        s_voice = NULL;
    }
    if (s_pcm_buf) {
        MEMFreeToDefaultHeap(s_pcm_buf);
        s_pcm_buf = NULL;
    }
    s_pcm_samples = 0;
    s_sample_rate = 0;
}

void audio_volume(int percent) {
    if(!s_voice || percent<0 || percent>100)return;
    AXVoiceVeData gain={.volume=(uint16_t)(0x8000u*percent/100),.delta=0};
    AXSetVoiceVe(s_voice,&gain);
}

void audio_play(void) {
    if (s_voice) AXSetVoiceState(s_voice, AX_VOICE_STATE_PLAYING);
}

void audio_stop(void) {
    if (s_voice) AXSetVoiceState(s_voice, AX_VOICE_STATE_STOPPED);
}

bool audio_is_playing(void) {
    if (!s_voice) return false;
    return AXIsVoiceRunning(s_voice) == TRUE;
}

uint32_t audio_get_position_ms(void) {
    if (!s_voice || !s_pcm_buf || s_sample_rate == 0) return 0;
    uint32_t offset = AXGetVoiceCurrentOffsetEx(s_voice, s_pcm_buf);
    return (uint32_t)((uint64_t)offset * 1000u / s_sample_rate);
}

uint32_t audio_get_duration_ms(void) {
    if (s_sample_rate == 0) return 0;
    return (uint32_t)((uint64_t)s_pcm_samples * 1000u / s_sample_rate);
}
