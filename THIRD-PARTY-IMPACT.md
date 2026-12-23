# Third-party impact assessment

Karaoke Party U is an independently maintained GPL-2.0-or-later project of Zuppi Games, with its
own repository, release downloads and issue tracker. It is derived in part from UltraStar Deluxe
and is not affiliated with, or endorsed by, any upstream project.

This is an engineering assessment, not legal advice.

## Summary

| Question | Answer |
|---|---|
| Must changes be submitted to UltraStar Deluxe or another upstream? | No. The GPL does not require it, and none are planned |
| Is any third-party repository, service or server changed by a release? | No. Only hosting that Zuppi Games chooses to use (see below) |
| Do dependencies need upstream modifications? | No. Stock devkitPro packages and an unmodified PL_MPEG are used |
| Can the game be maintained and distributed independently? | Yes, subject to the open licence question below |
| Does the game need any external service to run? | No |

## Upstream projects

| Project | What is used | Changed by us | Anything to send upstream |
|---|---|---|---|
| [UltraStar Deluxe](https://github.com/UltraStar-Deluxe/USDX) | Chart timing, scoring rules, pitch range, rating names, layouts adapted from the Modern theme, some Modern theme images | The derived parts were rewritten for the Wii U in 2026; the images are unchanged apart from removed metadata | Nothing |
| [devkitPro](https://github.com/devkitPro): devkitPPC, wut, newlib, libsysbase, Wii U and PowerPC libraries | Toolchain and statically linked libraries | No. Two USB functions that wut exports but does not declare are declared in our own source | Nothing. Licensing clarification is pending |
| [PL_MPEG](https://github.com/phoboslab/pl_mpeg) | Video decoder, included as source | No | Nothing |
| mpg123, SDL2, SDL2_image, SDL2_ttf, FreeType, HarfBuzz, Brotli, bzip2, libpng, libwebp, zlib, curl, Mbed TLS | Linked libraries, as built by devkitPro (including its patches) | No | Nothing |
| DejaVu and M PLUS 1p | Fonts | M PLUS 1p is renamed `japanese.ttf`, otherwise unchanged | Nothing |

Zuppi Games will not open pull requests or issues against these projects without the owner's
explicit approval.

## What a release touches

- **A new GitHub repository** owned by Zuppi Games. It is created from a sanitised export with its
  own history, not with GitHub's "fork" button, so nothing is linked to or pushed to the
  UltraStar Deluxe repository.
- **Release downloads and the issue tracker** of that repository.
- **The Zuppi Games website**, if the download is offered there.
- **The Homebrew App Store**, only if submitted. A submission is a request that its maintainers
  review; it needs separate approval from the owner and follows their rules.

No song sites, Nintendo services or other servers are involved.

## Run-time services

None are required. The game has no accounts, advertising, telemetry, update check or online song
catalogue.

- It reads console account names and pictures, and the Mii Maker database, on the console. It does
  not change them.
- The optional network library talks only to a web server that the user runs, at a private IPv4
  address on their own network, over plain HTTP.

Building the game uses devkitPro's published container image. Playing it does not.

## Licence obligations

| Obligation | How it is met |
|---|---|
| GPL-2.0-or-later text and copyright notices | `LICENSE`, `COPYRIGHT.md`, `USDX-CREDITS.txt`; also in the release zip |
| State that derived files were changed | Headers in the source files and `COPYRIGHT.md` |
| Complete corresponding source | This repository at the release tag, including the build files |
| Sources of statically linked libraries | Published with each release, with devkitPro's build recipes and patches (`docs/sources.md`). They are release downloads, not files committed to the repository |
| Library notices | `THIRD-PARTY-NOTICES.md` and `third_party/licenses/`; also in the release zip |
| mpg123 (LGPL-2.1) | Its source and the game's source are provided, so users can rebuild with a changed library |
| FreeType credit | "This software is based in part on the work of the FreeType Team." |
| University of California acknowledgement (`fnmatch.c`) | In `THIRD-PARTY-NOTICES.md` and the release zip |
| Font licences | DejaVu licence and SIL Open Font License, both shipped |
| GCC runtime | Covered by the GCC Runtime Library Exception |

The Zuppi Games name, the Karaoke Party U name, the mascot and project artwork are **not** under
the GPL (`assets/branding/LICENSE.md`). Modified versions must replace them.

## Open points

1. **libsysbase: licensing clarification pending.** Most of its files, added to newlib by devkitPro,
   carry no licence header. Clarification of its terms and any required notices is to be sought from
   devkitPro. No licence violation or incompatibility has been established. Supporting record: Dave
   Murphy's [submission of libsysbase to the newlib list, 21 May 2006](https://ecos.sourceware.org/ml/newlib/2006/msg00451.html). It shows who offered
   the code and that it was offered for inclusion in newlib. It states no licence for the C files, so
   it does not settle the question.
2. **USB declarations** (`UhsSetInterface`, `UhsSubmitIsocRequest` and the isochronous packet
   structure in `source/usb.c`). Development records show no outside source for them. Searches of
   public web pages and headers found the function names but no declarations. They were written on
   21 December 2026 with an AI coding assistant, from an analysis of how the console's own USB
   library handles the arguments, and then corrected by testing on hardware. No Nintendo code is
   included in this project.

   Limits of that finding:
   - This was not a clean-room process: the same assistant read the analysis and wrote the code.
   - It cannot be ruled out that the assistant drew on material from its training.
   - The meaning of the fields rests on behaviour observed on one console.
   - It is a record of sources, not legal advice. No legal review has been done.
