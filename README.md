# Phantasy Star II: a ROM-free engine

A port of *Phantasy Star II* (SEGA, Mega Drive, 1989) to modern computers, in
portable C with SDL3. It plays the original game's logic, maps, battles,
music (on an emulated YM2612, or re-voiced with Cycfi's Q synth) and script.
It also adds a CRT look, rebindable controls and gamepads. A "COMPUTER PLAYS"
mode can play the whole game.

**This repository contains none of the game.** There is no ROM and no art,
music, maps or text taken from one. You make the game's files once, on your
own machine, from your own cartridge image: the game asks for it the first
time it starts, extracts its files from it and checks each one. Nothing is
downloaded or sent anywhere.

## Playing

1. Download the package for your system from
   [Releases](../../releases) and unpack it.
2. You need your own image of *Phantasy Star II* for the USA/Europe,
   **revision 02**: 786,432 bytes, SHA-1
   `0711080e968490a6b8c5fafbb9db3e62ba597231` (commonly named
   "Phantasy Star II (UE) (REV02)"). A `.bin`, `.md`, `.gen` or `.smd` file
   works, and so does a `.zip` holding one.
3. Run `ps2\ps2.exe` (Windows) or `./ps2/ps2`. The first time, it asks
   for the image: drop the file onto its window, or press Enter and choose
   it. It makes the game's files (a few seconds), checks each one, and the
   game starts. Nothing else needs installing: the game makes them itself,
   in C. They go beside the game, or in your user folder, with the saves,
   where the game's folder cannot be written (it says where).
   On a Windows older than 10's version 1903, unpack it where it can be
   written if your user name has letters your Windows' own language has not.

From a terminal, give the image on the command line: `ps2\ps2.exe
path\to\image.bin` or `./ps2/ps2 /path/to/image.bin` (on Windows, dropping
the image onto `ps2.exe` does the same). On Linux, choosing the image with
Enter opens the desktop's file dialog, which needs xdg-desktop-portal or
zenity; dropping the file onto the window needs neither.

The packages are not signed. On Windows choose "More info", then "Run
anyway". On macOS, run `xattr -dr com.apple.quarantine .` once in the
unpacked folder.

### Languages

* **English**: the US script.
* **RETRANSLATED**: Excalibur_Z's
  [English retranslation](https://github.com/ExcalZ/ps2-retranslation),
  under its MIT licence. It is included.
* **JAPANESE**: needs the Japanese cartridge (*Kaerazaru Toki no Owari ni*)
  and a copy of Excalibur_Z's repository, which carries the Japanese
  script (its "Download ZIP" will do). Choose JAPANESE on the LANGUAGE menu
  (Escape) and the game asks for both; or, built from source, in `ps2/`:
  `./ps2_extract assets JP_IMAGE ps2-retranslation.zip` once the game's own
  files are made.

## Building from source

You need:

* a C11 compiler and make;
* SDL 3.4 or later, with pkg-config;
* a C++20 compiler for the re-voiced synth (optional: without one the game
  builds with the emulated chip alone). Cycfi's
  [Q](https://github.com/cycfi/Q), the synth's library, comes with this
  repository: its headers are in `Q/`, and `make` finds them.

Python 3 is needed only for the checks and the engine's own tools; the
checks that hold the C extraction to its Python twins want Pillow too.

```sh
git clone https://github.com/BaNavyBlue/ps2-engine.git
cd ps2-engine/ps2
make                                          # the game: ./ps2
./ps2 /path/to/image.bin                      # its files, from your image
                                              # (or start it and give it the image)
make ps2_extract && ./ps2_extract assets /path/to/image.bin
                                              # the same from a terminal
make headless route_probe && make routes      # the checks (all 173 pass;
                                              # 164 without the Japanese files)
```

On Windows, use MSYS2's UCRT64 shell. `ps2/docs/windows_build.md` is the
recipe and `ps2/tools/setup_msys2.sh` lists the packages. To build with
another copy of Q, give `Q_DIR=/path/to/Q`. `ps2/README.md` and `ps2/docs/`
describe the port itself.

## How it works

* `ps2/tools/rom_map.json` says where everything is in the cartridge, by
  the names the game's disassembly gives it: every label with its address,
  the art files' places and lengths, and the constants. It holds names and
  numbers only, no data and no code. The private tree makes it from the
  disassembly (`ps2/tools/make_rom_map.sh` assembles the disassembly, checks
  the result is the ROM byte for byte, and reads the listing).
* The game makes its files itself, in C (`ps2/src/extract/`, linked into
  the game). When it starts without them, a window of its own asks for the
  image and shows the steps (`ps2/src/platform/first_start_sdl3.c`;
  `ps2/docs/first_start.md`). It reads the image as players keep it (raw,
  `.smd`, with a copier's header, zipped), checks its size and SHA-1,
  finds what it needs through the map, runs each of the 19 steps
  `ps2/Makefile` names (`EXTRACTORS`), and writes `ps2/assets/` and its
  preload list. The 7,334 pictures go in one file, `ps2/assets/art.pack`
  (Windows takes seconds over that many small ones); `ps2 --originals`
  writes them out for editing (`ps2/docs/mods.md`). `./ps2_extract assets
  IMAGE` (`make ps2_extract`) does the same from a terminal, with the
  pictures as files unless given `--pack`, and `./ps2_extract NAME IMAGE
  -o OUT` runs one step.
* The port's Python extractors stay as the reference the C is held to:
  `ps2/tools/make_assets.py` runs them as `make extract ROM=image.bin`
  does, through `ps2/tools/rommap.py` and the map, and
  `ps2/tools/extract_c_check.py IMAGE` and
  `ps2/tools/make_assets_c_check.py IMAGE` hold every C step, and the
  whole run, to their files.
* `ps2/tools/assets.sha256` lists the files the engine was proved with
  (the engine's own list, kept in `overlay/ps2/tools/`). Every file made is
  checked against it. For a PNG it compares the picture, not the bytes,
  since compression varies between PNG writers.

Every push builds the game for Windows, Linux and macOS in GitHub Actions
(`.github/workflows/build.yml`). The packages are kept as each run's
artifacts. Pushing a tag `v*` publishes them as a release.

## Layout

| Path | What |
|---|---|
| `ps2/` | the port: source (`src/`), tools and extractors (`tools/`), test routes (`routes/`), compiled shaders, docs |
| `tools/` | the release packager, the leak check, the sync from the private tree, the list of proved files' maker, the copy of Q's headers |
| `Q/` | Cycfi Q's headers (v1.5.4, unchanged), which the re-voiced synth builds with |
| `overlay/ps2/` | the engine's own versions of files laid over the port: the icon (the private tree takes it from the cartridge) and the list of proved files |

## Licence

The engine's own work is MIT-licensed (`LICENSE`). The disassembly's names
in the ROM map, Nuked-OPN2, Q, SDL3 and the retranslation keep their own
terms; `NOTICE.md` lists them. *Phantasy Star II* is SEGA's. This project is not affiliated
with SEGA.

## Credits

* The disassembly, whose names the ROM map and the port's code use: lory90,
  *Phantasy Star II Disassembly for Mega Drive/Genesis* (Phantasy Star
  Cave).
* The English retranslation and the Japanese script data: Excalibur_Z.
* The YM2612: Nuked-OPN2, by Alexey Khokholov (Nuke.YKT).
* The re-voiced synth: Cycfi's Q, by Joel de Guzman.
* SDL3: Sam Lantinga and contributors.
