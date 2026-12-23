#!/usr/bin/env python3
"""(build 217) The cartridge's art packed back from the pictures.

    python3 tools/pack_art.py ROM [--assets assets] [--verbose]

The game draws from pictures (assets/art/) and the tree keeps no tile
sheets: this is the way back, for the round trip (tools/roundtrip.py's
"cartridge art", which calls it) and for a hacker who wants tiles again. It
is extract_pictures.py the other way round. Every picture is read as the
game reads it, and the files that say how the cartridge puts the same thing
on the screen -- the block definitions, the maps of the windows and the
screens, the sprites' frames and the enemies' maps in the JSON, the art
lists' tiles -- say which tile of which block of art each 8x8 piece of it
is, and how it is flipped. So each picture gives the tiles it shows, and a
tile shown in several pictures has to be the same in all of them.

What a pixel of a picture says of its tile's pixel:

* where the picture has an entry map (the sprites, the monsters, the
  levels, the windows), the palette entry it holds; the picture's own
  colour has to be that entry's in the colours its description gives, and
  nothing where the entry is 0;
* a portrait or a cut-scene picture has none: the entries of its palette
  line that hold the pixel's colour, narrowed by its slot map where it has
  one. Two entries of one colour cannot be told apart unless another
  picture of the same tile, in another palette, tells them;
* where pieces overlap (sprites; the first in front), a transparent pixel
  is entry 0 in all of them, and a drawn one is the first piece's that is
  not blank there -- known once every piece in front of it is, from the
  other places its tile is shown (solve).

Three things no picture can give, and EXPECTED lists them, so that a change
in what is given is noticed: a blank tile no block and no map names; a pixel
under another piece in every frame that has it; and a tile drawn over by an
animation's from the first field on (Motavia's sea), which the cartridge
holds twice -- its other copy is packed, and has to be the same.

The tree has no file for one map, the title's text (loc_6D75A: two frames
of sprite pieces, extract_pictures.py's): it is read from the cartridge, as
is where Noah's levels begin.
"""

import argparse
import json
import sys
from pathlib import Path

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).parent))
import extract_npcs  # noqa: E402
import extract_pictures as pictures  # noqa: E402
from disasm_art import DisasmArt  # noqa: E402

# What the pictures do not give, by block of art: (tiles no picture shows,
# all blank; pixels under other pieces wherever they are drawn; tiles an
# animation draws over, their copies packed).
EXPECTED = {
    "SegaLogoArt": (1, 0, 0),               # its blank tile
    "SlasherAttackArt": (0, 21, 0),         # in two tiles, behind others
    "tileset_dezolis_skure": (16, 0, 0),    # tiles no block names
    "tileset_motavia_dungeons": (6, 0, 0),
    "tileset_motavia_outside": (0, 0, 8),   # the sea, its frame 0
}

ANY = 0xFFFF                                # a pixel not known: 16 entries
BLANK = 1                                   # entry 0
ONE_PIECE = b"\x01" * 64

# An entry map's index -> the entries it can be: a sprite's 0-15, a level's
# line * 16 + entry.
ENTRY_MASKS = [1 << (i & 15) for i in range(256)]


def colours_of(texts):
    return [tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) for c in texts]


def drawn_as(entries, colours):
    """The RGBA picture an entry map makes in `colours`: nothing at 0."""
    p = entries.copy()
    p.putpalette([v for c in colours for v in c])
    out = Image.new("RGBA", entries.size, (0, 0, 0, 0))
    out.paste(p.convert("RGB"), (0, 0), entries.point([0] + [255] * 255, "L"))
    return out


class Packer:
    """The tiles of every block of art, filled in a picture at a time.

    `counts`: {block: its tiles}. A tile known of is 64 masks of the entries
    its pixels can be."""

    def __init__(self, counts):
        self.counts = counts
        self.tiles = {name: [None] * n for name, n in counts.items()}
        self.covered = {}       # a tile an animation's goes over -> that one
        self.problems = []
        self.pictures = 0
        self.unsolved = []      # (mask, [(tile, pixel), front first], where)
        self._told = set()

    def pool(self, *arts):
        """{VRAM tile: (block, tile)}: each (block, first tile) placed in
        turn, a later one over an earlier."""
        out = {}
        for name, at in arts:
            for i in range(self.counts[name]):
                out[at + i] = (name, i)
        return out

    def problem(self, text):
        self.problems.append(text)

    def picture(self, where, size, codes, masks, places):
        """One picture: `codes` a byte a pixel, `masks` what each says (0
        blank); `places` its tiles, the front ones first: (block and tile,
        x, y, flipped across, down)."""
        self.pictures += 1
        w, h = size
        pieces = bytearray(w * h)           # how many cover each pixel, to 2
        overlap = False
        for _, x, y, _, _ in places:
            for o in range(y * w + x, (y + 8) * w + x, w):
                if any(pieces[o:o + 8]):
                    overlap = True
                    pieces[o:o + 8] = bytes(2 if v else 1
                                            for v in pieces[o:o + 8])
                else:
                    pieces[o:o + 8] = ONE_PIECE[:8]
        nowhere = pieces.translate(b"\xff" + b"\x00" * 255)
        if int.from_bytes(nowhere, "big") & int.from_bytes(codes, "big"):
            self.problem(f"{where}: a pixel is drawn where no tile is")

        shared = {}
        for at, x, y, flip_h, flip_v in places:
            rows = [(y + (7 - r if flip_v else r)) * w + x for r in range(8)]
            step = -1 if flip_h else 1
            px = b"".join([codes[o:o + 8][::step] for o in rows])
            cover = b"".join([pieces[o:o + 8][::step] for o in rows]) \
                if overlap else ONE_PIECE
            alone = cover == ONE_PIECE
            if alone and masks is ENTRY_MASKS:
                if (at, px) in self._told:
                    continue
                self._told.add((at, px))
            name, n = at
            tile = self.tiles[name][n]
            if tile is None:
                tile = self.tiles[name][n] = [ANY] * 64
            for i in range(64):
                if cover[i] == 1:
                    left = tile[i] & masks[px[i]]
                    if left == 0:
                        self.problem(f"{where}: {name} tile {n} is not the "
                                     f"tile the other pictures of it show")
                        break
                    tile[i] = left
                else:
                    o = rows[i // 8] + (7 - i % 8 if flip_h else i % 8)
                    shared.setdefault(o, []).append((tile, i))
        for o, stack in shared.items():
            self.unsolved.append((masks[codes[o]], stack, where))

    def solve(self):
        """The pixels where pieces overlap, until none gives more."""
        moved = True
        while moved:
            moved = False
            left = []
            for shown, stack, where in self.unsolved:
                if shown == BLANK:
                    # nothing drawn: every piece is blank there
                    if any(not tile[i] & BLANK for tile, i in stack):
                        self.problem(f"{where}: a pixel is not drawn that "
                                     f"a tile there draws")
                    for tile, i in stack:
                        tile[i] = BLANK
                    moved = True
                    continue
                can = []
                for tile, i in stack:
                    if tile[i] & shown:
                        can.append((tile, i))
                    elif tile[i] & BLANK and tile[i] != BLANK:
                        tile[i] = BLANK     # not what shows: seen through
                        moved = True
                    if not tile[i] & BLANK:
                        break               # drawn: it hides the rest
                if not can:
                    self.problem(f"{where}: no tile there gives a pixel "
                                 f"that is drawn")
                elif len(can) == 1:
                    tile, i = can[0]
                    moved = moved or tile[i] & ~shown != 0
                    tile[i] &= shown
                else:
                    left.append((shown, stack, where))
            self.unsolved = left


class Tree:
    """The tree's files, each JSON read once."""

    def __init__(self, assets):
        self.assets = Path(assets)
        self._json = {}

    def json(self, path):
        if path not in self._json:
            self._json[path] = json.loads((self.assets / path).read_text())
        return self._json[path]

    def thing(self, folder):
        """(the folder, its description) of assets/art/<folder>/."""
        name = folder.rsplit("/", 1)[-1]
        return self.assets / "art" / folder, \
            self.json(f"art/{folder}/{name}.json")


# ---- the portraits and the cut-scene pictures: a colour a pixel

def colour_picture(p, folder, frame, colours, slots):
    """(size, codes, masks) of a picture with no entry map, in the 16
    `colours` of its line (None for one its palette does not load);
    `slots`, the entries its slot map tells."""
    im = Image.open(folder / frame["file"]).convert("RGBA")
    raw = im.tobytes()
    size = im.size
    told = bytes(size[0] * size[1])
    if "slots" in frame:
        with Image.open(folder / frame["slots"]) as sm:
            told = sm.tobytes()
    elif slots:
        p.problem(f"{frame['file']}: no slot map")
        slots = set()
    codes = bytearray(len(told))
    masks, seen = [BLANK], {(b"\x00\x00\x00\x00", 0): 0}
    for o, slot in enumerate(told):
        key = (raw[o * 4:o * 4 + 4], slot)
        code = seen.get(key)
        if code is None:
            can = sum(1 << e for e in range(1, 16) if colours[e] is not None
                      and bytes(colours[e]) + b"\xff" == key[0]
                      and (e == slot if slot else e not in slots))
            if can == 0:
                p.problem(f"{frame['file']}: a pixel #{key[0].hex()}, slot "
                          f"{slot}, is no entry of its palette")
            code = seen[key] = len(masks)
            masks.append(can or ANY)
        codes[o] = code
    return size, bytes(codes), masks


def portraits(p, tree):
    a = tree.assets
    index = tree.json("art/portraits/portraits.json")
    ptrs = tree.json("palettes/paletteptrs.json")
    listed = {e["index"]: e for e in tree.json("data/portraits.json")}
    shown = [(w["art"], listed.get(w["portrait"],
                                   pictures.BUILDING_PORTRAITS.get(
                                       w["portrait"])),
              index["windows"][str(w["portrait"])])
             for w in tree.json("data/portrait_windows.json")
             if str(w["portrait"]) in index["windows"]]
    shown.append((pictures.LIBRARY_GRAPH["window"], pictures.LIBRARY_GRAPH,
                  index["library_graph"]))
    for window, portrait, thing in shown:
        folder, desc = tree.thing(f"portraits/{thing}")
        sets, w, h, gids = pictures.tmx_layer(a / "winart" / f"{window}.tmx")
        colours, _ = pictures.palette_line(a, portrait["palette"], ptrs)
        art = portrait["art"]
        left, top = desc["at"][0] - 1, desc["at"][1]
        places = []
        for r in range(1, h - 1):
            for c in range(w):
                gid = gids[r * w + c]
                first, base = max(t for t in sets if t[0] <= gid)
                n = gid - first + base - portrait.get("art_byte", 0)
                if 0 <= n < p.counts[art]:
                    places.append(((art, n), (c - left) * 8, (r - top) * 8,
                                   False, False))
        p.picture(thing, *colour_picture(p, folder, desc["frames"]["1"],
                                         colours,
                                         pictures.SLOTS.get(thing, set())),
                  places)


def scenes(p, tree):
    a = tree.assets
    ptrs = tree.json("palettes/paletteptrs.json")
    for thing, spec in pictures.SCENES.items():
        folder, desc = tree.thing(f"scenes/{thing}")
        sets, w, h, gids = pictures.nametable_tmx(
            a / "nametables" / f"{spec['nametable']}.tmx")
        (line, palette), = spec["palettes"].items()
        colours, _ = pictures.palette_for_line(a, palette, ptrs, line)
        left, top = desc["at"]
        for key, first_row in spec.get("frames", {"1": 0}).items():
            size, codes, masks = colour_picture(
                p, folder, desc["frames"][key], colours,
                pictures.SLOTS.get(thing, set()))
            places = []
            for r in range(spec.get("rows", h)):
                for c in range(w):
                    word = gids[(first_row + r) * w + c]
                    gid = word & ~(pictures.H_FLIP | pictures.V_FLIP)
                    x, y = (c - left) * 8, (r - top) * 8
                    if gid == 0 or not (0 <= x < size[0]
                                        and 0 <= y < size[1]):
                        continue
                    first, _, sheet = max((t for t in sets if t[0] <= gid),
                                          key=lambda t: t[0])
                    if gid - first < p.counts[sheet.stem]:
                        places.append(((sheet.stem, gid - first), x, y,
                                       word & pictures.H_FLIP != 0,
                                       word & pictures.V_FLIP != 0))
            p.picture(f"{thing} {key}", size, codes, masks, places)


# ---- the sprites, the monsters, the windows: pictures with entry maps

def entry_picture(p, folder, frame, colours, pieces, pool):
    """One frame: `pieces` (x, y in the picture, width and height in tiles,
    first tile, flipped across, down), the front one first, their tiles down
    their columns, in `pool`; a tile no art is at draws nothing."""
    with Image.open(folder / frame["entries"]) as im:
        im.load()
        entries = im
    if "palette" in frame:
        colours = colours_of(frame["palette"])
    with Image.open(folder / frame["file"]) as im:
        own = im.convert("RGBA")
    if own.size != entries.size \
            or own.tobytes() != drawn_as(entries, colours).tobytes():
        p.problem(f"{frame['file']}: not its entry map's colours")
    places = []
    for x, y, across, down, first, flip_h, flip_v in pieces:
        for tx in range(across):
            for ty in range(down):
                at = pool.get(first + tx * down + ty)
                if at is not None:
                    places.append((
                        at, x + (across - 1 - tx if flip_h else tx) * 8,
                        y + (down - 1 - ty if flip_v else ty) * 8,
                        flip_h, flip_v))
    p.picture(frame["file"], entries.size, entries.tobytes(), ENTRY_MASKS,
              places)


def sprite_thing(p, tree, where, frames, pool, base):
    """A thing of frames in one rectangle: `frames`, each its pieces."""
    folder, desc = tree.thing(where)
    ax, ay = desc["anchor"]
    colours = colours_of(desc["palette"])
    for number, pieces in enumerate(frames):
        entry_picture(p, folder, desc["frames"][str(number)], colours,
                      [(q["x"] + ax, q["y"] + ay, q["w"], q["h"],
                        base + q["tile"], q["flip_h"], q["flip_v"])
                       for q in pieces], pool)


def sprites(p, tree):
    """The party, the ring, the people, the chests, the scene objects."""
    for name, look, _ in pictures.PARTY:
        sprite_thing(p, tree, f"party/{name}", [
            [{"x": -8, "y": -32, "w": 2, "h": 4,
              "tile": look * pictures.WALK_ART_TILES + tile,
              "flip_h": f >= pictures.WALK_FLIPPED_FROM, "flip_v": False}]
            for f, tile in enumerate(pictures.WALK_TILES)],
            p.pool(("CharWalkArt", 0)), 0)

    doc = tree.json("data/level_sprites.json")
    lists = [p.pool(*((f"sprite_{e['art']}", e["tile"]) for e in entries))
             for entries in doc["art_lists"]]
    ring = [[{"x": -8, "y": y, "w": 2, "h": 1, "tile": tile, "flip_h": flip,
              "flip_v": False} for y, tile in ((-24, 0), (-16, 2))]
            for _ in (0, 1) for flip in (False, True)]
    sprite_thing(p, tree, "objects/gaira_ring", ring,
                 lists[pictures.RING_LIST], pictures.RING_TILE)

    listed = {}                 # object -> the art lists it is drawn from
    for level in doc["levels"]:
        for o in level["objects"]:
            listed.setdefault(o["object"], set()).add(level["art_list"])
    index = tree.json("art/sprites.json")["objects"]
    for t in tree.json("data/npc_types.json") \
            + tree.json("data/chests.json")["types"] \
            + tree.json("data/scene_objects.json"):
        obj = t["object"]
        if obj in pictures.COLOURED:
            pools = [p.pool(pictures.COLOURED[obj][:2])]
        else:
            pools = [lists[n] for n in sorted(
                listed.get(obj, {pictures.OBJECT_LISTS.get(obj)}))]
        things = index[str(obj)]
        for where in [things] if isinstance(things, str) else things:
            for pool in pools:
                sprite_thing(p, tree, where,
                             t["frames"] + t.get("alt_frames", []), pool,
                             t["tile"])


def map_thing(p, tree, where, frames, pool, word_base):
    """A thing of frames each in its own rectangle: a map's cells or pieces
    (extract_pictures.map_frame_pieces), their words the map's plus the
    object's."""
    folder, desc = tree.thing(where)
    for number, frame in enumerate(frames):
        own = desc["frames"][str(number)]
        ax, ay = own["anchor"]
        pieces, lines = [], set()
        for q in pictures.map_frame_pieces(frame):
            word = (q["tile"] + word_base) & 0xFFFF
            lines.add(word >> pictures.LINE_SHIFT & 3)
            pieces.append((q["x"] + ax, q["y"] + ay, q["w"], q["h"],
                           word & 0x7FF, word & 0x0800 != 0,
                           word & 0x1000 != 0))
        first = word_base >> pictures.LINE_SHIFT & 3
        if lines != {first} and lines != {first + 1}:
            p.problem(f"{own['file']}: in palette lines {sorted(lines)}")
        # Mother Brain's frames in the line after her own
        key = "palette" if lines == {first} else "palette_next"
        entry_picture(p, folder, own, colours_of(desc[key]), pieces, pool)


def battle(p, tree):
    """The monsters, the party's battle poses, the effects."""
    doc = tree.json("data/battle.json")
    index = tree.json("art/sprites.json")
    for e in doc["enemies"]:
        map_thing(p, tree, index["monsters"][str(e["id"])],
                  doc["maps"][e["map"]],
                  p.pool((e["art_file"], pictures.ENEMY_ART_AT)),
                  pictures.ENEMY_TILE)
    for who, c in enumerate(doc["char_sprites"]):
        map_thing(p, tree, index["battle_party"][who],
                  [{"pieces": f} for f in doc["sprites"][c["map"]]],
                  p.pool((pictures.snake(c["art"]), 0)),
                  c["palette_line"] << pictures.LINE_SHIFT)
    uses = {}                   # map -> {line: the art sets it is drawn over}
    for props in doc["weapon_props"] + doc["tech_props"]:
        for key, line in (("map", "pal"), ("map2", "pal2")):
            if props[key] is not None:
                uses.setdefault(props[key], {}).setdefault(
                    props[line], set()).add(props["art"])
    for label, frames in doc["effect_maps"].items():
        for line, where in zip(sorted(uses[label]), index["effects"][label]):
            for n in sorted(uses[label][line]):
                parts = [(q["file"], q["vram"] // 32)
                         for q in doc["effect_art"][n]["parts"]]
                map_thing(p, tree, where, frames, p.pool(*parts),
                          pictures.EFFECT_TILE
                          + (line << pictures.LINE_SHIFT))


def windows(p, tree, rom):
    """The font, the ending's letters and the title's text."""
    for thing, art in (("font", pictures.FONT_ART),
                       ("credits_letters", pictures.CREDITS_ART)):
        folder, desc = tree.thing(f"windows/{thing}")
        across = desc["across"]
        entry_picture(p, folder, desc["frames"]["1"],
                      colours_of(desc["palette"]),
                      [(n % across * 8, n // across * 8, 1, 1, n, False,
                        False) for n in range(desc["cells"])],
                      p.pool((art, 0)))
    sprite_thing(p, tree, "objects/title_text",
                 extract_npcs.parse_mappings(rom, pictures.TITLE_TEXT_MAP),
                 p.pool((pictures.TITLE_TEXT_ART[0], 0)), 0)


# ---- the world maps' block sheets

def read_blocks(path):
    """A tileset's blocks, 16 words each."""
    return [[int(word, 16) for word in line.split()]
            for line in path.read_text().splitlines()
            if line.strip() and not line.startswith("#")]


def level_sheets(p, tree, rom):
    index = tree.json("art/levels/levels.json")["levels"]
    anims = {a["level"]: a for a in
             tree.json("data/level_anims.json")["anims"]}
    noah = rom.const(pictures.LEVEL_STARS_FROM)
    done = set()
    for level in tree.json("levels/levels.json")["levels"]:
        thing = index[str(level["index"])]
        if thing in done:
            continue
        done.add(thing)
        folder, desc = tree.thing(f"levels/{thing}")
        blocks = read_blocks(tree.assets / "levels"
                             / f"blocks_{desc['tileset']}.txt")
        arts = [(f"tileset_{desc['tileset']}", 0)]
        if level["tileset"] in pictures.LEVEL_MIST_TILESETS:
            arts.append(("level_mist", pictures.LEVEL_MIST[1]))
        if level["index"] >= noah:
            arts.append(("level_noah_stars", pictures.LEVEL_STARS[1]))
        for key, frame in desc["frames"].items():
            pool = p.pool(*arts)
            anim = anims.get(level["index"])
            if anim is not None:
                over = p.pool((f"anim_{thing}_{key}", anim["tile"]))
                for tile, at in over.items():
                    if key == "0" and tile in pool:
                        p.covered[pool[tile]] = at
                pool.update(over)
            level_sheet(p, f"{thing} {key}", folder, desc, frame, blocks,
                        pool)


def level_sheet(p, where, folder, desc, frame, blocks, pool):
    with Image.open(folder / frame["entries"]) as im:
        im.load()
        entries = im
    low, high = (Image.open(folder / frame[k]).convert("RGBA")
                 for k in ("file", "over"))
    low_drawn, high_drawn = low.getchannel("A"), high.getchannel("A")
    if ImageChops.multiply(low_drawn, high_drawn).getextrema()[1]:
        p.problem(f"{where}: a pixel in both of its pictures")
    both = low.copy()
    both.paste(high, (0, 0), high_drawn)
    if both.tobytes() != drawn_as(entries,
                                  colours_of(desc["palette"])).tobytes():
        p.problem(f"{where}: not its entry map's colours")
    w = entries.size[0]
    codes = entries.tobytes()
    low_drawn, high_drawn = low_drawn.tobytes(), high_drawn.tobytes()
    places = []
    for b, words in enumerate(blocks):
        for k, word in enumerate(words):
            at = pool.get(word & 0x7FF)
            if at is None:
                continue        # a block no level of the thing draws
            x = b % desc["across"] * pictures.LEVEL_BLOCK_PX + k % 4 * 8
            y = b // desc["across"] * pictures.LEVEL_BLOCK_PX + k // 4 * 8
            places.append((at, x, y, word & 0x0800 != 0, word & 0x1000 != 0))
            line = word >> pictures.LINE_SHIFT & 3
            other = low_drawn if word & 0x8000 else high_drawn
            for o in range(y * w + x, (y + 8) * w + x, w):
                if any(other[o:o + 8]):
                    p.problem(f"{where}: block {b} cell {k} in the wrong "
                              f"picture for its priority")
                    break
                if any(v != 0 and v >> 4 != line for v in codes[o:o + 8]):
                    p.problem(f"{where}: block {b} cell {k} not in line "
                              f"{line}")
                    break
    p.picture(where, entries.size, codes, ENTRY_MASKS, places)


# ----

def pack(assets, art):
    """The art `art` (a DisasmArt) names, from the pictures under `assets`:
    a Packer, its tiles filled in. The cartridge gives the blocks' names and
    sizes, not a pixel."""
    p = Packer({name: art.art_count(name) for name in art.names()})
    tree = Tree(assets)
    portraits(p, tree)
    scenes(p, tree)
    sprites(p, tree)
    battle(p, tree)
    windows(p, tree, art.rom)
    level_sheets(p, tree, art.rom)
    p.solve()
    return p


class Result:
    """The packed art held to the cartridge's: `failures`, `notes`, and the
    counts."""

    def __init__(self, p, art, expected=None):
        expected = EXPECTED if expected is None else expected
        self.failures = list(p.problems)
        self.notes = []
        self.pictures = p.pictures
        self.blocks = self.same = self.tiles = self.exact = 0
        self.alike = self.alike_tiles = 0
        for name in art.names():
            own = art.sheet(name)[0][:art.art_count(name)]
            blank = hidden = covered = 0
            bad = []
            for n, tile in enumerate(own):
                packed = p.tiles[name][n]
                other = p.covered.get((name, n))
                if packed is None and other is not None:
                    twin = art.sheet(other[0])[0][other[1]]
                    if twin == tile:
                        covered += 1
                    else:
                        bad.append(n)
                elif packed is None:
                    blank += 1
                    if any(tile):
                        bad.append(n)
                elif any(not mask >> v & 1 for mask, v in zip(packed, tile)):
                    bad.append(n)
                else:
                    unknown = sum(mask & (mask - 1) != 0 for mask in packed)
                    under = sum(mask & BLANK != 0 and mask != BLANK
                                for mask in packed)
                    hidden += under
                    self.exact += unknown == 0
                    self.alike += unknown - under
                    self.alike_tiles += unknown > under
            self.blocks += 1
            self.tiles += len(own)
            if bad:
                self.failures.append(
                    f"{name}: {len(bad)} of {len(own)} tiles are not the "
                    f"cartridge's, the first tile {bad[0]}")
                continue
            left = (blank, hidden, covered)
            if left != expected.get(name, (0, 0, 0)):
                self.failures.append(
                    f"{name}: {blank} tiles in no picture, {hidden} pixels "
                    f"under others, {covered} tiles under an animation; "
                    f"EXPECTED has {expected.get(name, (0, 0, 0))}")
                continue
            self.same += 1
            if left != (0, 0, 0):
                said = ((blank, "blank tiles no picture shows"),
                        (hidden, "pixels under other pieces in every "
                                 "picture"),
                        (covered, "tiles an animation draws over, packed "
                                  "from its own copy"))
                self.notes.append(f"{name}: " + ", ".join(
                    f"{n} {what}" for n, what in said if n))
        if self.alike:
            self.notes.append(
                f"{self.alike} pixels of {self.alike_tiles} tiles, the "
                f"portraits' and the cut-scenes' alone, are one of two or "
                f"more entries of the same colour: the cartridge's is among "
                f"them")

    def line(self):
        return (f"{self.same} of {self.blocks} blocks the same: "
                f"{self.tiles} tiles, {self.exact} known to the pixel, from "
                f"{self.pictures} pictures")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rom", type=Path, help="the cartridge image")
    ap.add_argument("--assets", type=Path, default=Path("assets"))
    ap.add_argument("--verbose", action="store_true",
                    help="every failure, not the first 40")
    args = ap.parse_args()
    art = DisasmArt(args.rom)
    result = Result(pack(args.assets, art), art)
    for text in result.failures[:None if args.verbose else 40]:
        print(f"FAIL {text}")
    for text in result.notes:
        print(f"note {text}")
    print(f"{'SAME' if not result.failures else 'DIFF'}: {result.line()}"
          + ("" if not result.failures
             else f"; {len(result.failures)} failures"))
    return 1 if result.failures else 0


if __name__ == "__main__":
    sys.exit(main())
