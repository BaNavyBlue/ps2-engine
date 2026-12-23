#!/usr/bin/env python3
"""(build 142) The pictures: the art as the game draws it
(docs/asset_format.md) -- for now the portraits, LoadPortraits' (ps2.asm:
11969) and Rolf's (BuildingScreen's), one full-colour picture each,
from what the other extractors wrote out of the ROM -- each portrait's
tile sheet (assets/tiles/<name>_portrait.png), its palette line
(PalettePtrs, assets/palettes) and its window's map (assets/winart, the
WindowArtLayoutPtrs entry). Run after them (`make extract` does).
(build 156) The art itself is read from the disassembly (disasm_art.py:
the tiles the sheet would hold), not from assets/tiles -- the portraits'
and the scenes' sheets are not kept there any more. (build 185) From the
cartridge image, by the disassembly's names for the art (tools/rommap.py):

    python3 tools/extract_pictures.py ROM --assets assets -o assets/art


A portrait window is the font's frame round an interior of the portrait's
tiles; the picture is that interior -- every cell the map draws from the
portrait's sheet, in the window's palette line (2: base $C400), pixel 0
transparent -- "the portrait without its window frame".

Writes, under the output folder (assets/art):
  portraits/<thing>/<thing>.json   the description
  portraits/<thing>/<thing>.png    the native picture, RGBA
  portraits/<thing>/<thing>_slots.png
                                   (build 146) where an effect recolours
                                   the picture: its slot map (SLOTS below)
  portraits/portraits.json         portrait window number -> thing, and
                                   (146) the library graph's thing

(build 146) The library graph is a picture too: LibrGraphPortArt through
its own window (WinID_LibraryGraphPortrait, WinArt_LibraryGraphPortrait,
base $A400 like Rolf's: line 1, the art at $4A0) in Pal_GraphPortrait
(PalettePtrs $2B), as BuildingScreen's library case loads it (loc_8304).

(build 147) And the cut-scene pictures (asset_format.md, "Cut-scene
pictures"), one a nametable (assets/nametables, extract_nametables.py):
the table drawn whole -- each cell its tile from its tileset's sheet, in
that tileset's palette line, flipped as the cell says, pixel 0
transparent -- in the palettes the game loads for that screen (SCENES),
cut to the cells that draw something. Writes
  scenes/<thing>/<thing>.json      the description; "at" is the cell of
                                   the table its top left is in
  scenes/<thing>/<thing>.png       the native picture, RGBA

(builds 195-197) The sprites, a picture a frame: the map's party, people
and objects, then the monsters (asset_format.md, "Each kind"), listed in
sprites.json. (build 198) And the battle's rest, each frame of a map
drawn over the art the game puts under it and cut to its own size and
anchor (draw_map_thing, as the monsters'):
  battle_party/<character>/        the character's battle map over its
                                   battle art at the party position's
                                   tile, in its line of the battle palette
  effects/<thing>/                 an effect map in one palette line, over
                                   every art set a weapon or technique
                                   draws it with (all alike, or a problem)
sprites.json's "battle_party" lists the eight by character, its
"effects" each map's things by the map's key in data/battle.json.

(build 199) Every sprite frame has its entry map beside it,
<thing>_<n>_entries.png (the frame's "entries"): an indexed PNG of the
frame's size whose index at a pixel is the palette entry (1-15, in the
line the frame is drawn in) the tile draws there, 0 where nothing is
drawn; a grey ramp so it can be looked at, as the slot maps. And every
sprite thing gives the sixteen colours it was made in ("palette"), a
frame made in another line's colours its own (the Gaira ring's line-1
frames). The game shows a pixel's own colour while its line holds the
colour it was made in at its entry, the line's colour otherwise, and an
effect's where one lights its entry (docs/asset_format.md, "The entry
maps").

(build 205) The world maps' block sheets (asset_format.md, "World maps"),
a thing a level palette -- 24, each palette used with one tileset alone --
named after the palette less "level_" (level_pictures says how each is
drawn):
  levels/<thing>/<thing>.json      the description: the tileset, the
                                   sheet's size, the blocks and how many
                                   across, the levels drawn in it, the
                                   frames, the 64 colours
  levels/<thing>/<thing>.png       every block of the tileset, 16 across,
                                   the low cells' pixels, RGBA
  levels/<thing>/<thing>_over.png  the high cells' pixels (what draws over
                                   the party), RGBA
  levels/<thing>/<thing>_entries.png
                                   each pixel's palette line * 16 + entry,
                                   0 where nothing is drawn; its PNG
                                   palette the 64 colours
  levels/levels.json               level index -> thing
A thing whose level has a tile animation has the three a frame of it,
<thing>_<n>*.png, keyed by the frame's number (motavia_outside, the sea;
underwater_passage).

(build 210) The windows and the font (asset_format.md, "Windows and the
font"), the art the windows and three other things draw from (windows_
pictures says how each is drawn):
  windows/font/font.json           the description: the sheet's size, the
                                   cells and how many across, a name for
                                   each cell, the lines it is drawn in, the
                                   entry the game over and the ending
                                   clear, the 16 colours
  windows/font/font.png            FontsIconsArt, a cell a part, 16 across,
                                   a part's cell its number, RGBA
  windows/font/font_entries.png    each pixel's palette entry, 0 where
                                   nothing is drawn; its PNG palette the
                                   16 colours
  windows/credits_letters/         the same for the ending's 26 capitals
  objects/title_text/              the title's text object, a sprite thing
                                   as step 3's: frame 0 the copyright line,
                                   frame 1 PUSH START BUTTON
"""

import argparse
import json
import re
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from disasm_art import DisasmArt  # noqa: E402
from ps2png import cram_to_rgb  # noqa: E402

PORTRAIT_LINE = 2          # WIN_BASE_PORTRAIT $C400: line 2

# Portrait numbers whose window the game never opens, so no picture: the
# table pairs them with art and a window all the same, and drawn they come
# out scrambled.
#   $19 (25), CentralTowerOutside2 -- the tower art in its second palette
#        through the teleport employee's window map; nothing sets
#        portrait_index to $19 and no door names it.
#   $1C (28), CentralTowerOutside3 -- the tower art through the battle's
#        empty-spots box (WinArt_BattleEmptySpots); loc_CC26 sets $1C for
#        Tyler's spaceship, whose case in BuildingScreen (loc_8326) skips
#        the portrait window (addq.w #1, (event_routine).w): the art and
#        palette load, no window shows them.
#   $1D (29), CentralTowerOutside3_Copy -- the same; set nowhere.
# And $1A (26), LibraryGraph: set nowhere either; the library loads the
# graph itself, at Rolf's $4A0 (BuildingScreen, the LibrGraphPortArt load),
# and shows it through Rolf's window -- its picture comes with his.
NEVER_SHOWN = {0x19, 0x1A, 0x1C, 0x1D}

# Window 0 is Rolf's, not LoadPortraits': BuildingScreen (ps2.asm:11876)
# decompresses RolfPortraitArt to VRAM $9400 -- tile $4A0, byte $A0 past the
# windows' $400 -- and loads Pal_RolfPortrait (PalettePtrs $11) on line 1,
# in every building but the library, the roof, Tyler's spaceship and the
# Esper mansion. His window (WinID_RolfPortrait, base $A400) draws it. In
# the library the same VRAM holds LibrGraphPortArt and its own palette
# ($2B), shown through WinID_RolfPortrait2 -- that picture changes colour
# with the overlay (a glow mask's job) and comes later.
BUILDING_PORTRAITS = {
    0: {"art": "rolf_portrait", "palette": 0x11, "name": "Rolf",
        "line": 1, "art_byte": 0xA0},
}

# (build 146) The library graph: not a portrait window, so not in
# portrait_windows.json; WinID_LibraryGraphPortrait ($55) draws it.
LIBRARY_GRAPH = {"art": "graph_portrait", "palette": 0x2B,
                 "name": "LibraryGraph", "line": 1, "art_byte": 0xA0,
                 "window": "WinArt_LibraryGraphPortrait",
                 "thing": "library_graph"}

# (build 146) Slot maps: the palette entries (1-15, in the picture's line)
# an effect writes while the picture is shown, so the compositor still
# knows which of its pixels take the effect's colour once there are no
# tiles behind it (docs/asset_format.md, "Colour effects": the glow mask).
# A slot map is an indexed PNG the size of the picture, a pixel's index
# its entry where the effect writes it, 0 elsewhere.
#   radar          Gaira's control panel cycles line 2 entry 5 (loc_66F6,
#                  ps2.asm:9527, through loc_6790's four colours;
#                  game.c's building_palette_cycle).
#   library_graph  loc_C4B2's PaletteLoad2 $32 (ps2.asm:18022) writes all
#                  of line 1 under the graph: its hidden lines appear.
#   (build 149) The cut-scene pictures' colour cycles:
#   sega_logo      PaletteCycle (ps2.asm:9226) slides CyclingPal_SegaLogo
#                  through line 0 entries 2-12, the sweep; entry 1 stays.
#   ending_stars   loc_6AE0, the credits' fade: line 3 entries 9-12, from
#                  black to the ramp's first row (ending_credits_fade.png).
#   tyler_monitor  loc_66F6 from event_routine $A: line 3 entries 12-15
#                  through loc_6798's four rows.
#   (build 155) mother_brain_stars  Her chase (loc_67FE): one of line 3's
#                  entries 8-15 lit at a time, every fourth frame.
SLOTS = {"radar": set([5]), "library_graph": set(range(1, 16)),
         "sega_logo": set(range(2, 13)), "ending_stars": set(range(9, 13)),
         "tyler_monitor": set(range(12, 16)),
         "mother_brain_stars": set(range(8, 16))}

# (build 147) The cut-scene pictures: the nametable each is drawn from, and
# the PalettePtrs entry the game loads into each palette line it uses.
#   lutz  The Esper mansion (BuildingScreen's loc_8364, ps2.asm:11914):
#         LutzPortraitArt at VRAM $0020, LutzPortraitTileInd 30x14 into
#         plane A at $C10A (column 5, row 2), PaletteLoad1 $3B
#         (Pal_LutzPortrait) for line 3.
#   (build 148) The pictures nothing but the screen's fades touches:
#   flight_planet_to_dezolis, flight_planet_to_motavia
#         The roof's flight (loc_C58A): loc_716BA 6x6 into plane B at row
#         7, column 22, loc_71362 at tile 1; PaletteLoad1 $39 when the
#         destination is DezolisSkure, $3A otherwise, for line 3.
#   nei_*  The two pictures after Neifirst (loc_7E02 cases 1 and 2,
#         ps2.asm:11498-11536): loc_AED00 at tile 1, NeiDeathTileInd 28x14
#         at plane A row 2, column 6, in PalettePtrs $35 (case 1) or $36
#         (case 2, which adds NeiBodyTileInd 6x4 at row 9, column 17).
#   battle_floor  BattleFloorTileInd at plane B row 12, tile $781, in
#         line 0 of the battle's palette ($2F, all four lines).
#   ending_*  The epilogue's six pages (loc_7932's pictures through
#         loc_7914, line 2 in PalettePtrs $44-$49, one a page) and the last
#         picture, wiped in band by band in PalettePtrs $4A.
#   (build 149) The colour cycles (their slot maps: SLOTS):
#   sega_logo  SegaScreen: SegaLogoArt at tile 0, SegaLogoTileInd 12x4
#         into plane A at column 14, row 12, Pal_Sega (PalettePtrs 0).
#   ending_stars  The ending's plane B, EndingStarfieldTileInd 40x28 at
#         tile $480, line 3: cleared, so black, until the PaletteLoad1 $4B
#         (lines 2-3) after loc_634E's fade to white, before the final
#         days' page (ps2.asm:10939).
#   tyler_monitor  Tyler's spaceship (loc_CD50, loc_CDDE):
#         TylerSpcshp_MonitorTileInd's five 15x12 frames ($168 bytes
#         apart), one at a time into plane A at column 19, row 3, in
#         PalettePtrs $2A (lines 2-3); frames keyed by loc_CDDE's number.
#   (build 150) The last of the fades-only group, missed in 148:
#   dream_waking  The dream's second picture, Rolf waking (loc_D59C,
#         ps2.asm:19577): DreamWakingTileInd 28x14 into plane A at $C10C
#         (column 6, row 2), loc_6FF22 at tile 1, PaletteLoad1 $30 for
#         line 3 into the fade target and loc_61F4 fading line 3 alone in.
#   (build 151) Dissolved in and out (the reveal mask, VideoPicture's
#   `hidden`), in line 3 of the title's palette (Pal_TitleScr, PalettePtrs
#   1, all four lines), which IntroScreen and Tyler's spaceship
#   (loc_8326) both load:
#   dream_battle  The dream's fight (loc_D534, ps2.asm:19549; Tyler's
#         event_routine 3): loc_70A32 28x14 into plane A at column 6, row
#         2, loc_6D7BA at tile 1, loc_6BBE in and loc_6C54 out on $FA tiles.
#   dream_help  Tyler's second picture, "Help!!!": loc_70D42 28x14 in the
#         same place over loc_6F040, in and out on $96 tiles.
#   (build 152) tyler_portrait  Tyler's spaceship's last view (event_routine
#         7, loc_CD50): TylerPortraitTileInd 13x12 into plane A at column 6,
#         row 3, in line 2 of PalettePtrs $2A (lines 2-3; the monitor's
#         frames are its line 3), dissolved in on $B4 tiles with the monitor
#         from TylerSpaceshipArt at tile 1.
#   (build 154) The title screen (TitleScreen, ps2.asm:10632), both planes
#   in Pal_TitleScr (PalettePtrs 1):
#   title  TitleScrPlaneATileInd 40x28 in plane A: the figures
#         (TitleScrWomenArt, tile $E1, line 2) and the logo
#         (TitScrPhantasyStarLogoArt, tile $200, line 2), one picture,
#         each dissolved in by FadeArtTiles on its own range (287 tiles,
#         then 256) -- the game binds the picture once a range.
#   title_background  TitleScrBGTileInd 40x28 in plane B, TitleScrBGArt at
#         tile 1, line 1: only the screen's fades.
#   gameover_background  GameOverScreen's plane B (ps2.asm:12255):
#         loc_6C5DA (GameOverBGTileInd, build 153) over the same art and
#         palette -- the title's background two rows up, two rows of its
#         own below; only fades.
#   (build 155) mother_brain_stars  The star field behind Mother Brain
#         (BattleScreen, ps2.asm:12088): loc_AE8A0 40x14 into plane B from
#         row 0, over her art at tile 1, in line 3 of the battle's $2F
#         (her one group's colours go to line 2); dissolved in with all
#         the enemy art (FadeArtTiles on $200 tiles from 0), the chase
#         along entries 8-15 (SLOTS).
SCENES = {
    "lutz": {"nametable": "LutzPortraitTileInd", "palettes": {3: 0x3B}},
    "flight_planet_to_dezolis": {"nametable": "SpaceshipPlanetTileInd",
                                 "palettes": {3: 0x39}},
    "flight_planet_to_motavia": {"nametable": "SpaceshipPlanetTileInd",
                                 "palettes": {3: 0x3A}},
    "nei_face": {"nametable": "NeiDeathTileInd", "palettes": {1: 0x35}},
    "nei_face_starry": {"nametable": "NeiDeathTileInd",
                        "palettes": {1: 0x36}},
    "nei_eyes_closed": {"nametable": "NeiBodyTileInd",
                        "palettes": {1: 0x36}},
    "battle_floor": {"nametable": "BattleFloorTileInd",
                     "palettes": {0: 0x2F}},
    "ending_rudo": {"nametable": "EndingPage1PortraitTileInd",
                    "palettes": {2: 0x44}},
    "ending_amy": {"nametable": "EndingPage2PortraitTileInd",
                   "palettes": {2: 0x45}},
    "ending_kain": {"nametable": "EndingPage3PortraitTileInd",
                    "palettes": {2: 0x46}},
    "ending_shir": {"nametable": "EndingPage4PortraitTileInd",
                    "palettes": {2: 0x47}},
    "ending_hugh": {"nametable": "EndingPage5PortraitTileInd",
                    "palettes": {2: 0x48}},
    "ending_anna": {"nametable": "EndingPage6PortraitTileInd",
                    "palettes": {2: 0x49}},
    "ending_rolf": {"nametable": "EndingLastPictureTileInd",
                    "palettes": {2: 0x4A}},
    "sega_logo": {"nametable": "SegaLogoTileInd", "palettes": {0: 0x00}},
    "ending_stars": {"nametable": "EndingStarfieldTileInd",
                     "palettes": {3: 0x4B}},
    "tyler_monitor": {"nametable": "TylerSpcshp_MonitorTileInd",
                      "palettes": {3: 0x2A}, "rows": 12,
                      "frames": {str(n): n * 12 for n in range(5)}},
    "dream_waking": {"nametable": "DreamWakingTileInd",
                     "palettes": {3: 0x30}},
    "dream_battle": {"nametable": "DreamBattleTileInd",
                     "palettes": {3: 0x01}},
    "dream_help": {"nametable": "DreamHelpTileInd",
                   "palettes": {3: 0x01}},
    "tyler_portrait": {"nametable": "TylerPortraitTileInd",
                       "palettes": {2: 0x2A}},
    "title": {"nametable": "TitleScrPlaneATileInd", "palettes": {2: 0x01}},
    "title_background": {"nametable": "TitleScrBGTileInd",
                         "palettes": {1: 0x01}},
    "gameover_background": {"nametable": "GameOverBGTileInd",
                            "palettes": {1: 0x01}},
    "mother_brain_stars": {"nametable": "MotherBrainMachineTileInd",
                           "palettes": {3: 0x2F}},
}


def tmx_layer(path):
    """The tmx's tilesets (firstgid, byte_base) and its one layer's gids."""
    text = Path(path).read_text()
    sets = []
    for m in re.finditer(r'<tileset firstgid="(\d+)"(.*?)</tileset>', text,
                         re.S):
        base = re.search(r'name="byte_base" type="int" value="(-?\d+)"',
                         m.group(2))
        sets.append((int(m.group(1)), int(base.group(1)) if base else 0))
    sets.sort()
    w = int(re.search(r'<layer[^>]* width="(\d+)"', text).group(1))
    h = int(re.search(r'<layer[^>]* height="(\d+)"', text).group(1))
    csv = re.search(r'<data encoding="csv">(.*?)</data>', text, re.S).group(1)
    gids = [int(v) for v in csv.replace("\n", "").split(",") if v.strip()]
    return sets, w, h, gids


def palette_line(asset_dir, index, ptrs):
    """PalettePtrs entry `index`'s 16 colours, as its PNG holds them."""
    entry = next(e for e in ptrs if e["index"] == index)
    im = Image.open(asset_dir / "palettes" / entry["file"])
    pal = im.getpalette()[:16 * 3]
    return [tuple(pal[i * 3:i * 3 + 3]) for i in range(16)], entry


def write_json(path, obj):
    """JSON as the tree keeps it: two-space indents, LF line ends on any
    system (build 146: Windows's write_text wrote CRLF)."""
    path.write_text(json.dumps(obj, indent=2) + "\n", newline="\n")


def make_picture(a, da, out, win_art, p, ptrs, made, problems,
                 thing=None):
    """One picture: window `win_art`'s interior cells drawn from `p`'s art
    in `p`'s palette line. Returns its thing, or None. Windows that draw
    the same art the same way share one (`made`, picture -> thing)."""
    art_byte = p.get("art_byte", 0)
    line = p.get("line", PORTRAIT_LINE)
    sheet = p["art"]
    sets, w, h, gids = tmx_layer(a / "winart" / (win_art + ".tmx"))
    tiles = da.tiles(sheet)
    count = len(tiles)
    colours, pentry = palette_line(a, p["palette"], ptrs)

    def byte_of(gid):
        """The window map's byte for a cell: what loc_980A adds to the
        base, whichever tileset the .tmx shows it with."""
        first, base = max(t for t in sets if t[0] <= gid)
        return gid - first + base

    # The interior: rows 1 .. h-2 (rows 0 and h-1 are the frame's top
    # and bottom, the font's), every column, drawn from base $C400:
    # tile $400 + byte, the portrait's art for a byte inside it.
    cells = [(r, c) for r in range(1, h - 1) for c in range(w)
             if 0 <= byte_of(gids[r * w + c]) - art_byte < count]
    if not cells:
        problems.append(f"{win_art}: no cell from {sheet}")
        return None
    r0 = min(r for r, _ in cells)
    r1 = max(r for r, _ in cells)
    c0 = min(c for _, c in cells)
    c1 = max(c for _, c in cells)
    pw, ph = (c1 - c0 + 1) * 8, (r1 - r0 + 1) * 8
    im = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
    entries = Image.new("P", (pw, ph), 0)
    px = im.load()
    ex = entries.load()
    for r, c in cells:
        t = tiles[byte_of(gids[r * w + c]) - art_byte]
        for y in range(8):
            for x in range(8):
                i = t[y][x]
                if i != 0:
                    px[(c - c0) * 8 + x, (r - r0) * 8 + y] = \
                        colours[i] + (255,)
                    ex[(c - c0) * 8 + x, (r - r0) * 8 + y] = i
    # A thing a picture: windows that draw the same art the same way
    # share one (the four Dezolians); the same art in another window
    # arrangement is a thing of its own, named for its portrait.
    if thing is None:
        thing = sheet[:-len("_portrait")] if sheet.endswith("_portrait") \
            else sheet
    key = im.tobytes() + bytes(f"{pw}x{ph}", "ascii")
    if key in made:
        return made[key]
    if thing in made.values():
        thing = re.sub(r"(?<!^)(?=[A-Z])", "_", p["name"]).lower()
        thing = re.sub(r"_+", "_", thing)
    made[key] = thing
    d = out / "portraits" / thing
    d.mkdir(parents=True, exist_ok=True)
    im.save(d / (thing + ".png"), optimize=True)
    frame = {"file": thing + ".png"}
    slots = SLOTS.get(thing)
    if slots:
        # (build 146) The entries the effect writes, 0 elsewhere; a grey
        # ramp so the map can be looked at.
        sm = entries.point(lambda i: i if i in slots else 0)
        sm.putpalette([v for i in range(16) for v in (i * 17,) * 3])
        sm.save(d / (thing + "_slots.png"), optimize=True)
        frame["slots"] = thing + "_slots.png"
    desc = {
        "thing": thing,
        "kind": "portrait",
        "size": [pw, ph],
        "anchor": [0, 0],
        "frames": {"1": frame},
        "window": win_art,
        # The picture's top left in the window, in cells from the
        # frame's top-left corner (interior column j is frame column
        # j + 1).
        "at": [c0 + 1, r0],
        "source": f"{sheet}.png, PalettePtrs {p['palette']} "
                  f"({pentry['name']}) in line {line}, "
                  f"{win_art}",
    }
    write_json(d / (thing + ".json"), desc)
    return thing


def nametable_tmx(path):
    """A nametable's tilesets (firstgid, properties, sheet path) and its
    layer: width, height and the gids with Tiled's flip bits."""
    text = Path(path).read_text()
    sets = []
    for m in re.finditer(r'<tileset firstgid="(\d+)"(.*?)</tileset>', text,
                         re.S):
        body = m.group(2)
        props = {k: int(v) for k, v in re.findall(
            r'<property name="(\w+)" type="int" value="(-?\d+)"', body)}
        image = re.search(r'<image source="([^"]+)"', body).group(1)
        sets.append((int(m.group(1)), props, Path(path).parent / image))
    sets.sort(key=lambda t: t[0])
    w = int(re.search(r'<layer[^>]* width="(\d+)"', text).group(1))
    h = int(re.search(r'<layer[^>]* height="(\d+)"', text).group(1))
    csv = re.search(r'<data encoding="csv">(.*?)</data>', text, re.S).group(1)
    gids = [int(v) for v in csv.replace("\n", "").split(",") if v.strip()]
    return sets, w, h, gids


H_FLIP, V_FLIP, D_FLIP = 0x80000000, 0x40000000, 0x20000000


def palette_for_line(a, index, ptrs, line):
    """(build 148) PalettePtrs entry `index`'s colours for palette line
    `line`: its PNG's colour k is RAM entry (its line * 16 + its entry + k),
    for its `words` colours -- so a four-line palette (the battle's) gives
    each of its lines. None for an entry it does not load. Returns the 16
    and the entry."""
    entry = next(e for e in ptrs if e["index"] == index)
    pal = Image.open(a / "palettes" / entry["file"]).getpalette()
    start = entry["line"] * 16 + entry["entry"]
    colours = []
    for e in range(16):
        k = line * 16 + e - start
        colours.append(tuple(pal[k * 3:k * 3 + 3])
                       if 0 <= k < entry["words"] else None)
    return colours, entry


def scene_picture(a, da, out, thing, spec, ptrs, problems):
    """(build 147) One cut-scene picture: `spec`'s nametable drawn whole in
    its palettes, cut to the cells that draw something. Returns True when
    it was written. (build 148) Cut to the cells that name a tile, drawn or
    not: once the art is not loaded, a cell the picture left out would
    show whatever else is in VRAM at its tile (the Nei scenes' art goes
    over the level's). (build 149) A table that stacks frames (`spec`'s
    "frames": the game's number for each -> its first row, "rows" tall)
    gives a picture a frame, every one cut to the cells any of them names
    so they share "size" and "at" (from the frame's first row); a thing in
    SLOTS gets a slot map a frame."""
    name = spec["nametable"]
    sets, w, h, gids = nametable_tmx(a / "nametables" / (name + ".tmx"))
    lines = {line: palette_for_line(a, index, ptrs, line)
             for line, index in spec["palettes"].items()}
    frames = spec.get("frames", {"1": 0})
    rows = spec.get("rows", h)
    named = set()
    sheets = {}
    drawn = {}
    for key, first in frames.items():
        for r in range(rows):
            for c in range(w):
                g = gids[(first + r) * w + c]
                gid = g & ~(H_FLIP | V_FLIP | D_FLIP)
                if gid == 0:
                    continue
                at = f"{c},{first + r}"
                if g & D_FLIP:
                    problems.append(f"{name}: a diagonal flip at {at}")
                    continue
                first_gid, props, sheet = max((t for t in sets
                                               if t[0] <= gid),
                                              key=lambda t: t[0])
                if props.get("vram_base", 0) + gid - first_gid != 0:
                    named.add((r, c))
                # (build 156) The tileset's sheet by name, its tiles
                # from the cartridge image (build 185; the disassembly
                # until then).
                sheet = sheet.stem
                if sheet not in sheets:
                    sheets[sheet] = da.tiles(sheet)
                tile = sheets[sheet][gid - first_gid]
                if g & V_FLIP:
                    tile = tile[::-1]
                if g & H_FLIP:
                    tile = [row[::-1] for row in tile]
                if all(i == 0 for row in tile for i in row):
                    continue
                line = props.get("palette_line", 0)
                if line not in lines:
                    problems.append(f"{name}: cell {at} draws in line "
                                    f"{line}, which SCENES gives no palette")
                    continue
                colours = lines[line][0]
                if any(colours[i] is None for row in tile for i in row if i):
                    problems.append(f"{name}: cell {at} draws a colour of "
                                    f"line {line} its palette does not load")
                    continue
                drawn[(key, r, c)] = (tile, colours)
    if not drawn:
        problems.append(f"{name}: nothing drawn")
        return False
    r0 = min(r for r, _ in named)
    r1 = max(r for r, _ in named)
    c0 = min(c for _, c in named)
    c1 = max(c for _, c in named)
    pw, ph = (c1 - c0 + 1) * 8, (r1 - r0 + 1) * 8
    slots = SLOTS.get(thing, set())
    d = out / "scenes" / thing
    d.mkdir(parents=True, exist_ok=True)
    described = {}
    for key in frames:
        stem = thing if len(frames) == 1 else f"{thing}_{key}"
        im = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        entries = Image.new("P", (pw, ph), 0)
        px = im.load()
        ex = entries.load()
        for (k, r, c), (tile, colours) in drawn.items():
            if k != key:
                continue
            for y in range(8):
                for x in range(8):
                    i = tile[y][x]
                    if i != 0:
                        at = ((c - c0) * 8 + x, (r - r0) * 8 + y)
                        px[at] = colours[i] + (255,)
                        ex[at] = i if i in slots else 0
        im.save(d / (stem + ".png"), optimize=True)
        frame = {"file": stem + ".png"}
        if slots:
            # As make_picture's: the entries the effect writes, a grey ramp
            # so the map can be looked at.
            entries.putpalette([v for i in range(16) for v in (i * 17,) * 3])
            entries.save(d / (stem + "_slots.png"), optimize=True)
            frame["slots"] = stem + "_slots.png"
        described[key] = frame
    used = ", ".join(f"line {line} PalettePtrs {index} "
                     f"({lines[line][1]['name']})"
                     for line, index in sorted(spec["palettes"].items()))
    table = name if len(frames) == 1 else \
        f"{name} ({rows} rows a frame, from row " + \
        ", ".join(f"{first} for {key}" for key, first in frames.items()) + ")"
    desc = {
        "thing": thing,
        "kind": "scene",
        "size": [pw, ph],
        "anchor": [0, 0],
        "frames": described,
        "nametable": name,
        # The picture's top left in the table (in a frame of a stacked
        # table: from the frame's first row), in cells.
        "at": [c0, r0],
        "source": f"{', '.join(sorted(s + '.png' for s in sheets))}, "
                  f"{used}, {table}",
    }
    write_json(d / (thing + ".json"), desc)
    return True


# ---- (build 195) The sprites as pictures: asset_format.md's step 3, its
# first part -- the party, the townspeople, the chests and the scene
# objects the map draws in its two lines of PALETTE_FIELD_COMMON. A frame
# is the thing as the screen shows it: every piece of the game's frame
# drawn where it goes, flipped as it is, the first piece in front (the
# sprite list draws the earlier entry over the later), in the line the
# thing is drawn in. Each thing's frames share one rectangle, `size`, and
# `anchor` is the pixel in it that the object's place puts on the screen.
# (build 196) The scene objects drawn in lines 2 and 3 take the level's or
# a scene's palette: step 3's second part, below (COLOURED).

FIELD_COMMON = 0x02        # PalettePtrs: lines 0 and 1 on every map

# The party: CharWalkArt, 72 tiles a look, a 16x32 frame each step
# (RenderCharSprites, game.c's render_walker), placed at the character's
# place less (8, 32). The frames are the game's 0-11: up, down, left,
# then right (the left frames mirrored), three steps each.
PARTY = [("rolf", 0, 0), ("nei", 1, 1), ("rudo", 4, 0), ("amy", 2, 0),
         ("hugh", 5, 1), ("anna", 3, 0), ("kain", 5, 0), ("shir", 2, 1)]
WALK_TILES = [0x18, 0x20, 0x28, 0x00, 0x08, 0x10, 0x30, 0x38, 0x40,
              0x30, 0x38, 0x40]
WALK_ART_TILES = 72
WALK_FLIPPED_FROM = 9      # FACE_RIGHT

# The ring the party wears on Gaira (loc_12B36): art list 13 puts its art
# (loc_5D12C) $20 tiles on from each party slot's frame -- two tiles
# behind the character at y-24, two in front at y-16 -- in the
# character's line, flipped as the character is. Frame line * 2 + flip:
# both rows, the back above the front.
RING_LIST = 13
RING_TILE = 0x320

# The objects whose art no level's list places (art_export.py's EXTRA):
# the code loads their list itself.
OBJECT_LISTS = {0x1D: 0, 0x2B: 4, 0x2D: 4, 0x2C: 12, 0x45: 12}

# The townspeople's and the chests' friendly names (their art's); a scene
# object's is its ObjID_ name in snake case.
SPRITE_THINGS = {
    "MotaYoungMan": "motavian_young_man",
    "MotaYoungWoman": "motavian_young_woman",
    "MotaOldMan": "motavian_old_man",
    "MotaChild": "motavian_child",
    "MotaYoungMan2": "motavian_young_man_2",
    "MotaYoungMan3": "motavian_young_man_3",
    "MotaYoungWoman2": "motavian_young_woman_2",
    "MotaOldMan2": "motavian_old_man_2",
    "MotaChild2": "motavian_child_2",
    "MotaRoron": "roron_mota",
    "Dezolian": "dezolian",
    "MuskCat": "musk_cat",
    "DezoTreasureChest": "dezolis_chest",
    "MotaTreasureChest": "motavia_chest",
}

# (build 196) The scene objects drawn in lines 2 and 3 -- the doors, the
# pump, the mansion's movers and its shut door, the monitor's explosion,
# the spaceship, the ending's UFO. Their line holds the level's palette or
# a scene's, so each is a picture set a colour set: one thing for each
# palette it is drawn under, named after that palette where there are
# several (openable_door_tubes; a level's palette by its name less
# "level_"), each description giving the line's sixteen colours as it was
# made in them ("palette"), so the game shows the thing whose colours the
# line holds. A level's object is drawn under the level's palette, in its
# art list; COLOURED names the art and the palette of those the code
# places, which no level's list does:
#   MonitorExplosion  Tyler's spaceship (loc_CE20, ObjETS_Init):
#        Map_PalmExplosion over TylerSpaceshipArt, which the monitor's
#        dissolve put at tile 1, in line 3 of PalettePtrs $2A -- loc_CD50
#        loads it for lines 2 and 3 as the monitor comes in, before the
#        explosion's step.
#   Spaceship  the roof's flight (loc_C58A): SpaceshipArt (loc_71702) at
#        tile $400 in PalettePtrs $3C, line 2.
#   EndingUfo  the credits (Obj_EndingUFO): loc_B6E30 at tile $480, the
#        UFO's 45 tiles after the starfield's 50, in line 2 of PalettePtrs
#        $4B, the final days page's two lines (the page routine's copy).
COLOURED = {
    0x07: ("tyler_spaceship_art", 1, 0x2A),
    0x44: ("SpaceshipArt", 0x400, 0x3C),
    0x08: ("EndingStarfieldUfoArt", 0x480, 0x4B),
}


def snake(name):
    """CamelCase to snake_case, runs of _ one (ex_pictures.c's
    snake_name)."""
    return re.sub(r"_+", "_", re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower())


def art_tiles(da, label):
    """The tiles of the art at `label`, 64 indices each (as extract_npcs.py
    decompresses them for the sprite sheets)."""
    from ps2art import decompress
    from ps2png import tile_indices
    tiles, _ = decompress(da.rom.rom, da.rom.addr(label))
    return [tile_indices(t) for t in tiles]


def place_list(da, entries, cache):
    """{tile: 64 indices} for an art list, each art at its tile."""
    pool = {}
    for e in entries:
        if e["source"] not in cache:
            cache[e["source"]] = art_tiles(da, e["source"])
        for i, t in enumerate(cache[e["source"]]):
            pool[e["tile"] + i] = t
    return pool


def write_entries(path, w, h, entries):
    """(build 199) A frame's entry map: indices, a grey ramp of 16 for a
    palette, as make_picture's slot maps (ex_pictures.c's write_slots)."""
    em = Image.frombytes("P", (w, h), bytes(entries))
    em.putpalette([v for i in range(16) for v in (i * 17,) * 3])
    em.save(path, optimize=True)


def hex_colours(colours):
    return ["#%02x%02x%02x" % tuple(c) for c in colours]


def draw_frame(pieces, pool, base, colours, ox, oy, w, h):
    """One frame, RGBA w x h: the pieces drawn last first, each at its
    place plus (ox, oy), its tiles column by column from `base`; colour 0
    and a tile no art covers draw nothing. Returns the pixels, (build 199)
    the entry map (each pixel's entry, 0 where nothing is drawn) and the
    count of pieces' tiles no art covered."""
    rgba = bytearray(w * h * 4)
    entries = bytearray(w * h)
    missing = 0
    for p in reversed(pieces):
        pw, ph = p["w"] * 8, p["h"] * 8
        for tx in range(p["w"]):
            for ty in range(p["h"]):
                if base + p["tile"] + tx * p["h"] + ty not in pool:
                    missing += 1
        for dy in range(ph):
            for dx in range(pw):
                sx = pw - 1 - dx if p["flip_h"] else dx
                sy = ph - 1 - dy if p["flip_v"] else dy
                tile = pool.get(base + p["tile"] + (sx // 8) * p["h"]
                                + sy // 8)
                if tile is None:
                    continue
                k = tile[(sy % 8) * 8 + sx % 8]
                if k == 0:
                    continue
                o = (oy + p["y"] + dy) * w + ox + p["x"] + dx
                rgba[o * 4:o * 4 + 4] = bytes(colours[k]) + b"\xff"
                entries[o] = k
    return (bytes(rgba), bytes(entries)), missing


def render_thing(frames, pool, base):
    """A thing's frames -- {number: (pieces, colours)} -- drawn in the
    rectangle all of them fit in: (w, h, x0, y0, {number: (RGBA, entry
    map)}, the count of pieces' tiles no art covered)."""
    boxes = [(p["x"], p["y"], p["x"] + p["w"] * 8, p["y"] + p["h"] * 8)
             for pieces, _ in frames.values() for p in pieces]
    x0 = min(b[0] for b in boxes)
    y0 = min(b[1] for b in boxes)
    w = max(b[2] for b in boxes) - x0
    h = max(b[3] for b in boxes) - y0
    drawn = {}
    missing = 0
    for number, (pieces, colours) in frames.items():
        drawn[number], miss = draw_frame(pieces, pool, base, colours, -x0,
                                         -y0, w, h)
        missing += miss
    return w, h, x0, y0, drawn, missing


def write_sprite_thing(out, kind_dir, kind, thing, frames, pool, base,
                       source):
    """A thing's frames -- {number: (pieces, colours)} -- as RGBA PNGs,
    (build 199) each with its entry map, and its description, every frame
    in the rectangle all of them fit in; the sixteen colours of the line
    the thing was made in (the first frame's: build 196 gave them for the
    coloured things alone) as its `palette`, and a frame made in other
    colours with its own. Returns the count of pieces' tiles no art
    covered."""
    w, h, x0, y0, drawn, missing = render_thing(frames, pool, base)
    folder = out / kind_dir / thing
    folder.mkdir(parents=True, exist_ok=True)
    palette = frames[min(frames)][1]
    desc_frames = {}
    for number, (rgba, entries) in drawn.items():
        file = f"{thing}_{number}.png"
        Image.frombytes("RGBA", (w, h), rgba).save(folder / file)
        efile = f"{thing}_{number}_entries.png"
        write_entries(folder / efile, w, h, entries)
        desc_frames[str(number)] = {"file": file, "entries": efile}
        if list(frames[number][1]) != list(palette):
            desc_frames[str(number)]["palette"] = \
                hex_colours(frames[number][1])
    desc = {"thing": thing, "kind": kind, "size": [w, h],
            "anchor": [-x0, -y0], "frames": desc_frames,
            "palette": hex_colours(palette)}
    desc["source"] = source
    write_json(folder / f"{thing}.json", desc)
    return missing


def coloured_things(a, da, out, t, kind_dir, kind, sprites, level_pal,
                    ptrs, cache, problems):
    """(build 196) A scene object drawn in line 2 or 3: a thing for each
    palette it is drawn under -- a level's in the level's art list, or
    COLOURED's -- in the order they come (the first level's first), named
    after the palette where there are several. Levels under one palette
    whose art lists draw it otherwise are a problem. Returns, a thing
    each, its name and the count of pieces' tiles no art covers."""
    obj, line, name = t["object"], t["palette_line"], t["name"]
    pieces = list(t["frames"]) + list(t.get("alt_frames", []))
    sets = []                   # (palette, [pools], where)
    if obj in COLOURED:
        art, at, pal = COLOURED[obj]
        pool = {at + i: sum(tile, []) for i, tile in
                enumerate(da.tiles(art))}
        sets.append((pal, [pool], f"{art} at tile {at:#x}"))
    else:
        by_pal = {}
        for lv in sprites["levels"]:
            if all(o["object"] != obj for o in lv["objects"]):
                continue
            pal = level_pal.get(lv["level"])
            if pal is None:
                problems.append(f"{name}: level {lv['level']} has no "
                                f"palette")
                continue
            s = by_pal.setdefault(pal, ([], []))
            if lv["art_list"] not in s[0]:
                s[0].append(lv["art_list"])
            s[1].append(lv["name"])
        for pal, (lsts, names) in by_pal.items():
            pools = [place_list(da, sprites["art_lists"][lst], cache)
                     for lst in lsts]
            sets.append((pal, pools,
                         f"art list {lsts[0]} ({', '.join(names)})"))
    if not sets:
        problems.append(f"{name}: no level and no COLOURED entry places it")
        return []

    base = SPRITE_THINGS.get(name, snake(name))
    made = []
    for pal, pools, where in sets:
        colours, entry = palette_for_line(a, pal, ptrs, line)
        if None in colours:
            problems.append(f"{name}: PalettePtrs {pal} does not fill "
                            f"line {line}")
            continue
        frames = {f: (p, colours) for f, p in enumerate(pieces)}
        first = render_thing(frames, pools[0], t["tile"])
        for other in pools[1:]:
            if render_thing(frames, other, t["tile"])[4] != first[4]:
                problems.append(f"{name}: the levels under PalettePtrs "
                                f"{pal} draw it from other art")
        thing = base
        if len(sets) > 1:
            thing = f"{base}_{entry['name'].removeprefix('level_')}"
        missing = write_sprite_thing(
            out, kind_dir, kind, thing, frames, pools[0], t["tile"],
            f"ObjID_{name} ({obj:#x}), {where} from tile {t['tile']:#x}, "
            f"line {line} of PalettePtrs {pal} ({entry['name']})")
        made.append((thing, missing))
    return made


# ---- (build 197) The monsters: asset_format.md's step 3, the battle's
# first part. One picture set an enemy (126, as decided after build 138:
# a Fire Ant and an Armorant are two folders, though one shape), a
# picture a frame of its map (Battle_*Map), keyed by the frame's number
# there, the one the scripts in battle.json show. Everything an enemy
# draws is a frame of its map: its body, its overlays ($10/$11, which take
# its map, art and tile word) and the hits it spawns ($12/$13, the same),
# so each overlay frame is a picture of its own, never baked into the
# body's (asset_format.md's "Open for the owner" 2, the proposal).
#
# A frame is a nametable block (cells on plane A, loc_572) or sprite
# pieces (loc_526); either is drawn whole, each cell or piece where it
# goes, flipped as it is, the first piece in front, and cut to the cells
# and pieces it has -- a block's cells that name no tile are left out (the
# game skips them), and one that names a blank tile counts (it covers what
# was there). Each frame has its own `size` and `anchor` (the pixel the
# object's place puts on the screen); the description's `size` and
# `anchor` are the rectangle every frame fits in. A block is drawn on the
# plane's cells: its top left in the cell that holds the place plus the
# block's offset, so its anchor is exact for a place on the cell grid
# (every enemy's is: y $F8, EnemyXPosArray's columns), and an overlay at
# another place snaps as the game snaps it.
#
# Colours: the enemy's fifteen (EnemyData's first 15 words) in entries
# 1-15 of its line -- 2 for the first group, 3 for the second, the same
# colours -- entry 0 the battle palette's (PalettePtrs $2F, line 2), in
# the description's `palette`. Mother Brain's map draws most of its frames
# one line on (tile words with $2000: line 3, the star field's, which her
# chase lights), so her description also gives that line's colours as
# her battle loads them (PalettePtrs $2F's line 3; no second group),
# `palette_next`. The game draws a cell or a piece from its frame while
# its line holds the colours the frame was made in, else from its tiles.

BATTLE_PALETTE = 0x2F      # PalettePtrs: the battle's four lines
ENEMY_LINE = 2             # the first group's line; its art at tile 1
ENEMY_TILE = 0x4000        # the first group's tile word (line 2, tile 0)
ENEMY_ART_AT = 1           # loc_796: the art decompressed to tile 1
MONSTER_THINGS = {"DarkFrce": "dark_force", "Mombrain": "mother_brain"}


def monster_thing(label):
    """An enemy's thing: its label less Enemy_, in snake case; the two
    last bosses by their names."""
    name = label.removeprefix("Enemy_")
    return MONSTER_THINGS.get(name, snake(name))


def map_frame_pieces(frame):
    """A map frame's cells or pieces, each a piece: x, y, w, h (tiles),
    tile (the map's word, flips and line bits included), in the frame's
    order. A block's cells are 1x1 pieces at its offset, the zero ones
    left out."""
    if "cells" in frame:
        return [{"x": frame["x"] + c * 8, "y": frame["y"] + r * 8,
                 "w": 1, "h": 1, "tile": word}
                for r, row in enumerate(frame["cells"])
                for c, word in enumerate(row) if word != 0]
    return [{"x": p["x"], "y": p["y"], "w": ((p["size"] >> 2) & 3) + 1,
             "h": (p["size"] & 3) + 1, "tile": p["tile"]}
            for p in frame["pieces"]]


def draw_map_frame(pieces, pool, lines, word_base):
    """One frame cut to its pieces: (w, h, anchor x, anchor y, RGBA, the
    count of tiles no art covers, the lines it draws in). Each piece's
    tile word is the map's plus the object's (`word_base`: the first
    group's $4000 for an enemy): its line `lines` gives the colours of,
    its tile the one `pool` ({tile: 64 indices}) holds at that number.
    (build 198) A pool in place of the enemy's art list, so the party's
    and the effects' art is placed where the game places it."""
    x0 = min(p["x"] for p in pieces)
    y0 = min(p["y"] for p in pieces)
    w = max(p["x"] + p["w"] * 8 for p in pieces) - x0
    h = max(p["y"] + p["h"] * 8 for p in pieces) - y0
    rgba = bytearray(w * h * 4)
    entries = bytearray(w * h)
    missing = 0
    used = set()
    for p in reversed(pieces):
        word = (p["tile"] + word_base) & 0xFFFF
        line = (word >> 13) & 3
        used.add(line)
        colours = lines.get(line)
        flip_h, flip_v = (word >> 11) & 1, (word >> 12) & 1
        first = word & 0x7FF
        pw, ph = p["w"] * 8, p["h"] * 8
        for tx in range(p["w"]):
            for ty in range(p["h"]):
                if first + tx * p["h"] + ty not in pool:
                    missing += 1
        if colours is None:
            continue
        for dy in range(ph):
            for dx in range(pw):
                sx = pw - 1 - dx if flip_h else dx
                sy = ph - 1 - dy if flip_v else dy
                tile = pool.get(first + (sx // 8) * p["h"] + sy // 8)
                if tile is None:
                    continue
                k = tile[(sy % 8) * 8 + sx % 8]
                if k == 0:
                    continue
                o = (p["y"] - y0 + dy) * w + p["x"] - x0 + dx
                rgba[o * 4:o * 4 + 4] = bytes(colours[k]) + b"\xff"
                entries[o] = k
    return w, h, -x0, -y0, (bytes(rgba), bytes(entries)), missing, used


def monster_pictures(a, da, out, ptrs, problems):
    """Every enemy's picture set, assets/art/monsters/<thing>/. Returns
    the index (enemy id -> "monsters/<thing>") and a line for each thing
    some of whose frames name tiles no art covers."""
    battle = json.loads((a / "data/battle.json").read_text())
    line2, entry = palette_for_line(a, BATTLE_PALETTE, ptrs, ENEMY_LINE)
    line3, _ = palette_for_line(a, BATTLE_PALETTE, ptrs, ENEMY_LINE + 1)
    pal_name = f"PalettePtrs {BATTLE_PALETTE:#x} ({entry['name']})"
    index = {}
    notes = []
    names = set()
    for e in battle["enemies"]:
        thing = monster_thing(e["label"])
        if thing in names:
            problems.append(f"{e['label']}: a second enemy named {thing}")
            continue
        names.add(thing)
        colours = [line2[0]] + [cram_to_rgb(int(c, 16))
                                for c in e["palette"]]
        lines = {ENEMY_LINE: colours, ENEMY_LINE + 1: line3}
        pool = {ENEMY_ART_AT + i: sum(t, [])
                for i, t in enumerate(da.tiles(e["art_file"]))}
        drawn, missing, used = draw_map_thing(
            thing, battle["maps"][e["map"]], pool, lines, ENEMY_TILE,
            problems)
        if used - set(lines):
            problems.append(f"{thing}: a frame in line "
                            f"{sorted(used - set(lines))}")
        extra = {}
        if ENEMY_LINE + 1 in used:
            extra["palette_next"] = ["#%02x%02x%02x" % c for c in line3]
        write_map_thing(out / "monsters" / thing, thing, "monster", drawn,
                        colours, extra,
                        f"{e['label']} ({e['id']}): {e['map']} over "
                        f"{e['art']} at tile {ENEMY_ART_AT}, its fifteen "
                        f"colours in line {ENEMY_LINE} of {pal_name}"
                        + (f", the frames with $2000 in line "
                           f"{ENEMY_LINE + 1}" if ENEMY_LINE + 1 in used
                           else ""))
        if missing:
            notes.append(f"{thing}: {missing} tiles no art covers")
        index[str(e["id"])] = f"monsters/{thing}"
    return index, notes


def draw_map_thing(thing, frames, pool, lines, word_base, problems):
    """(build 198; build 197's monster_pictures until then) A map's frames,
    each drawn with draw_map_frame: ({number: (w, h, ax, ay, RGBA)}, the
    count of tiles no art covers, the lines drawn in). A frame that draws
    nothing is a problem."""
    drawn = {}
    missing = 0
    used = set()
    for number, frame in enumerate(frames):
        pieces = map_frame_pieces(frame)
        if not pieces:
            problems.append(f"{thing}: frame {number} draws nothing")
            continue
        w, h, ax, ay, rgba, miss, lns = draw_map_frame(pieces, pool, lines,
                                                       word_base)
        missing += miss
        used |= lns
        drawn[number] = (w, h, ax, ay, rgba)
    return drawn, missing, used


def write_map_thing(folder, thing, kind, drawn, colours, extra, source):
    """(build 198; build 197's monster_pictures until then) A thing of
    frames each cut to its own rectangle -- `drawn`, draw_map_thing's --
    as PNGs and its description: `size` and `anchor` the rectangle every
    frame fits in at its anchor, `palette` the sixteen colours they were
    made in, `extra`'s keys after it, then `source`."""
    folder.mkdir(parents=True, exist_ok=True)
    desc_frames = {}
    boxes = []
    for number, (w, h, ax, ay, (rgba, entries)) in drawn.items():
        file = f"{thing}_{number}.png"
        Image.frombytes("RGBA", (w, h), rgba).save(folder / file)
        efile = f"{thing}_{number}_entries.png"     # (build 199)
        write_entries(folder / efile, w, h, entries)
        desc_frames[str(number)] = {"file": file, "entries": efile,
                                    "size": [w, h], "anchor": [ax, ay]}
        boxes.append((-ax, -ay, w - ax, h - ay))
    x0 = min(b[0] for b in boxes)
    y0 = min(b[1] for b in boxes)
    desc = {"thing": thing, "kind": kind,
            "size": [max(b[2] for b in boxes) - x0,
                     max(b[3] for b in boxes) - y0],
            "anchor": [-x0, -y0], "frames": desc_frames,
            "palette": ["#%02x%02x%02x" % c for c in colours]}
    desc.update(extra)
    desc["source"] = source
    write_json(folder / f"{thing}.json", desc)


# ---- (build 198) The party's battle poses and the weapons' and
# techniques' effects: asset_format.md's step 3, the battle's rest
# (docs/asset_format.md, "Each kind": "whole frames per object, as
# monsters") -- a picture a frame of the object's map, each cut to its own
# rectangle with its own anchor, as build 197's monsters.
#
# The party (battle_party/<character>/): each character's map
# (battle.json's char_sprites, Battle_CharObjectPtrs: Map_RolfBattle and
# the rest), every frame its sprite pieces over the character's art
# (Battle_RolfArt ...: loc_796 puts the art of the character in party
# position n at tile $200 + $80 n, and the tile word carries the
# character's line, 8(a4)), in its line of the battle palette (PalettePtrs
# $2F; lines 0 and 1 hold the party's colours). Amy and Shir share their
# art, as Hugh and Kain do, each with a map of their own; a character is a
# thing whatever position it stands in.
#
# The effects (effects/<thing>/): the objects $B-$D a weapon or a
# technique launches (and the $B and $12 they spawn over the target) draw
# with tile word $0400 or $2400 -- line 0 or 1, by the properties' palette
# bit -- one of battle.json's effect_maps, over the art WeaponTechArtPtrs
# put at tile $400 ($8000) and $480 ($9000) for the action (loc_608A). A
# thing is a map in one line: each map is drawn over the same tiles by
# every weapon and technique that names it (checked: a map over two arts
# that draw it otherwise is a problem), so the map and its line are what
# the screen shows; the Slasher's attack is drawn in both lines (the AC and
# Nei Slashers in line 1), so it is two things, named by line. The map's
# key in battle.json indexes them in sprites.json's "effects", a list each.

LINE_SHIFT = 13            # a tile word's line, bits 13-14
EFFECT_TILE = 0x400        # $8000: the effects' art, and their tile word
EFFECT_THINGS = {"WeaponBar": "steel_bar", "WeaponPulse": "pulse_cannon",
                 "WpnBowGun": "bowgun", "WpnLacSword": "laco_sword",
                 "WpnLaserSwd": "laser_sword"}


def effect_thing(label):
    """An effect's thing: its map's label less Map_ and a Tech, Weapon or
    Wpn in front, in snake case; five by EFFECT_THINGS."""
    name = label.removeprefix("Map_")
    if name in EFFECT_THINGS:
        return EFFECT_THINGS[name]
    for front in ("Tech", "Weapon", "Wpn"):
        if name.startswith(front):
            name = name[len(front):]
            break
    return snake(name)


def art_pool(da, name, at, pool):
    """`pool` with sheet `name`'s own tiles (not the grid's padding: past
    them the tiles hold what was there) placed from tile `at`."""
    tiles = da.tiles(name)
    for i in range(da.art_count(name)):
        pool[at + i] = sum(tiles[i], [])
    return pool


def battle_party_pictures(a, da, out, ptrs, problems):
    """The party's battle poses, assets/art/battle_party/<character>/.
    Returns the index (character id -> "battle_party/<character>") and a
    line for each thing some of whose frames name tiles no art covers."""
    battle = json.loads((a / "data/battle.json").read_text())
    index = []
    notes = []
    for c, cs in enumerate(battle["char_sprites"]):
        name = PARTY[c][0]
        line = cs["palette_line"]
        colours, entry = palette_for_line(a, BATTLE_PALETTE, ptrs, line)
        pal_name = f"PalettePtrs {BATTLE_PALETTE:#x} ({entry['name']})"
        pool = art_pool(da, snake(cs["art"]), 0, {})
        frames = [{"pieces": f} for f in battle["sprites"][cs["map"]]]
        drawn, missing, used = draw_map_thing(
            name, frames, pool, {line: colours}, line << LINE_SHIFT,
            problems)
        if used - {line}:
            problems.append(f"{name}: a frame in line "
                            f"{sorted(used - {line})}")
        write_map_thing(out / "battle_party" / name, name, "battle_party",
                        drawn, colours, {},
                        f"{cs['map']} over {cs['art']} at the party "
                        f"position's tile ($200 + $80 n), line {line} of "
                        f"{pal_name}")
        if missing:
            notes.append(f"{name}: {missing} tiles no art covers")
        index.append(f"battle_party/{name}")
    return index, notes


def effect_pictures(a, da, out, ptrs, problems):
    """The weapons' and techniques' effects, assets/art/effects/<thing>/.
    Returns the index (effect map -> ["effects/<thing>", ...], a thing a
    line it is drawn in) and a line for each thing some of whose frames
    name tiles no art covers."""
    battle = json.loads((a / "data/battle.json").read_text())
    arts = battle["effect_art"]
    uses = {}                  # map -> {line: [art index, ...]}
    for kind in ("weapon_props", "tech_props"):
        for p in battle[kind]:
            for key, pal in (("map", "pal"), ("map2", "pal2")):
                if p[key] is None:
                    continue
                lines = uses.setdefault(p[key], {})
                at = lines.setdefault(p[pal], [])
                if p["art"] not in at:
                    at.append(p["art"])
    index = {}
    notes = []
    names = set()
    for label, frames in battle["effect_maps"].items():
        if label not in uses:
            problems.append(f"{label}: no weapon or technique draws it")
            continue
        base = effect_thing(label)
        made = []
        for line in sorted(uses[label]):
            colours, entry = palette_for_line(a, BATTLE_PALETTE, ptrs, line)
            pal_name = f"PalettePtrs {BATTLE_PALETTE:#x} ({entry['name']})"
            thing = base if len(uses[label]) == 1 else f"{base}_line_{line}"
            if thing in names:
                problems.append(f"{label}: a second effect named {thing}")
                continue
            names.add(thing)
            first = None
            for n in uses[label][line]:
                pool = {}
                for part in arts[n]["parts"]:
                    art_pool(da, part["file"], part["vram"] // 0x20, pool)
                drawn = draw_map_thing(thing, frames, pool, {line: colours},
                                       EFFECT_TILE + (line << LINE_SHIFT),
                                       problems)
                if first is None:
                    first = drawn
                elif drawn[0] != first[0]:
                    problems.append(f"{thing}: {arts[n]['label']} draws it "
                                    f"otherwise than "
                                    f"{arts[uses[label][line][0]]['label']}")
            drawn, missing, used = first
            if used - {line}:
                problems.append(f"{thing}: a frame in line "
                                f"{sorted(used - {line})}")
            over = ", ".join(arts[n]["label"] for n in uses[label][line])
            write_map_thing(out / "effects" / thing, thing, "effect", drawn,
                            colours, {},
                            f"{label} over {over} (WeaponTechArtPtrs: the art "
                            f"at tiles $400 and $480), line {line} of "
                            f"{pal_name}")
            if missing:
                notes.append(f"{thing}: {missing} tiles no art covers")
            made.append(f"effects/{thing}")
        index[label] = made
    return index, notes


def sprite_pictures(a, da, out, ptrs, problems, battle=None):
    """The party, the Gaira ring, the townspeople, the chests and the scene
    objects in lines 0 and 1, and their index, assets/art/sprites.json
    ((build 197) with the enemies' index under "monsters"; (build 198) the
    party's battle poses' under "battle_party" and the effects' under
    "effects": `battle`, those keys' indexes, in that order).
    Returns how many things, and a line for each thing some of whose
    pieces name tiles no art covers (frames the game never shows)."""
    common = [palette_for_line(a, FIELD_COMMON, ptrs, line)[0]
              for line in (0, 1)]
    field = f"PalettePtrs {FIELD_COMMON} (field_common)"
    notes = []

    walk = {i: sum(t, []) for i, t in enumerate(da.tiles("CharWalkArt"))}
    party = []
    for name, art, line in PARTY:
        frames = {f: ([{"x": -8, "y": -32, "w": 2, "h": 4,
                        "tile": art * WALK_ART_TILES + tiles,
                        "flip_h": f >= WALK_FLIPPED_FROM, "flip_v": False}],
                      common[line])
                  for f, tiles in enumerate(WALK_TILES)}
        if write_sprite_thing(out, "party", "party", name, frames, walk, 0,
                              f"CharWalkArt tiles {art * WALK_ART_TILES:#x}"
                              f"+{WALK_ART_TILES}, line {line} of {field}"):
            problems.append(f"{name}: tiles past CharWalkArt")
        party.append(name)

    sprites = json.loads((a / "data/level_sprites.json").read_text())
    lists = sprites["art_lists"]
    first_list = {}
    for lv in sprites["levels"]:
        for o in lv["objects"]:
            first_list.setdefault(o["object"], lv["art_list"])
    cache = {}

    ring = {}
    for line in (0, 1):
        for flip in (False, True):
            ring[line * 2 + int(flip)] = (
                [{"x": -8, "y": -24, "w": 2, "h": 1, "tile": 0,
                  "flip_h": flip, "flip_v": False},
                 {"x": -8, "y": -16, "w": 2, "h": 1, "tile": 2,
                  "flip_h": flip, "flip_v": False}], common[line])
    if write_sprite_thing(out, "objects", "object", "gaira_ring", ring,
                          place_list(da, lists[RING_LIST], cache), RING_TILE,
                          f"art list {RING_LIST} at tile {RING_TILE:#x}, "
                          f"lines 0 and 1 of {field}: frame line * 2 + "
                          f"flipped"):
        problems.append("gaira_ring: tiles no art covers")

    index = {}
    things = len(party) + 1
    groups = [("people", "person",
               json.loads((a / "data/npc_types.json").read_text())),
              ("objects", "object",
               json.loads((a / "data/chests.json").read_text())["types"]),
              ("objects", "object",
               json.loads((a / "data/scene_objects.json").read_text()))]
    level_pal = {lv["index"]: lv["palette"] for lv in json.loads(
        (a / "levels/levels.json").read_text())["levels"]}
    for kind_dir, kind, types in groups:
        for t in types:
            line = t["palette_line"]
            obj = t["object"]
            if line > 1:
                # (build 196) a thing a colour set, listed in their order
                made = coloured_things(a, da, out, t, kind_dir, kind,
                                       sprites, level_pal, ptrs, cache,
                                       problems)
                for thing, missing in made:
                    if missing:
                        notes.append(f"{thing}: {missing} tiles no art "
                                     f"covers")
                if made:
                    index[str(obj)] = [f"{kind_dir}/{thing}"
                                       for thing, _ in made]
                things += len(made)
                continue
            lst = first_list.get(obj, OBJECT_LISTS.get(obj))
            if lst is None:
                problems.append(f"{t['name']}: no art list places its art")
                continue
            thing = SPRITE_THINGS.get(t["name"], snake(t["name"]))
            frames = {f: (pieces, common[line])
                      for f, pieces in enumerate(t["frames"])}
            for f, pieces in enumerate(t.get("alt_frames", [])):
                frames[len(t["frames"]) + f] = (pieces, common[line])
            missing = write_sprite_thing(
                out, kind_dir, kind, thing, frames,
                place_list(da, lists[lst], cache), t["tile"],
                f"ObjID_{t['name']} ({obj:#x}), art list {lst} from tile "
                f"{t['tile']:#x}, line {line} of {field}")
            if missing:
                notes.append(f"{thing}: {missing} tiles no art covers")
            index[str(obj)] = f"{kind_dir}/{thing}"
            things += 1

    doc = {"party": party, "gaira_ring": "objects/gaira_ring",
           "objects": index}
    doc.update(battle or {})
    write_json(out / "sprites.json", doc)
    return things, notes


# ---- (build 205) The world maps: asset_format.md's step 4, its
# extractor. A block sheet for each of the 24 colour sets the levels are
# drawn in -- each level palette is used with one tileset alone, so a thing
# is a palette, named after it less "level_" (`guaron`, `motavia_towns`) --
# every block of the tileset drawn at 32x32, 16 across as
# assets/levels/blocks_<tileset>.png lays them out (so a Tiled map's gid is
# still the block + 1), each cell its tile flipped as its word says, in its
# palette line's colours as the level loads them.
#
# The tiles are the pool the game has while the level shows
# (LoadLevelData, ps2.asm:13229-13392): the tileset's art at tile 0, the
# mist (loc_412F8) at $181 on the level types 1, 3 and 6 (loc_9222),
# Noah's stars (loc_39E9C) at $F1 from NoahGroundF on (loc_923C), and a
# tile animation's frame at its tile (loc_118F4: Motavia's sea at 1, the
# underwater passage's at $10E). A thing whose level has a tile animation
# has a sheet for each of its frames, keyed by the frame's number in
# assets/data/level_anims.json, as tyler_monitor's are keyed; the rest one,
# keyed "1", as a one-frame scene's. A tile the pool does not hold draws
# nothing: only blocks no level of the pair draws name one (a note), and a
# block a level does draw naming one is a problem.
#
# The colours as loaded: PalettePtrs 2 (field_common) in lines 0 and 1, the
# level's palette in 2 and 3, and on the mist's level types line 1 entry 7
# made $ECA (loc_9222). The blocks draw in lines 2 and 3, and in line 1 for
# the mist alone; line 0 only as the blank word.
#
# Priority is a cell's, and a block may mix the two, so each frame is two
# pictures: `<thing>.png` the low cells' pixels and `<thing>_over.png` the
# high cells' -- what draws over the party, painted rather than flagged --
# and an entry map, `<thing>_entries.png`, whose index at a pixel is its
# palette line * 16 + entry (0 where nothing is drawn: the two pictures
# never overlap), its PNG palette the 64 colours, so it is also the sheet
# as a whole in the pair's colours. The description's `palette` is those
# 64 colours: a pixel shows its own colour while the line holds, at its
# entry, the colour it was made in, as the sprites' frames do (the entry
# maps, build 199).

LEVEL_MIST_TILESETS = (1, 3, 6)     # loc_9222's level types
LEVEL_MIST = ("loc_412F8", 0x181)   # the art, the tile it goes to
LEVEL_MIST_ENTRY = 1 * 16 + 7       # line 1 entry 7 ...
LEVEL_MIST_COLOUR = 0x0ECA          # ... made $ECA (loc_9222)
LEVEL_STARS = ("loc_39E9C", 0xF1)   # loc_923C, from NoahGroundF on
LEVEL_STARS_FROM = "LevelID_NoahGroundF"
LEVEL_BLOCK_PX = 32
LEVEL_SHEET_BLOCKS = 16             # extract_levels.py's SHEET_BLOCKS


def level_sheet(defs, pool, colours, across):
    """A tileset's blocks drawn over the tile pool ({tile: 64 indices}) in
    `colours` (64, by line * 16 + entry): (w, h, low RGBA, high RGBA, entry
    map, the blocks that name a tile the pool lacks)."""
    count = len(defs) // 32
    down = (count + across - 1) // across
    w, h = across * LEVEL_BLOCK_PX, down * LEVEL_BLOCK_PX
    low = bytearray(w * h * 4)
    high = bytearray(w * h * 4)
    entries = bytearray(w * h)
    lacking = set()
    for b in range(count):
        bx = (b % across) * LEVEL_BLOCK_PX
        by = (b // across) * LEVEL_BLOCK_PX
        for r in range(4):
            for c in range(4):
                o = b * 32 + (r * 4 + c) * 2
                word = int.from_bytes(defs[o:o + 2], "big")
                tile = pool.get(word & 0x7FF)
                if tile is None:
                    lacking.add(b)
                    continue
                hf, vf = (word >> 11) & 1, (word >> 12) & 1
                line = (word >> 13) & 3
                out = high if word & 0x8000 else low
                for y in range(8):
                    sy = 7 - y if vf else y
                    for x in range(8):
                        sx = 7 - x if hf else x
                        k = tile[sy * 8 + sx]
                        if k == 0:
                            continue
                        i = (by + r * 8 + y) * w + bx + c * 8 + x
                        out[i * 4:i * 4 + 4] = bytes(colours[line * 16 + k]) \
                            + b"\xff"
                        entries[i] = line * 16 + k
    return w, h, bytes(low), bytes(high), bytes(entries), lacking


def level_blocks_used(a, lv, patches):
    """The blocks a level's maps draw (its Tiled maps), and the map
    patches' (loc_9258) on it."""
    used = set()
    files = [lv["files"]["map"]] + list(lv["files"]["backdrop"].values())
    for f in files:
        if f is not None:
            used |= {g - 1 for g in tmx_layers_gids(a / "levels" / f)}
    for p in patches:
        if p["level"] != lv["index"]:
            continue
        if "replace" in p:
            used.add(p["replace"]["to"])
        if "set" in p:
            used.add(p["set"]["block"])
        if "runs" in p:
            used.add(p["runs"]["block"])
            used |= {n for _, _, n in p["runs"]["entries"] if n & 0x80}
    return used


def tmx_layers_gids(path):
    """Every gid of every layer of a level's Tiled map."""
    text = Path(path).read_text()
    gids = set()
    for m in re.finditer(r'<data encoding="csv">(.*?)</data>', text, re.S):
        gids |= {int(v) for v in m.group(1).replace("\n", "").split(",")
                 if v.strip()}
    return gids


def level_pictures(a, da, out, ptrs, problems):
    """The block sheets, a thing a level palette, and their index,
    levels/levels.json (level index -> thing). Returns how many things and
    a note for each whose sheet has blocks that name tiles its pool lacks
    (blocks none of its levels draws)."""
    import asset_names
    import extract_levels
    import nemesis
    import ps2png
    from ps2art import decompress
    from ps2png import tile_indices

    rom = da.rom
    levels = json.loads((a / "levels/levels.json").read_text())["levels"]
    anims = json.loads((a / "data/level_anims.json").read_text())["anims"]
    patches = json.loads((a / "data/map_patches.json").read_text())[
        "patches"]
    sets = extract_levels.tileset_pointers(rom)
    stars_from = rom.const(LEVEL_STARS_FROM)

    def tiles_of(data):
        return [tile_indices(t) for t in data]

    mist = tiles_of(decompress(extract_levels.stream(rom, LEVEL_MIST[0]))[0])
    stars = tiles_of(decompress(extract_levels.stream(rom,
                                                      LEVEL_STARS[0]))[0])
    common = [palette_for_line(a, FIELD_COMMON, ptrs, line)
              for line in (0, 1)]

    pairs = {}                  # palette -> its levels, in their order
    for lv in levels:
        pairs.setdefault(lv["palette"], []).append(lv)

    folder = out / "levels"
    made = {}                   # palette -> its thing
    notes = []
    for pal, lvs in pairs.items():
        ts = lvs[0]["tileset"]
        lines = common + [palette_for_line(a, pal, ptrs, line)
                          for line in (2, 3)]
        entry = lines[2][1]
        thing = entry["name"].removeprefix("level_")
        if any(lv["tileset"] != ts for lv in lvs):
            problems.append(f"{thing}: its levels are on more than one "
                            f"tileset")
            continue
        colours = [c for cs, _ in lines for c in cs]
        if None in colours:
            problems.append(f"{thing}: a palette line is not loaded")
            continue
        art_sym, def_sym = sets[ts]
        art = tiles_of(nemesis.decompress(extract_levels.stream(rom,
                                                                art_sym))[0])
        defs = b"".join(decompress(extract_levels.stream(rom, def_sym))[0])
        pool = dict(enumerate(art))
        source = [f"tileset {ts} ({asset_names.TILESET_NAMES[ts]}: "
                  f"{art_sym} at tile 0, blocks {def_sym})"]
        if ts in LEVEL_MIST_TILESETS:
            pool.update({LEVEL_MIST[1] + i: t for i, t in enumerate(mist)})
            colours[LEVEL_MIST_ENTRY] = cram_to_rgb(LEVEL_MIST_COLOUR)
            source.append(f"the mist ({LEVEL_MIST[0]}) at tile "
                          f"{LEVEL_MIST[1]:#x}")
        late = [lv["index"] >= stars_from for lv in lvs]
        if any(late) and not all(late):
            problems.append(f"{thing}: levels before and after "
                            f"{LEVEL_STARS_FROM}")
        if all(late):
            pool.update({LEVEL_STARS[1] + i: t for i, t in enumerate(stars)})
            source.append(f"Noah's stars ({LEVEL_STARS[0]}) at tile "
                          f"{LEVEL_STARS[1]:#x}")
        source.append(f"lines 0 and 1 PalettePtrs {FIELD_COMMON} "
                      f"(field_common)")
        if ts in LEVEL_MIST_TILESETS:
            source.append(f"line 1 entry 7 ${LEVEL_MIST_COLOUR:03X}")
        source.append(f"lines 2 and 3 PalettePtrs {pal} ({entry['name']})")

        anim = [an for an in anims
                if any(lv["index"] == an["level"] for lv in lvs)]
        frames = {}             # key -> (pool, file stem)
        if anim:
            an = anim[0]
            if len(anim) > 1 or len(lvs) > 1:
                problems.append(f"{thing}: a tile animation on a palette "
                                f"more than one level uses")
            # the art is the frames end to end (extract_levels.py's
            # TILE_ANIMS: 8 tiles a frame for the sea, 16 for the passage)
            raw = rom.blob(an["source"])
            n = len(raw) // len(an["frames"])
            if n * len(an["frames"]) != len(raw) or n % 32 != 0:
                problems.append(f"{thing}: {an['source']} is not "
                                f"{len(an['frames'])} frames of whole tiles")
            for f in range(len(an["frames"])):
                p = dict(pool)
                chunk = raw[f * n:(f + 1) * n]
                p.update({an["tile"] + i: tile_indices(chunk[i * 32:
                                                             i * 32 + 32])
                          for i in range(n // 32)})
                frames[str(f)] = (p, f"{thing}_{f}")
            source.append(f"the tile animation's frame ({an['source']}) at "
                          f"tile {an['tile']:#x}, a frame each")
        else:
            frames["1"] = (pool, thing)

        across = min(LEVEL_SHEET_BLOCKS, len(defs) // 32) or 1
        used = set()
        for lv in lvs:
            used |= level_blocks_used(a, lv, patches)
        (folder / thing).mkdir(parents=True, exist_ok=True)
        desc_frames = {}
        lacking = set()
        for key, (p, stem) in frames.items():
            w, h, low, high, entries, lack = level_sheet(defs, p, colours,
                                                         across)
            lacking |= lack
            Image.frombytes("RGBA", (w, h), low).save(
                folder / thing / f"{stem}.png")
            Image.frombytes("RGBA", (w, h), high).save(
                folder / thing / f"{stem}_over.png")
            ps2png.write_flat(folder / thing / f"{stem}_entries.png", w, h,
                              entries, colours)
            desc_frames[key] = {"file": f"{stem}.png",
                                "over": f"{stem}_over.png",
                                "entries": f"{stem}_entries.png"}
        drawn = sorted(lacking & used)
        if drawn:
            problems.append(f"{thing}: blocks its levels draw name tiles the "
                            f"pool lacks: {drawn}")
        elif lacking:
            notes.append(f"{thing}: blocks {sorted(lacking)} name tiles the "
                         f"pool lacks (none of its levels draws them)")
        desc = {"thing": thing, "kind": "level",
                "tileset": asset_names.TILESET_NAMES[ts],
                "size": [w, h], "block": [LEVEL_BLOCK_PX, LEVEL_BLOCK_PX],
                "blocks": len(defs) // 32, "across": across,
                "levels": [lv["index"] for lv in lvs],
                "frames": desc_frames, "palette": hex_colours(colours),
                "source": "; ".join(source)}
        write_json(folder / thing / f"{thing}.json", desc)
        made[pal] = thing
    folder.mkdir(parents=True, exist_ok=True)
    index = {str(lv["index"]): made[lv["palette"]] for lv in levels
             if lv["palette"] in made}
    write_json(folder / "levels.json", {"levels": index})
    return len(pairs), notes


# ---- (build 210) Windows and the font: asset_format.md's step 5, its
# extractor. After build 208 the game draws from the tile pool only what
# build 209's survey found there: the font, the ending's credits letters,
# the title's text object and the proportional languages' runs (which are
# drawn from the font's cells and the language's own face). The first
# three become pictures here, and since build 214 the game reads nothing
# else for them.
#
# The font is FontsIconsArt, which every screen with a window puts at tile
# $500 (on the field, in battle, on the title, the game over and the
# ending): 192 cells, every window map byte and every text code a number
# into the one set -- frame parts, icons and letters mixed in a row -- so
# one sheet, laid out as the game numbers its parts, 16 across, a part's
# cell its number. Drawn in line 0 alone and never flipped; line 0 is the
# same on the field, the title, the game over and the ending (field_common's
# and title_screen's first lines), and differs in battle (entry 0 $200,
# entry 6 $444), so the sheet is made in the field's line 0 and its entry
# map says each pixel's entry, the sprites' rule drawing it in battle's.
# On the game over and the ending the game places it with entry 11, the
# fill, made 0 (DrawArtTiles2, ps2.asm:12320): the text sits on the
# picture with no box ("cleared_entry").
#
# The credits letters (loc_B6C2C, EndingCreditsLettersArt) are the
# ending's alone, put over the font's first 26 tiles: the capitals A-Z,
# drawn in line 0 for a capital and in line 1 for a lower-case letter
# (the same capital, entry 1 of line 1 made $A44 by the ending), in the
# title's palette, which the ending loads. Their one entry is 1.
#
# The title's text (Obj_CopyrightText, ps2.asm:8116, and
# Obj_PushStartButton, 8074) is two objects on one map, loc_6D75A, tile
# word $2300: title_copyright_art at $300 in line 1 of the title's
# palette, frame 0 the copyright line, frame 1 PUSH START BUTTON. A sprite
# thing as step 3's, objects/title_text.

FONT_ART = "FontsIconsArt"
FONT_CLEARED_ENTRY = 11             # DrawArtTiles2: the fill
CREDITS_ART = "EndingCreditsLettersArt"
TITLE_SCREEN = 0x01                 # PalettePtrs: Pal_TitleScr
TITLE_TEXT_ART = ("title_copyright_art", 0x300)
TITLE_TEXT_MAP = "loc_6D75A"
SHEET_ACROSS = 16
KATAKANA = ["mo", "ya", "yu", "yo", "ra", "ri", "ru", "re", "ro", "wa",
            "wo", "n", "small_a", "small_i"]
KATAKANA_LATE = ["small_e", "small_o", "small_tsu", "small_ya",
                 "small_yu", "small_yo", "long_vowel"]


def font_names():
    """A name for each of the font's 192 cells, by its number: what the
    game draws it for where it draws it -- the window charset's characters
    (ps2.asm:25824, 'A' $27) by themselves -- and what it shows where the
    game never draws it (the Japanese cartridge's katakana and the copies
    the US font kept)."""
    names = [None] * 192

    def put(first, seq):
        for i, n in enumerate(seq):
            if names[first + i] is not None:
                raise ValueError(f"font cell {first + i:#x} named twice")
            names[first + i] = n

    # WinArt_BattleEmptySpots: the battle's empty party place, 4x4
    put(0x00, [f"empty_place_{i}" for i in range(16)])
    put(0x10, ["B_wide", "C_wide"])
    # loc_114DA: the battle commands' 2x2 icons (WinArt_BattleCommands)
    for i, command in enumerate(("attack", "technique", "item", "defend")):
        put(0x12 + 4 * i, [f"{command}_icon_{k}" for k in range(4)])
    # Map_Cursor_Triangle's 2x2 sprite, its tiles down its columns
    put(0x22, [f"triangle_{k}" for k in range(4)])
    put(0x26, ["fill"])                 # the space; the name entry's cursor
    put(0x27, [chr(ord("A") + i) for i in range(26)])
    put(0x41, [chr(ord("a") + i) for i in range(26)])
    put(0x5B, [",", ".", ";", "\"", "?", "!", "'", "-", "ellipsis_dot",
               "/", "down_triangle", "lamp_housing_left_2",
               "lamp_housing_right_2", "lamp_left_2", "lamp_right_2"])
    # loc_114EA: the battle's status marks over the HP and TP labels
    put(0x6A, ["asleep_0", "asleep_1", "paralysed_0", "paralysed_1",
               "poisoned_0", "poisoned_1", "dead_0", "dead_1",
               "poisoned_2", "poisoned_3", "dead_2", "dead_3"])
    put(0x76, [chr(ord("0") + i) for i in range(10)])
    put(0x80, [":"])
    put(0x81, [f"katakana_{k}" for k in KATAKANA])
    put(0x8F, ["frame_top_dakuten"])
    put(0x90, [f"katakana_{k}" for k in KATAKANA_LATE])
    # the number printers' digits ($97 + the digit: loc_1135A, loc_9746)
    # and the windows' labels (NEXT, HP, TP, LV; label_E the equipped mark)
    put(0x97, [f"number_{i}" for i in range(10)])
    put(0xA1, [f"label_{c}" for c in "ADEHLMNOPSTVWXY"])
    put(0xB0, ["corner_bracket_open", "corner_bracket_close", "slash_2",
               "down_triangle_2", "lamp_housing_left", "lamp_housing_right",
               "lamp_left", "lamp_right", "frame_top_left", "frame_top",
               "frame_top_right", "frame_left", "frame_right",
               "frame_bottom_left", "frame_bottom", "frame_bottom_right"])
    if None in names:
        raise ValueError(f"font cell {names.index(None):#x} has no name")
    return names


def cell_sheet(tiles, colours, across):
    """Tiles laid out `across` a row, a tile a cell, in `colours` (16):
    (w, h, RGBA, entry map), pixel 0 transparent and entry 0."""
    rows = (len(tiles) + across - 1) // across
    w, h = across * 8, rows * 8
    rgba = bytearray(w * h * 4)
    entries = bytearray(w * h)
    for n, t in enumerate(tiles):
        cx, cy = (n % across) * 8, (n // across) * 8
        for y in range(8):
            for x in range(8):
                k = t[y * 8 + x]
                if k == 0:
                    continue
                i = (cy + y) * w + cx + x
                rgba[i * 4:i * 4 + 4] = bytes(colours[k]) + b"\xff"
                entries[i] = k
    return w, h, bytes(rgba), bytes(entries)


def write_cell_sheet(out, thing, tiles, colours, names, lines, extra,
                     source):
    """windows/<thing>/: the sheet, its entry map and its description."""
    import ps2png
    folder = out / "windows" / thing
    folder.mkdir(parents=True, exist_ok=True)
    w, h, rgba, entries = cell_sheet(tiles, colours, SHEET_ACROSS)
    Image.frombytes("RGBA", (w, h), rgba).save(folder / f"{thing}.png")
    ps2png.write_flat(folder / f"{thing}_entries.png", w, h, entries,
                      colours)
    desc = {"thing": thing, "kind": "windows", "size": [w, h],
            "cell": [8, 8], "cells": len(tiles), "across": SHEET_ACROSS,
            "names": names, "lines": lines}
    desc.update(extra)
    desc["frames"] = {"1": {"file": f"{thing}.png",
                            "entries": f"{thing}_entries.png"}}
    desc["palette"] = hex_colours(colours)
    desc["source"] = source
    write_json(folder / f"{thing}.json", desc)


def windows_pictures(a, da, out, ptrs, problems):
    """The font, the credits letters and the title's text. Returns how
    many things."""
    import extract_npcs
    field = palette_for_line(a, FIELD_COMMON, ptrs, 0)[0]
    title = [palette_for_line(a, TITLE_SCREEN, ptrs, line)[0]
             for line in (0, 1)]
    if None in field + title[0] + title[1]:
        problems.append("windows: a palette line is not loaded")
        return 0

    tiles = da.tiles(FONT_ART)
    font = [sum(tiles[i], []) for i in range(da.art_count(FONT_ART))]
    names = font_names()
    if len(font) != len(names):
        problems.append(f"font: {len(font)} tiles, {len(names)} names")
        return 0
    write_cell_sheet(out, "font", font, field, names, [0],
                     {"cleared_entry": FONT_CLEARED_ENTRY},
                     f"{FONT_ART} at tile 0x500, line 0 of PalettePtrs "
                     f"{FIELD_COMMON} (field_common); entry "
                     f"{FONT_CLEARED_ENTRY} cleared on the game over and "
                     f"the ending (DrawArtTiles2)")

    tiles = da.tiles(CREDITS_ART)
    letters = [sum(tiles[i], []) for i in range(da.art_count(CREDITS_ART))]
    if len(letters) != 26:
        problems.append(f"credits_letters: {len(letters)} tiles, not 26")
        return 1
    write_cell_sheet(out, "credits_letters", letters, title[0],
                     [chr(ord("A") + i) for i in range(26)], [0, 1], {},
                     f"{CREDITS_ART} (loc_B6C2C) over the font's first 26 "
                     f"tiles in the ending, line 0 of PalettePtrs "
                     f"{TITLE_SCREEN} (title_screen); a lower-case letter "
                     f"the capital in line 1, its entry 1 $A44")

    art, at = TITLE_TEXT_ART
    pool = art_pool(da, art, at, {})
    frames = {f: (pieces, title[1]) for f, pieces in
              enumerate(extract_npcs.parse_mappings(da.rom, TITLE_TEXT_MAP))}
    if write_sprite_thing(out, "objects", "object", "title_text", frames,
                          pool, at,
                          f"ObjID_CopyrightText (frame 0) and "
                          f"ObjID_PushStartButton5 (frame 1): "
                          f"{TITLE_TEXT_MAP} over {art} at tile {at:#x}, "
                          f"line 1 of PalettePtrs {TITLE_SCREEN} "
                          f"(title_screen)"):
        problems.append("title_text: tiles no art covers")
    return 3


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rom", type=Path, help="the cartridge image")
    ap.add_argument("--assets", default="assets", type=Path)
    ap.add_argument("-o", "--out", default="assets/art", type=Path)
    args = ap.parse_args()

    a = args.assets
    da = DisasmArt(args.rom)
    windows = json.loads((a / "data/portrait_windows.json").read_text())
    portraits = {e["index"]: e for e in
                 json.loads((a / "data/portraits.json").read_text())}
    ptrs = json.loads((a / "palettes/paletteptrs.json").read_text())

    # (build 216) The same files made as one before (assets/art.pack, the
    # game's first start), which the game would read in place of these.
    Path(f"{args.out}.pack").unlink(missing_ok=True)

    index = {}
    made = {}
    problems = []
    for win in windows:
        n = win["portrait"]
        p = portraits.get(n, BUILDING_PORTRAITS.get(n))
        if n in NEVER_SHOWN:
            continue
        if p is None:
            problems.append(f"window {n}: no portrait")
            continue
        thing = make_picture(a, da, args.out, win["art"], p, ptrs, made,
                             problems)
        if thing is not None:
            index[str(n)] = thing
    graph = make_picture(a, da, args.out, LIBRARY_GRAPH["window"],
                         LIBRARY_GRAPH, ptrs, made, problems,
                         LIBRARY_GRAPH["thing"])

    (args.out / "portraits").mkdir(parents=True, exist_ok=True)
    write_json(args.out / "portraits" / "portraits.json",
               {"windows": index, "library_graph": graph})
    print(f"portraits: {len(index)} pictures and the library graph -> "
          f"{args.out / 'portraits'}")
    scenes = [t for t, spec in SCENES.items()
              if scene_picture(a, da, args.out, t, spec, ptrs, problems)]
    print(f"scenes: {len(scenes)} pictures -> {args.out / 'scenes'}")
    monsters, monster_notes = monster_pictures(a, da, args.out, ptrs,
                                               problems)
    poses, pose_notes = battle_party_pictures(a, da, args.out, ptrs,
                                              problems)
    effects, effect_notes = effect_pictures(a, da, args.out, ptrs, problems)
    things, notes = sprite_pictures(a, da, args.out, ptrs, problems,
                                    {"monsters": monsters,
                                     "battle_party": poses,
                                     "effects": effects})
    sheets, level_notes = level_pictures(a, da, args.out, ptrs, problems)
    print(f"sprites: {things} things -> {args.out} (party, people, "
          f"objects)")
    for n in notes:
        print("  " + n)
    print(f"monsters: {len(monsters)} things -> "
          f"{args.out / 'monsters'}")
    for n in monster_notes:
        print("  " + n)
    print(f"battle poses: {len(poses)} things -> "
          f"{args.out / 'battle_party'}")
    for n in pose_notes:
        print("  " + n)
    print(f"effects: {sum(len(t) for t in effects.values())} things -> "
          f"{args.out / 'effects'}")
    for n in effect_notes:
        print("  " + n)
    print(f"levels: {sheets} things -> {args.out / 'levels'}")
    for n in level_notes:
        print("  " + n)
    windows = windows_pictures(a, da, args.out, ptrs, problems)
    print(f"windows: {windows} things -> {args.out / 'windows'} (the font, "
          f"the credits letters) and {args.out / 'objects'} (the title's "
          f"text)")
    for p in problems:
        print("  " + p, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
