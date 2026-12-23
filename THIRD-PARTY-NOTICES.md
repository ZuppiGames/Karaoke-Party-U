# Third-party notices

Linked statically into the Wii U program. Full texts are in `third_party/licenses/`.

| Component | Version | Licence applied | Text |
|---|---|---|---|
| mpg123 (libmpg123) | 1.33.4 | LGPL-2.1, used here under its GPL-compatible terms | mpg123.txt |
| SDL2 (Wii U port) | 2.32.10 | zlib | SDL2.txt |
| SDL2_image | 2.6.3 | zlib | SDL2_image.txt |
| SDL2_ttf | 2.20.2 | zlib | SDL2_ttf.txt |
| FreeType | 2.14.1 | GPL-2.0-or-later (of the two offered licences) | freetype-GPLv2.txt, freetype-choice.txt |
| HarfBuzz | 12.3.2 | Old MIT | harfbuzz.txt |
| Brotli | 1.2.0 | MIT | brotli.txt |
| bzip2 | 1.0.8 | bzip2 | bzip2.txt |
| libpng | 1.6.55 | libpng | libpng.txt |
| libwebp | 1.6.0 | BSD | libwebp.txt |
| zlib | 1.3.1 | zlib | zlib.txt |
| curl | 8.7.1 | curl | curl.txt |
| Mbed TLS | 2.28.8 | GPL-2.0-or-later (of the two offered licences) | mbedtls.txt |
| PL_MPEG (`source/pl_mpeg.h`) | vendored | MIT | pl_mpeg.txt |
| wut | 1.9.2 | zlib, Copyright (C) devkitPro and wut authors | wut.txt |
| newlib (with devkitPro's patch) | 4.6.0.20260123 | several permissive licences | newlib.txt |
| libsysbase (part of that patch) | as above | **see the note below** | libgloss.txt |
| fnmatch.c (part of libsysbase) | as above | BSD, Copyright (c) 1989, 1993, 1994 The Regents of the University of California | fnmatch.txt |
| libgcc (GCC) | 16.2.0 | GPL-3.0 with the GCC Runtime Library Exception | upstream |

Fonts shipped with the game: DejaVu Sans Bold (`assets/font/LICENSE`) and M PLUS 1p Bold,
Copyright 2016 The M+ Project Authors, SIL Open Font License 1.1 (`assets/font/OFL-MPLUS1p.txt`),
from the google/fonts repository at commit ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9, unchanged and
renamed `japanese.ttf`.

This software is based in part on the work of the FreeType Team.

Some of these libraries contain code by further authors, with notices of its own. Those linked into
the program are reproduced in `embedded-notices.txt`: yuv2rgb (Adrien Descamps, BSD 3-Clause),
SDL_qsort (Gareth McCaughan) and SDL_rotate (Andreas Schiffler) in SDL2; the XPaint GIF code (David
Koblas, Torsten Martinsen), QOI (Dominic Szablewski, MIT), stb_image (Sean Barrett) and NanoSVG
(Mikko Mononen) in SDL2_image; the BDF and PCF font drivers (Francesco Zappa Nardelli, Computing
Research Labs, The Open Group and others) in FreeType; and the Mbed TLS copyright notice.

### libsysbase

libsysbase is added to newlib's libgloss by devkitPro. It was offered to the newlib project by Dave
Murphy in a message of 21 May 2006 ([archived](https://ecos.sourceware.org/ml/newlib/2006/msg00451.html)). Later changes in devkitPro's newlib
repository are by Dave Murphy, fincs, Extrems, Omega and oreo639. This is attribution, not a
statement of who holds copyright.

Neither that message nor the C files attached to it state a copyright holder or a licence. The
build files in the same patch carry notices from Cygnus Support and the Free Software Foundation,
which cover those files. Nearly all of the C files still carry no notice of their own, and
confirmation of their terms is pending. devkitPro's patch, with every notice it contains, is in the
library sources download.

This product includes software developed by the University of California, Berkeley and its
contributors.

See `docs/sources.md` for the source archives.

The console's own system libraries are used at run time and are not distributed.
