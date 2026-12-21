# The art as the game draws it: the proposed format (build 139c, for the owner)

**Status: a proposal, partly approved (after build 139d: the folder layout
A and glow masks). Nothing under src/ or assets/ followed it until build
142: the portraits do now (`assets/art/portraits/`, order 2 below).** It is
written for the owner to look at and change before any code; the decisions
still open are his (the last section); his answers so far are the section
before it. Build 139b's handover (job B) and docs/palette_effects.md ("Full
colour", "Proposed order") are where it comes from.

The owner, after build 139a: every visual asset moves off "palette combined
with sprite chunks" to files that look like the thing in the game, which
the game reads -- "human hackable", no export step, no assembly-style
image parsing and palettizing. "World map stuff probably makes sense to
keep as one big sprite sheet, but not portraits or characters and
creatures." The same files serve **high-definition art for a parallel
game-play mode**: no palettes in HD, and no 8x8 pieces -- an HD sprite is a
whole painted frame.

## The principles

1. **A file is what you see.** A picture is a full-colour PNG (RGBA,
   transparent where nothing is drawn) of exactly what the screen shows
   for that thing -- a portrait as a portrait, a monster's frame as the
   monster in that pose. No palette, no tile sheet to assemble, no map of
   8x8 pieces. Open it in any editor, paint, save; the game shows it.
2. **The game reads the file a person edits.** There is no export: the
   extractor writes these files once from the ROM, the game loads them, a
   mod replaces them (mods/ takes the same paths, as for the music).
3. **Native pixels are the game's unit.** Every position, size and anchor
   is in Mega Drive pixels (320x224 a screen). Game logic never sees HD.
4. **Two art sets, one description.** (HD is a bonus: the game is
   complete with the native set alone.) The native set is 1x, exactly the
   ROM's pixels in their colours. The HD set has the same names in a
   parallel folder, each file drawn at a whole-number scale of its native
   size (4x by default) into the same native rectangle. Which set draws is
   a menu setting; a thing with no HD file falls back to its native picture
   scaled up, so HD can be painted a piece at a time.
5. **Timing stays where the game keeps it.** What makes a frame change --
   a monster's attack script with its hit and its overlays, a walk cycle,
   an event's steps -- is game logic and stays in the game's data
   (battle.json's scripts, the object code), which is JSON or C already.
   The art description says which picture is frame N and where it sits;
   it carries timing only for animations that are purely visual (the
   water's tiles, a glow cycle, the title's sparkle) and for HD
   in-betweens (below, "The owner's answers").
6. **Every kind is proved before its old path goes**: every route's
   frames drawn the new way equal the old way pixel for pixel; only then is
   that kind's tile + map + palette loader deleted (docs/palette_effects.md's
   proof, kind by kind).

## The files

Layout A, the owner's choice of the three put to him (B kept both sets in one
folder a thing, C a subfolder a set):

    assets/art/<kind>/<thing>/<thing>.json     the description (shared)
    assets/art/<kind>/<thing>/<frame>.png      native pictures, 1x
    assets/art_hd/<kind>/<thing>/<frame>.png   HD pictures, same names
    mods/art/... and mods/art_hd/...           a mod of either, by path

`<kind>` is `portraits`, `scenes`, `party`, `people`, `objects`,
`monsters`, `effects`, `battle_party`, `levels`, `windows`. Names are the
port's friendly names (asset_names.py), never ROM labels.

**The description**, one a thing:

```json
{
  "thing": "fire_ant",
  "kind": "monster",
  "size": [64, 56],
  "anchor": [32, 56],
  "frames": {
    "1": { "file": "idle_1.png", "anchor": [32, 56] },
    "2": { "file": "idle_2.png", "anchor": [31, 56] }
  },
  "overlays": { "attack": "fire_ant_attack", "technique": "fire_ant_spit" },
  "layer": "under_windows",
  "source": "Battle_AntArt, Battle_AntMap, the enemy's 15 colours (for checking)"
}
```

- `size`: the native rectangle every frame fits in; `anchor`: the point the
  game places (an enemy's feet, a sprite's origin as its mapping has it).
  A frame may give its own anchor where its picture is cut tighter.
- `frames`: keyed by the number the game's script uses, so the scripts in
  battle.json keep working unchanged.
- HD needs no entry: `art_hd/.../idle_1.png` at 256x224 is idle_1 at 4x.
  A file whose size is not a whole multiple of the native picture's is
  refused, naming it.
- `source`: written by the extractor, never read -- what the picture was
  made from, for checking against the ROM.
- (build 146) A frame's `slots`: its glow mask, `<frame>_slots.png` beside
  it, an indexed PNG of the same size whose index at a pixel is the
  palette entry (1-15, in the line the picture is drawn in) an effect
  writes there, 0 elsewhere; the extractor writes one only where an
  effect touches the picture (tools/extract_pictures.py, SLOTS). The
  grey ramp is only so it can be looked at; the index is what counts.
- (build 148) Transparent pixels are the ROM's colour 0, where a tile
  draws nothing and whatever is behind shows: most often the screen's
  black, but the battle's flashes (the backdrop's colour) show through the
  floor. (Build 148 said the stars show through the ending's pages: they
  are black there, their palette line cleared until the final days' page,
  build 149.) A viewer that paints transparency white
  (the Photos app, Paint) shows those pixels white where the game shows
  black; one that paints a checkerboard (GIMP, Krita, Paint.NET) shows
  them as what they are. They stay transparent: made opaque black they
  would hide what the game shows through them.
- (build 199) **The entry maps.** A sprite frame's `entries`,
  `<frame>_entries.png` beside it: an indexed PNG of the same size whose
  index at a pixel is the palette entry (1-15, in the line the frame is
  drawn in) the frame was drawn with there, 0 where it draws nothing --
  a slot map for every drawn pixel, made from the tiles by the
  extractor. With the description's `palette` (every sprite thing has
  one now; a frame made in another line's colours its own) it keeps the
  game's colour semantics with no tiles: a pixel shows its own colour
  while its line holds, at its entry, the colour it was made in, the
  line's colour otherwise, and an effect's glow where one lights the
  entry -- Herzog Zwei's rule for its pictures (its sessions 88-89),
  with the entry from the frame instead of the tile. Why a map and not
  the colour looked up in the palette: 56 of the 219 things' palettes
  give one colour to several entries (most often black; Mother Brain's
  line is all black as loaded, her lights all glow), so the colour does
  not say the entry. What it gives: a palette mod or an enemy's colours
  edited in battle.json recolour the frames as they did the tiles; a
  sprite drawn while its line holds other colours (a battle's first
  tick from the field, a mansion level's objects before its palette) is
  drawn exactly as the tiles were; the glow needs no tile. A modder who
  paints a pixel and wants it kept under any palette sets its entry 0.

## Each kind

**Portraits** (the shopkeepers, the party's faces, the Data Memory's
screen): one picture each, the portrait without its window frame (the
window system draws the frame). Today: a tile sheet, a window map and a
palette line.

**Cut-scene pictures** (the dreams, Lutz, Tyler, the ending's pages, the
title, the Sega logo): one picture a plane where the screen has two (plane
A over plane B), each its full drawn area -- the title as the title. A
picture another picture scrolls over stays two pictures.

**The party, townspeople and scene objects on the map**: a frame a facing
and step, whole (the party's walk is 4 facings x its steps). Their
movement and timing stay in the object code.

**Monsters** (126 enemies, drawn from 42 shapes in 123 colour sets):
**one picture set per enemy**, as decided after build 138 -- a Fire Ant
and an Armorant are two folders, so recolouring one never touches the
other. A frame is whatever the enemy's map draws for it, whole: the ROM
mixes plane A cells (most idle frames) and sprite pieces (most attack
frames) in one map set (docs/battle.md), and each becomes one picture.

*The overlays.* An enemy's attack or technique adds one or two pieces
beside its body -- the Locusta's arm reaching up, a claw, a bite, a spit,
a beam -- drawn from the enemy's own art and map. They are not the
party's weapon and technique effects (below); they belong to the enemy.
In the ROM each is a separate object (the enemy's overlay objects, $10
and $11, loc_3166 and loc_31BC): the attack script launches it, it takes
the enemy's art, map and place, and runs its own frame script beside the
body's. 183 of the enemies' attacks and techniques launch one (nearly
every enemy, counted from battle.json's scripts); no idle loop does. The
proposal keeps each overlay as **its own set of whole frames**, placed by
the game as now, rather than baking body and overlay together: the game
moves and times them as two objects, so two sets of pictures is what the
game already draws, and a body frame and an overlay frame can be painted
apart. (Nothing of the enemy boxes is above either: build 100b found the
body's cells and the overlays' pieces both draw over the boxes.) That is
the whole of "parts": no creature combines frames any other way, so no
creature needs a parts system with anchors.

*As built (build 197).* `assets/art/monsters/<enemy>/`, one folder for
each of the 126 enemies (the seven no formation places among them),
named as the port names them (`fire_ant`, `dark_force`,
`mother_brain`): `<enemy>_<n>.png` for every frame `n` of the enemy's
map, the number the frame scripts in battle.json use, so the body's
frames and the overlays' frames are each a picture of their own and
nothing is baked together (open item 2, as proposed). A frame is what
the map draws for it, whole -- a block of plane A cells or a set of
sprite pieces alike -- in the enemy's fifteen colours, cut to its own
drawn pixels: its own `size`, and its `anchor`, the pixel of the
object's place (where the game puts the enemy, or its overlay, beside
it). The description's `size` and `anchor` are the rectangle every
frame fits in, placed at its anchor, and the place in it. `palette` is
the line's sixteen colours the frames were made in (the enemy's
fifteen, entry 0 black); Mother Brain's frames that draw parts of her
in the next line (`$2000` in their pieces' words: the star field's
line, which her lights chase) give that line's colours as
`palette_next`. 2,535 frames, 2,661 files; `sprites.json`'s `monsters`
names each enemy's folder by its number. The game draws each enemy's
cells and pieces from the frame its map frame names, through the enemy
art's reveal mask (the dissolve in, game over's erase), while the line
it is drawn in holds the frame's colours -- else from the tiles, so an
edit to an enemy's colours in data/battle.json still recolours it.

**Effects** (weapons' and techniques' effects, the party's battle poses):
whole frames per object, as monsters.

*As built (build 198).* `assets/art/battle_party/<character>/`, one
folder for each of the eight (`rolf` ... `shir`): every frame of the
character's battle map (Map_RolfBattle and the rest, 7 or 8 frames),
`<character>_<n>.png`, over the character's battle art in its line of
the battle palette (lines 0 and 1 hold the party's colours), each frame
cut to its own pixels with its own `size` and `anchor` as a monster's.
Amy and Shir share their art, as Hugh and Kain do; each is a folder of
their own. `assets/art/effects/<thing>/`, one folder for each effect
map in each line it is drawn in: a weapon or technique names a map, an
art set (WeaponTechArtPtrs, put at tiles $400 and $480 for the action)
and a palette bit (line 0 or 1), and every art set that draws one map
draws it over the same tiles (the extractor checks it), so the map and
its line are what the screen shows -- 30 maps, 31 things: the Slasher's
attack is drawn in line 0 and, for the AC and Nei Slashers, line 1
(`slasher_attack_line_0`, `slasher_attack_line_1`). Each is named for
its map less `Map_` and a `Tech`, `Weapon` or `Wpn` in front (`foi`,
`zan_cast`, `shift_cast`, the one Res, Shift, Fanbi, Deban and Sak all
cast with), five by hand (`steel_bar`, `pulse_cannon`, `bowgun`,
`laco_sword`, `laser_sword`). 8 and 31 things, 477 frames (58 and
419), 516 files; `sprites.json`'s `battle_party` lists the
characters' folders by character, its `effects` each map's things (by
the map's key in data/battle.json). The game draws a character's or
an effect's pieces from the frame its map frame names while the line
they are drawn in holds the frame's colours -- else from the tiles, so
an edit to the battle palette still recolours them.

**World maps** (levels; the owner's "one big sprite sheet"):
- *Native*: a full-colour **block sheet** per tileset and colour set (the
  24 pairs; a block is 32x32, 4x4 of the ROM's tiles, every flip and
  palette line already applied), and the Tiled maps over it as today
  (gid = block + 1), so a level is edited in Tiled with its real colours.
  A block's **high-priority** pixels -- the ones that draw over the party,
  like the overhead pipes -- go in a second sheet beside it,
  `<sheet>_over.png`, so "what is in front" is painted, not flagged.
- *HD*: the ROM builds every level from its blocks, the same 32x32 blocks
  repeated over and over; an HD block sheet keeps that look (every tree the
  same tree). **A painted level** is the other way: the level's plane B and
  plane A each one big picture at the HD scale (Motavia's overworld at 4x
  is 12,288 x 8,192), drawn freely like an illustration of the map -- no
  repeats, no grid -- with its `_over` picture beside it. "Painted" means
  only that: drawn whole rather than assembled from blocks; nothing to do
  with saturation or glow. The build cuts it into GPU-sized chunks and the
  artist never sees a block; the native Tiled map still drives collision,
  doors and encounters, so the painting must keep walls where the map has
  them. Each map patch (a dam drained, a road opened, a door unlocked) is a
  painted overlay picture for its rectangle. A level with no painting
  draws from HD block sheets, and with none of those, the native sheet
  scaled.
- *What the native sheets are drawn from* (build 203's survey, before
  the extractor). The 24 pairs are 24 palettes, each used with one
  tileset alone, so a pair is named by its palette (`level_guaron`,
  `level_motavia_towns`). A sheet is the blocks drawn from the tile pool
  the game has while the level shows: the tileset's art at tile 0; the
  mist at $181-$197 on tilesets 1, 3 and 6 (build 141b); Noah's stars at
  $F1-$F6 from NoahGroundF on (build 203, which found the port had never
  placed them); and a tile animation's frame at its tile -- Motavia's sea
  at tiles 1-8, two frames, and the underwater passage's at $10E-$11D,
  three, the latter drawn by tileset 3's block 100, which only that
  level's map uses. Every tile a block of any level's map names is then
  one the game places. The colours as loaded: PalettePtrs 2 in lines 0
  and 1, the level's palette in 2 and 3, and on tilesets 1, 3 and 6 line
  1's entry 7 made $ECA (the mist's). The blocks draw in lines 2 and 3,
  and in line 1 for the mist alone. Priority is a cell's, and blocks mix
  the two (36 of motavia_dungeons' 129 blocks, 27 of the towns' 134,
  none of dezolis_skure's), so `_over` takes the high cells' pixels. The
  layout proposed for the extractor is NOTES' ("Next", step 4).
- *As built (build 205), the extractor.* `assets/art/levels/<thing>/`,
  one folder for each of the 24 level palettes, named after the palette
  less `level_` (`motavia_outside`, `dezolis_skure`, `guaron`, `noah`),
  kind `level`; `levels.json` beside them names each level's thing by
  the level's number. A sheet is every block of the tileset, 16 across
  in the layout of the old `assets/levels/blocks_<tileset>.png`, so a
  Tiled map's gid is still the block + 1: `<thing>.png` the low cells'
  pixels and `<thing>_over.png` the high cells', both RGBA, transparent
  where nothing is drawn, and `<thing>_entries.png` each pixel's palette
  line * 16 + entry (0 where nothing is drawn; the two pictures never
  overlap), whose PNG palette is the 64 colours -- so the entry map is
  also the whole sheet in the pair's colours, the view a Tiled map's
  tileset image could name. The description gives the tileset, the
  sheet's `size`, `block` (32 x 32), `blocks` and `across`, the
  `levels` drawn in it, the `frames`, and `palette`, the 64 colours as
  the level loads them (lines 0-1 PalettePtrs 2, the mist's $ECA in line
  1 entry 7 on its level types, lines 2-3 the level's): a pixel shows its
  own colour while its line holds the colour it was made in at its
  entry, as the sprites' frames do. One frame, keyed "1" as a one-frame
  scene's, except where the level has a tile animation: Motavia's sea
  (`motavia_outside_0`, `_1`) and the underwater passage's
  (`underwater_passage_0` to `_2`), a sheet each animation frame keyed
  by its number in assets/data/level_anims.json. Motavia's frame 0 is
  the tileset's own art at tiles 1-8: the screen shows it before the
  first step too. Blocks 69 and 70 of tileset 6 (Noah's stars) and 100
  of tileset 3 (the passage's animated tiles) draw nothing in the other
  pairs of their tileset, whose levels never draw them (the extractor
  says so; a block a level draws naming a tile the pool lacks is a
  problem). 27 sheets, 81 PNGs (each sheet's two pictures and its entry
  map) and 24 descriptions, 106 files with the index, 1.3 MB. Held to the tiles: every pixel's entry is the old block
  render's index but in the cells drawn from the mist, the stars and the
  animations, and those are the game's own sheets' (level_mist.png,
  level_noah_stars.png, anim_*.png), each pixel's colour its entry's,
  each in the low or the over picture by its cell's priority (docs/
  history.md, Build 205). The game does not read them yet.
- *As built (build 206), the planes drawn from the sheets, the tiles
  still the reference.* core/level.c's level_draw_plane, where every
  level cell is made, gives each its block and its place in it (video.h's
  Cell: `from_block`, `block`, `block_cell`; a u16 block, no new limit),
  and whoever draws the level's planes names the frame's sheet (Video's
  `level_sheet`: art.h's `art_level_sheet(level, frame)`, the frame 1 or,
  on Motavia and in the passage, the tile animation's frame last placed;
  cleared each frame with the pictures). The compositor (video.c's
  `sheet_pixel`) takes such a cell's pixel from the sheet at the block's
  corner plus the cell's place -- the sheet has the flips and lines --
  from `_over` for a high cell and the low picture else: its colour the
  sprites' rule with the entry from `_entries.png` (the glow where lit;
  the line's colour where the line does not hold the colour the sheet
  was made in there, so a palette mod still recolours a level; else the
  sheet's own), and its index the tile's, as the sprites' frames were
  drawn in builds 195-200. The game over's erase is the cells' reveal
  mask (Video's `level_hidden`). Every other cell on a level's planes --
  the windows' text and frames, a scene's picture -- is drawn from its
  tile as before. The colour check holds every sheet pixel to its tile
  (docs/harness.md, "(build 206)"): on every route, 7.2 billion pixels
  from 25 of the 27 sheets, 0 differ. It found the port a field late
  with the tile animation (docs/game.md, "Tile animation"), fixed in the
  same build. Two sheets no route draws yet, `blue_dam` and
  `yellow_dam` (no route goes into those dams); the committed check that
  draws every block of every sheet, as build 200's
  sprite_things_check, is the next build's.
- *Every block drawn (build 207).* tools/level_sheets_check.py, as
  build 200's sprite_things_check was for the sprites: a route for each
  of the 24 things, on a level of it loaded as the game loads it, whose
  level screen shows the tileset's blocks laid out as the sheet is
  (route_probe's `blocks`, game_debug_blocks: core/level.c's
  `level_draw_blocks` on plane A, nobody drawn), each view held through
  every state of the level's palette animation and every frame of its
  tile animation, under the colour check. Every one of the 27 sheets had
  every block on screen whole (3,083 blocks), 0 frames differ, its
  routes' colour hashes in the proofs (docs/harness.md, "(build 207)").
  With the routes' 7.2 billion pixels, every block of every sheet is
  now held to its tiles, the blue and yellow dams' included, and the
  loader can go out.

**Windows and the font**: a full-colour sheet of the window parts
(corners, edges, fill, cursor, icons) and a font sheet with a JSON giving
each character's cell; native and HD alike. The window system keeps
drawing windows from the parts; text stays text.

## Colour effects in place of palette effects

From docs/palette_effects.md, kind by kind:
- **Fades and flashes** (the black and white fades in the ROM's channel
  order, the damage floor, a hit's red): colour maths on the finished
  frame, the same formulas, native and HD alike.
- **The backdrop**: the frame's own colour.
- **Colour cycling** (Mother Brain's lights, the dungeons' and towns'
  cycles, the water, the Sega logo's sweep, the credits' fade, Tyler's
  monitor, Gaira's panel). In the ROM the picture is drawn once and the
  effect rewrites a few palette entries every few frames; every pixel drawn
  with those entries changes colour. With no palette there are two ways:
  - **A glow mask**: a second picture beside the art, the same size, whose
    pixels say "this pixel takes cycle colour 5" (or nothing). The effect
    still runs every frame exactly as the ROM's does -- it steps its
    counter and sets, say, Mother Brain's 22 cycle colours -- and the
    drawing step paints each masked pixel in its colour's current value.
    On the GPU path that drawing step is a few lines in the shader (the
    mask a texture, the 22 colours a small table updated each frame); on
    the CPU path it is the same lookup in the compose. So it is both: a
    per-frame effect that drives the colours, and a shader (or compose)
    pass that applies them. The extractor makes the mask from the ROM's
    picture, so native is exact by construction; an HD painter paints an
    HD mask beside the HD picture. In HDR the masked pixels can be lifted
    above paper white, which is where Mother Brain's lights and the Nei
    Sword's flash would glow.
  - **An animation**: the picture repainted once per cycle step. Plain to
    edit (each step is just a picture), but heavy where the cycles
    combine: Mother Brain's chase, glow and rainbow run at different
    rates, so her picture would need a frame for every combination.
  The proposal is glow masks, native and HD, with animations allowed for a
  thing where an artist prefers frames.

## The order, once this is approved

1. The renderer's colour layer (docs/palette_effects.md's step 2): every
   frame composed as colour beside the index plane, every route drawn both
   ways and equal; the palette path still shown. (Done in build 140.)
2. Portraits and cut-scene pictures -- the first check **one portrait
   shown native and HD** -- then the rest of them; proved, their old
   loader deleted. (Build 142: the portraits extracted as pictures,
   `assets/art/portraits/`, and drawn from them -- a picture bound to the
   tiles it was made from, its colours shown, the tiles' indices kept as
   the reference -- proved equal to the tiles on every route. Build 145:
   a route draws every one of the 27 pictures, the twelve 142 left
   undrawn among them. The HD check waits for the owner's HD art
   (answer 5 below), so the old loader goes out first: build 146.
   Build 146: the library graph a picture too, and the first glow masks
   -- "slots" in a frame, `<thing>_slots.png`, an indexed PNG whose index
   is the palette entry an effect writes at that pixel: the radar's
   DANGER (Gaira's control panel) and the graph's hidden lines (its
   overlay). Build 146a: the loader out -- no portrait art to VRAM, no
   portrait palette loaded (Lutz's, not a picture yet, stays); the
   palette path takes a picture's pixels from the colour plane, and a
   route shot with a picture is RGB. Every route's frames the same
   colours as 146's but one made to open Rolf's window where the game
   never does. Build 147: the first cut-scene picture, Lutz
   (`assets/art/scenes/lutz/`: LutzPortraitTileInd drawn whole, "at" its
   cell in the table), bound over the table's cells, his art and palette
   no longer loaded. Build 148: the scenes nothing but fades touches --
   the roof's flight's planet (one picture by where the ship goes), Nei's
   face after Neifirst in each case's palette and her closed eyes, the
   battle floor, the ending's six pages and its last picture -- the same
   way. Build 149: the colour cycles, each with its glow mask -- the SEGA
   logo (its sweep), the ending's star field (the credits' fade) and
   Tyler's monitor, the first thing of several frames (`"frames"` keyed
   "0"-"4" as the game numbers them, `tyler_monitor_<n>.png` each with its
   `_slots.png`). The logo's art and palette are no longer loaded; the
   star field's art stays for the ending's UFO, a sprite from the same
   sheet, and the monitor's for the dissolve that brings it and Tyler in,
   which waits for the reveal mask. Build 150: the dream's waking, the
   last picture only fades touch -- its line's own fade in, line 3 alone
   -- its art and palette no longer loaded. The tables left all change
   their tiles pixel by pixel, for the reveal mask. Build 151: the reveal
   mask -- a dissolve as the set of a tile's 64 places it has put in or
   taken out, the same in every tile of its range, so a picture is drawn
   through it (the compositor's, with no file: the order is
   `assets/tables/dissolve_order.json`); the dream's fight and Tyler's
   "Help!!!" through it, their art no longer loaded. An HD picture would
   take the mask a native pixel to its block. Build 152: Tyler's portrait,
   and the monitor, through the dissolve that brings them in; their art
   stays for the monitor's explosion, a sprite from the same tiles. Build
   154: the title -- plane A one picture (the figures and the logo), bound
   once a dissolve's tile range, each with its own mask; plane B and game
   over's background pictures too; their art no longer loaded. Build 155:
   the stars behind Mother Brain, with the chase's slot map, through the
   enemy art's mask (the battle's dissolve in, game over's erase); her art
   stays for her figure. Every nametable picture is a picture now. Build
   156: the sheets of the art the pictures replaced leave the tree; the
   extractors read it from the disassembly (tools/disasm_art.py).)
3. The party, townspeople, objects; monsters and their overlays; effects.
   (Build 195, the first part: the sprites the map draws in the field's
   two lines (PALETTE_FIELD_COMMON) -- the party's eight characters, the
   Gaira ring, the twelve kinds of townspeople, the two chests and the
   fourteen scene objects in those lines -- a picture a frame,
   `assets/art/{party,people,objects}/<thing>/`, indexed by
   `assets/art/sprites.json`. Each sprite names its frame (Sprite's
   `art`, `art_x`, `art_y`): no picture is bound over tile numbers. The
   compositor takes the colour from the frame and the index from the
   tile, the tiles still the reference; the colour check holds every
   sprite pixel to them. Herzog Zwei's session 89 did the same for its
   units. Build 196, the second part: the scene objects in lines 2 and
   3, whose colours are the level's or a scene's palette's -- the
   doors, the pump, the Esper mansion's machines and its shut door, the
   monitor's explosion, the spaceship, the ending's UFO -- a picture set
   a colour set: one thing for each palette the object is drawn under
   (the openable door six, the destroyable door two), named after the
   palette where there are several; 17 things. Each description gives
   the sixteen colours of the line its frames were made in (`palette`),
   and a sprite shows the thing whose colours its line holds
   (art_object_frame), or its tiles where none does, so a palette mod
   still recolours them. Build 197, the battle's first part: the
   monsters, a picture set an enemy, a picture a frame of its map (the
   body's and the overlays' frames alike, each its own picture: "Each
   kind", Monsters, as built), drawn cell by cell where a frame is a
   block of plane A (a cell names its frame: video.h's VideoCellArt) and
   piece by piece where it is sprites, loaded the first time a battle
   shows the enemy. Build 198, the battle's rest: the party's battle
   poses, a picture set a character, and the weapons' and techniques'
   effects, a picture set an effect map in each line it is drawn in
   ("Each kind", Effects, as built), drawn piece by piece as the
   monsters' sprites are, each loaded the first time a battle shows
   it. Build 199, the loader out's first half: every sprite frame's
   entry map ("The files", the entry maps) and every thing's `palette`;
   a sprite always drawn from its frame, through its entry map in the
   line's colours where its line holds others (until 199 such a sprite
   was drawn from its tiles); the colour check holds every entry map to
   the tiles under it on every tick the screen is not covered. Build
   200: every thing the game can show drawn by a committed check, while
   the tiles are still the reference -- tools/sprite_things_check.py's
   routes (a battle for each formation of a cover of the placed enemies,
   every weapon's and technique's way of drawing its effect, the four
   doors and Hugh's walk no route shows) with the routes' own: 211 of the
   219 things, 0 frames differ; the 8 left the game never shows (seven
   enemies no formation places, a young man no town places). Build
   201, the loader out: the sprite art no longer placed in the tile pool
   (the field's art lists, the walk, the battle's enemies, poses and
   effects, the spaceship, Tyler's ship, the ending's UFO); a sprite with
   a frame is drawn from it alone, its index from its entry map (line *
   16 + entry), its pixels marked a frame's as the pictures' are; a
   sprite with none is not drawn. Every route's colour hash and every
   sprite_things_check route's the same as build 200's. The 8 things the
   game never shows keep the extractor alone as their tiles' record. The
   sprites' sheets in assets/tiles (CharWalkArt, the battle poses',
   `sprite_*`, the ships', the UFO's) are read by nothing in the game
   now -- the extractors take the art from the cartridge by the
   disassembly's names, as since build 185 -- and stay until a build
   takes them out, as build 156 took the portraits'. The tile pool keeps
   the map's art, the font, the copyright line, the mist, the tile
   animations and the credits' letters: steps 4 and 5.)
4. World maps. (Build 203: the survey of what the sheets are drawn from
   -- "Each kind", World maps -- which found Noah's star field never
   placed by the port, and placed it. Build 205: the extractor -- the 24
   block sheets, `assets/art/levels/<thing>/`, "Each kind", World maps,
   as built -- held to the tiles; the game does not draw from them yet.
   Build 206: the planes drawn from them, the tiles still the reference
   -- each level cell names its block and place, the compositor takes
   its colour from the level's sheet and its index from the tile, and
   the colour check holds every sheet pixel to its tile; it found the
   port's tile animation a field late, fixed in the same build. Build
   207: the committed check that draws every block of every sheet under
   the colour check, tools/level_sheets_check.py: 27 of 27 sheets, 0
   differ. Next, the loader out.)
5. Windows and the font.

Each step a build of its own, with the proof above and the owner's look at
stills (or a short video) of what changed. The native steps wait on no
one. Only each step's HD check waits for his HD art (answer 5 below). In
his words: the high-res assets "NEVER halted the engine sprites to
pictures" (2026-12-14).

## The owner's answers so far (after build 139b)

1. **HD is a bonus feature.** The native set is the game; HD is an
   optional set laid over it, a file at a time. 4x stays the default
   scale, any whole scale allowed per file; nothing in the game depends on
   HD existing.
2. **Timing can be finer in HD.** The game's timing (a script's steps, the
   hit, the sounds) stays the native one. An HD frame may be split into
   **in-betweens**: the HD description lists, for a native frame, several
   HD pictures with their ticks, adding up to the native frame's time, so
   an HD attack can move more smoothly and still land its hit on the same
   tick:

   ```json
   "frames": {
     "3": { "file": "attack_3.png",
            "hd_inbetweens": [ { "file": "attack_3a.png", "ticks": 2 },
                               { "file": "attack_3b.png", "ticks": 2 } ] }
   }
   ```

   A native step lasts two to eight ticks (a sixtieth of a second each), so
   one to seven in-betweens fit at the tick. Finer than a tick (smoothing
   on a 120 Hz screen) would mean blending between pictures at display
   rate; possible later, not proposed now.
3. **The folder layout is A** (after build 139d: "the asset files paths
   sound good to me"): `assets/art/<kind>/<thing>/` holds `<thing>.json`
   and the native pictures, `assets/art_hd/<kind>/<thing>/` the HD
   pictures under the same names; one description a thing.
4. **Glow masks** for colour cycling (after build 139d: "we can try glow"),
   native and HD; animations still allowed for a thing an artist prefers
   to paint in frames.
5. **No HD stand-ins** (after build 144: "Not ready I don't have assets"):
   the HD check waits until there is painted HD art. An upscale made to
   stand in for it (NOTES' plan after 142) is not the check.
6. **HD is drawn without the CRT model, and in HDR** (after build 144:
   "HD really shouldn't need any CRT since it can have native pixel
   resolution, it would be nice to introduce HDR elements when the actual
   art is available"): an HD frame goes to the display at its own
   resolution, with no scanlines, mask or phosphor model, and in HDR where
   the display has it -- the glow masks' pixels above paper white, as
   "Colour effects" above has it. Today the HDR encode (HDR10 or scRGB,
   WHITE and PEAK) is the CRT chain's last stage (CrtSettings; crt_hdr_why
   allows no HDR without the chain), so HD will need that stage on its
   own.

## Open for the owner

(Answered after build 139d and moved above: the folder layout, A; glow
masks.)

1. **Painted HD levels** (above: a level drawn whole as one big HD
   picture, collision still from the native map) as the HD target, with
   HD block sheets as the fallback -- or HD block sheets only. Needed by
   step 4 (world maps).
2. **Overlays as their own frame sets** (proposed), not baked into the
   enemy's frames. Needed by step 3 (monsters), which goes ahead with
   the proposal until he says otherwise. (Build 197 built it so: an
   overlay's frames are pictures of their own in the enemy's folder,
   numbered as its map numbers them, beside the body's.)
3. **The extractor's `source` notes** in each description (what the
   picture was made from, never read) -- keep or leave out.
