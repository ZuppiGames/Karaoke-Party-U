# Release notes

## Packaging revision r1 of 1.0.0-beta.1 (23 December 2026)

Documentation and licence notices only. **The game program is identical to 1.0.0-beta.1**, so if you
have installed it there is nothing to redo.

- Added the notices of code bundled inside SDL2, SDL2_image and FreeType, and the Mbed TLS copyright
  notice (`embedded-notices.txt`).
- Added attribution and the 2006 submission record for libsysbase.
- Described where the USB declarations came from.

The source archive of this revision matches the tag `v1.0.0-beta.1-r1`. The earlier tag
`v1.0.0-beta.1` has not been moved and still marks the first publication.

## 1.0.0-beta.1 (Public Beta 1)

The first public version of Karaoke Party U by Zuppi Games, a karaoke game for the Wii U derived
in part from UltraStar Deluxe.

### What is in it

- UltraStar-format songs from the SD card or, optionally, from a web server on your home network.
- Solo, taking turns, singing together and duet charts, with three difficulty levels.
- Song queue, scores and personal bests.
- Console Miis or guests as singers.
- The GamePad microphone or USB microphones.
- TV vocals with volume, reverb and pitch correction, off by default.
- First-launch guide and nine languages.

### Tested on hardware

One console. Two singers with two USB microphones and Mii selection work. See
[what has been verified](USER-GUIDE.md#what-has-been-verified) for everything else.

### Experimental

- **Four players, including with SingStar USB adapters,** is not fully hardware validated.

### Known bug

- **Intermittent audible crackling when TV vocal monitoring is enabled.** Monitoring is off by
  default. If you turn it on and hear crackling, turn it off again in the Audio tab.

### Minor cosmetic bug

- The title on the TV's waiting screen can be cut off ("Karaoke Par..."). A fix is planned for Beta 2.

### Licensing

- **libsysbase licensing clarification is pending.** No licence violation or incompatibility has
  been established. See [THIRD-PARTY-IMPACT.md](THIRD-PARTY-IMPACT.md).

### Not in this version

- Importing portraits for Miis that do not belong to a console account.
- OGG, AAC and MP4 files.

Fixes to audio monitoring and work on four-player support are planned for after Beta 1.
