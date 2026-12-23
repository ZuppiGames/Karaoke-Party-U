# Karaoke Party U

A free karaoke game for the Wii U, by Zuppi Games. Sing along to your own UltraStar-format songs,
alone or with friends, with lyrics and notes on the TV and controls on the GamePad.

**Status: Public Beta 1.** It has had a first test on one console; see the compatibility table below.

Karaoke Party U is unofficial homebrew. It is not affiliated with, or endorsed by, Nintendo, Sony,
the UltraStar Deluxe project or the authors of UltraStar. **No songs are included.** Use only
songs you have obtained lawfully.

## Download and installation

**No copyrighted songs are included.** The game comes without any songs; use only songs you have
obtained lawfully.

### You need

- A Wii U that already runs [Aroma](https://aroma.foryour.cafe/). Installing Aroma is not covered
  here; follow its official instructions.
- The Wii U GamePad and a TV.
- An SD card formatted as **FAT32**, and a computer to copy files to it.
- Optional: USB microphones. The GamePad microphone is used when none is plugged in.

### Install

1. From the **Releases** page, download `karaoke-party-u.zip` and `SHA256SUMS`. The two "source"
   archives are not needed to play.
2. Optional check, in Windows PowerShell: `Get-FileHash karaoke-party-u.zip`. The result must match
   the line for that file in `SHA256SUMS` (capital letters do not matter).
3. Turn the Wii U off and put the SD card in your computer.
4. Extract the zip (in Windows: right-click it, **Extract All**). You get two folders, `wiiu` and
   `songs`.
5. Copy **those two folders** to the top level of the card. **Merge** them with folders already
   there; never delete or replace your existing `wiiu` folder. (On a Mac, hold Option and choose
   **Merge**.)

The game must end up exactly here:

```
SD card
├── wiiu
│   └── apps
│       └── karaoke-party-u
│           ├── karaoke-party-u.wuhb
│           └── (pictures, fonts, languages, documents, licences)
└── songs
    ├── README.txt
    └── (your song folders)
```

### Start the game

Put the card back, start the Wii U with Aroma and choose **Karaoke Party U** on the Wii U Menu. A
five-page guide opens the first time; the game then opens on the song library.

### Connect USB microphones

Plug them into the console's USB ports, preferably before starting the game. If one is added later,
use Settings, **Find mics** (not during a song). Each singer is given a microphone when you add a
song to the queue. A microphone must be a standard USB audio device with 16-bit input at 16 to
48 kHz; devices offering only 44.1 kHz do not work.

### Add songs

Songs must be in UltraStar format. Give each song **its own folder directly inside `songs`**:

```
songs
└── Artist - Title
    ├── Artist - Title.txt     (the chart, required)
    ├── Artist - Title.mp3     (the music, required: MP3 or 16-bit WAV)
    ├── cover.jpg              (optional)
    └── video.mpg              (optional, MPEG-1 up to 352 x 288)
```

The file names must match the `#MP3:`, `#COVER:` and `#VIDEO:` lines in the chart. OGG, AAC and MP4
files are not supported. More in the [user guide](USER-GUIDE.md#songs).

### Offline or network songs

**Offline (the normal way):** copy songs to the SD card as above. No network is needed.

**Optional, from a computer or NAS on your home network** (not yet tested in this version):

1. Put the song folders in a folder on that machine. Charts must be UTF-8.
2. With Python 3, run `python nas_index.py "path/to/that/folder"` to write the song list,
   `songs.tsv`. The script is in the zip under `wiiu/apps/karaoke-party-u/docs/`.
3. Serve the folder over plain HTTP, for example from inside it: `python -m http.server 8080`
4. In the game: Settings, **Songs and storage**, **Change address**, then type `http://`, the
   server's IP address and `:8080`.

Plain HTTP is not protected. Use it only on a network you trust, never over the internet. Details:
[network library](USER-GUIDE.md#network-library).

### Update

1. Back up `wiiu/apps/karaoke-party-u/` (it holds your settings and scores).
2. Copy the new zip's `wiiu` folder onto the card, merging and replacing files. Do not delete the
   old folder first.

### Uninstall

Delete `wiiu/apps/karaoke-party-u/` (this removes settings and scores), and, if present,
`wiiu/karaoke-party-u-cache/` and `wiiu/karaoke-party-u-video/`. Keep `songs` if you want your songs.

### Troubleshooting

- **Not on the Wii U Menu:** check that Aroma is running, the card is FAT32 and the `.wuhb` file is
  at the path above, with no extra folder level.
- **"No songs yet":** each song needs its own folder directly inside `songs`, with a `.txt` chart.
- **No score:** check the singer's microphone on the **Singers** tab.
- **Crackling:** turn **TV vocals** off in the **Audio** tab.

More answers: [Troubleshooting](TROUBLESHOOTING.md).

## Screenshots

Captured on a Wii U from this version, with made-up demo songs and guest singers.

![Two guests singing: notes, lyrics, pitch trails and scores on the TV](docs/screenshots/two-players.png)

*Two singers on the TV: notes, lyrics, each voice's pitch trail and score.*

| | |
|---|---|
| ![Karaoke Party U title screen](docs/screenshots/title.png)<br>*Title screen.* | ![Song chooser on the TV](docs/screenshots/library-tv.png)<br>*Choosing a song, as shown on the TV.* |
| ![Welcome guide on the GamePad](docs/screenshots/welcome.png)<br>*The first-launch guide on the GamePad.* | ![Language choice on the GamePad](docs/screenshots/language.png)<br>*Nine languages to choose from.* |
| ![Song library on the GamePad](docs/screenshots/library-gamepad.png)<br>*The song library on the GamePad.* | ![Audio controls on the GamePad](docs/screenshots/audio.png)<br>*Audio controls. TV vocals are off by default.* |

## Compatibility

| Setup | Status |
|---|---|
| Two singers with two USB microphones | Works |
| Choosing a Mii as a singer | Works |
| Four players, including SingStar USB adapters | **Experimental.** Not fully hardware validated |
| TV vocal monitoring | **Known bug:** intermittent crackling. Off by default |

Details and everything not yet tested: [what has been verified](USER-GUIDE.md#what-has-been-verified).

## What you need

- A Wii U already running [Aroma](https://aroma.foryour.cafe/), with its GamePad.
- An SD card (FAT32).
- Songs in UltraStar format.
- Optionally, USB microphones. The GamePad microphone also works.

## Get started

- [Quick start](QUICK-START.md): install and sing your first song.
- [User guide](USER-GUIDE.md): everything the game does.
- [Troubleshooting](TROUBLESHOOTING.md): common problems.
- [Release notes](RELEASE-NOTES.md): what is in this version.

## Features

- Solo, taking turns, singing together and duet charts, with three difficulty levels.
- Song queue, scores out of 10,000 and personal bests for Miis.
- TV vocals with volume, reverb and pitch correction.
- Your console's Miis as singers, or guests.
- Optional songs from a web server on your home network.
- English, German, French, Spanish, Italian, Brazilian Portuguese, Dutch, Polish and Japanese.
  All but English are provisional translations that no native speaker has checked.

## Known issues

- Intermittent audible crackling when TV vocal monitoring is enabled. Monitoring is off by default
  and off again each time the game starts. Workaround: in the Audio tab, **TV vocals**, **Turn off**.
- Cosmetic: the title on the TV's waiting screen can be cut off ("Karaoke Par..."). A fix is planned
  for Beta 2.
- Four-player singing, including with SingStar USB adapters, is experimental and not fully hardware
  validated.

## Privacy

Offline play needs no network. There are no accounts, advertising or telemetry. The game reads Mii
names and account pictures on your console and keeps scores, settings and a small diagnostic log on
your SD card. Nothing is uploaded.

## Build

With devkitPro installed: `make check`, then `make package`. Release builds use the container
`devkitpro/devkitppc@sha256:04bab308c032848c1ca5a09c02b4aaa4d505efd7996aab05b9a4eb15231b2868`.

## Acknowledgements

Karaoke Party U builds upon the work of the [UltraStar Deluxe](https://github.com/UltraStar-Deluxe/USDX) project and the wider UltraStar community.

We would like to thank the original developers, contributors and maintainers for their work on open-source karaoke software and the UltraStar song format.

Our goal is to bring that karaoke experience to the Nintendo Wii U, allowing families and friends to enjoy singing together.

Karaoke Party U is independently developed and maintained by Zuppi Games. It is not an official UltraStar Deluxe release.

Full upstream credits, copyright notices and licence information are included in this repository.

Thank you to the open-source and Wii U homebrew communities for making projects like ours possible.

## Contributing

Bug reports, translations and code are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence, credits and source

The program is GPL-2.0-or-later (see `LICENSE` and `COPYRIGHT.md`). It is derived in part from
[UltraStar Deluxe](https://github.com/UltraStar-Deluxe/USDX); thank you to its authors. Libraries
and fonts are credited in `THIRD-PARTY-NOTICES.md`. The Zuppi Games name and mascot are licensed
separately (`assets/branding/LICENSE.md`).

The source of each release is this repository at the matching tag (for the current downloads,
`v1.0.0-beta.1-r1`, a documentation-only packaging revision of 1.0.0-beta.1). The sources of the linked
libraries are published next to each release. See [THIRD-PARTY-IMPACT.md](THIRD-PARTY-IMPACT.md)
for how this project relates to the projects it uses.

Parts of this program were written with AI assistance.
