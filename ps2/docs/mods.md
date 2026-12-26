# The mods folder (builds 138b, 138c)

The owner, after build 138a: the notes -- and the game's files generally --
should be changeable by people without the source code. Since build 125 the
packaged game (`make dist`) carries every file it reads inside itself and
read nothing beside it, so a player could change nothing. Build 138b gave
the packaged game a mods folder; (138c, the owner: "why would it just be in
the distro?") every build has one now -- the game built in the tree too,
whose own files are its `assets/`. Only the probe and the tools never read
it, so the routes and the harness are as before.

## What a player sees

Every start says where the folder is and how many mods are in use
(`mods: mods, 1 in use`), then names each. On its first start the
packaged game writes:

    mods/README.txt          how to use the folder
    mods/originals/...       the files the game carries under assets/ but
                             its pictures, as it carries them: music/,
                             palettes/, nametables/, winart/, levels/,
                             data/, script/, lang/, tables/ (855 files)
    mods/originals/pack_id.txt

(build 218) The pictures, `assets/art/`, are 7,334 files more, which took
Windows most of that start's 5 to 6 seconds (0.6 without them). They are
written when asked for: `ps2 --originals`, from a terminal, writes every
file the game carries, the pictures to `mods/originals/art/`, and ends.

The game never reads `originals/`. It writes it again only when the game
itself changes (pack_id.txt, a hash of the program's pack, as COMPUTER
PLAYS's harness folder has had since build 125) -- the pictures too then,
where an earlier program's are there (218) -- and it touches nothing else
under `mods/`.

To change a file, copy it from `originals/` to the same place under
`mods/` and edit the copy:

    mods/originals/music/songs/phantasy.txt  ->  mods/music/songs/phantasy.txt

At the next start the game reads the copy in place of its own and says so
on its console (`mods: mods/music/songs/phantasy.txt in place of the
game's own`). Deleting the copy undoes it. A file that is not one the game
carries is ignored.

A game built in the tree writes only `mods/README.txt` (when it is
missing): its own files are `assets/` beside it, so a mod is a file copied
from `assets/music/songs/phantasy.txt` to `mods/music/songs/phantasy.txt`.
`mods/` is in .gitignore and left out of `make dist`'s source.zip.

(build 216) A game that made its files from the player's cartridge
(docs/first_start.md) is the same, but its pictures, `assets/art/`, are one
file, `assets/art.pack`. To have them as files to copy, run the game once
from a terminal as

    ps2 --originals

It writes the 7,334 of them to `mods/originals/art/`, says so and ends; the
game never reads them there. A mod is then what it always was: the copy at
the same place under `mods/`, read in place of the pack's.

The packaged game run from the tree's top (`dist/ps2-linux/ps2` from
`ps2/`) finds the tree's `assets/` there and stays, so its mods folder is
the tree's `mods/`, as its saves are the tree's `saves/` (home.c,
build 123); run from its own folder it uses `dist/ps2-linux/mods/`. `make
dist` empties `dist/<name>/`, a mods folder there included.

Where the folder is: `mods` beside the game when that folder can be
written, else beside the saves in the user's own data folder
(`%LOCALAPPDATA%\PhantasyStarII\mods` on Windows; `$XDG_DATA_HOME`, or
`~/.local/share`, then `phantasy-star-ii/mods`), the saves' rule
(home.c). `PS2_MODS` names another. (build 219) Such a game's own files are
in the data folder too, under `made/`, when it made them from a cartridge
(docs/first_start.md, "A game folder that cannot be written"): that is where
the `assets/` to copy from is, not a place for mods.

## A song's two files (build 139b)

Since build 139b a song is in two files: its tracker file,
`music/songs/<song>.trk` (docs/audio.md, "The tracker format"), and the
stream text in its song file, `music/songs/<file>.txt`. Where both are
there the game reads the tracker. The first of these found is read:

1. the song's `.trk` in the mods folder,
2. its song file in the mods folder,
3. the game's own `.trk`,
4. the game's own song file.

The second is there so a stream text mod (`phantasy.txt` copied into
`mods/` and edited, as above) is not hidden behind the game's `.trk`. A
`.trk` copied in beside it wins over it. The two songs of a pair file
(`pleasure_and_exciting_town.txt`) each go by their own `.trk`: with the
pair file as a mod and no `.trk` mod, both come from the mod.

## Chords of up to 16 notes (build 184)

A chord can be as big as a tracker cell: up to 16 notes (`chord 16`, or a
cell of 16 notes), on any channel, in a song or an effect. The Mega Drive's
chip has five music channels besides the drums, and the game's own chords
of three borrow two of them (FM4 and FM5, which its songs leave free); a
bigger chord's notes take the music channels the song leaves free after
the chord's own, then voices of the port's own: extra chips on the chip
synth (six notes each), extra voices on Q. So a song can keep its melody
and bass and still play a chord of six. They are made at start-up for the
music read, only as many as the mods' chords need, and the game's own
music needs none: it sounds as it always has. A 17th note is refused, as
any mistake in the song text is:

    songtext: assets/music/songs/phantasy.trk:136: more than 16 notes in a cell

docs/audio.md, "Chords past the chip", says how; until build 184 a chord
past the free channels played its notes on the effects' channels, and past
the sixth part on whatever the driver's memory held.

## The map's sprites as pictures (build 195)

The party, the townspeople, the chests and the scene objects on the map
are pictures since build 195, a picture a frame, as the screen shows
them (docs/asset_format.md, step 3):

    art/party/<character>/<character>_<n>.png     n 0-11: up, down, left,
                                                  right, three steps each
    art/people/<kind>/<kind>_<n>.png              a townsperson's frames
    art/objects/<thing>/<thing>_<n>.png           a chest (2 and 3: its
                                                  other look), Darum, the
                                                  scooter, the Gaira ring
    art/<kind>/<thing>/<thing>.json               the frames, their size
                                                  and the anchor
    art/sprites.json                              which thing is whose

Paint a frame and copy it to the same place under `mods/`: the game shows
the thing as painted, its shape too, inside the rectangles of the pieces
the game puts it on the screen with (a character's frame is one 16x32
piece; a chest's or a scooter's several). Until the tiles go
(asset_format.md's order) the palette path (`PS2_DRAW=palette`) and the
checks still draw the tiles, and the colour check counts a painted
pixel as one that differs. Every frame of a thing is the same size, its
`anchor` the pixel on the thing's place on the map (a character's feet).
A frame whose PNG is not the description's size is refused, and the
thing's folder set aside, as for any picture.

(build 196) The scene objects drawn in the level's or a scene's colours
-- the doors, the pump, the Esper mansion's machines and its shut door,
the explosion in Tyler's monitor, the spaceship, the ending's UFO -- are
pictures too, one thing for each palette the object is drawn under.
Where there are several, each folder is named after its palette (the
level's name less `level_`), and `sprites.json` lists them all for the
object:

    art/objects/openable_door_tubes/        the Tubes' locked door; the
    art/objects/openable_door_yellow_dam/   dams' and the Control
    ...                                     Tower's beside it
    art/objects/destroyable_door_shure_nido/
    art/objects/pump/                       one palette: no suffix

Their descriptions have a `palette`: the sixteen colours (`#rrggbb`) of
the line the frames were made in. A sprite shows the frames of the thing
whose colours its line holds (entries 1 to 15) and, with none, is drawn
from its tiles. So a door painted in `openable_door_tubes` shows in the
Tubes and nowhere else, and a level's palette edited in `mods/palettes/`
(whose colours then match no thing's) still recolours its doors: they
are drawn from their tiles, in the edited colours. A `palette` that is
not sixteen such colours is refused, and the thing's folder set aside.

(build 197) The monsters too, a folder an enemy, a picture a frame of
its map -- the frame scripts' numbers in `data/battle.json`, the
overlays' frames (the Locusta's arm, a claw, a spit) each a picture
beside the body's:

    art/monsters/<enemy>/<enemy>_<n>.png       frame n, cut to what it
                                               draws
    art/monsters/<enemy>/<enemy>.json          each frame's size and
                                               anchor (the enemy's
                                               place), the colours

A frame may be any size of its own (its `size` in the description says
which, and a PNG that is not it is refused, the enemy's folder set
aside); its `anchor` is the pixel the game puts on the enemy's place.
Painted inside the rectangles of the cells and pieces the game draws the
frame with, it shows as painted. The colours are the enemy's fifteen
(`palette`): an enemy whose colours are edited in `mods/data/battle.json`
matches none of its frames and is drawn from its tiles, in the edited
colours, as before 197. An enemy's pictures are read the first time a
battle shows it.

(build 198) The party's battle poses and the weapons' and techniques'
effects the same way, each frame cut to what it draws:

    art/battle_party/<character>/<character>_<n>.png
                                               frame n of the character's
                                               battle map (its standing,
                                               raised arm, attacks)
    art/effects/<effect>/<effect>_<n>.png      frame n of an effect's map
                                               (a sword's swing, Foi's
                                               fire, a shot's flight)

An effect is a map in one palette line, named after it (`foi`,
`zan_cast`, `zan_attack`, `knife`, `pulse_cannon`); every weapon or
technique that draws the map shows its frames, so painting `shift_cast`
repaints what Res, Shift, Fanbi, Deban and Sak all cast with. The
Slasher's attack is two, `slasher_attack_line_0` and
`slasher_attack_line_1` (the AC and Nei Slashers'). The colours are
the battle palette's lines 0 and 1 (`palettes/battle.png`): edited
there, no frame matches and the party and the effects are drawn from
their tiles in the edited colours. Each is read the first time a battle
shows it.

(build 199) Every sprite frame has an entry map beside it, and a thing
with frames is drawn from them always, never from its tiles:

    art/<kind>/<thing>/<thing>_<n>_entries.png  frame n's entry map

An indexed PNG of the frame's size (grey so it can be looked at; the
index is what counts): at each pixel the palette entry, 1 to 15, the
frame was drawn with there, 0 where it draws nothing. Every thing's
description has its `palette` now (the field's things too: the colours
of the line they were made in; the Gaira ring's line-1 frames give their
own). A pixel shows its own colour while the line it is drawn in holds,
at the pixel's entry, the colour the frame was made in there; otherwise
the line's colour; and where an effect lights its entry (Mother Brain's
lights), the effect's. So:

* a painted frame shows as painted while its line holds the game's own
  colours -- with the game's own palettes, always but on a tick or two
  the screen is covered (a battle's first tick from the field);
* a palette edited in `mods/palettes/`, or an enemy's colours in
  `mods/data/battle.json`, recolours each pixel whose entry it changed,
  painted or not, as it recoloured the tiles; set a pixel's entry to 0 in
  the entry map and it keeps its own colour under any palette (and no
  effect lights it);
* a frame painted a new shape wants its entry map painted to match: each
  new pixel the entry it should follow, or 0.

An entry map that is not the frame's size, or holds an index past 15,
is refused and the thing's folder set aside, as a frame of the wrong
size is. A frame with no `entries` took each pixel's entry from the
tile under it while the tiles were still drawn; (build 201) since the
loader went (docs/asset_format.md's step 3) there are no tiles under a
sprite -- the frame alone says where it draws, its entry map each
pixel's entry -- and a frame with no `entries` shows its own colours
always, as if its every pixel were entry 0 (no palette recolours it, no
effect lights it). tools/mods_check.py's `door_no_entries`: the Tubes'
door's description with its `entries` taken out, under the Tubes'
palette inverted, keeps the door's own colours where
`door_palette_edited` shows it in the inverted ones.

## The world maps as pictures (build 206)

The levels' planes are drawn from block sheets since build 206
(docs/asset_format.md, "World maps"), one folder for each level palette:

    art/levels/<thing>/<thing>.png            the blocks' low pixels
    art/levels/<thing>/<thing>_over.png       the pixels that draw over
                                              the party (the overhead
                                              pipes)
    art/levels/<thing>/<thing>_entries.png    each pixel's palette line
                                              * 16 + entry, 0 where
                                              nothing is drawn
    art/levels/<thing>/<thing>.json           the size, the blocks, the
                                              64 colours it was made in
    art/levels/levels.json                    which thing is each level's

A sheet is every block of the level's tileset, 32 x 32 pixels each, 16
to a row: block `n` is at column `n % 16`, row `n / 16` -- the block a
Tiled map's gid `n + 1` names (`assets/levels/*.tmx`), so a sheet and a
map are edited side by side. Motavia's two sheets (`motavia_outside_0`
and `_1`) are the sea's two frames, and the underwater passage's three
its water's; every other is one (`<thing>.png`). Paint a block and copy
the sheet to the same place under `mods/`: every level of that palette
draws the block as painted, inside the block's cells (a block's 16 cells
draw whatever the map's block names there). A pixel keeps to the low or
the over picture its cell is in: a high cell's pixels are drawn from
`_over`, a low one's from the low picture. (build 208) The sheet alone
draws the level: where its pictures are transparent nothing is drawn,
and its entry map gives each pixel's palette entry. The palette path
(`PS2_DRAW=palette`) draws the entry map through the palette, so it
shows a painted sheet in its entries' colours, not the paint; the colour
check counts a painted pixel as one that differs (it is for the game's
own files). Until 208 the tiles drew beneath the sheet and gave every
pixel its entry. The tiles (`tiles/tileset_*.png`, `level_mist.png`,
`level_noah_stars.png`, `anim_*.png`) are not read by the game any more,
nor in the game's files since build 217:
a mod of them changes nothing -- paint the sheet.

The colours follow the sprites' rule (build 199, above): a pixel shows
its own colour while the line it is in holds, at its entry, the colour
the sheet was made in there (the description's `palette`, the four
lines as the level loads them), the line's colour otherwise, and the
effect's where a palette animation lights its entry (a town's lamps,
Noah's glow). So a level palette edited in `mods/palettes/` recolours
every pixel whose entry it changed, painted or not, as it recoloured the
tiles; and an entry of 0 in the entry map keeps the pixel's own colour
under any palette. A sheet whose pictures or entry map are not the
description's `size`, an entry map holding an index past 63, a
`palette` that is not 64 colours or a `block` that is not 32 x 32 is
refused, and the thing's folder set aside. tools/mods_check.py:
`level_sheet_png_size` (Motavia's sheet the wrong size: the crawl as
with no mods), `level_sheet_painted` (Motavia's two pictures inverted:
the crawl drawn from them) and `palette_edited` (Motavia's palette
inverted: the crawl the same as the palette's way draws it); (build 217)
`old_tile_sheets` (a mod's tile sheets from before, Motavia's, its sea's and
the windows', none of them a PNG: not read, so nothing refused, and the
crawl as with no mods).

## The windows' font as a picture (build 211)

The windows' cells -- their frames, fills, letters, digits, icons and
marks -- and the four sprites made of the same parts (the menus' lamp,
the "more" triangle, the name entry's blinking cell and its destination
mark) are drawn from the font's sheet since build 211
(docs/asset_format.md, "Windows and the font"):

    art/windows/font/font.png                 the 192 parts, 16 to a row
    art/windows/font/font_entries.png         each pixel's palette entry
                                              (0-15), 0 where nothing is
                                              drawn
    art/windows/font/font.json                the size, the parts' names,
                                              the 16 colours it was made
                                              in, the entry cleared

Part `n` is the 8 x 8 cell at column `n % 16`, row `n / 16`, the number
the window maps (`assets/winart/*.tmx`) and the text name it by --
`font.json`'s `names` say what each is ("A", "frame_top_left", "fill",
"attack_icon_0" ...). Paint a part and copy the sheet to the same place
under `mods/`: every window draws it so. The colours follow the sprites'
rule, as the level sheets' do: a pixel shows its own colour while palette
line 0 holds, at its entry, the colour the sheet was made in there (the
field's line 0), the line's otherwise -- so in battle, whose line 0 has
another grey at entry 6, the font's greys there are the battle's, as
they always were, and a palette edited in `mods/palettes/` recolours the
windows. On the game over and the ending the font is placed with its
fill's entry (`cleared_entry`, 11) drawn as nothing, so the text sits on
the picture with no box; a pixel painted in that entry is not drawn
there either. (build 213) A language's text (RETRANSLATED, JAPANESE) sits
on the painted parts too -- until 213 its paper was the stock font's --
and its ink stays the window's text colour, palette line 0's entry 1: the
face's PNG (`lang/<language>/font.png`) says where the ink is, not its
colour.

`art/windows/credits_letters/` is the same for the ending's 26 credits
capitals (part 0 "A"), drawn in line 0, and in line 1 for a lower-case
letter, whose entry 1 the ending makes $A44: paint a letter once and the
credits show it in both. The title's copyright line and PUSH START BUTTON
are a sprite thing of their own, `art/objects/title_text/` (frames 0 and
1, a picture and an entry map each, made in line 1 of the title's
palette), as the map's things are (above).

(build 214) The sheets are all there is: the tiles they were made from
(`tiles/FontsIconsArt.png`, `EndingCreditsLettersArt.png`,
`title_copyright_art.png`) are not read, and a mod of them changes
nothing. The Escape menu is drawn from the font's sheet as well, so a
painted font reaches it. The palette path (`PS2_DRAW=palette`) draws the
entry map through the live palette, so a painted sheet is seen only in
the colour plane, the one the game shows, and the colour check counts
every painted pixel as one that differs (it is for the game's own files).
A sheet whose picture or
entry map is not the description's `size`, an entry map holding an index
past 15, a `cell` that is not 8 x 8, an `across` and `cells` that do not
fit the size, a `palette` that is not 16 colours or a `cleared_entry`
that is not an entry 1-15 is refused, the thing's folder set aside and
the game's own read.
tools/mods_check.py, in a battle with its party windows on screen:
`font_png_size` (the font's picture the wrong size: the battle as with no
mods) and `font_painted` (the font inverted: the windows drawn from it,
the sound the same); `battle_palette_edited` now draws the windows in the
edited colours too, the same as the palette's way. (build 214)
`font_painted_in_his_language` and
`font_painted_in_the_menu` (the font inverted under RETRANSLATED's text
and in the Escape menu: no pixel of the stock fill left),
`credits_letters_png_size`, `title_text_png_size` and `title_text_painted`.

## When a mod is refused

The music is guarded: if the song text refuses a mod (a word it does not
know, a note out of range, a label given twice or missing -- songtext.c's
refusals, each naming the file and line), the game says so, sets aside
every mod under `music/`, and plays its own music:

    songtext: assets/music/songs/phantasy.txt:16: instrument: no instrument is named 'phantasy_mud' (fm_instruments.json)
    mods: mods/music/songs/phantasy.txt set aside
    mods: the music above was refused (its assets/ path is the mods folder's); the game's own played instead

The drums the same, under `music/drums`. (build 139b) A tracker file the
same, refused in tracker.py's words:

    songtext: assets/music/songs/phantasy.trk:136: fm1 lasts 13 ticks here; with tick 2 a length is a multiple of 2 up to 254
    mods: mods/music/songs/phantasy.trk set aside
    mods: the music above was refused (its assets/ path is the mods folder's); the game's own played instead

(build 157d) **Every other kind is guarded too**, a file at a time: a
picture, a map, a JSON file, a script or the credits that its loader
refuses is set aside, and the loader reads the game's own in its place:

    png: assets/lang/retranslation/font.png is not a PNG
    mods: mods/lang/retranslation/font.png set aside
    mods: it was refused (above); the game's own assets/lang/retranslation/font.png is read in its place

What counts as refused is what the loader itself turns down. The formats:
a PNG it cannot read (png_load_indexed, png_load_rgba), a Tiled map
(tmx_load), a JSON file that does not parse (json_parse_file). Then each
loader's own rules about a file that reads: a language's face not whole
tiles (tileset_load), a colour ramp with a pixel past its palette and a dissolve
order not 64 places of 0-7 (table.c), a nametable cell flipped
diagonally or in no tileset (nametable_load), a window map cell flipped,
empty or past its tileset (winmap_load), a script with no entries
(script_load), the credits' refusals (credits_load), a level map without
its planes (level_load: the map and its backdrop planes' maps), and a
picture whose description, picture and slot map do not agree
(picture_load_frame: the whole thing's folder is set aside, those three
being one). A mod that reads but means something odd -- a price of
`"ten"`, a JSON field missing that its loader has a default for -- is not
refused: the game plays what it says, as before. `tools/mods_check.py`
(in proof.sh) runs the headless game with one broken file of each kind
and holds it to the game with none: the same WAV and last frame, the mod
named as set aside. Until 157d most of these stopped the game at its
start (exit 1, the loader's message alone).

## How it is built

* **assetfs.c**: `assetfs_set_mods(dir)` before the first read. (138c)
  Each asset path is looked for under the mods folder the first time it is
  asked for (`mod_find`), and the answer kept. Every way the game reads a
  file asks it: the cache (`store`, the tree's preload and late reads;
  `store_packed`, the pack's) and `assetfs_pack_find`, the reader the song
  text, the instruments, the drums, the tables, nametables and window maps
  ask before they read the disk themselves -- in a tree build too, where
  it gives a mod or nothing. `assetfs_pack_entry` still gives the pack's
  own (the originals and COMPUTER PLAYS's harness are written from it).
  `assetfs_mods_drop(prefix)` sets a loader's mods aside, putting the
  game's own bytes back in the cache (the pack's, or the file under
  assets/). `assetfs_mods_count` and `assetfs_mods_path` for the report.
  (157d) `assetfs_mod_refused(path)`: the loaders' retry -- true when the
  refused bytes were a mod's, now set aside; `assetfs_mods_refused_under`
  for a picture's folder.
* **home.c**: `home_mods` (the folder, by the saves' rule, the user-folder
  part now one function both use) and `home_write_originals` (with no
  pack, README.txt alone; (218) with one, all but the pictures).
  `home_write_pictures` is `--originals`.
* **main.c**: the folder set before the preload, in every build; after it
  the originals (or README) written, the folder and count said, each mod
  named.
* **audio.c**: `audio_load_music` builds the image again without the
  music's mods when the song text refused one; the drums likewise. (139b)
  It hands the song text `assetfs_is_mod` (`songtext_set_mod_test`), which
  says whether a path is a mod's (`mod_find`), for the choice between a
  song's `.trk` and its song file.
* The probe (route_probe, the routes, play.py, the trials) and the tools
  never call `assetfs_set_mods`, so nothing here runs in them.
* (138c) tools/make_pack.py packs without `shaders/` when the tree has
  none (said; the packed game then draws without the CRT chain) instead of
  stopping: a complete tree travels without it.

## Checked (build 138b)

From an empty folder holding only the packed headless game
(`make dist_headless`): the first start wrote 938 files and pack_id.txt,
and its attract WAV (2400 frames) was byte for byte the tree build's
(97141d6d...); a second start wrote nothing. `phantasy.txt` copied to
`mods/music/songs/` with two `C6` notes made `C3`: the mod named at start,
the WAV different (the title theme's notes moved). The same file with an
instrument name misspelt: the refusal by file and line, the mod set aside,
the WAV the original's byte for byte. `level_motavia_outside.png` and
`title_screen.png` with their colours inverted in `mods/palettes/`: both
named, the last frame different.

(138c) The game built in the tree, in a copy with a `mods/` folder: no
mods -- `mods: mods, 0 in use`, README.txt written, the attract WAV
97141d6d... as before; phantasy.txt from assets/ into mods/ with the two
C6 made C3 -- named, the WAV 1e15a626..., the packaged game's with the same
mod; the misspelt instrument -- set aside, the WAV the original's. The
packaged game again from an empty folder, the same three.

(build 168, 139b's code made again) The headless game in a copy of the
tree, the attract WAV (2400 frames), a song's two files: no mods,
97141d6d...; a phantasy.txt mod (the first note an octave down) read over
the game's phantasy.trk, 6a4341fc... -- the same as the same edit made in a
phantasy.trk mod, 6a4341fc...; the phantasy.txt mod with an unedited
phantasy.trk mod beside it, the `.trk` read, 97141d6d...; a phantasy.trk mod
with a length off the tick, refused as above, set aside, 97141d6d...; the
copy's own phantasy.trk broken the same way, the refusal said and no
music.
