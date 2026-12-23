// SPDX-License-Identifier: GPL-2.0-or-later
// Karaoke Party U, Copyright (C) 2026 Zuppi Games. Portions derived from UltraStar Deluxe
// (C) its contributors; modified 2026. See COPYRIGHT.md.
#pragma once
/* Screen text is written in English and looked up as it is drawn. A language is
   a text file of "English<tab>translation" lines; a missing line stays English. */
void lang_load(const char *app_dir, const char *code); /* "en" clears */
/* The translation, or the text itself. A table key ending in * matches a prefix. */
const char *tr(const char *english);
