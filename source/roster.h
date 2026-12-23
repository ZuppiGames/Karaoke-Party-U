// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define GUESTS 8
#define PEOPLE 128 /* guests, account Miis and Mii Maker Miis */
typedef struct {
    int name[4], color[4], sources[4], difficulty[4], sensitivity[4], gain[4], players;
    uint32_t handles[4], channels[4];
} Cast;
typedef struct {
    uint32_t id;
    char name[48];
    int difficulty, sensitivity, gain, preferred;
    uint32_t look; /* changes when a Mii Maker Mii is redrawn */
} Profile;
typedef struct {
    int best, rank, plays;
    bool record;
} Standing;
extern Profile people[PEOPLE];
extern int people_count;
bool lineup_save(const Cast *c);
bool lineup_load(Cast *c);
int singer_hit(int x, int y, bool guests, int page);
bool singer_set(Cast *c, int row, int person);
/* Points a cast at the same people after the list is re-read. */
void roster_remap(Cast *c, const Profile *old);
void profile_open(const char *root);
void profile_load(int person);
bool profile_save(const Cast *cast);
bool record_scores(const Cast *cast, const int scores[4], const unsigned charts[4],
                   Standing out[4]);
unsigned chart_key(const char *path);
#ifdef __cplusplus
extern "C" {
#endif
/* Where pictures go: the console's own for account Miis, and the record to
   draw from for the rest. */
typedef struct {
    void (*picture)(int person, int mood, const void *tga, unsigned bytes);
    void (*record)(int person, const unsigned char *mii);
} FaceSink;
int accounts_read(Profile *dest, const FaceSink *faces);
void power_session(bool active);
#ifdef __cplusplus
}
#endif
