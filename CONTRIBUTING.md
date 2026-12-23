# Contributing

Thank you for helping. Karaoke Party U is maintained by Zuppi Games, independently of the projects
it builds on. Please do not send bug reports about this game to UltraStar Deluxe or devkitPro.

## Reporting bugs

Search the issues first, then open one with the matching template: bug report, microphone
compatibility, feature request or translation. See the end of
[TROUBLESHOOTING.md](TROUBLESHOOTING.md) for what to include. One problem per issue. Reports about real hardware,
especially microphones, are very welcome, including what **does** work.

## Translations

Each language is one file in `assets/lang/`, with one line per text: the English, a tab, then the
translation.

- Do not change the English side.
- Keep placeholders such as `%s` and `%d`, in the same order. A line that does not match is ignored.
- A `*` at the end of the English marks a message that continues with a file name or number; keep
  it in the translation.
- Keep translations short so that they fit their buttons, and test on a console if you can.
- Say whether you are a native speaker.

A new language also needs an entry in the language list in `source/setup.c`, and a font that has
all its characters.

## Code

- Build with `make check` and `make package` (see [README.md](README.md)).
- Keep changes small and explain how you tested them. Say if a change was not run on a console.
- Discuss large changes in an issue first.
- Changes to audio or USB code need testing on real hardware.

## What we cannot accept

- Songs, lyrics, charts, cover art or videos that you do not have the right to share.
- Nintendo code, assets, keys or Mii data, or pictures of real people.
- Code or assets whose licence is not compatible with GPL-2.0-or-later.

## Licence of contributions

By contributing you agree that your contribution is licensed under GPL-2.0-or-later and that you
have the right to license it. If you used AI tools, say so; you remain responsible for the result.
