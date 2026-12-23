// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* FFL_ODB.dat: "FFOC", a version word, 3000 records of 92 bytes, further
   bookkeeping, and a CRC-16 that makes the whole file sum to zero. Each record
   has the Mii ID at 0x0C and ten UTF-16BE letters of name at 0x1A. */
#include "miidb.h"
#include <string.h>
#include <zlib.h>

enum { HEADER = 8, RECORD = 92, RECORDS = 3000, ID_AT = 0x0c, NAME_AT = 0x1a, NAME_UNITS = 10 };

uint32_t miidb_key(const unsigned char id[MII_ID_BYTES]) {
    return ((uint32_t)crc32(0, id, MII_ID_BYTES) & 0x3fffffff) | 0x40000000;
}

static unsigned crc16(const unsigned char *p, size_t n) {
    unsigned crc = 0;
    while (n--) {
        crc ^= (unsigned)*p++ << 8;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1) & 0xffff;
    }
    return crc;
}

static void name_utf8(char *out, size_t size, const unsigned char *in) {
    size_t n = 0;
    for (int i = 0; i < NAME_UNITS; i++) {
        unsigned c = (unsigned)in[i * 2] << 8 | in[i * 2 + 1];
        if (!c)
            break;
        if (c >= 0xd800 && c < 0xe000)
            c = '?'; /* Mii Maker's keyboard has no characters outside the BMP */
        if (n + 4 > size)
            break;
        if (c < 0x80)
            out[n++] = c;
        else if (c < 0x800) {
            out[n++] = 0xc0 | c >> 6;
            out[n++] = 0x80 | (c & 63);
        } else {
            out[n++] = 0xe0 | c >> 12;
            out[n++] = 0x80 | (c >> 6 & 63);
            out[n++] = 0x80 | (c & 63);
        }
    }
    out[n] = 0;
}

int miidb_append(Profile *dest, int count, int max, const unsigned char *data, size_t size,
                 const unsigned char (*known)[MII_ID_BYTES], int known_count, MiiFound found) {
    if (size < HEADER + RECORDS * RECORD + 2 || memcmp(data, "FFOC", 4) || crc16(data, size))
        return -1;
    for (int i = 0; i < RECORDS && count < max; i++) {
        const unsigned char *mii = data + HEADER + i * RECORD, *id = mii + ID_AT;
        static const unsigned char empty[MII_ID_BYTES];
        if (!memcmp(id, empty, MII_ID_BYTES))
            continue;
        bool seen = false;
        for (int k = 0; k < known_count && !seen; k++)
            seen = !memcmp(id, known[k], MII_ID_BYTES);
        uint32_t key = miidb_key(id);
        for (int k = 0; k < count && !seen; k++)
            seen = dest[k].id == key;
        if (seen)
            continue;
        Profile p = {.id = key};
        name_utf8(p.name, sizeof p.name, mii + NAME_AT);
        if (!p.name[0])
            continue;
        p.look = (uint32_t)crc32(0, mii, RECORD);
        if (found)
            found(count, mii);
        dest[count++] = p;
    }
    return count;
}
