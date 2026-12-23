#!/usr/bin/env python3
"""(build 157d) A refused mod is set aside and the game's own read in its
place (docs/mods.md, "When a mod is refused").

  python3 tools/mods_check.py [--game ./ps2_headless] [--frames 3600]
                              [--jobs N] [--keep DIR] [--packed]

The headless game (main.c, the only one that reads a mods folder) from
power-on through the SEGA screen and the title into the attract crawl on
Motavia, once with no mods and once a case: each case puts one broken
file in a scratch mods folder (PS2_MODS) -- a picture, a map, a JSON
file, a script, the credits, each the way a loader refuses it. A case
passes when the game runs to the end, says the mod was set aside, and
plays and draws exactly what it does with no mods (the WAV and the last
frame byte for byte). A last case, an edit the loaders take, must be
named in use, not set aside, and change the last frame: the mods are
still read.

The runs are in one scratch folder holding the tree's assets/ (hard links
where the file system has them), which none of them writes, each with a
mods and a saves folder of its own (PS2_MODS, PS2_SAVES); (until build 214
each made its own assets/). Until 157d only the music was guarded: most of
these cases stopped the game at its start ("game_init" fails; exit 1).

(build 216) With --packed the game's pictures are one file, assets/art.pack,
as its first start makes them, with no assets/art/ at all: every case the
same (tools/picture_pack_check.py runs it so).
"""
import argparse
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import packfile  # noqa: E402

TREE = Path(__file__).resolve().parent.parent


def own(rel):
    return (TREE / "assets" / rel).read_bytes()


def png_bytes(img):
    out = io.BytesIO()
    img.save(out, format="PNG")
    return out.getvalue()


def indexed_png(w, h):
    img = Image.new("P", (w, h), 0)
    img.putpalette([0, 0, 0, 255, 255, 255])
    return png_bytes(img)


def ramp_past_palette():
    """sega_logo_sweep.png with a pixel past its PLTE: three colours, so
    two bits a pixel (Pillow's choice), and a pixel of colour 3."""
    src = Image.open(TREE / "assets/palettes/sega_logo_sweep.png")
    img = Image.new("P", src.size, 0)
    img.putpalette([0, 0, 0, 255, 255, 255, 128, 128, 128])
    img.putpixel((0, 0), 3)
    return png_bytes(img)


def dissolve_short():
    text = own("tables/dissolve_order.json").decode()
    i = text.index('"order"')
    j = text.index("[", text.index("[", i) + 1)        # the first position
    k = text.index("]", j) + 1
    rest = text[k:].lstrip()
    if rest.startswith(","):
        rest = rest[1:]
    return (text[:j] + rest.lstrip()).encode()


def json_unclosed():
    text = own("data/items.json").decode().rstrip()
    return text[:-1].encode()                            # no closing bracket


def tmx_cut():
    data = own("nametables/TitleScrBGTileInd.tmx")
    return data[: len(data) // 2]


def gid_flagged(rel, flag):
    """The map's first non-empty cell with a Tiled flip flag on it."""
    text = own(rel).decode()
    i = text.index('encoding="csv">') + len('encoding="csv">')
    m = re.compile(r"[1-9][0-9]*").search(text, i)
    gid = int(m.group(0)) | flag
    return (text[: m.start()] + str(gid) + text[m.end():]).encode()


def picture_size_wrong():
    text = own("art/scenes/sega_logo/sega_logo.json").decode()
    return re.sub(r'"size":\s*\[[^\]]*\]', '"size": [1, 1]', text,
                  count=1).encode()


def rgba_png(w, h):
    return png_bytes(Image.new("RGBA", (w, h), (255, 0, 255, 255)))


def credits_no_end():
    lines = own("script/ending_credits.txt").decode().split("\n")
    return "\n".join(line for line in lines
                     if line.strip() != "{end}").encode()


def level_no_plane_a():
    return own("levels/00_MotaviaOutside.tmx").decode().replace(
        'name="planeA"', 'name="planeX"').encode()


def palette_inverted(rel="palettes/level_motavia_outside.png"):
    """The control: a palette the loaders take, its colours inverted."""
    src = Image.open(TREE / "assets" / rel)
    pal = src.getpalette()
    src.putpalette([255 - v for v in pal])
    return png_bytes(src)


# name, {path under assets/: bytes}, the loader that refuses it
CASES = [
    # (build 214) The windows' font's entry map; until 213 this and
    # tile_sheet_grid (now a language's face, below) broke the title's
    # tile sheet, which the game reads no more.
    ("png_not_a_png", {"art/windows/font/font_entries.png": b"not a png"},
     "png"),
    ("palette_png_cut", {"palettes/level_motavia_outside.png": None},
     "png"),
    ("ramp_past_palette", {"palettes/sega_logo_sweep.png": None}, "table"),
    ("dissolve_63", {"tables/dissolve_order.json": None}, "table"),
    ("json_unclosed", {"data/items.json": None}, "json"),
    ("tmx_cut", {"nametables/TitleScrBGTileInd.tmx": None}, "tmx"),
    ("nametable_diagonal", {"nametables/SegaLogoTileInd.tmx": None},
     "nametable"),
    ("winmap_flipped", {"winart/WinArt_AmyPortrait.tmx": None}, "winmap"),
    ("picture_size", {"art/scenes/sega_logo/sega_logo.json": None}, "art"),
    ("picture_png_size", {"art/portraits/rolf/rolf.png": None}, "art"),
    ("script_empty", {"script/Script_Opening.txt": b"# nothing\n"},
     "script"),
    ("credits_no_end", {"script/ending_credits.txt": None}, "credits"),
    ("level_no_plane_a", {"levels/00_MotaviaOutside.tmx": None}, "level"),
    # (build 195) A sprite's frame another size than its description's.
    ("sprite_png_size", {"art/party/rolf/rolf_4.png": None}, "art"),
    # (build 196) A coloured thing's "palette" not sixteen colours.
    ("sprite_palette_short", {"art/objects/pump/pump.json": None}, "art"),
    # (build 199) A sprite frame's entry map another size than the frame.
    ("sprite_entries_size", {"art/party/rolf/rolf_4_entries.png": None},
     "art"),
    # (build 206) A level's block sheet another size than its
    # description's: Motavia's, which the crawl is drawn from.
    ("level_sheet_png_size",
     {"art/levels/motavia_outside/motavia_outside_0.png": None}, "art"),
    # (build 214) The ending's credits letters and the title's text, read
    # at the start since their tiles went: a picture another size than its
    # description's.
    ("credits_letters_png_size",
     {"art/windows/credits_letters/credits_letters.png": None}, "art"),
    ("title_text_png_size", {"art/objects/title_text/title_text_0.png": None},
     "art"),
]
MAKE = {
    "palette_png_cut": lambda: own("palettes/level_motavia_outside.png")[:40],
    "ramp_past_palette": ramp_past_palette,
    "dissolve_63": dissolve_short,
    "json_unclosed": json_unclosed,
    "tmx_cut": tmx_cut,
    "nametable_diagonal": lambda: gid_flagged(
        "nametables/SegaLogoTileInd.tmx", 0x20000000),
    "winmap_flipped": lambda: gid_flagged("winart/WinArt_AmyPortrait.tmx",
                                          0x80000000),
    "picture_size": picture_size_wrong,
    "picture_png_size": lambda: rgba_png(8, 8),
    "sprite_png_size": lambda: rgba_png(16, 16),
    "sprite_palette_short": lambda: palette_short("art/objects/pump/pump.json"),
    "sprite_entries_size": lambda: indexed_png(8, 8),
    "level_sheet_png_size": lambda: rgba_png(8, 8),
    "credits_letters_png_size": lambda: rgba_png(8, 8),
    "title_text_png_size": lambda: rgba_png(8, 8),
    "credits_no_end": credits_no_end,
    "level_no_plane_a": level_no_plane_a,
}
CONTROL = ("palette_edited", {"palettes/level_motavia_outside.png": None})
# (build 206) The level's planes are drawn from its block sheet, made in
# the colours the level loads (its description's "palette"): under
# Motavia's palette edited no line holds them, so the crawl is drawn in
# the edited colours -- the last frame the same drawn the palette's way
# (PS2_DRAW=palette). And the sheet painted: Motavia's two pictures, each
# colour inverted, taken and drawn in the crawl (the last frame changed,
# the sound the same).
LEVEL_CONTROL = ("level_sheet_painted",
                 {"art/levels/motavia_outside/motavia_outside_0.png": None,
                  "art/levels/motavia_outside/motavia_outside_0_over.png":
                  None})
# (build 208) The loader out: Motavia's tileset art and its sea's two
# frames, which builds to 207 placed in the tile pool -- the index plane's
# source, so the palette path's -- painted (every index but 0 moved on 7
# in its 1-15). The game reads none of them now: the crawl drawn the
# palette's way is the same as with no mods drawn so, and the sound the
# same. (On build 207's game the last frame differs.)
LEVEL_TILES = ("level_tiles_painted",
               ["tiles/tileset_motavia_outside.png",
                "tiles/anim_motavia_outside_0.png",
                "tiles/anim_motavia_outside_1.png"])
# (build 195) And a sprite's frames painted: Rolf's, each colour inverted,
# taken and drawn. The crawl shows no sprite, so this one and a run with no
# mods start on the map (PS2_LEVEL: Paseo, Rolf at cell 24,24, a
# townsperson beside him) for SPRITE_FRAMES frames.
SPRITE_CONTROL = ("sprite_painted",
                  {f"art/party/rolf/rolf_{n}.png": None for n in range(12)})
SPRITE_LEVEL = "4,24,24"
SPRITE_FRAMES = 240


# (build 196) A coloured thing (a scene object in lines 2 and 3, a thing
# a colour set): the Tubes' locked door's frames painted, in the Tubes in
# front of it, taken and drawn; and the Tubes' palette edited (inverted),
# where no door frame is in the colours its line holds, so the door is
# drawn in the edited colours -- the last frame the same drawn the
# palette's way (PS2_DRAW=palette), where with its frames' own colours
# shown it would not be. (Until build 199 drawn from its tiles; since,
# from its frames through their entry maps.) (The pump, whose description
# the refused case cuts, shows only once Nei is gone, which a level's
# start has not set.)
DOOR_CONTROL = ("door_painted",
                {f"art/objects/openable_door_tubes/openable_door_tubes_{n}.png":
                 None for n in range(4)})
DOOR_PALETTE = "palettes/level_tubes.png"
DOOR_LEVEL = "15,9,17"
# (build 201) The door's description naming no entry maps, under the same
# edited palette: taken, and the door drawn in its frames' own colours
# (there are no tiles under it to give an entry), so the last frame is
# not door_palette_edited's, where the door follows the palette.
DOOR_DESCRIPTION = "art/objects/openable_door_tubes/openable_door_tubes.json"

# (build 197) A monster (docs/asset_format.md, step 3; a picture set an
# enemy, loaded when a battle first asks for it), so these run a battle:
# PS2_BATTLE 1, three Fire Ants from a new game, for MONSTER_FRAMES
# frames (the fade from white, the dissolve, the ants' idle). A frame of
# another size than its own "size", refused and the ant's folder set
# aside -- the battle drawn and played as with no mods; the ant's frames
# painted (inverted), taken and drawn; and the ant's colours edited in
# data/battle.json (each CRAM word's channels inverted), where none of
# its frames is in the colours its line holds, so the ants are drawn in
# the edited colours (from their tiles until build 199; since, from their
# frames through their entry maps) -- the last frame the same drawn the
# palette's way.
MONSTER_BATTLE = "1"
MONSTER_FRAMES = 240
MONSTER_FRAME = "art/monsters/fire_ant/fire_ant_0.png"
MONSTER_CONTROL = ("monster_painted",
                   {f"art/monsters/fire_ant/fire_ant_{n}.png": None
                    for n in range(18)})
MONSTER_COLOURS = "data/battle.json"


# (build 198) The party's battle poses (a picture set a character, loaded
# when a battle first asks for it), in the same battle: a frame of Rolf's
# of another size refused and his folder set aside, the battle as with no
# mods; his seven frames painted (inverted), taken and drawn; and the
# battle palette edited (inverted), so no line holds the colours his
# frames were made in and he is drawn in the edited colours (from his
# tiles until build 199; since, from his frames through their entry
# maps) -- the last frame the same drawn the palette's way. (The
# effects' frames show only in a fight, which these runs never reach; a
# route under the colour check catches one painted, docs/history.md.)
POSE_FRAME = "art/battle_party/rolf/rolf_0.png"
POSE_CONTROL = ("battle_pose_painted",
                {f"art/battle_party/rolf/rolf_{n}.png": None
                 for n in range(7)})
POSE_PALETTE = "palettes/battle.png"

# (build 211) The windows' font (docs/asset_format.md, step 5: the
# windows' cells drawn from its sheet, the tiles the reference), in the
# same battle, whose party windows are on screen: the sheet another size
# than its description's, refused and its folder set aside -- the battle
# as with no mods; and the sheet painted (each colour inverted), taken and
# drawn (the last frame changed, the sound the same). The battle palette
# edited (battle_palette_edited, above) draws the font in the edited
# colours too, the palette's way.
FONT_SHEET = "art/windows/font/font.png"

# (build 214) The loader out: no window drawn over tiles, the Escape menu
# from the font's sheet as well. The three tile sheets the game placed in
# the tile pool until then, none of them a PNG, in the same battle: not
# read, so nothing refused and the battle as with no mods (build 213's
# game reads all three at its start, and sets them aside).
WINDOW_TILES = ("window_tiles_broken",
                {f"tiles/{sheet}.png": b"not a png"
                 for sheet in ("FontsIconsArt", "EndingCreditsLettersArt",
                               "title_copyright_art")})
# The font painted under a language's text: the same battle in RETRANSLATED
# (settings.json), whose names and orders are drawn on the font's parts --
# no pixel of the party's windows left in the stock fill's colour (blue,
# $800; until build 213 each letter's paper was). And a language's face not
# whole tiles, refused: the only tile sheets the game reads now.
HIS_SETTINGS = '{"language": "retranslation"}'
HIS_FACE = "lang/retranslation/font.png"
STOCK_FILL = (0, 0, 144)
PARTY_WINDOWS = (10, 170, 310, 214)     # inside their frames: x0 y0 x1 y1
# The font painted in the Escape menu, opened on the title: the menu drawn
# from it, none of it in the stock fill (until build 214 the menu drew the
# font's tiles, and stayed blue).
MENU_KEYS = "600:ESCAPE"
MENU_FRAMES = 660
WHOLE_FRAME = (0, 0, 320, 224)
# The title's text painted (both frames), the copyright line on the
# finished title drawn from it.
TITLE_TEXT = [f"art/objects/title_text/title_text_{n}.png" for n in range(2)]
TITLE_FRAMES = 1200

FRAME_OF = {}           # each run's last frame, a PPM's bytes


def in_stock_fill(name, box):
    """The pixels of run `name`'s last frame, inside box, in the stock
    font's fill's colour; -1 with no frame."""
    if FRAME_OF.get(name) is None:
        return -1
    raw = Image.open(io.BytesIO(FRAME_OF[name])).convert("RGB").crop(
        box).tobytes()
    fill = bytes(STOCK_FILL)
    return sum(raw[i:i + 3] == fill for i in range(0, len(raw), 3))


def monster_colours_edited():
    """battle.json with the Fire Ant's fifteen colours inverted."""
    data = json.loads(own(MONSTER_COLOURS))
    ant = next(e for e in data["enemies"] if e["label"] == "Enemy_FireAnt")
    ant["palette"] = ["%04X" % (int(c, 16) ^ 0x0EEE) for c in ant["palette"]]
    return (json.dumps(data, indent=2) + "\n").encode()


def palette_short(rel):
    """A coloured thing's description with fifteen colours."""
    desc = json.loads(own(rel))
    desc["palette"] = desc["palette"][:15]
    return (json.dumps(desc, indent=2) + "\n").encode()


def entries_dropped(rel):
    """(build 201) A sprite thing's description whose frames name no
    entry map."""
    desc = json.loads(own(rel))
    for frame in desc["frames"].values():
        frame.pop("entries", None)
    return (json.dumps(desc, indent=2) + "\n").encode()


def tiles_moved(rel):
    """(build 208) A tile sheet with every index but 0 moved on 7 in its
    1-15: the same size and palette, the loaders would take it."""
    src = Image.open(io.BytesIO(own(rel)))
    pal = src.getpalette()
    out = src.point(lambda v: v if v % 16 == 0
                    else (v & ~15) | ((v % 16 - 1 + 7) % 15 + 1))
    out.putpalette(pal)
    return png_bytes(out)


def sprite_inverted(rel):
    r, g, b, a = Image.open(io.BytesIO(own(rel))).convert("RGBA").split()
    inverted = [ch.point(lambda v: 255 - v) for ch in (r, g, b)]
    return png_bytes(Image.merge("RGBA", (*inverted, a)))


def link_tree(dst, packed=False):
    """assets/ into dst: hard links, or copies where links fail. (build 216)
    `packed`: assets/art/'s files in assets/art.pack instead."""
    if packed:
        art = TREE / "assets/art"
        (dst / "assets").mkdir()
        (dst / "assets" / packfile.PICTURES).write_bytes(packfile.pack_bytes(
            (p.relative_to(TREE).as_posix(), p.read_bytes())
            for p in sorted(art.rglob("*")) if p.is_file()))
    def link(src, to):
        try:
            os.link(src, to)
        except OSError:
            shutil.copy2(src, to)
    shutil.copytree(TREE / "assets", dst / "assets", copy_function=link,
                    dirs_exist_ok=packed,
                    ignore=lambda d, names: ["art"] if packed
                    and Path(d) == TREE / "assets" else [])


def run(game, base, frames, name, mods, keep, level=None, draw=None,
        battle=None, settings=None, raw=None):
    """One run of the game in `base`, whose assets/ every run reads and
    none writes, with a mods and a saves folder of its own. (build 214:
    until then each run made its own assets/, much of the check's
    time.)"""
    scratch = Path(tempfile.mkdtemp(prefix=f"mods_{name}_",
                                    dir=keep if keep else None))
    try:
        modsdir = scratch / "mods"
        modsdir.mkdir()
        (scratch / "saves").mkdir()
        for rel, data in mods.items():
            f = modsdir / rel
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(data)
        env = dict(os.environ, PS2_FRAMES=str(frames),
                   PS2_WAV=str(scratch / "out.wav"),
                   PS2_OUT=str(scratch / "out.ppm"),
                   PS2_MODS=str(modsdir), PS2_SAVES=str(scratch / "saves"))
        if level is not None:
            env["PS2_LEVEL"] = level
        if draw is not None:
            env["PS2_DRAW"] = draw
        if battle is not None:
            env["PS2_BATTLE"] = battle
        if settings is not None:                        # (build 214)
            (scratch / "saves" / "settings.json").write_text(settings)
        if raw is not None:
            env["PS2_RAW"] = raw
        p = subprocess.run([game], cwd=base, env=env, capture_output=True,
                           text=True, timeout=900)
        if keep:
            (scratch / "stderr.txt").write_text(p.stderr)
        digest = {}
        for out in ("out.wav", "out.ppm"):
            f = scratch / out
            digest[out] = (hashlib.sha256(f.read_bytes()).hexdigest()
                           if f.exists() else None)
        last = scratch / "out.ppm"
        FRAME_OF[name] = last.read_bytes() if last.exists() else None
        return p.returncode, p.stderr, digest
    finally:
        if not keep:
            shutil.rmtree(scratch, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default="./ps2_headless")
    ap.add_argument("--frames", type=int, default=3600)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--keep", default=None,
                    help="keep each run's scratch folder under DIR")
    ap.add_argument("--packed", action="store_true",
                    help="the game's pictures in one file")
    a = ap.parse_args()
    game = str(Path(a.game).resolve())
    if a.keep:
        Path(a.keep).mkdir(parents=True, exist_ok=True)

    cases = []
    for name, files, kind in CASES:
        mods = {rel: (data if data is not None else MAKE[name]())
                for rel, data in files.items()}
        cases.append((name, mods, kind))
    control_mods = {rel: palette_inverted() for rel in CONTROL[1]}
    level_mods = {rel: sprite_inverted(rel) for rel in LEVEL_CONTROL[1]}
    tiles_mods = {rel: tiles_moved(rel) for rel in LEVEL_TILES[1]}
    sprite_mods = {rel: sprite_inverted(rel) for rel in SPRITE_CONTROL[1]}
    door_mods = {rel: sprite_inverted(rel) for rel in DOOR_CONTROL[1]}
    tubes_mods = {DOOR_PALETTE: palette_inverted(DOOR_PALETTE)}
    door_no_entries = dict(tubes_mods)
    door_no_entries[DOOR_DESCRIPTION] = entries_dropped(DOOR_DESCRIPTION)
    monster_size = {MONSTER_FRAME: rgba_png(8, 8)}
    monster_mods = {rel: sprite_inverted(rel) for rel in MONSTER_CONTROL[1]}
    ant_colours = {MONSTER_COLOURS: monster_colours_edited()}
    pose_size = {POSE_FRAME: rgba_png(8, 8)}
    pose_mods = {rel: sprite_inverted(rel) for rel in POSE_CONTROL[1]}
    battle_palette = {POSE_PALETTE: palette_inverted(POSE_PALETTE)}
    font_size = {FONT_SHEET: rgba_png(8, 8)}
    font_mods = {FONT_SHEET: sprite_inverted(FONT_SHEET)}
    face_grid = {HIS_FACE: indexed_png(7, 7)}
    text_mods = {rel: sprite_inverted(rel) for rel in TITLE_TEXT}

    jobs = [("none", {}, a.frames, None, None, None)] \
        + [(n, m, a.frames, None, None, None) for n, m, _ in cases] \
        + [(CONTROL[0], control_mods, a.frames, None, None, None),
           # (build 206) the level's sheet
           ("palette_edited_drawn_by_palette", control_mods, a.frames,
            None, "palette", None),
           (LEVEL_CONTROL[0], level_mods, a.frames, None, None, None),
           # (build 208) the level's tiles, no longer read
           ("none_drawn_by_palette", {}, a.frames, None, "palette", None),
           (LEVEL_TILES[0], tiles_mods, a.frames, None, "palette", None),
           ("none_on_the_map", {}, SPRITE_FRAMES, SPRITE_LEVEL, None, None),
           (SPRITE_CONTROL[0], sprite_mods, SPRITE_FRAMES, SPRITE_LEVEL,
            None, None),
           ("none_by_the_door", {}, SPRITE_FRAMES, DOOR_LEVEL, None, None),
           (DOOR_CONTROL[0], door_mods, SPRITE_FRAMES, DOOR_LEVEL, None,
            None),
           ("door_palette_edited", tubes_mods, SPRITE_FRAMES, DOOR_LEVEL,
            None, None),
           ("door_palette_edited_drawn_by_palette", tubes_mods,
            SPRITE_FRAMES, DOOR_LEVEL, "palette", None),
           ("door_no_entries", door_no_entries, SPRITE_FRAMES, DOOR_LEVEL,
            None, None),
           # (build 197) the monsters, in a battle
           ("none_in_battle", {}, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           ("monster_png_size", monster_size, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           (MONSTER_CONTROL[0], monster_mods, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           ("monster_colours_edited", ant_colours, MONSTER_FRAMES, None,
            None, MONSTER_BATTLE),
           ("monster_colours_edited_drawn_by_palette", ant_colours,
            MONSTER_FRAMES, None, "palette", MONSTER_BATTLE),
           # (build 198) the party's battle poses, in the same battle
           ("battle_pose_png_size", pose_size, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           (POSE_CONTROL[0], pose_mods, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           ("battle_palette_edited", battle_palette, MONSTER_FRAMES, None,
            None, MONSTER_BATTLE),
           ("battle_palette_edited_drawn_by_palette", battle_palette,
            MONSTER_FRAMES, None, "palette", MONSTER_BATTLE),
           # (build 211) the windows' font, in the same battle
           ("font_png_size", font_size, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           ("font_painted", font_mods, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           # (build 214) no tiles under a window; the font under a
           # language's text and in the Escape menu; the title's text
           (WINDOW_TILES[0], WINDOW_TILES[1], MONSTER_FRAMES, None, None,
            MONSTER_BATTLE),
           ("none_in_his_language", {}, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE, HIS_SETTINGS),
           ("tile_sheet_grid", face_grid, MONSTER_FRAMES, None, None,
            MONSTER_BATTLE, HIS_SETTINGS),
           ("font_painted_in_his_language", font_mods, MONSTER_FRAMES, None,
            None, MONSTER_BATTLE, HIS_SETTINGS),
           ("none_in_the_menu", {}, MENU_FRAMES, None, None, None, None,
            MENU_KEYS),
           ("font_painted_in_the_menu", font_mods, MENU_FRAMES, None, None,
            None, None, MENU_KEYS),
           ("none_on_the_title", {}, TITLE_FRAMES, None, None, None),
           ("title_text_painted", text_mods, TITLE_FRAMES, None, None,
            None)]
    with tempfile.TemporaryDirectory(prefix="mods_game_") as base, \
            ThreadPoolExecutor(a.jobs) as ex:
        link_tree(Path(base), a.packed)
        results = dict(zip([j[0] for j in jobs],
                           ex.map(lambda j: run(game, base, j[2], j[0], j[1],
                                                a.keep, *j[3:]), jobs)))

    rc0, err0, base = results["none"]
    good = rc0 == 0 and base["out.wav"] is not None
    print(f"{'ok  ' if good else 'FAIL'} no mods: exit {rc0}, "
          f"{a.frames} frames")
    for name, mods, kind in cases:
        rc, err, dig = results[name]
        rel = next(iter(mods))
        aside = f"{rel} set aside" in err.replace("\\", "/")
        said = "refused (above)" in err
        same = dig == base
        ok = rc == 0 and aside and said and same
        good = good and ok
        why = [] if ok else [f"exit {rc}"] + \
            (["not set aside"] if not aside else []) + \
            (["no refusal said"] if not said else []) + \
            (["output differs"] if not same else [])
        print(f"{'ok  ' if ok else 'FAIL'} {name} ({kind}): {rel}"
              + ("" if ok else " -- " + ", ".join(why)))
    rc, err, dig = results[CONTROL[0]]
    rel = next(iter(CONTROL[1]))
    in_use = f"{rel} in place of the game's own" in err.replace("\\", "/")
    aside = "set aside" in err
    # (build 206) The crawl is drawn from Motavia's sheet: in the edited
    # colours, as the palette's way draws it.
    rc_p, _, by_palette = results["palette_edited_drawn_by_palette"]
    same = dig["out.ppm"] == by_palette["out.ppm"]
    ok = (rc == 0 and rc_p == 0 and in_use and not aside
          and dig["out.ppm"] != base["out.ppm"] and same)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {CONTROL[0]} (taken): {rel} in use, "
          f"the last frame {'changed' if dig['out.ppm'] != base['out.ppm'] else 'the same'}, "
          f"{'the same' if same else 'not the same'} drawn the palette's way")
    # (build 206) Motavia's sheet painted, taken and drawn.
    rc, err, dig = results[LEVEL_CONTROL[0]]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in LEVEL_CONTROL[1])
    aside = "set aside" in err
    changed = dig["out.ppm"] != base["out.ppm"]
    same_wav = dig["out.wav"] == base["out.wav"]
    ok = (rc == 0 and used == len(LEVEL_CONTROL[1]) and not aside
          and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {LEVEL_CONTROL[0]} (taken): "
          f"{used} of {len(LEVEL_CONTROL[1])} pictures in use, the last "
          f"frame {'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    # (build 208) Motavia's tiles painted, and not read: drawn the
    # palette's way, the crawl as with no mods.
    rc_n, _, none_p = results["none_drawn_by_palette"]
    rc, err, dig = results[LEVEL_TILES[0]]
    aside = "set aside" in err
    same = dig == none_p
    ok = rc == 0 and rc_n == 0 and not aside and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {LEVEL_TILES[0]} (not read): "
          f"{len(LEVEL_TILES[1])} tile sheets painted, drawn the palette's "
          f"way the last frame "
          f"{'the same' if dig['out.ppm'] == none_p['out.ppm'] else 'changed'}"
          f", the sound "
          f"{'the same' if dig['out.wav'] == none_p['out.wav'] else 'changed'}"
          + (", something set aside" if aside else ""))
    rc_map, _, on_map = results["none_on_the_map"]
    rc, err, dig = results[SPRITE_CONTROL[0]]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in SPRITE_CONTROL[1])
    aside = "set aside" in err
    changed = dig["out.ppm"] != on_map["out.ppm"]
    same_wav = dig["out.wav"] == on_map["out.wav"]
    ok = (rc == 0 and rc_map == 0 and used == len(SPRITE_CONTROL[1])
          and not aside and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {SPRITE_CONTROL[0]} (taken): "
          f"{used} of {len(SPRITE_CONTROL[1])} frames in use, the last frame "
          f"{'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    # (build 196) The door's frames painted, taken; the palette edited,
    # the door in its colours.
    rc_door, _, by_door = results["none_by_the_door"]
    rc, err, dig = results[DOOR_CONTROL[0]]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in DOOR_CONTROL[1])
    aside = "set aside" in err
    changed = dig["out.ppm"] != by_door["out.ppm"]
    same_wav = dig["out.wav"] == by_door["out.wav"]
    ok = (rc == 0 and rc_door == 0 and used == len(DOOR_CONTROL[1])
          and not aside and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {DOOR_CONTROL[0]} (taken): "
          f"{used} of {len(DOOR_CONTROL[1])} frames in use, the last frame "
          f"{'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    rc, err, dig = results["door_palette_edited"]
    rc_p, _, by_palette = results["door_palette_edited_drawn_by_palette"]
    rel = DOOR_PALETTE
    in_use = f"{rel} in place of the game's own" in err.replace("\\", "/")
    aside = "set aside" in err
    changed = dig["out.ppm"] != by_door["out.ppm"]
    same = dig["out.ppm"] == by_palette["out.ppm"]
    ok = rc == 0 and rc_p == 0 and in_use and not aside and changed and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} door_palette_edited (taken): {rel} in "
          f"use, the last frame {'changed' if changed else 'the same'}, "
          f"{'the same' if same else 'not the same'} drawn the palette's way")
    # (build 201) No entry maps: the door keeps its own colours.
    rc, err, dig_n = results["door_no_entries"]
    in_use = all(f"{r} in place of the game's own" in err.replace("\\", "/")
                 for r in door_no_entries)
    aside = "set aside" in err
    own_colours = dig_n["out.ppm"] != dig["out.ppm"]
    ok = rc == 0 and in_use and not aside and own_colours
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} door_no_entries (taken): "
          f"{DOOR_DESCRIPTION} with no entry maps in use, the door "
          f"{'in its own colours' if own_colours else 'as the palette has it'}")
    # (build 197) The monsters: a frame refused, the ant painted, its
    # colours edited.
    rc_b, _, in_battle = results["none_in_battle"]
    rc, err, dig = results["monster_png_size"]
    aside = f"{MONSTER_FRAME} set aside" in err.replace("\\", "/")
    said = "refused (above)" in err
    same = dig == in_battle
    ok = rc == 0 and rc_b == 0 and aside and said and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} monster_png_size (art): "
          f"{MONSTER_FRAME}" + ("" if ok else
                                f" -- exit {rc}, set aside {aside}, "
                                f"said {said}, the same {same}"))
    rc, err, dig = results[MONSTER_CONTROL[0]]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in MONSTER_CONTROL[1])
    aside = "set aside" in err
    changed = dig["out.ppm"] != in_battle["out.ppm"]
    same_wav = dig["out.wav"] == in_battle["out.wav"]
    ok = (rc == 0 and rc_b == 0 and used == len(MONSTER_CONTROL[1])
          and not aside and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {MONSTER_CONTROL[0]} (taken): "
          f"{used} of {len(MONSTER_CONTROL[1])} frames in use, the last "
          f"frame {'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    rc, err, dig = results["monster_colours_edited"]
    rc_p, _, by_palette = results["monster_colours_edited_drawn_by_palette"]
    in_use = (f"{MONSTER_COLOURS} in place of the game's own"
              in err.replace("\\", "/"))
    aside = "set aside" in err
    changed = dig["out.ppm"] != in_battle["out.ppm"]
    same = dig["out.ppm"] == by_palette["out.ppm"]
    ok = rc == 0 and rc_p == 0 and in_use and not aside and changed and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} monster_colours_edited (taken): "
          f"{MONSTER_COLOURS} in use, the last frame "
          f"{'changed' if changed else 'the same'}, "
          f"{'the same' if same else 'not the same'} drawn the palette's way")
    # (build 198) The party's battle poses: a frame refused, Rolf painted,
    # the battle palette edited.
    rc, err, dig = results["battle_pose_png_size"]
    aside = f"{POSE_FRAME} set aside" in err.replace("\\", "/")
    said = "refused (above)" in err
    same = dig == in_battle
    ok = rc == 0 and rc_b == 0 and aside and said and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} battle_pose_png_size (art): "
          f"{POSE_FRAME}" + ("" if ok else
                             f" -- exit {rc}, set aside {aside}, "
                             f"said {said}, the same {same}"))
    rc, err, dig = results[POSE_CONTROL[0]]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in POSE_CONTROL[1])
    aside = "set aside" in err
    changed = dig["out.ppm"] != in_battle["out.ppm"]
    same_wav = dig["out.wav"] == in_battle["out.wav"]
    ok = (rc == 0 and rc_b == 0 and used == len(POSE_CONTROL[1])
          and not aside and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {POSE_CONTROL[0]} (taken): "
          f"{used} of {len(POSE_CONTROL[1])} frames in use, the last "
          f"frame {'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    rc, err, dig = results["battle_palette_edited"]
    rc_p, _, by_palette = results["battle_palette_edited_drawn_by_palette"]
    in_use = (f"{POSE_PALETTE} in place of the game's own"
              in err.replace("\\", "/"))
    aside = "set aside" in err
    changed = dig["out.ppm"] != in_battle["out.ppm"]
    same = dig["out.ppm"] == by_palette["out.ppm"]
    ok = rc == 0 and rc_p == 0 and in_use and not aside and changed and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} battle_palette_edited (taken): "
          f"{POSE_PALETTE} in use, the last frame "
          f"{'changed' if changed else 'the same'}, "
          f"{'the same' if same else 'not the same'} drawn the palette's way")
    # (build 211) The windows' font: refused, then painted.
    rc, err, dig = results["font_png_size"]
    aside = f"{FONT_SHEET} set aside" in err.replace("\\", "/")
    said = "refused (above)" in err
    same = dig == in_battle
    ok = rc == 0 and rc_b == 0 and aside and said and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} font_png_size (art): {FONT_SHEET}"
          + ("" if ok else f" -- exit {rc}, set aside {aside}, said {said}, "
                           f"the same {same}"))
    rc, err, dig = results["font_painted"]
    in_use = (f"{FONT_SHEET} in place of the game's own"
              in err.replace("\\", "/"))
    aside = "set aside" in err
    changed = dig["out.ppm"] != in_battle["out.ppm"]
    same_wav = dig["out.wav"] == in_battle["out.wav"]
    ok = (rc == 0 and rc_b == 0 and in_use and not aside and changed
          and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} font_painted (taken): {FONT_SHEET} "
          f"in use, the last frame {'changed' if changed else 'the same'}, "
          f"the sound {'the same' if same_wav else 'changed'}")
    # (build 214) The windows' tile sheets broken, and not read.
    rc, err, dig = results[WINDOW_TILES[0]]
    aside = "set aside" in err
    same = dig == in_battle
    ok = rc == 0 and rc_b == 0 and not aside and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} {WINDOW_TILES[0]} (not read): "
          f"{len(WINDOW_TILES[1])} tile sheets no PNGs, "
          f"{'something' if aside else 'nothing'} set aside, the battle "
          f"{'the same' if same else 'not the same'}")
    # A language's face refused, and the font painted under its text.
    rc_h, _, in_his = results["none_in_his_language"]
    rc, err, dig = results["tile_sheet_grid"]
    aside = f"{HIS_FACE} set aside" in err.replace("\\", "/")
    said = "refused (above)" in err
    same = dig == in_his
    ok = rc == 0 and rc_h == 0 and aside and said and same
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} tile_sheet_grid (tileset): {HIS_FACE}"
          + ("" if ok else f" -- exit {rc}, set aside {aside}, said {said}, "
                           f"the same {same}"))
    # (Its own look, not the stock language's: the run is in RETRANSLATED.)
    his = in_his["out.ppm"] != in_battle["out.ppm"]
    for name, none, rel, box, where in (
            ("font_painted_in_his_language", "none_in_his_language",
             FONT_SHEET, PARTY_WINDOWS, "the party's windows"),
            ("font_painted_in_the_menu", "none_in_the_menu", FONT_SHEET,
             WHOLE_FRAME, "the Escape menu")):
        rc_n, _, before = results[none]
        rc, err, dig = results[name]
        in_use = f"{rel} in place of the game's own" in err.replace("\\", "/")
        aside = "set aside" in err
        same_wav = dig["out.wav"] == before["out.wav"]
        stock = in_stock_fill(none, box)
        left = in_stock_fill(name, box)
        ok = (rc == 0 and rc_n == 0 and in_use and not aside and same_wav
              and his and stock > 0 and left == 0)
        good = good and ok
        print(f"{'ok  ' if ok else 'FAIL'} {name} (taken): {rel} in use, "
              f"{left} of {stock} pixels of {where} left in the stock fill, "
              f"the sound {'the same' if same_wav else 'changed'}")
    # The title's text painted.
    rc_t, _, on_title = results["none_on_the_title"]
    rc, err, dig = results["title_text_painted"]
    used = sum(f"{r} in place of the game's own" in err.replace("\\", "/")
               for r in TITLE_TEXT)
    aside = "set aside" in err
    changed = dig["out.ppm"] != on_title["out.ppm"]
    same_wav = dig["out.wav"] == on_title["out.wav"]
    ok = (rc == 0 and rc_t == 0 and used == len(TITLE_TEXT) and not aside
          and changed and same_wav)
    good = good and ok
    print(f"{'ok  ' if ok else 'FAIL'} title_text_painted (taken): "
          f"{used} of {len(TITLE_TEXT)} frames in use, the last frame "
          f"{'changed' if changed else 'the same'}, the sound "
          f"{'the same' if same_wav else 'changed'}")
    print("PASS" if good else "FAIL")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
