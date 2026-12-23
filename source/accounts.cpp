// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#include "roster.h"
extern "C" {
#include "miidb.h"
}
#include <SDL.h>
#include <coreinit/energysaver.h>
#include <cstdio>
#include <cstring>
#include <nn/act/client_cpp.h>
#include <zlib.h>

// The Mii Maker database, one folder per console region. Only ever read.
static size_t read_database(unsigned char *out, size_t max) {
    static const char *regions[] = {"1004a000", "1004a100", "1004a200"};
    for (const char *region : regions) {
        char path[128];
        snprintf(path, sizeof path, "/vol/storage_mlc01/usr/save/00050010/%s/user/common/db/FFL_ODB.dat", region);
        if (FILE *f = fopen(path, "rb")) {
            size_t n = fread(out, 1, max, f);
            fclose(f);
            return n;
        }
    }
    return 0;
}

// Account Miis first (they keep their account IDs and pictures), then every
// other Mii Maker Mii. With no avatar callback this only lists them, and
// returns -1 rather than a partial list.
static void (*recordSink)(int, const unsigned char *);
static void found_record(int index, const unsigned char *mii) { recordSink(GUESTS + index, mii); }

// The console keeps a normal and several expression pictures for each account.
// All but the first are compressed.
static void account_faces(const FaceSink *faces, int person, nn::act::SlotNo slot) {
    static const int types[] = {0, 2, 6}; // normal, smiling, sorrowful
    alignas(64) static unsigned char image[128 * 128 * 4 + 1024];
    static unsigned char plain[128 * 128 * 4 + 1024];
    for (int mood = 0; mood < 3; mood++) {
        size_t bytes = 0;
        if (!nn::act::GetMiiImageEx(&bytes, image, sizeof image, types[mood], slot).IsSuccess() || bytes < 18 ||
            bytes > sizeof image)
            continue;
        const unsigned char *tga = image;
        if (image[0] == 0x78) {
            uLongf length = sizeof plain;
            if (uncompress(plain, &length, image, bytes) != Z_OK)
                continue;
            tga = plain, bytes = length;
        }
        faces->picture(person, mood, tga, bytes);
    }
}

extern "C" int accounts_read(Profile *dest, const FaceSink *faces) {
    using namespace nn::act;
    const int max = PEOPLE - GUESTS;
    int count = 0, known_count = 0;
    unsigned char known[12][MII_ID_BYTES];
    if (Initialize().IsSuccess()) {
        for (SlotNo slot = 1; slot <= 12; slot++) {
            if (!IsSlotOccupied(slot))
                continue;
            int16_t name[MiiNameSize] = {};
            auto id = GetPersistentIdEx(slot);
            if (!id || !GetMiiNameEx(name, slot).IsSuccess())
                continue;
            name[MiiNameSize - 1] = 0;
            char *utf = SDL_iconv_string("UTF-8", "UTF-16BE", (const char *)name, sizeof name);
            if (!utf)
                continue;
            Profile &p = dest[count];
            p = Profile{};
            p.id = id;
            snprintf(p.name, sizeof p.name, "%s", utf);
            SDL_free(utf);
            alignas(64) static unsigned char mii[128];
            if (GetMiiEx((FFLStoreData *)mii, slot).IsSuccess())
                memcpy(known[known_count++], mii + 0x0c, MII_ID_BYTES);
            if (faces)
                account_faces(faces, GUESTS + count, slot);
            count++;
        }
        Finalize();
    } else if (!faces)
        return -1;
    static unsigned char database[300 * 1024];
    size_t size = read_database(database, sizeof database);
    recordSink = faces ? faces->record : NULL;
    int total = miidb_append(dest, count, max, database, size, known, known_count,
                             recordSink ? found_record : NULL);
    return total >= 0 ? total : faces ? count : -1;
}
extern "C" void power_session(bool active) {
    static bool dim, apd, drc, held;
    if (held == active)
        return;
    held = active;
    if (active) {
        uint32_t value = 0;
        drc = IMGetDimEnableDRC(&value) == 0 && value && IMSetDimEnableDRC(false) == 0;
        dim = IMIsDimEnabled(&value) == 0 && value && IMDisableDim() == 0;
        apd = IMIsAPDEnabled(&value) == 0 && value && IMDisableAPD() == 0;
    } else {
        if (apd)
            IMEnableAPD();
        if (dim)
            IMEnableDim();
        if (drc)
            IMSetDimEnableDRC(true);
    }
}
