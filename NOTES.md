# ps2-engine: working notes

The public version of the phantasy-star-2 port: the same engine, with no
assets and no ROM data in the tree. A player supplies a cartridge image they
own: the game asks for it on its first start and makes `ps2/assets/` from it
itself, in C (`ps2/src/extract/`; `./ps2_extract assets IMAGE` does the same
from a terminal), checking every file. The extraction reads the image
itself, finding what it needs through `ps2/tools/rom_map.json`; no
disassembly is needed or shipped, and no Python. README.md is the front
page; this file holds the decisions, what is proved and what is next.

## Decisions (the owner)

* (2026-11-20) A separate repository, so the private tree keeps its assets
  and history (the private history holds every asset, so it cannot be
  published).
* It is the owner's own: github.com/BaNavyBlue/ps2-engine, committed as
  BaNavyBlue with the owner's university address (this clone's git config;
  the owner chose it over GitHub's noreply address). The private port is
  written under a pseudonym, and nothing of that alias goes into this
  repository: not in the tools, the docs, the commit messages or the
  history. `tools/sync_private.py` reads the name from the private clone's
  git config, writes it as "the owner", and refuses to finish if the name,
  an address, a machine's IP or a home folder is left. The other way holds
  too: the private tree never names this repository.
* The working copy sits outside the folder that holds the pseudonymous
  repos, so their rules and hooks never apply to it.
* The US/European cartridge is required: *Phantasy Star II (USA, Europe)*,
  Rev 02, the one the disassembly is of.
* The Japanese cartridge is optional and adds the JAPANESE language only.
* Excalibur_Z's retranslation ships as it is (`ps2/assets/lang/retranslation/`,
  his MIT work, with his notice).
* Licence: MIT for the engine's own work (`LICENSE`, "Copyright (c) 2026
  BaNavyBlue"); the third parties keep theirs (`NOTICE.md`). The
  disassembly's names in `ps2/tools/rom_map.json` are lory90's and stay
  outside the MIT grant until lory90 is asked.
* Working builds come from the repository: GitHub Actions builds Windows,
  Linux and macOS on every push (artifacts), and a `v*` tag publishes them
  as a release.
* (2026-11-21) The game's text quoted in the tree stays: `script_ids.h`'s
  comments, the routes' `expect text` lines, the docs' quotations. No asset
  file and no ROM data beyond the small tables below.
* (2026-11-21) No disassembly here. A first version shipped a template of
  it (every data literal a placeholder) that the setup filled from the
  image; asked why it was included, the owner said: "do the rewrite to read
  the ROM directly". The private tree's build 185 did that: its extractors
  read the image through `tools/rom_map.json` (the disassembly's labels in
  line order, the drums', the binclude'd files and the constants, each with
  its place in the ROM) and `tools/rommap.py`. The template, its restore
  and `make_template.sh` went.
* (2026-11-21) The history starts without the template. The first version
  had been pushed once, while the repository was private; the owner chose
  to replace the history with one commit and force-push it, so the template
  was never public.
* (2026-11-21) The game makes its files itself. Asked why the exe could not
  see it was the first start and take the ROM (and the Japanese one)
  itself, so no one runs a script, the owner said "yes, start step 1": the
  private tree's build 186. A game with no files opens a window that takes
  the image (dropped, chosen, or on the command line) and runs
  `ps2/tools/make_assets.py` with the Python it finds -- in the Windows
  package, `python\pythonw.exe` -- and JAPANESE on the LANGUAGE menu asks
  for its two files the same way. `tools/setup.py` became a wrapper around
  that script; the list of proved files moved from `tools/` to
  `overlay/ps2/tools/`, which each sync lays down as `ps2/tools/`, where the
  script looks.
* (2026-11-22) Step 2, the extraction in C, so that no Python is needed
  anywhere. The owner asked "why should I need python at all is c not good
  enough?", and set the bar: maximum cross-platform reach, as few special
  or OS-dependent libraries as possible, nothing but standard C (and a
  little C++) unless something is clearly better. So the extractors are
  C11 with the tree's own JSON and PNG code and nothing more (SDL3 stays
  the game's only library; Q stays optional). The private tree's builds
  187-189 wrote 18 of the 21 steps in C (`ps2/src/extract/`, run one with
  `./ps2_extract NAME ROM -o OUT`), each held to its Python twin by
  `ps2/tools/extract_c_check.py`. The Python extractors stay as their
  reference; the game still runs them until every step has its twin.
  (2026-11-25) The private tree's builds 190-192a finished that: the last
  three steps (tables, music, drums), the Japanese importer (`./ps2_extract
  japanese`) and make_assets.py's own part (`./ps2_extract assets IMAGE`:
  the files told apart, every step, the preload list, the check against
  the list of proved files), each held to its Python by
  `extract_c_check.py`, `japanese_c_check.py` and `make_assets_c_check.py`.
  Synced here at 192a, on the owner's word ("If we're testing the asset
  extraction obviously you need to push the engine"). The game's window
  still ran the Python; it runs the C since the private tree's build 193
  (below, 2026-11-25, later).
* (2026-11-23) Q comes with the repository. Asked whether Q could be
  linked into the repository or cloned from the README: `Q/` holds Q
  v1.5.4's headers and its infra's, unchanged (1.3 MB: everything the game
  includes; infra's two test frameworks, catch.hpp and doctest.hpp, left
  out), with Q's LICENSE and `Q/VERSION`, copied by `tools/vendor_q.py
  Q_CLONE`. The port's Makefile looks in the repository's top folder
  first (`ps2/../Q`, the private tree's build 189a), so any clone, or
  GitHub's "Download ZIP", builds the game with Q from plain `make`, and
  CI fetches nothing for it. A submodule would bring Q's whole tree (119
  MB, and 259 MB of history) for the 2.4 MB of headers; a link points at
  one machine's folder.
* (2026-11-24) The first release, v0.1.0, is Windows and Linux: the owner
  will check the Mac build later and wanted those two out now. The release
  job waits for the Windows and Linux jobs only and publishes their
  packages; the macOS job still runs on every push (its package stays the
  run's artifact). macOS joins a release once its job has been seen to
  pass: add it to the release job's `needs` and downloads, and to the
  release notes. The notes now say what README.txt says: start the game,
  it asks for the image the first time.
* (2026-11-25, later) No Python anywhere a player goes. The private tree's
  build 193 has the game's first-start window run the C extraction on a
  thread of its own, every file by its UTF-8 name (`ps2/src/extract/exfs.c`:
  wide calls on Windows), so the game needs nothing to make its files.
  Synced and pushed at the owner's word ("yes, sync the engine and push
  both"). With it the packages lost python.org's embeddable Python, Pillow,
  `setup.bat` and `setup.sh` (`tools/make_release.py`, the workflow's
  download step), and `tools/setup.py` went: from a terminal, a player gives
  the image on the game's command line, and a build from source has
  `./ps2_extract assets IMAGE`. `tools/make_expected.py` takes each file's
  digest from `ps2_extract digest` (the picture of a PNG, as the game
  checks it), so the engine's own tools need nothing but Python's own
  library; the Python extractors and their checks, in `ps2/tools/`, want
  Pillow still, as the reference the C is held to.
* (2026-11-25, night) Release v0.2.0, at the owner's word ("tag v0.2.0"):
  the packages without Python. The tag is on 76e19a7, after its push's run
  (#8) had passed every job; the tag's run (#9) passed every job and
  published Windows (6.5 MB) and Linux (5.2 MB), macOS still held back.
  The released Windows zip, downloaded and its SHA-256 checked against the
  release's SHA256SUMS.txt (no Python and no setup script in it), unzipped
  fresh and its game started from another folder with the zipped image:
  1,076 of 1,076 as proved, then the game, nothing left in the folder it
  was started from.
* (2026-11-29) Synced at the private tree's build 194, for the owner's
  Linux laptop on battery, where the music lagged and the picture was
  choppy: "lets keep music in time and give picture some slack". Each
  refresh a locked frame missed is made up for the music (a whole tick
  on the screens that play to it), and on battery SDL_GPU lets 3 frames be
  in flight, 2 plugged in (`PS2_FRAMES_IN_FLIGHT` fixes it); `PS2_PACE`
  shows `fps`, `made up` and `in flight` (`ps2/docs/engine.md`, "Frame
  pacing"). Here after the sync: `./ps2_extract assets` 1,076 of 1,076 as
  proved; `make -j32 all headless route_probe patches_check` with no
  warnings; `make routes` 163 of 172, the 9 Japanese ones failing as
  before; `rom_leak_check.py` over the changed files the same hits as
  before the sync (docs/history.md's and game.c's quotes, kept).
* (2026-12-16) Synced at the private tree's build 204, on the owner's
  Linux laptop (Arch, GCC 16.2.1), for its fix to the JAPANESE language:
  made from the retranslation's GitHub zip of its main (6e1e643 that day,
  v1.0.6; the proved text is 061e1f5's, and his text files are the same
  at both), it had been told "its text may differ" and then "1 files
  differ" (exit 3), because lang.json named the commit. Now its "source"
  names his two files, and the proved commit is named only when a
  Japanese file differs (`ps2/docs/first_start.md`). Builds 195-203 came
  with it: the sprites', monsters' and party's frames as files, the
  loader out, Noah's star field, the corrected ROM map. The shell scripts
  came across executable, the private tree's mode (the syncs from
  Windows had dropped it). After the sync: `make -j20 all headless
  route_probe patches_check ps2_extract` with no warning (patches_check
  once the files are made); `./ps2_extract assets` on the raw image made
  8,173 files, each the private tree's (1,021 the same bytes, 7,150 PNGs
  the same picture) but the engine's icon and the preload list, which
  leaves out the 32 Japanese files; the private tree's are those and its
  own icon source. `make routes` 164 of 173 (the 9 Japanese routes
  failing). `make_expected.py`: 8,173 files (us), 33 (ja); then 8,173 of
  8,173 as proved. Then `./ps2_extract assets` on the Japanese
  cartridge's zip and the retranslation's GitHub zip, downloaded that
  day: both told apart, no line about the commit, 8,205 of 8,205 as
  proved, "Done.", exit 0. `make routes` 173 of 173, their 819 files byte
  for byte the private tree's proof of build 204. `tools/lang_check.py`
  PASS, the Japanese crawl at last. `tools/make_assets_c_check.py` (the
  raw image, the GitHub zip, the Japanese cartridge) PASS: 35 runs, both
  twins the same, digests 8,220 of 8,224 (the 4 unread as they should
  be). The leak check (both cartridges, the private assets, the US and
  Japanese script) over the 69 files new or changed: the same findings,
  file for file, as their committed versions (src/game/npc.c, game.c,
  battle.c, docs/languages.md, docs/history.md, docs/harness.md,
  tools/rom_left_review.tsv); the two new files nothing. The build 194
  sync this one follows was checked first: the private tree's build 194
  synced again gives its ps2/ file for file (modes aside), so nothing of
  it is lost. Not run: the first-start window (it needs a person), the
  packages, macOS, Windows.
* (2026-12-20) Synced at the private tree's build 207, on the owner's word
  ("sync ps2-engine"), on the Windows desktop. Builds 205-207 bring the
  world maps' block sheets, `assets/art/levels/<thing>/` (24 things, 27
  sheets: each sheet's picture, its `_over` picture and its entry map, and
  a JSON a thing), made by the extraction's pictures step
  (`ps2/src/extract/ex_pictures.c`, its Python twin
  `ps2/tools/extract_pictures.py`); the levels drawn from them, the tiles
  still the reference; and `ps2/tools/level_sheets_check.py`, which draws
  every block of every sheet under the colour check. After the sync:
  `make -j4 all headless route_probe patches_check ps2_extract` with no
  warning, patches_check PASS; `./ps2_extract assets` on the raw image
  made 8,279 files, each the private tree's (1,046 the same bytes, 7,231
  PNGs the same picture) but the engine's icon and the preload list,
  which leaves out the 32 Japanese files; the 106 new files among them.
  `make routes` 165 of 174, the 9 Japanese routes failing (no Japanese
  cartridge on this machine); the 165's 779 files byte for byte the
  private tree's proof of build 207. `level_sheets_check.py`: 24 routes,
  12,176 frames, 0 differ, 27 of 27 sheets with every block on screen
  whole, its whole output (the colour hashes too) the private tree's
  proof's. `make_expected.py`: 8,279 files (us), 33 (ja). It sorts the
  paths by their parts as spelt now, so Windows and Linux write the same
  list: on Windows they had sorted with their case folded, which moved 40
  lines of the list the Linux sync wrote. Against that list the change is
  the 106 new files and the preload list's two lines. In a copy of the
  files to commit, `./ps2_extract assets` on the zipped image: 8,279 of
  8,279 as proved, exit 0. The leak check (the US cartridge, the private
  assets, the US and Japanese script) over the 25 files new or changed:
  the same findings as their committed versions (docs/game.md,
  docs/harness.md, docs/history.md, src/game/game.c), and one line of the
  game's text in the new route's `expect text`
  (routes/passage_first_water.route). The private tree's commit compiled
  on glibc with no warning (its build 207). Not run: the Japanese files
  and routes (no Japanese cartridge here), `extract_c_check.py` and
  `make_assets_c_check.py` (the private tree ran both at its build 205),
  the first-start window, the packages, macOS, GCC 16.
* (2026-12-21) Synced at the private tree's build 214, on the owner's word
  ("sync the engine"), on the Windows desktop. Builds 208-214 finish the
  move to pictures: the levels, the windows, the font, the ending's credits
  letters, the title's text and the languages' lines are all drawn from
  picture files, and the pool of the cartridge's tiles they were drawn from
  is gone, so the game reads nothing under `ps2/assets/tiles/` (the
  extraction still makes them: the checks hold the pictures to them). New
  files: `assets/art/windows/font/`, `assets/art/windows/credits_letters/`
  and `assets/art/objects/title_text/`, 11 in all; a new check,
  `ps2/tools/window_parts_check.py`; a mod's painted font reaches every
  window, the languages' text and the Escape menu. After the sync: `make
  -j24 all headless route_probe patches_check ps2_extract` with no warning
  (patches_check once the files are made), patches_check PASS;
  `./ps2_extract assets` on the raw image made 8,290 files, each the
  private tree's (1,049 the same bytes, 7,239 PNGs the same picture) but
  the engine's icon and the preload list, which leaves out the 32 Japanese
  files. `make_expected.py`: 8,290 files (us), 33 (ja); against the last
  list, the 11 new files and the preload list's two lines. `make routes`
  166 of 175, the 9 Japanese routes failing (no Japanese cartridge on this
  machine); the 166's 791 files byte for byte the private tree's proof of
  build 214 but two pictures of `lang_switch_select`, taken after it asks
  for JAPANESE: the private tree's own build gives these same two with its
  Japanese files taken away. `window_parts_check.py`: 7 routes, 0 differ, 9
  of 9 views, the one face made here right. `level_sheets_check.py`: 24
  routes, 0 differ, 27 of 27 sheets. `extract_c_check.py` PASS (21 steps,
  8,255 files). `mods_check.py` PASS (40 cases). `make_assets_c_check.py
  IMAGE` PASS (20 runs, digests 8,305 of 8,309, the 4 left unread as they
  should be). In a copy of the files to commit, `assets/` holding only the
  shipped files: `./ps2_extract assets` on the zipped image, 8,290 of 8,290
  as proved, exit 0. The leak check (the US cartridge, the private assets,
  the US and Japanese script) over the 57 files new or changed: the same
  findings as their committed versions (docs/game.md, docs/harness.md,
  docs/history.md, docs/languages.md, src/game/battle.c, src/game/game.c)
  and one short line more of the game's text, quoted in docs/history.md
  (Build 210, what a glyph of the font is for); the two new files nothing.
  Synced once more after these, for `ps2/docs/history.md` alone: no other
  file differs, so the checks stand.
  The private tree's commit compiled on glibc with no warning. Not run: the
  Japanese files and routes, the first-start window, the packages, macOS,
  GCC 16.
* (2026-12-22) Synced at the private tree's build 215, on the owner's word
  ("sync the public engines too"), on the Windows desktop. It takes build
  194's third frame in flight on battery back out, with
  `PS2_FRAMES_IN_FLIGHT` and `PS2_PACE`'s `in flight`: the Linux laptop's
  choppy picture was a task manager open on its desktop, not the battery
  (`ps2/docs/engine.md`, "What the laptop's misses were"). The music's
  make-up of missed refreshes stays. Six files change, no extractor among
  them, so the list of proved files is the same. After the sync: `make -j8
  all headless route_probe ps2_extract` with no warning, patches_check
  PASS; `./ps2_extract assets` on the raw image, 8,290 of 8,290 as proved,
  and on the zipped image in a copy of the files to commit, the same.
  `make routes` 166 of 175, the 9 Japanese routes failing (no Japanese
  cartridge on this machine); the 166's 791 files byte for byte the private
  tree's proof of build 215 but the two pictures of `lang_switch_select`,
  as at 214. The leak check over the files changed: the same findings as
  their committed versions (docs/history.md). The private tree's commit
  compiled on glibc with no warning, `platform_sdl3.c` against SDL3's
  headers, and its window was run and closed on Windows. Not run here: the
  level sheet, window part, mod and extraction checks (nothing they read
  changed; they passed at 214), the Japanese files and routes, the
  first-start window, the packages, macOS, GCC 16.
* (2026-12-22, night) Synced at the private tree's build 216, on the owner's
  word ("sync and push the engine"), on the Windows desktop. The first start
  makes the pictures as one file, `ps2/assets/art.pack` (11.3 MB), where
  7,334 small ones had brought it to 9 to 14 s; 3 to 6 s in the private
  tree's timing. The game reads the pack or the files, whichever is there;
  `./ps2_extract assets` makes files unless given `--pack`; `ps2
  --originals` writes the pictures out for editing (`ps2/docs/first_start.md`,
  "The pictures in one file"). New: `ps2/src/core/packfile.[ch]`,
  `ps2/tools/packfile.py`, `ps2/tools/picture_pack_check.py`. README.md, the
  package's README.txt and the release notes say "a few seconds" now. The
  files made are the same, so the list of proved files is too. After the
  sync: `make all headless route_probe patches_check ps2_extract` with no
  warning, patches_check PASS; `./ps2_extract assets` on the raw image,
  8,290 of 8,290 as proved, and with `--pack` on the zipped image in a copy
  of the files to commit, the same, with no `assets/art/`. `make routes` 166
  of 175, the 9 Japanese routes failing (no Japanese cartridge on this
  machine); the 166's 791 files byte for byte those of the private tree's
  build 216, built and run here from a clone, but the two pictures of
  `lang_switch_select`, as at 214. `picture_pack_check.py` PASS, and with
  `--image` PASS (8,256 files the same bytes either way); `mods_check.py`
  PASS; `extract_c_check.py` PASS (21 steps); `make_assets_c_check.py IMAGE`
  PASS (21 runs, digests 8,305 of 8,309, the 4 left unread as they should
  be); `level_sheets_check.py` 24 routes, 0 differ, 27 of 27 sheets;
  `window_parts_check.py` 7 routes, 0 differ, 9 of 9 views. The leak check
  over the 39 files new or changed: the same findings as their committed
  versions (docs/harness.md, docs/history.md); the four new files nothing.
  The Windows package, built static as CI builds it (only Windows' own
  DLLs, no warning, 7.3 MB) and unpacked fresh on the SSD, its game started
  with the zipped image on its command line: the window, 8,290 of 8,290 as
  proved, `assets/art.pack` and no `assets/art/`, no `.part` left, then the
  game (8,284 files, Direct3D 12), closed with exit code 0; started again
  from another folder, straight to the game, nothing left in that folder.
  Its first start took 18 s with other work holding the machine at about
  90% (4 s of it the program's own, the pictures step 0.8 s), so that is no
  measure of 216; earlier tries at 90 to 100% had not ended in 80 s, and
  `./ps2_extract` waited as long there.
  Not run: the Japanese files and routes, dropping or choosing the image by
  hand, the Linux and macOS packages, GCC 16 on Linux.
* (2026-12-23) Synced at the private tree's build 217, on the owner's word
  ("then sync the engine"), on the Windows desktop. The cartridge's art is
  no longer written out as sheets of tiles, which nothing had read since
  build 214: `ps2/assets/tiles/` (122 PNGs) and six pictures of level blocks
  are not made, so the game makes 8,162 files where it made 8,290, in 19
  steps where it took 21. The Tiled maps name the level sheets and the font's
  picture instead, so their files changed. `ps2/tools/pack_art.py`, new,
  packs the cartridge's art back from the pictures (`ps2/docs/harness.md`,
  "(build 217)"). A copy of the game whose files were made before keeps the
  old sheets until they are deleted, and plays the same. The game itself
  changes in one message and comments. README.md says 19 steps.
  The list of proved files is new (`make_expected.py`): against the last,
  128 gone (the sheets), none added, 376 changed (188 level maps and 102
  level descriptions, 84 window maps, `level_anims.json`, the preload list).
  Every file made here from the raw image is the private tree's (1,049 the
  same bytes, 7,111 PNGs the same picture) but the engine's icon and the
  preload list, which leaves out the 32 Japanese files.
  After the sync: `make all headless route_probe patches_check ps2_extract`
  with no warning, patches_check PASS; in a copy of the files to commit,
  `./ps2_extract assets --pack` on the zipped image, 8,162 of 8,162 as
  proved. `make routes` 166 of 175, the 9 Japanese routes failing (no
  Japanese cartridge on this machine); the 166's 791 files byte for byte the
  private tree's proof of build 217 but the two pictures of
  `lang_switch_select`, as at 214. `pack_art.py` SAME (158 of 158 blocks);
  `extract_c_check.py` PASS (19 steps, 8,127 files); `make_assets_c_check.py
  IMAGE` PASS (21 runs, digests 8,177 of 8,181, the 4 left unread as they
  should be); `picture_pack_check.py` PASS, and with `--image` PASS;
  `mods_check.py` PASS (39 cases); `level_sheets_check.py` 24 routes,
  0 differ, 27 of 27 sheets; `window_parts_check.py` 7 routes, 0 differ, 9
  of 9 views. The leak check over the 46 files new or changed: the same
  findings as their committed versions; the new file nothing.
  The Windows package, built static as CI builds it (only Windows' own
  DLLs, no warning, 7.3 MB) and unpacked fresh on the SSD, its game started
  from another folder with the zipped image on its command line: 8,162 of
  8,162 as proved, `assets/art.pack` and no `assets/art/`, no `.part` left,
  then the game (8,156 files, Direct3D 12), closed with exit code 0; 6 s,
  with other work holding the machine at 97%. Started again, 1.8 s, straight
  to the game; nothing left in the folder it was started from.
  The private tree's commit compiled on glibc with no warning. Not run: the
  Japanese files and routes, dropping or choosing the image by hand, the
  Linux and macOS packages, GCC 16 on Linux.
* (2026-12-25) Synced at the private tree's build 218, on the owner's word,
  on the Windows desktop. What changes is `make dist`'s game, the one with
  the files packed in, which this repository does not hand out: it writes all
  but its pictures to `mods/originals/` on its first start, and the pictures
  too for `ps2 --originals`. The rest is code nothing called, taken out. 19
  files change, no extractor among them, so the files made and the list of
  proved files are the same, and it needs no release of its own.
  After the sync: `make all headless route_probe patches_check ps2_extract`
  with no warning, patches_check 14 of 14; `./ps2_extract assets` on the raw
  image, 8,162 of 8,162 as proved, and with `--pack` on the zipped image in
  a copy of the files to commit, the same. `make routes` 166 of 175, the 9
  Japanese routes failing (no Japanese cartridge on this machine); the 166's
  791 files byte for byte the private tree's proof of build 218 but the two
  pictures of `lang_switch_select`, as at 214. `picture_pack_check.py` PASS,
  with `--image` PASS, and with `--dist` on the packed headless game PASS;
  `mods_check.py` PASS (39 cases); `level_sheets_check.py` 24 routes,
  0 differ, 27 of 27 sheets; `window_parts_check.py` 7 routes, 0 differ, 9
  of 9 views. The leak check over the 19 files changed: the same findings as
  their committed versions (docs/harness.md, docs/history.md). Not run: the
  extraction checks (no extractor changed), the window, the packages, the
  Japanese files and routes, macOS, GCC 16 on Linux.
* (2026-12-25, later) Synced at the private tree's build 219, on the owner's
  word, on the Windows desktop. A player sees this one: where the game's own
  folder cannot be written (installed for every user, a read-only disk), the
  first start failed; it makes its files in the player's data folder now,
  `made/ID` beside the saves, ID a hash of `tools/assets.sha256`, and the
  window says where (docs/first_start.md, "A game folder that cannot be
  written"). A game whose folder can be written does as it did. The rest is
  functions nothing called, taken out. 31 files change and
  `tools/made_folder_check.py` is new; the list of proved files is the same.
  README.md and the package's README.txt say where the files go.
  After the sync: `make all headless route_probe patches_check ps2_extract
  dist_headless` from clean with no warning, patches_check 14 of 14;
  `./ps2_extract assets` on the raw image, 8,162 of 8,162 as proved, and with
  `--pack` on the zipped image in a copy of the files to commit, the same.
  `make routes` 166 of 175, the 9 Japanese routes failing (no Japanese
  cartridge on this machine); the 166's 791 files byte for byte the private
  tree's proof of build 219 but the two pictures of `lang_switch_select`, as
  at 214. `made_folder_check.py` PASS (10 cases), with `--image` PASS (5);
  `extract_c_check.py` and `make_assets_c_check.py` (the image alone) PASS;
  `picture_pack_check.py` PASS, with `--image` PASS, with `--dist` PASS;
  `mods_check.py` PASS (39 cases); `level_sheets_check.py` 24 routes, 0
  differ, 27 of 27 sheets; `window_parts_check.py` 7 routes, 0 differ, 9 of
  9 views. The leak check over the 32 files: the same findings as their
  committed versions (docs/harness.md, docs/history.md, src/game/game.c).
  The window, from a copy of these files in a folder nobody may write (an
  access rule), over remote desktop: it names the folder; given the zipped
  image on its command line it made all 8,162 files there and played on to
  the SEGA screen, with nothing written in the game's folder. Not run: a
  copy under Program Files itself, the packages, the Japanese files and
  routes, GCC 16 on Linux.
* (2026-12-26) Synced at the private tree's build 220, on the owner's word
  ("push both, sync the engine and release v0.3.3"), on the Windows desktop.
  A player sees this one: on Windows, a player whose name has letters the
  system's code page has not got had a data folder the game could not open,
  so from a folder that cannot be written v0.3.2 did not start for them, and
  their saves and mods were lost before that. The programs' manifest says
  UTF-8 now (`ps2/src/platform/utf8.manifest`; Windows 10 1903 on).
  `ps2/tools/codepage_check.py` is new, with `ps2/tools/as_codepage.c`, which
  starts a program as on a Windows of another code page: this desktop's own is
  UTF-8 and shows nothing of it. 16 files change, 4 of them new, and
  README.md, which says what an older Windows leaves; the list of proved
  files is the same.
  After the sync: `make all headless route_probe patches_check as_codepage
  ps2_extract dist_headless` from clean with no warning, patches_check 14 of
  14; `./ps2_extract assets` on the raw image, 8,162 of 8,162 as proved, and
  with `--pack` on the zipped image in a copy of the files to commit, the
  same. `codepage_check.py` with `--image` and `--carries` PASS, 22 of 22.
  `make routes` 166 of 175, the 9 Japanese routes failing (no Japanese
  cartridge on this machine); the 166's 791 files byte for byte the private
  tree's proof of build 220 but the two pictures of `lang_switch_select`, as
  before. `made_folder_check.py`, `picture_pack_check.py` (each with `--image`
  too, the second with `--dist`), `extract_c_check.py`,
  `make_assets_c_check.py` (the image alone) and `mods_check.py` (39 cases)
  PASS; `level_sheets_check.py` and `window_parts_check.py` 0 differ. The leak
  check over the 16 files: the same findings as their committed versions
  (docs/harness.md, docs/history.md).
  The Windows package, built as CI builds it, its game started by
  as_codepage under 1252 from a locked folder for a player called `Łukasz 日本
  Зоя`, SDL's dummy drivers in place of a screen: 8,162 of 8,162 files made in
  that player's folder, the second start straight to the game, nothing written
  beside it. Not run: a real Windows set to 1252, the first-start window on a
  screen, the Japanese files and routes, GCC 16 on Linux.

## How the tree is made

```sh
python3 tools/sync_private.py ~/Desktop/GIT/Claude/phantasy-star-2   # ps2/, scrubbed
(cd ps2 && make ps2_extract && ./ps2_extract assets ROM)             # ps2/assets/, checked
(cd ps2 && make -j all headless route_probe && make -j routes)       # the proofs
python3 tools/make_expected.py ~/Desktop/GIT/Claude/phantasy-star-2  # when the assets changed
python3 tools/rom_leak_check.py --rom ROM --assets PRIVATE/ps2/assets \
    --known-text PRIVATE/ps2/assets/script \
    --known-text PRIVATE/ps2/assets/lang/ja/script FILES_TO_COMMIT
```

`ps2/` is emptied and rewritten by each sync (`ps2/.synced-from-private`
marks it), so the engine's own files live outside it, or in `overlay/ps2/`
(laid over each sync: the icon, and `tools/assets.sha256`, the list of
proved files, which `make_expected.py` writes in both places). The made
assets and the builds go with each sync too: make the files again after
one (`patches_check` and the routes read them). Left behind: assets/ (but for the
retranslation, the language list and the Q patches, which are the port's or
free to pass on), route_out/ (frames and recordings of the game), every
picture and sound (docs' screenshots too), CLAUDE.md,
NOTES_next_context.md, docs/machines.md, docs/old/.

The ROM map is the private tree's: when the disassembly changes, its
`tools/make_rom_map.sh DISASM ROM WORK` assembles it for the listing,
checks the output against the ROM byte for byte and writes the map; the
next sync brings it.

On the Windows desktop: run MSYS2's Python by its full path from Git Bash.
The sync reads the private clone's `user.name` with the git on the PATH,
and MSYS2's own git does not follow that clone's identity include (Git for
Windows's does).

## What is proved (2026-11-21, the Windows desktop)

* The ROM: 786,432 bytes, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`.
* The map comes from the disassembly's AS listing, and the disassembly
  assembles to exactly that ROM given two things (make_rom_map.sh does
  both):
  * `cpu 68020` in place of `cpu 68000` for the assembly. AS 1.42 Bld 306
    treats a 68000's addresses as 24-bit (`IsShortAdr` in code68k.c), so
    `btst #6, $FFFFF8` became a short address, and the sound driver's input
    code came out 160 bytes short. The change moves no line.
  * The disassembly's own linker, `AS/ps2p2bin.c`; the stock `p2bin` places
    the Z80 driver wrongly.
* The private tree's build 185, from the image alone (no disassembly
  anywhere it could reach): 1,107 of its 1,109 asset files the same as the
  old extractors made them. The two that changed are now the private
  tree's: `data/battle.json` (18 battle animation scripts' tails, past
  every byte the game's interpreter can reach; the old reader had joined
  other tables' bytes) and `data/flag_names.json` (two notes that quoted
  the disassembly's comments, which the game never reads). Its 172 routes
  pass with every route_out file the same, the Dark Force trial the same.
* `tools/setup.py` here: 1,076 of 1,076 files as proved (about 5 s); every
  one the same as the private tree's but the engine's own icon and the
  preload list, which leaves out the 32 Japanese files.
* In this repository after the sync: `make -j32 all headless route_probe
  patches_check` builds, and `make routes` passes 162 of 172. The 10 that
  fail all use the Japanese language (lang_ja_*, lang_menu, lang_switch_*),
  whose files only `setup.py --ja` makes.
* (Build 186: the first start.) The Windows package (`make_release.py`,
  the static `ps2.exe`, the same embeddable Python and Pillow) unzipped
  fresh, its game started from its folder with the image on the command
  line (as when it is dropped onto the exe), no `PS2_PYTHON` and no Python
  on the PATH: it found `..\python\pythonw.exe`, showed the steps (no
  console window), 1,076 of 1,076 files as proved, exit 0, then the game
  with 1,070 files. Started again: no window, the game. Another fresh copy
  through `setup.bat`, now the wrapper: 1,076 of 1,076. In the repository:
  `setup.py` 1,076 of 1,076; `make_expected.py` writes the same hashes;
  `make routes` 163 of 172 -- lang_menu passes now, the menu keeping
  JAPANESE shown while it is up though its files are not made, as the
  route expects; the 9 left need those files. `lang_check.py`: every part
  but the Japanese crawl (no files here), its new part with the private
  tree's frames. The leak check over the 23 files changed: the same three
  files and counts as at the last commit, nothing new.
* (2026-11-22, the private tree's build 189: the extractors in C.) After
  the sync: `setup.py` 1,076 of 1,076 files as proved (the assets did not
  change); `make -j32 all headless route_probe patches_check ps2_extract`
  with no warning; `make routes` 163 of 172, the same 9 Japanese routes
  failing as at 186. `tools/extract_c_check.py` here: 18 steps in C, their
  981 files the Python's (271 PNGs the same picture, 710 the same bytes),
  the whole extraction's 1,041 files the same. In the private tree the C
  compiled against glibc (GCC 13.3, Ubuntu) with no warning. The leak
  check over the 40 files new or changed: only docs/history.md, with the
  same 4 raw runs and 48 lines of text as the committed one.
* (2026-11-23, Q in the repository; the private tree's build 189a.) The
  static `ps2.exe` built as CI builds it, with `Q/`'s headers (the
  compile lines' -isystem are `Q/`'s), no warning, only Windows' own DLLs.
  Packaged as v0.1.0 (`make_release.py`, the embeddable Python 3.14.7 and
  Pillow 12.3.0, their SHA-256 checked): 25.7 MB. `make_release.py` had
  named a dotted version's zip wrong (`with_suffix` took `.0-windows` for
  a suffix: ps2-engine-v0.1.zip); fixed, as the tar.gz already was. The
  zip unpacked fresh, its game started from outside its folder with the
  image on the command line and nothing but Windows on the PATH: it found
  `..\python\pythonw.exe`, 1,076 of 1,076 files as proved, status 0, then
  the game (1,070 files, Direct3D 12). Started again: the game, no
  window. The leak check over the 150 files new or changed: only
  docs/history.md, as before.
* (2026-11-25, the private tree's build 192a: the whole extraction in C.)
  After the sync: `setup.py` 1,076 of 1,076 (the assets did not change);
  `make -j32 all headless route_probe patches_check ps2_extract` with no
  warning; `make routes` 163 of 172, the same 9 Japanese routes failing.
  `extract_c_check.py`: 21 steps, 1,041 files the Python's (273 PNGs the
  same picture, 768 the same bytes). `make_assets_c_check.py IMAGE`: 20
  runs, both the same, digests 1,091 of 1,095 (the 4 left unread as they
  should be). Synced at 192 first, that check stopped at once: it copied
  this tree's list of proved files into its Python games only, and the
  private tree has no list; 192a leaves it behind. Its JAPANESE part and
  `japanese_c_check.py` want the Japanese cartridge here (`--ja`): their
  `--stand-in` is built from the Japanese files, which this tree has not
  made, and exits 2 saying so. In a copy of the files to commit, `assets/`
  holding only the shipped files: `./ps2_extract assets` on the zipped
  image, 1,076 of 1,076 as proved. The leak check over the 36 files new
  or changed: docs/history.md (4 raw runs, 48 lines of text) and
  docs/languages.md (1 line), as in the committed ones.
* (2026-11-25, later, the private tree's build 193: the window runs the
  C; packages without Python.) After the sync: `./ps2_extract assets` on
  the zipped image, 1,076 of 1,076 as proved; `make -j32 all headless
  route_probe patches_check ps2_extract` with no warning; `make routes` 163
  of 172, the same 9 Japanese routes failing. `extract_c_check.py` PASS (21
  steps, 1,041 files) and `make_assets_c_check.py IMAGE` PASS (20 runs,
  digests 1,091 of 1,095). `make_expected.py` through `ps2_extract digest`
  wrote the list byte for byte as Pillow's digests had (1,076 files, 33 for
  JAPANESE), but for its reworded header. The Windows package built as CI
  builds it (static, only Windows' own DLLs), packed with no Python: 6.5 MB
  (25.7 MB with it). Unzipped fresh, its game started from another folder
  with the zipped image on its command line: the window and its steps,
  1,076 of 1,076 as proved, the files in the game's own folder and nothing
  in the folder it was started from, then the game (1,070 files, Direct3D
  12), about 1.7 s in all; started again, straight to the game. The leak
  check over the 27 files new or changed: docs/history.md (4 raw runs, 48
  lines) and docs/languages.md (1 line), as in the committed ones. In the
  private tree the window's code compiled on glibc against SDL3's headers;
  never linked or run on Linux or macOS.
* A clone of this commit checked out with git's CRLF conversion on (as on
  Windows): its text stays LF (`.gitattributes`), and its setup gives
  1,076 of 1,076. From that clone, the Windows package (`make_release.py`,
  a static `ps2.exe`: only Windows' own DLLs) through its `setup.bat`:
  1,076 of 1,076, 9 s.
* (2026-11-20, on the template version) The Windows package (a static `ps2.exe`,
  python.org's embeddable Python 3.14.7 with Pillow 12.3.0 from PyPI)
  through `setup.bat`: 1,076 of 1,076. That run first found 113 PNGs whose
  bytes differed (another zlib in PyPI's Pillow) with the same pictures;
  PNGs are checked by their picture since then. Its game, started outside
  its folder, found its folder, 1,070 asset files, Direct3D 12 with the
  DXIL shaders; `objdump -p` of the exe: only Windows' own DLLs.
* The leak check over the 572 files to commit (with the ROM, the private
  assets, the US and Japanese script):
  * no file the same as a game asset, except the shipped ones above;
  * ROM bytes: a few tables written as hex in the C source (smps.c,
    building.c, game.c, npc.c; fm_probe.cpp and q_patch_template.py, the
    instrument voices) and four short raw runs (docs/history.md,
    tools/to_srm.py, the retranslation's names.json);
  * the game's text: short lines in 93 files: `src/game/script_ids.h`'s
    comments, the routes' `expect text` lines, the docs' quotations;
  * the map and the new tools: nothing.
* No alias, email, machine name, account name, IP address or home path in
  the files to commit.

## Not yet run or seen

* Until 2026-11-24 the workflow was not valid YAML (an unquoted step name
  with ": " in it, `Build (static: ...)`), so runs #1-#4 failed without
  running a job. Check the file with a YAML parser before pushing a change
  to it. Runs #5 (tag v0.1.0) and #6 (main, 05d3077), as the owner read
  them: completed successfully, every job, macOS included -- so the port
  compiles and links on macOS (clang, universal), and release v0.1.0
  (Windows, Linux) is published. Nobody has run the macOS package yet,
  nor the Linux package (the owner's own Linux build works).
* The extraction on macOS: since the game links it (2026-11-25, later),
  CI compiles and links it with the game on all three: runs #8 and #9
  passed, macOS (clang, universal) included. Never run there. On Linux,
  `./ps2_extract assets` (both cartridges) and `make_assets_c_check.py`
  ran on 2026-12-16 (above). On the owner's Linux machine the game
  started with no files (`./ps2/ps2 /path/to/image.bin`, or the window's
  drop and dialog) is still to be seen.
* The packages without Python: the Windows one tried here (v0.2.0's own
  zip too); the Linux one (v0.2.0) and the macOS artifact never run.
  v0.2.0's Linux package, read here (2026-11-25): its SHA-256 is the
  release's, no Python in it, `ps2/ps2` the only file with exec bits (the
  repo's `.sh` files are 644 in git too). The binary needs only
  `libc.so.6`, `libm.so.6` and `ld-linux-x86-64.so.2`, but GLIBC_2.38
  (`readelf -V`; `readelf -W --dyn-syms` names `strlcpy`/`strlcat`,
  `fmod`/`fmodf` and the `__isoc23_strtol`/`sscanf` family): Ubuntu 23.10
  and later, Debian 13, Fedora 39 -- not Ubuntu 22.04, Mint 21 or Debian
  12. The README doesn't say so yet.
* The JAPANESE language through the game's window (through
  `./ps2_extract assets JP_IMAGE RETRANSLATION` on Linux, 2026-12-16:
  every file as proved).
* The packaged game played by a person: only its start-up log and the
  first-start window's pictures were read. Dropping the image on the
  window and the file dialog need a person.
* The first-start window on Linux and macOS (compiled on Linux against
  SDL3's headers only; never linked or run there).

## Next

1. The macOS package (run #9's artifact `ps2-engine-macos`, no Python),
   when the owner tries it on a Mac: if it plays, attach it to release
   v0.2.0 and add macOS to the release job (see the 2026-11-24 decision).
   And v0.2.0's Linux package on the owner's Linux machine: unpacked, the
   game started with the image on its command line and by the window.
2. (2026-11-24) Public, with release v0.1.0. The owner deleted run #1, the
   only public link to the replaced commit e4902a1; that commit (with the
   stripped `PSII_Disasm/`) still opens by its ID (checked: HTTP 200).
   Removing it for certain means GitHub Support, or deleting and
   recreating the repository (then push main and the tag again): the
   owner's call, offered and not taken up.
3. JAPANESE through the game's window, by a person (the 9 language
   routes and lang_check's Japanese crawl passed on 2026-12-16, with the
   files made by `./ps2_extract`).
4. The Linux floor (see "Not yet run or seen"): build the Linux job on
   `ubuntu-22.04` (glibc 2.35; GCC 11 there, so the C++ for Q has to
   build with it) and read the push's run before any tag; or keep 24.04
   and say glibc 2.38 in the README and the release notes. The owner's
   choice; hz-engine's Linux job is the same. (2026-11-25) Put off: the
   owner builds from source on Arch for now ("I'll build on arch for
   now"); the workflow stays on 24.04 until they pick.
5. Later: other revisions of the cartridge (refused by their SHA-1;
   supporting one means a map of its own).
6. (2026-12-22) Release v0.3.1 is out, on the sync at build 216 (4760193):
   Windows and Linux, with the first start that makes the pictures as one
   file. The tag's run (#17) passed Windows, Linux and the release job. The
   released Windows zip, downloaded and its SHA-256 checked, started fresh
   on this desktop with a zipped image: 8,290 of 8,290 files, no `.part`,
   the game up; 21 and 24 s with the machine at 87 to 94% from other work,
   2.7 s of it the program's own processor time, the pictures step 0.7 s.
   Its second start took 3.6 s. A first start on an idle machine has not
   been timed from the package. The Linux package was unpacked and its files
   compared with the tag's, not run.
   macOS: the runs of the syncs at builds 204, 207 and 214 (#11, #12, #13)
   passed it; in #14, #15, #16 and #18 its job was cancelled with no machine
   from GitHub, so those runs count as failed. The tag's run (#17, build 216)
   and #19 (the sync at build 218, 2026-12-25) passed it.
   The syncs at builds 217 and 218 change nothing a player sees. The one at
   219 does (a game folder that cannot be written): release v0.3.2, tagged
   on that sync (7e94f83) and published 2026-12-25 on the owner's word,
   Windows and Linux. Both packages were downloaded, their SHA-256 checked
   and their files compared with the tag's: the same. The Windows one, on
   this desktop with a zipped image: from a folder nobody may write, 8,162
   of 8,162 files in the user folder, none added to its own; from an
   ordinary one, beside the game, and a second start makes nothing. The
   Linux package was not run (it needs glibc 2.38, as before).
   v0.3.0's (build 215) README.txt and release notes say "about a second"
   for a first start of 9 to 14 s; v0.3.1's say "a few seconds".

## Open

* The engine's text is the private tree's text: anyone with both could
  tell they are the same work. The private repos' links are secret, which is
  what keeps them apart.
