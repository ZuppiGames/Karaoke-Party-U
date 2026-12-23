# User guide

For Karaoke Party U 1.0.0-beta.1. Button and menu names are given in English.

Contents: [About](#about) · [Requirements](#requirements) · [Installing](#installing) ·
[First launch](#first-launch) · [Songs](#songs) · [Microphones](#microphones) ·
[Singers and Miis](#singers-and-miis) · [Playing](#playing) · [Controls](#controls) ·
[Scores](#scores) · [Audio](#audio) · [Settings](#settings) · [Network library](#network-library) ·
[Languages](#languages) · [Updating](#updating) · [Uninstalling](#uninstalling) ·
[Known issues](#known-issues) · [Help and contributing](#help-and-contributing) ·
[Licences](#licences-credits-and-source)

## About

Karaoke Party U is a free karaoke game for the Wii U by Zuppi Games. It plays songs in the
UltraStar format: the TV shows lyrics and the notes to sing, the GamePad is used for choosing and
controlling, and your pitch is scored.

It is unofficial homebrew, not affiliated with or endorsed by Nintendo, Sony, the UltraStar Deluxe
project or the authors of UltraStar. **No songs are included.** You must obtain compatible songs
yourself, lawfully, and have the right to use them.

## Requirements

- A Wii U already set up with [Aroma](https://aroma.foryour.cafe/). This guide does not cover
  installing Aroma; follow its official instructions.
- The Wii U GamePad. The game is operated with it, mostly by touch.
- A TV. Lyrics and notes appear there.
- An SD card formatted as FAT32.
- A computer to copy files to the card.
- Optional: USB microphones.

### What has been verified

Public Beta 1 has had a first test on **one console**. Anything not marked **Works** should be
treated as unproven.

| Area | Status |
|---|---|
| Starting the game and completing the first-launch guide (English) | Works |
| Song library from `SD:/songs`, and singing a song to its results | Works |
| Two singers with two USB microphones | Works. The microphone models were not recorded |
| Choosing a Mii as a singer | Works |
| Four players, including with SingStar USB adapters | **Experimental.** Not fully hardware validated |
| TV vocal monitoring | **Known bug:** intermittent crackling. Off by default |
| Singing with the GamePad microphone | Not yet tested in this version |
| Duets, network library, choosing another songs folder | Not yet tested in this version |
| Other languages, including Japanese | Not yet tested on a console |
| Installing by copying to the card as described below; starting from the Wii U Menu | Not yet tested |
| Long sessions, unplugging microphones | Not yet tested |

Earlier development builds, not this one, produced sound and scores with two Logitech USB
microphones (USB ID 046d:0a03) and one SingStar USB adapter (USB ID 1415:0000).

## Installing

1. Download `karaoke-party-u.zip` and `SHA256SUMS` from the project's release page. To check the
   download, compare the zip's SHA-256 with the one in `SHA256SUMS`. In Windows PowerShell:
   `Get-FileHash karaoke-party-u.zip`
2. Put the SD card in your computer.
3. Unzip, then copy the `wiiu` and `songs` folders to the top level of the card. Merge them with
   existing folders; do not replace them. (On a Mac, hold Option and choose **Merge**.)
4. The game is then in `wiiu/apps/karaoke-party-u/`.
5. Put the card back, start the Wii U with Aroma, and choose **Karaoke Party U** on the Wii U Menu.

<!-- screenshot: Wii U Menu icon -->

## First launch

A five-page guide opens the first time:

1. **Choose your language.** **Skip** closes the guide.
2. **Welcome.**
3. **Your songs.** Shows the songs folder and how many songs were found. You can choose another
   folder or set up a network library.
4. **Microphones.** Shows how many USB microphone inputs were found. Touch **Find mics** after
   plugging one in.
5. **Ready to sing.**

A goes to the next page and B goes back. Open it again from Settings, **Guide and language**.

<!-- screenshot: guide, songs page -->

## Songs

### Folder structure

The songs folder is `songs` at the top of the SD card unless you choose another. Each song has its
own folder **directly inside** it. Folders nested deeper are not searched.

```
songs/
├── Artist One - First Song/
│   ├── Artist One - First Song.txt    chart (required)
│   ├── Artist One - First Song.mp3    music (required)
│   ├── cover.jpg                      optional
│   ├── background [BG].jpg            optional
│   └── video.mpg                      optional
└── Artist Two - Second Song/
    ├── song.txt
    └── song.wav
```

Keep one chart per folder. If there are several `.txt` files, the first in alphabetical order is
used.

### Supported files

| Part | Formats | Notes |
|---|---|---|
| Chart | UltraStar `.txt` | UTF-8, Windows-1252 or Windows-1250 |
| Music | MP3, or 16-bit PCM WAV (mono or stereo) | An MP3 may be up to 12 minutes |
| Cover | JPEG, PNG, WebP | Named by `#COVER` |
| Background | JPEG, PNG, WebP | Named by `#BACKGROUND`, or any picture with `[BG]` in its name; otherwise the cover |
| Video | MPEG-1 (`.mpg`), up to 352 × 288 | Named by `#VIDEO` |

**Not supported:** OGG, M4A, AAC, FLAC and MP4, including MP4 video. Convert these yourself before
copying.

### Chart tags

Used: `TITLE`, `ARTIST`, `MP3` or `AUDIO`, `BPM`, `GAP`, `COVER`, `BACKGROUND`, `VIDEO`,
`VIDEOGAP`, `RELATIVE`, `ENCODING`, `P1`, `P2`, `DUETSINGERP1`, `DUETSINGERP2`. Tempo change lines
(`B beat bpm`) and duet parts are supported. Other tags are ignored.

A chart needs a valid BPM and at least one note. Without `ENCODING`, a chart that is not valid
UTF-8 is read as Windows-1252. File and folder names are not converted, so prefer names that your
computer writes to the card without problems.

### Limits and refreshing

Up to 500 songs. After adding songs, restart the game, touch the refresh button above the song
list, or use Settings, **Refresh catalogue**.

### Choosing another folder

Settings, **Songs and storage**, **Choose folder**. Touch folders to open them, then **Use this
folder**. The folder must be on the SD card; the top level of the card itself cannot be chosen.

## Microphones

- The GamePad microphone works with nothing plugged in.
- USB microphones plug into the console's USB ports. A USB device must be a standard USB audio
  device offering 16-bit mono or stereo at a whole-thousand sample rate from 16 to 48 kHz, such as
  48 kHz. Devices that offer only 44.1 kHz will not work.
- A stereo receiver that carries two microphones appears as separate left and right inputs.
- Up to four singers can sing at once, each with their own microphone. **Four-player singing,
  including with SingStar USB adapters, is experimental and not fully hardware validated.**
- After plugging in, use **Find mics** in Settings if it does not appear. This is not available
  during a song.

The number of singers you can add to a song is limited to the number of microphones found.

## Singers and Miis

Choose from:

- **Console Miis.** Miis belonging to a user account on the console show their picture.
- **Other Mii Maker Miis** are listed by name with a plain face.
- **Guests.** For anyone without a Mii. Guest scores are not kept.

The game only reads your Miis. **Importing portraits for other Miis is not part of this version.**

On the **Singers** tab you can set who sings when you press Start without using the queue. For each
singer card you can touch:

- the face, to choose a person;
- the difficulty, to change it;
- the microphone, to assign another;
- the level meter, to change that microphone's sensitivity;
- the colour, to change it.

<!-- screenshot: Singers tab -->

## Playing

### Main menu

| Tile | What it does |
|---|---|
| Sing | Pick a song and go |
| Party | Two singers take turns and compare |
| Options | Settings |
| Exit | Back to the Wii U |

### Choosing a song

On the **Library** tab, touch a song. **Search songs or artists** opens a keyboard. The play button
previews up to 20 seconds. **Add to queue** asks **Who's singing?**

### Difficulty

| Level | How close your note must be |
|---|---|
| Easy | Within two semitones |
| Medium | Within one semitone |
| Hard | Within half a semitone |

Singing in a lower or higher octave is fine. Each singer can have a different level.

### The queue

The **Queue** tab lists up to 32 songs, each with its own singers. You can change the singers, move
a song up or down, or remove it. Songs play from the top. After the results, the next queued song
starts on its own after a few seconds. You can add songs while someone is singing. The queue is not
kept when you leave the game.

### During a song

Use the bar at the bottom of the GamePad to pause, skip or stop. A duet chart first asks each
singer to choose a part.

<!-- screenshot: TV during a song -->
<!-- screenshot: TV results -->

## Controls

The GamePad is required. Most choices are made by touch. A Pro Controller or Wii Remote is not
supported. The TV is a display only.

| Button | Action |
|---|---|
| A | Start, confirm, continue |
| B | Back, or stop a song |
| X | Add the selected song to the queue |
| Y | Preview the selected song |
| + | Pause or resume |
| − | Skip to the next queued song |
| ZL, ZR | Previous or next tab |
| D-pad | Move through lists, Settings and the main menu |
| L, R | Jump through lists |
| HOME | The usual Wii U HOME Menu |

The **Who's singing?** choices, the folder picker and the address keypad need touch.

### Screens

The **TV** shows lyrics, notes, scores, results and what is coming up. The **GamePad** has the
**Library**, **Queue**, **Singers** and **Audio** tabs, the Settings cog, and the playback bar.

## Scores

A song is worth up to 10,000 points: up to 9,000 for notes, with golden notes counting double, and
up to 1,000 for completing lines. Freestyle notes are not scored. Rap notes score for any clear
voice.

Personal bests, rank and number of plays are kept for every Mii (console account or Mii Maker),
separately for each song, duet part and difficulty. **Editing a song's `.txt` file starts a new scoreboard for it.** Guests have no
saved scores.

## Audio

Open the **Audio** tab.

- **Music:** the volume of the song.
- **TV vocals:** plays the microphones through the TV. It is **off by default** and off again each
  time the game starts.
  While on, the music is turned down to make room. See [Known issues](#known-issues).
- For each singer: level up or down, **Mute**, and **Effects**, which has voice volume, **Reverb**
  and **Auto-Tune**. Effects change what you hear, not your score.

With TV vocals on, keep microphones away from the TV speakers to avoid feedback. There can be a
short delay between singing and hearing yourself.

## Settings

Touch the cog.

| Setting | Meaning |
|---|---|
| Song previews | Allow previews with Y |
| Background video | Play song videos; during a song it applies to the next one |
| Note labels on TV | Show note names |
| Refresh catalogue | Look for songs again |
| Find mics | Look for microphones again |
| Songs and storage | Songs folder and network library |
| Guide and language | Run the guide again |
| Main menu | Return to the main menu |

The panel also shows the number of Miis found and the version.

## Network library

Optional. Songs can be kept on a computer or NAS and downloaded to the SD card when chosen.

### What the server needs

- A device on the same home network with a private IPv4 address (starting `10.`, `192.168.` or
  `172.16.` to `172.31.`).
- A web server that serves a folder over **plain HTTP**, without a password and without redirects.
  SMB shares, HTTPS and host names are not supported.
- Python 3 to create the song list, using `nas_index.py`. It is next to this guide in the release
  zip, and in `tools/` in the repository.

### Setting it up

1. Put one song folder per song in a folder on the server, using the layout above. Charts for the
   network library must be **UTF-8** and have an `#MP3` or `#AUDIO` line.
2. Run this after adding or changing songs. It writes `songs.tsv` next to the folders:
   `python3 nas_index.py /path/to/library` (on Windows, `python` instead of `python3`)
3. Serve that folder. For a simple test, from inside it: `python3 -m http.server 8080`
4. In the game: Settings, **Songs and storage**, **Change address**. Type the address, such as
   `http://SERVER-ADDRESS:8080`, with the server's numbers in place of `SERVER-ADDRESS`, and touch
   **Done**.
5. Set **Download space on SD** with **Change size** (256 to 8192 MB).

Limits: 500 songs, 8 files per song, 512 MB per file. Downloaded songs stay available when the
server is off, until the space is needed for others.

**Security:** plain HTTP cannot protect against tampering. Use it only on a network you trust, and
do not expose the server to the internet.

## Languages

English, German, French, Spanish, Italian, Brazilian Portuguese, Dutch, Polish and Japanese.
Change it in Settings, **Guide and language**, on the guide's first page. Translations other than
English are provisional and unchecked by native speakers. Some messages may appear in English.

## Updating

Your settings, singers and scores are files in `wiiu/apps/karaoke-party-u/` that the release zip
does not contain.

1. Back up `wiiu/apps/karaoke-party-u/` to your computer.
2. Copy the new release's `wiiu` folder onto the card, **merging** and replacing files. Never
   delete the old folder first.
3. `songs/README.txt` from the zip may be overwritten; your song folders are not.

Saved data: `setup.txt`, `preferences.txt`, `lineup.txt`, `nas.txt`, files ending `.prefs` and
`.scores`.

## Uninstalling

Delete from the SD card:

- `wiiu/apps/karaoke-party-u/` (this also deletes settings and scores);
- `wiiu/karaoke-party-u-cache/` and `wiiu/karaoke-party-u-video/`, if present.

Delete your `songs` folder only if you no longer want the songs. The game installs nothing into the
console's internal memory.

## Known issues

- **Intermittent audible crackling when TV vocal monitoring is enabled.** Monitoring is off by
  default. Workaround: disable TV vocals in the Audio tab (**TV vocals**, **Turn off**).
- Four-player singing, including with SingStar USB adapters, is experimental and not fully hardware
  validated.
- Translations are provisional.

## Help and contributing

See [Troubleshooting](TROUBLESHOOTING.md). To report a bug or contribute a translation or code, use
the project's GitHub page and read `CONTRIBUTING.md` there.

## Licences, credits and source

Karaoke Party U is free software under the GNU General Public License, version 2 or later. It is
derived in part from [UltraStar Deluxe](https://github.com/UltraStar-Deluxe/USDX); thank you to its
team and contributors. It is not an official UltraStar Deluxe release.

Licence and credit files are installed in `wiiu/apps/karaoke-party-u/licenses/`. The source code of
each release, and of the libraries it includes, is available from the project's release page. The
Zuppi Games name and mascot are not covered by the GPL.
