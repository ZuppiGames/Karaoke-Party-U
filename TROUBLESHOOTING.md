# Troubleshooting

## The game is not on the Wii U Menu

- Check that the console started with Aroma.
- The file must be at `wiiu/apps/karaoke-party-u/karaoke-party-u.wuhb` on the card. A common
  mistake is an extra folder level left over from unzipping.
- The card must be FAT32.

## "No songs yet", or a song is missing

- The songs folder is `songs` at the top of the card unless you changed it in Settings,
  **Songs and storage**.
- Each song needs its **own folder directly inside** the songs folder.
- The folder needs a `.txt` chart with `#TITLE`, `#ARTIST` or `#MP3` lines at the top.
- With several `.txt` files, only the first alphabetically is read.
- Refresh with the button above the list, or restart the game.
- The limit is 500 songs.

## "Audio not found"

The name after `#MP3:` or `#AUDIO:` in the chart must match the music file exactly. MP3 and 16-bit
PCM WAV work. OGG, M4A and MP4 do not.

## A song does not load

- **Invalid BPM:** the chart needs a `#BPM` above zero.
- **No notes found:** the chart has no note lines.
- **Invalid or oversized chart:** a note line is damaged or the chart is very large.
- **WAV must be PCM** or **16-bit:** convert the file.
- **MP3 incomplete or too long:** the limit is 12 minutes.

## Wrong characters in titles or lyrics

Save the chart as UTF-8, or add `#ENCODING:CP1250` or `#ENCODING:CP1252` to it. Names taken from
folder names are not converted.

## Lyrics are early or late

The timing comes from the chart. Change `#GAP` (milliseconds before the first beat) in the `.txt`
file. This starts a new scoreboard for that song.

## Video does not play

Only MPEG-1 `.mpg` video up to 352 × 288 works. Check that **Background video** is on. The song
plays with a still picture if the video cannot be used.

## A USB microphone is not found

- Plug it into the console, then use Settings, **Find mics** (not during a song).
- It must be a standard USB audio device with 16-bit input at 16 to 48 kHz in whole thousands.
  44.1 kHz only devices do not work.
- Try another USB port, without a hub. Hubs are untested.
- Meanwhile, the GamePad microphone works.

## The microphone is found but there is no score

- On the **Singers** tab, check that the singer is assigned that microphone.
- Watch the level meter while singing. Touch it to raise the sensitivity.
- Try **Easy** difficulty.
- Turn the music down if the microphone picks up the TV.

## "Check microphones on Singers" or "Check mics in Queue / Edit"

A chosen microphone was unplugged or is not sending sound. Reconnect it or assign another.

## Crackling

Known issue when TV vocals are on. Open the **Audio** tab and touch **Turn off** next to
**TV vocals**. If it crackles with TV vocals off, please report it.

## No vocals from the TV

**TV vocals** is off each time the game starts. Turn it on in the **Audio** tab, and check that the
singer is not muted.

## Network library

- **NAS offline:** the server is off, the address is wrong, or it is on another network.
- The address must look like `http://` followed by the server's four numbers, with an optional
  port and folder. Names and `https://` are not accepted.
- Run `nas_index.py` again after changing songs, then **Refresh catalogue**.
- **Cache full:** choose a larger download space, or remove songs from the queue.
- **Download failed:** check the server, then refresh.
- From a computer on the same network, open the address followed by `/songs.tsv`. You should see
  the song list.

## Scores or settings are not saved

Check that the SD card is not full or write-protected. Guest scores are never saved.

## Still stuck

Report it on **Karaoke Party U's** GitHub Issues page, not to UltraStar Deluxe, devkitPro or Aroma.
Include:

- the game version (shown in Settings) and your Aroma version;
- what you did, what you expected and what happened;
- your microphone model, if relevant;
- `diagnostics.log` and `previous.log` from `wiiu/apps/karaoke-party-u/`. Start the game again only
  once after a problem, so that `previous.log` still holds it. Read the files before sharing them.

Do not attach songs, Mii pictures or your network address.
