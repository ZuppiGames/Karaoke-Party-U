// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "usb.h"
#include <nsysuhs/uhs.h>
#include <string.h>
#include <whb/log.h>

static unsigned char descriptors[4096] __attribute__((aligned(64)));
static UhsHandle host __attribute__((aligned(64)));
static unsigned char buffer[UHS_CONFIG_BUFFER_SIZE + 1] __attribute__((aligned(64)));
static UhsConfig cfg = {
    .controller_num = 0, .buffer = buffer, .buffer_size = UHS_CONFIG_BUFFER_SIZE};
static UhsInterfaceProfile profiles[32] __attribute__((aligned(64)));
#include <coreinit/cache.h>
#include <stdint.h>
// nsysuhs exports both functions, but this WUT version omits their prototypes.
// Each isochronous result contains the request, status and actual byte count.
// Experimental ABI, tested with Aroma. DMA buffers are cache-line isolated.
typedef struct {
    uint32_t count;
    void *buffer;
    uint32_t bytes;
    struct {
        uint32_t requested;
        int32_t status;
        uint32_t actual;
    } frame[32];
} Packet;
_Static_assert(sizeof(Packet) == 396, "UHS isochronous packet layout");
extern int UhsSetInterface(UhsHandle *, uint32_t, uint8_t);
extern int UhsSubmitIsocRequest(UhsHandle *, uint32_t, uint8_t, int, uint32_t, uint32_t, Packet *,
                                int);
#include "inputs.h"
#include <SDL.h>
#include <stdio.h>
#define GROUP 16
#define DEPTH 8
typedef struct {
    unsigned char data[200 * GROUP] __attribute__((aligned(64)));
    unsigned valid;
    uint16_t bytes[GROUP];
} Block;
typedef struct {
    Block blocks[DEPTH];
    Packet packet;
    unsigned char rate[64] __attribute__((aligned(64)));
    unsigned char original[4096];
    unsigned char check[4096] __attribute__((aligned(64)));
    UhsInterfaceProfile candidates[32] __attribute__((aligned(64)));
    int hz, programmable, alt, vendor, product, interface, unique;
    SDL_atomic_t detached, active_id, reconnects;
    SDL_atomic_t status, actual;
    uint32_t id, mask, last;
    int first, channels, ep, size, nominal;
    SDL_atomic_t missed;
    SDL_Thread *thread;
    SDL_atomic_t stop, read, write, errors, last_rc;
} Stream;
static Stream streams[4];
static int opened, nstreams, next_input;

static void removed(void *ctx, int32_t a, int32_t b) {
    (void)a;
    (void)b;
    if (ctx)
        SDL_AtomicSet(&((Stream *)ctx)->detached, 1);
}
static void close_endpoint(Stream *s) {
    int id = SDL_AtomicGet(&s->active_id);
    if (!id)
        return;
    if (s->mask)
        UhsAdministerEndpoint(&host, id, UHS_ADMIN_EP_DISABLE, s->mask, 0, 0);
    UhsSetInterface(&host, id, 0);
    UhsReleaseInterface(&host, id, false);
    s->mask = 0;
    SDL_AtomicSet(&s->active_id, 0);
}
// Query only advertised UAC1 Feature Unit controls. Mixer state belongs to
// the user. Sensitivity adjustments in Zuppi are local to the detector.
#ifdef ZUPPI_DIAGNOSTICS
static int feature_read(Stream *s, int index, int control, int request, int size) {
    memset(s->rate, 0, 64);
    DCFlushRange(s->rate, 64);
    int rc =
        UhsSubmitControlRequest(&host, s->id, s->rate, request, 0xa1, control, index, size, 100000);
    if (rc != size)
        return -1000000;
    return size == 1 ? s->rate[0] : (int16_t)(s->rate[0] | s->rate[1] << 8);
}
static void read_mixer(Stream *s) {
    int ac = -1, units = 0;
    for (unsigned pos = 0; pos + 2 <= sizeof s->original;) {
        const unsigned char *d = s->original + pos;
        unsigned len = d[0];
        if (len < 2 || pos + len > sizeof s->original)
            break;
        if (d[1] == 4 && len >= 9)
            ac = d[5] == 1 && d[6] == 1 && !d[7] ? d[2] : -1;
        if (ac >= 0 && d[1] == 0x24 && len >= 8 && d[2] == 6 && d[5] && units < 4) {
            int index = (d[3] << 8) | ac;
            units++;
            for (unsigned ch = 0; ch <= s->channels && 6 + (ch + 1) * d[5] < len; ch++) {
                int flags = d[6 + ch * d[5]];
                WHBLogPrintf("Zuppi mixer unit=%d channel=%u flags=%x", d[3], ch, flags);
                if (flags & 1)
                    WHBLogPrintf("Zuppi mixer mute=%d", feature_read(s, index, 256 + ch, 0x81, 1));
                if (flags & 2) {
                    int cur = feature_read(s, index, 512 + ch, 0x81, 2);
                    int low = feature_read(s, index, 512 + ch, 0x82, 2);
                    int high = feature_read(s, index, 512 + ch, 0x83, 2);
                    WHBLogPrintf("Zuppi mixer dB256 current=%d min=%d max=%d", cur, low, high);
                }
            }
        }
        pos += len;
    }
    WHBLogPrintf("Zuppi mixer units=%d", units);
}
#endif
static bool start_endpoint(Stream *s, uint32_t id) {
    int alt = s->alt, packet = s->size, hz = s->hz, ep = s->ep | 128,
        programmable = s->programmable;
    unsigned char *rate = s->rate;
    SDL_AtomicSet(&s->detached, 0);
    int status = UhsAcquireInterface(&host, id, s, removed);
    if (status < 0) {
        if (!s->thread)
            WHBLogPrintf("Zuppi UAC id=%x acquire failed rc=%d", id, status);
        return false;
    }
    SDL_AtomicSet(&s->active_id, id);
    status = UhsSetInterface(&host, id, alt);
    if (status < 0) {
        if (!s->thread)
            WHBLogPrintf("Zuppi UAC id=%x alternate failed rc=%d", id, status);
        goto fail;
    }
    uint32_t mask = 1u << (16 + s->ep);
    status = UhsAdministerEndpoint(&host, id, UHS_ADMIN_EP_ENABLE, mask, 2, packet * GROUP);
    if (status < 0) {
        if (!s->thread)
            WHBLogPrintf("Zuppi UAC id=%x enable failed rc=%d", id, status);
        goto fail;
    }
    s->mask = mask;
    if (programmable) {
        rate[0] = hz;
        rate[1] = hz >> 8;
        rate[2] = hz >> 16;
        DCFlushRange(rate, 64);
        int rc = UhsSubmitControlRequest(&host, id, rate, 1, 0x22, 0x100, ep, 3, 100000);
        memset(rate, 0, 64);
        DCFlushRange(rate, 64);
        int got = UhsSubmitControlRequest(&host, id, rate, 0x81, 0xa2, 0x100, ep, 3, 100000);
        int current = rate[0] + 256 * rate[1] + 65536 * rate[2];
        if (!s->thread)
            WHBLogPrintf("Zuppi UAC id=%x set=%d get=%d Hz=%d", id, rc, got, current);
        if (got != 3 || current != hz)
            goto fail;
    }

    return true;
fail:
    close_endpoint(s);
    return false;
}
// Rebind only a unique matching interface. An ambiguous replacement must
// never receive another singer's score. Do all device I/O off the AX/UI path.
static bool reconnect(Stream *s) {
    uint32_t id = 0;
    for (int pass = 0; pass < 2; pass++) {
        UhsInterfaceFilter filter =
            pass ? (UhsInterfaceFilter){.match_params = MATCH_ANY}
                 : (UhsInterfaceFilter){.match_params = MATCH_IF_CLASS, .if_class = 1};
        memset(s->candidates, 0, sizeof s->candidates);
        int count = UhsQueryInterfaces(&host, &filter, s->candidates, 32);
        for (int i = 0; i < count && i < 32; i++) {
            UhsInterfaceProfile *p = s->candidates + i;
            if (p->dev_desc.idVendor != s->vendor || p->dev_desc.idProduct != s->product ||
                p->if_desc.bInterfaceNumber != s->interface || p->if_desc.bInterfaceSubClass != 2)
                continue;
            if (!p->if_handle || p->if_desc.bInterfaceClass != 1 || p->dev_desc.bDeviceClass == 9)
                continue;
            if (id && id != p->if_handle)
                return false;
            id = p->if_handle;
        }
    }
    if (!id)
        return false;
    memset(s->check, 0, sizeof s->check);
    if ((int)UhsGetFullConfigDescriptor(&host, id, s->check, sizeof s->check) < 0 ||
        memcmp(s->original, s->check, sizeof s->check))
        return false;
    return start_endpoint(s, id);
}
static int capture(void *arg) {
    Stream *s = arg;
    int size = s->size;
    Packet *p = &s->packet;
    unsigned failures = 0;
    while (!SDL_AtomicGet(&s->stop)) {
        if (failures >= 10 || SDL_AtomicGet(&s->detached)) {
            SDL_AtomicSet(&s->detached, 1);
            if (!s->unique)
                break;
            close_endpoint(s);
            for (int i = 0; i < 20 && !SDL_AtomicGet(&s->stop); i++)
                SDL_Delay(25);
            if (SDL_AtomicGet(&s->stop))
                break;
            if (!reconnect(s)) {
                failures = 10;
                continue;
            }
            SDL_AtomicAdd(&s->reconnects, 1);
            failures = 0;
        }
        int w = SDL_AtomicGet(&s->write), next = (w + 1) % DEPTH;
        if (next == SDL_AtomicGet(&s->read)) {
            SDL_Delay(1);
            continue;
        }
        Block *b = s->blocks + w;
        memset(p, 0, sizeof *p);
        p->count = GROUP;
        p->buffer = b->data;
        p->bytes = size * GROUP;
        for (int i = 0; i < GROUP; i++)
            p->frame[i].requested = size;
        // Clear each variable-size slot so an unwritten transfer cannot replay stale audio.
        if (size > s->nominal) {
            memset(b->data, 0, p->bytes);
            DCFlushRange(b->data, p->bytes);
        }
        DCInvalidateRange(b->data, p->bytes);
        int rc = UhsSubmitIsocRequest(&host, SDL_AtomicGet(&s->active_id), s->ep,
                                      ENDPOINT_TRANSFER_IN, 0, 1, p, 100000);
        SDL_AtomicSet(&s->last_rc, rc);
        DCInvalidateRange(b->data, size * GROUP);
        if (rc > 0) {
            SDL_AtomicSet(&s->status, p->frame[1].status);
            SDL_AtomicSet(&s->actual, p->frame[1].actual);
        }
        b->valid = 0;
        for (int i = 0; i < rc && i < GROUP; i++) {
            unsigned actual = p->frame[i].actual;
            // UHS returned -0x21001f on the adapter's 192-byte payload in
            // a 200-byte slot. Accept only complete frames near the negotiated rate.
            int delta = (int)actual - s->nominal;
            bool shortFrame = p->frame[i].status == -0x21001f && actual < size &&
                              size > s->nominal && delta >= -2 * s->channels &&
                              delta <= 2 * s->channels;
            if ((!p->frame[i].status || shortFrame) && actual && actual <= size &&
                actual % (2 * s->channels) == 0) {
                b->bytes[i] = actual;
                b->valid |= 1u << i;
            }
        }
        SDL_AtomicAdd(&s->missed, GROUP - __builtin_popcount(b->valid));
        if (b->valid) {
            SDL_AtomicSet(&s->write, next);
            failures = 0;
        } else {
            SDL_AtomicAdd(&s->errors, 1);
            failures++;
            if (failures > 10)
                SDL_Delay(100);
            SDL_Delay(2);
        }
    }
    return 0;
}
void usb_poll(void) {
    unsigned now = SDL_GetTicks();
    for (int j = 0; j < nstreams; j++) {
        Stream *s = streams + j;
        int r = SDL_AtomicGet(&s->read), end = SDL_AtomicGet(&s->write), size = s->size;
        // Do not correlate samples across a disconnect or a long media load.
        if (s->last && now - s->last >= 80) {
            for (int i = s->first; i < s->first + s->channels; i++) {
                inputs[i].bias = 0;
                unsigned sensitivity = inputs[i].pitch.sensitivity;
                pitch_configure(&inputs[i].pitch, inputs[i].rate);
                inputs[i].pitch.sensitivity = sensitivity;
            }
            s->last = 0;
            SDL_AtomicSet(&s->read, end);
            r = end;
        }
        while (r != end) {
            Block *b = s->blocks + r;
            for (int i = 0; i < GROUP; i++) {
                if (b->valid & (1u << i))
                    input_pcm(s->first, s->channels, b->data + i * size, b->bytes[i]);
                else
                    for (int ch = 0; ch < s->channels; ch++)
                        pitch_gap(&inputs[s->first + ch].pitch, s->hz / 1000);
            }
            s->last = now;
            r = (r + 1) % DEPTH;
            SDL_AtomicSet(&s->read, r);
        }
        for (int i = s->first; i < s->first + s->channels; i++) {
            uint32_t active = SDL_AtomicGet(&s->active_id);
            if (active)
                inputs[i].handle = active;
            inputs[i].available = s->last && now - s->last < 80 && !SDL_AtomicGet(&s->detached);
            input_analyze(i);
        }
    }
}
void usb_report(void) {
    for (int j = 0; j < nstreams; j++) {
        Stream *s = streams + j;
        for (int i = s->first; i < s->first + s->channels; i++) {
            AudioInput *in = inputs + i;
            if (i == s->first)
                WHBLogPrintf("Zuppi packet id=%x retries=%d status=%d actual=%d",
                             SDL_AtomicGet(&s->active_id), SDL_AtomicGet(&s->reconnects),
                             SDL_AtomicGet(&s->status), SDL_AtomicGet(&s->actual));
#ifdef ZUPPI_DIAGNOSTICS
            WHBLogPrintf("Zuppi pitch in=%d checks=%u voiced=%u quiet=%u reject=%u repeat=%u offline=%u",
                         i, in->analyzed, in->voiced, in->quiet, in->rejected, in->repeated, in->offline);
            in->analyzed = in->voiced = in->quiet = in->rejected = in->repeated = in->offline = 0;
#endif
            WHBLogPrintf("Zuppi PCM input=%d rc=%d errors=%d missed=%d samples=%u nz=%u peak=%d "
                         "tone=%d bias=%d",
                         i, SDL_AtomicGet(&s->last_rc), SDL_AtomicGet(&s->errors),
                         SDL_AtomicGet(&s->missed), in->frames, in->nonzero, (int)(1000 * in->peak),
                         in->valid ? in->absolute : -1, (int)in->bias);
        }
    }
}
static void release(Stream *s) {
    SDL_AtomicSet(&s->stop, 1);
    if (s->thread)
        SDL_WaitThread(s->thread, NULL);
    close_endpoint(s);
}
void usb_shutdown(void) {
    while (nstreams)
        release(streams + --nstreams);
    if (opened)
        UhsClientClose(&host);
    opened = 0;
}
static void inspect_stream(UhsInterfaceProfile *profile, int unique, uint32_t id, unsigned alt,
                           int ep, int channels, int hz, int programmable, int packet) {
    if (next_input + channels > INPUTS)
        return;
    for (int i = 0; i < nstreams; i++)
        if (streams[i].id == id)
            return;
    Stream *s = streams + nstreams;
    memset(s, 0, sizeof *s);
    s->id = id;
    s->first = next_input;
    s->ep = ep & 15;
    s->channels = channels;
    s->size = packet;
    s->nominal = channels * 2 * (hz / 1000);
    s->alt = alt;
    s->hz = hz;
    s->programmable = programmable;
    s->vendor = profile->dev_desc.idVendor;
    s->product = profile->dev_desc.idProduct;
    s->interface = profile->if_desc.bInterfaceNumber;
    s->unique = unique;
    memcpy(s->original, descriptors, sizeof descriptors);
    if (!start_endpoint(s, id))
        return;
#ifdef ZUPPI_DIAGNOSTICS
    read_mixer(s);
#endif
    s->thread = SDL_CreateThreadWithStackSize(capture, "usb audio", 65536, s);
    if (!s->thread)
        goto fail;
    for (int k = 0; k < channels; k++) {
        char label[48];
        snprintf(label, sizeof label, "Microphone %d%s", nstreams + 1,
                 channels == 1 ? "" : k ? "  /  Right" : "  /  Left");
        input_reset(next_input, label, hz);
        inputs[next_input].handle = id;
        inputs[next_input++].channel = k;
    }
    nstreams++;
    return;
fail:
    release(s);
}
static uint32_t seen[32];
static int seen_count;
// UHS owns hubs. Inventory is read-only and never selects, resets or claims
// a hub or storage device. Log advertised power, not an inferred current draw.
#ifdef ZUPPI_DIAGNOSTICS
// Some filters return unrelated profiles. Count only descriptors that actually
// advertise hub class, and keep the raw return code for diagnosis.
static int count_hubs(const UhsInterfaceProfile *list, int count) {
    int verified = 0;
    for (int i = 0; i < count && i < 32; i++) {
        if (list[i].dev_desc.bDeviceClass == 9 || list[i].if_desc.bInterfaceClass == 9)
            verified++;
    }
    return verified;
}
static void topology_report(int filtered, int total, int streams, int hubs, int extra) {
    UhsInterfaceFilter filter = {.match_params = MATCH_DEV_CLASS, .dev_class = 9};
    static UhsInterfaceProfile hub[32] __attribute__((aligned(64)));
    memset(hub, 0, sizeof hub);
    int dev = UhsQueryInterfaces(&host, &filter, hub, 32);
    int devices = count_hubs(hub, dev);
    memset(hub, 0, sizeof hub);
    filter = (UhsInterfaceFilter){.match_params = MATCH_IF_CLASS, .if_class = 9};
    int iface = UhsQueryInterfaces(&host, &filter, hub, 32);
    int interfaces = count_hubs(hub, iface);
    WHBLogPrintf("Zuppi topology total=%d audio_filter=%d streaming=%d hub_any=%d hub_dev=%d/%d "
                 "hub_if=%d/%d extra=%d",
                 total, filtered, streams, hubs, devices, dev, interfaces, iface, extra);
}
#endif
static int query_audio(bool report) {
    memset(profiles, 0, sizeof profiles);
    UhsInterfaceFilter filter = {.match_params = MATCH_IF_CLASS, .if_class = 1};
    int count = UhsQueryInterfaces(&host, &filter, profiles, 32);
    int filtered = count;
    static UhsInterfaceProfile all[32] __attribute__((aligned(64)));
    memset(all, 0, sizeof all);
    filter = (UhsInterfaceFilter){.match_params = MATCH_ANY};
    int total = UhsQueryInterfaces(&host, &filter, all, 32);
    if (count < 0 && total < 0)
        return count;
    if (count < 0)
        count = 0;
    int streams = 0, hubs = 0;
    for (int i = 0; i < total && i < 32; i++) {
        UhsInterfaceProfile *p = all + i;
        bool hub = p->dev_desc.bDeviceClass == 9 || p->if_desc.bInterfaceClass == 9;
        bool audio = p->if_desc.bInterfaceClass == 1;
        if (!hub && !audio)
            continue;
        if (hub)
            hubs++;
        if (audio && p->if_desc.bInterfaceSubClass == 2)
            streams++;
        if (report)
            WHBLogPrintf("Zuppi inventory %04x:%04x handle=%x dev=%u if=%u class=%u sub=%u "
                         "proto=%u attr=%02x max_mA=%u",
                         p->dev_desc.idVendor, p->dev_desc.idProduct, p->if_handle,
                         p->dev_desc.bDeviceClass, p->if_desc.bInterfaceNumber,
                         p->if_desc.bInterfaceClass, p->if_desc.bInterfaceSubClass,
                         p->if_desc.bInterfaceProtocol, p->cfg_desc.bmAttributes,
                         2 * p->cfg_desc.bMaxPower);
        if (!audio || hub || !p->if_handle || count >= 32)
            continue;
        int j = 0;
        while (j < count && profiles[j].if_handle != p->if_handle)
            j++;
        if (j == count)
            profiles[count++] = *p;
    }
#ifdef ZUPPI_DIAGNOSTICS
    if (report)
        topology_report(filtered, total, streams, hubs, count - (filtered < 0 ? 0 : filtered));
#else
    (void)filtered;
    (void)streams;
    (void)hubs;
#endif
    return count;
}
// Poll only outside playback. Some UHS versions omit already claimed interfaces.
int usb_changed(void) {
    static uint32_t due;
    uint32_t now = SDL_GetTicks();
    if (!opened || !SDL_TICKS_PASSED(now, due))
        return 0;
    due = now + 3000;
    for (int i = 0; i < nstreams; i++)
        if (SDL_AtomicGet(&streams[i].detached) && !streams[i].unique)
            return 1;
    bool report = false;
#ifdef ZUPPI_DIAGNOSTICS
    // Periodic snapshots let us compare hub changes without stopping capture.
    static unsigned polls;
    report = ++polls % 5 == 0;
#endif
    int count = query_audio(report);
    for (int i = 0; i < count && i < 32; i++) {
        UhsInterfaceProfile *p = profiles + i;
        if (p->if_desc.bInterfaceClass != 1 || p->if_desc.bInterfaceSubClass != 2)
            continue;
        int k = 0;
        while (k < seen_count && seen[k] != p->if_handle)
            k++;
        if (k == seen_count) {
            int known = 0;
            for (int j = 0; j < nstreams; j++)
                if ((uint32_t)SDL_AtomicGet(&streams[j].active_id) == p->if_handle)
                    known = 1;
            if (!known)
                return 1;
        }
    }
    return 0;
}
int usb_scan(void) {
    usb_shutdown();
    next_input = 1;
    for (int i = 1; i < INPUTS; i++)
        input_reset(i, "", 0);
    memset(profiles, 0, sizeof profiles);
    memset(&host, 0, sizeof host);
    int status = UhsClientOpen(&host, &cfg);
    WHBLogPrintf("Zuppi UHS open=%d", status);
    if (status != 0)
        return -1;
    opened = 1;
    seen_count = 0;
    int count = query_audio(true);
    WHBLogPrintf("Zuppi UHS query=%d", count);
    int audio = 0;
    for (int i = 0; i < count && i < 32; i++) {
        UhsInterfaceProfile *p = &profiles[i];
        if (!p->if_desc.bLength)
            continue;
        WHBLogPrintf("Zuppi USB %04x:%04x interface=%u alt=%u class=%u sub=%u ep=%u",
                     p->dev_desc.idVendor, p->dev_desc.idProduct, p->if_desc.bInterfaceNumber,
                     p->if_desc.bAlternateSetting, p->if_desc.bInterfaceClass,
                     p->if_desc.bInterfaceSubClass, p->if_desc.bNumEndpoints);
        if (p->if_desc.bInterfaceClass != 1)
            continue;
        if (p->if_desc.bInterfaceSubClass == 2) {
            audio++;
            seen[seen_count++] = p->if_handle;
            memset(descriptors, 0, sizeof descriptors);
            int rc =
                UhsGetFullConfigDescriptor(&host, p->if_handle, descriptors, sizeof descriptors);
            WHBLogPrintf("Zuppi USB config=%d bytes=%u", rc, p->cfg_desc.wTotalLength);
            if (rc < 0)
                continue;
            // Prefer a stereo alternate over mono even when mono is listed first.
            int bestChannels = 0, bestAlt = 0, bestEndpoint = 0, bestRate = 0, bestControl = 0,
                bestCapacity = 0;
            int endpoint = 0, capacity = 0, fixed = 0, pcm = 0, stream = 0, alt = 0, hz = 0,
                channels = 0;
            for (unsigned pos = 0; pos + 2 <= sizeof descriptors;) {
                const unsigned char *d = descriptors + pos;
                unsigned len = d[0];
                if (len < 2 || pos + len > sizeof descriptors)
                    break;
                if (d[1] == 4 && len >= 9) {
                    stream =
                        d[5] == 1 && d[6] == 2 && d[7] == 0 && d[2] == p->if_desc.bInterfaceNumber;
                    alt = d[3];
                    endpoint = capacity = fixed = pcm = hz = channels = 0;
                    if (stream)
                        WHBLogPrintf("Zuppi USB stream %d alt=%d endpoints=%d", d[2], d[3], d[4]);
                }
                if (stream && len >= 7 && d[1] == 0x24 && d[2] == 1)
                    pcm = d[5] == 1 && d[6] == 0;
                if (stream && len >= 7 && (d[1] == 0x25 || d[1] == 0x24))
                    WHBLogPrintf("Zuppi USB detail %02x %02x %02x %02x %02x %02x %02x", len, d[1],
                                 d[2], d[3], d[4], d[5], d[6]);
                if (stream && d[1] == 5 && len >= 7) {
                    // UHS normalizes standard descriptor words to host order.
                    capacity = 256 * d[4] + d[5];
                    endpoint =
                        ((d[2] & 128) && (d[2] & 15) && (d[3] & 3) == 1 && d[6] == 1) ? d[2] : 0;
                    WHBLogPrintf("Zuppi USB endpoint=%02x attr=%02x packet=%d interval=%d", d[2],
                                 d[3], capacity, d[6]);
                }
                if (stream && d[1] == 0x25 && len >= 7 && d[2] == 1 && endpoint && pcm && hz &&
                    channels && alt) {
                    int programmable = d[3] & 1;
                    if ((programmable || fixed) && capacity >= channels * 2 * (hz / 1000) &&
                        capacity <= 200 && capacity % (channels * 2) == 0 &&
                        (channels > bestChannels || (channels == bestChannels && hz > bestRate))) {
                        bestChannels = channels;
                        bestAlt = alt;
                        bestEndpoint = endpoint;
                        bestRate = hz;
                        bestControl = programmable;
                        bestCapacity = capacity;
                    }
                    endpoint = 0;
                }
                if (stream && d[1] == 0x24 && len >= 8 && d[2] == 2 && d[3] == 1) {
                    channels = (d[5] == 2 && d[6] == 16 && d[4] <= 2) ? d[4] : 0;
                    WHBLogPrintf("Zuppi USB channels=%d bytes=%d bits=%d", d[4], d[5], d[6]);
                    // Only discrete full-speed rates with integral samples per ms.
                    hz = 0;
                    fixed = d[7] == 1;
                    if (d[7] && len == 8 + 3 * d[7])
                        for (unsigned j = 8; j + 3 <= len; j += 3) {
                            int h = d[j] + 256 * d[j + 1] + 65536 * d[j + 2];
                            WHBLogPrintf("Zuppi USB rate=%d", h);
                            if (h >= 16000 && h <= 48000 && h % 1000 == 0 && h > hz)
                                hz = h;
                        }
                }
                pos += len;
            }
            if (bestChannels) {
                WHBLogPrintf("Zuppi UAC selecting alt=%d channels=%d capacity=%d", bestAlt,
                             bestChannels, bestCapacity);
                int unique = 1;
                for (int z = 0; z < count && z < 32; z++) {
                    UhsInterfaceProfile *other = profiles + z;
                    if (z != i && other->dev_desc.idVendor == p->dev_desc.idVendor &&
                        other->dev_desc.idProduct == p->dev_desc.idProduct &&
                        other->if_desc.bInterfaceNumber == p->if_desc.bInterfaceNumber)
                        unique = 0;
                }
                inspect_stream(p, unique, p->if_handle, bestAlt, bestEndpoint, bestChannels,
                               bestRate, bestControl, bestCapacity);
            }
        }
        for (int k = 0; k < 16; k++) {
            UhsEndpointDescriptor *ep = &p->in_endpoints[k];
            if (ep->bLength)
                WHBLogPrintf("Zuppi USB IN %02x attr=%02x packet=%u interval=%u",
                             ep->bEndpointAddress, ep->bmAttributes, ep->wMaxPacketSize,
                             ep->bInterval);
        }
    }
    return count < 0 ? -1 : audio;
}
