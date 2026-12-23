// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
/* Read-only view of the Mii Maker database (FFL_ODB.dat). */
#pragma once
#include "roster.h"
#include <stddef.h>
#define MII_ID_BYTES 10
/* A stable 32-bit key for scores and preferences. It stays below the console's
   account IDs (0x8xxxxxxx), and renaming or editing a Mii does not change it. */
uint32_t miidb_key(const unsigned char id[MII_ID_BYTES]);
/* Appends the Miis in a database image to dest, skipping those whose ID is
   already in known[]. Returns the new count, or -1 if the image is damaged. */
typedef void (*MiiFound)(int index, const unsigned char *record);
int miidb_append(Profile *dest, int count, int max, const unsigned char *data, size_t size,
                 const unsigned char (*known)[MII_ID_BYTES], int known_count, MiiFound found);
