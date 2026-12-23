#!/usr/bin/env python3
"""(build 156) The art as the cartridge holds it, by name.

Every block of tiles in the cartridge image, by the name the tree calls it:
its tiles, padded to the grid a sheet of it has, and that grid. The
extractors that need the ROM's tiles read them here -- the pictures, the
window maps' and screen nametables' tilesets, the art dump -- and
tools/pack_art.py holds the pictures to them.

(build 185) From the cartridge image through tools/rom_map.json
(tools/rommap.py), by the disassembly's names for the art, where it read
ps2.asm and art/ itself until then.

(build 217) Every block now, where it was the two art extractors' alone, and
no tile sheet is kept in the tree: the game has drawn everything from
pictures since build 214, so extract_art.py and extract_inline_art.py, which
wrote assets/tiles/, are gone, their lists and names here, and
extract_levels.py and extract_npcs.py write no sheets. The blocks:

* the disassembly's art/<stem>.bin files (asset_names.art_name) and the
  compressed blocks inline in ps2.asm under a label (output_name);
* `sprite_<name>`, the level sprites' (asset_names.SPRITE_ART_NAMES);
* `tileset_<name>`, the six level tilesets, Nemesis-compressed;
  `level_mist` and `level_noah_stars`, which go over them;
* `anim_<level>_<n>`, the two tile animations' frames, uncompressed.

    python3 tools/disasm_art.py ROM [NAME ...] [--sheets DIR]

lists the blocks, their tiles and where each is; --sheets writes each into
DIR as an indexed PNG, 16 tiles across (a portrait 8), in a grey ramp: the
sheets assets/tiles/ held, for looking at or for a tool that wants tiles.
"""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import asset_names  # noqa: E402
import nemesis  # noqa: E402
import ps2png  # noqa: E402
from ps2art import decompress  # noqa: E402
from rommap import RomMap  # noqa: E402

# ---- the blocks inline in ps2.asm (extract_inline_art.py's, until build
# 217): FontsIconsArt (ps2.asm:48014) holds the game's glyphs, item icons
# and window frame tiles as inline bytes in the art/*.bin files' format, and
# so do the labels below. A label's block is its bytes up to the next label;
# the compressed stream in it ends itself.

INLINE_LABELS = ["FontsIconsArt", "SegaLogoArt", "loc_6D7BA", "loc_6F040",
                  "loc_6FF22", "loc_71362", "loc_71702",
                  "loc_2B1F0", "loc_7567A", "loc_AED00"]

# The 27 enemies whose art is inline rather than a binclude; the other 15
# are art/*.bin files. Named the way the bin stems are (battle_ant_art),
# as battle.json names an enemy's art.
INLINE_ENEMY_ART = [
    "Battle_ArchDrgnArt", "Battle_ArmyEyeArt", "Battle_CatmanArt",
    "Battle_Cooley61Art", "Battle_DarkFrceArt", "Battle_DarksideArt",
    "Battle_DezoOwlArt", "Battle_EyesoreArt", "Battle_FireEyeArt",
    "Battle_FirefallArt", "Battle_LungArt", "Battle_MastodonArt",
    "Battle_MazgammaArt", "Battle_MechomanArt", "Battle_MetalmanArt",
    "Battle_MombrainArt", "Battle_MystcapeArt", "Battle_NeifirstArt",
    "Battle_OrangahArt", "Battle_PugHitArt", "Battle_RabbitArt",
    "Battle_TerakiteArt", "Battle_VanArt", "Battle_WirefaceArt",
    "Battle_WizardArt", "Battle_WolfangArt", "Battle_WresterArt",
]
INLINE_LABELS += INLINE_ENEMY_ART

# The weapon and technique effects WeaponTechArtPtrs (ps2.asm:46030) names,
# all inline but KnifeArt (art/knife_art.bin). Kept under their own labels
# because battle.json's effect_art names them that way.
EFFECT_ART = [
    "AcidShotArt", "BowgunArt", "DebanAttackArt", "EijiaAttackArt",
    "FireStaffArt", "FoiArt", "GajAttackArt", "GajCastArt", "GenArt",
    "GraAttackArt", "GraCastArt", "LacoSwordArt", "LaserBarArt",
    "LaserShotArt", "LaserSwordArt", "MegidCastArt", "NeiShotAttackArt",
    "NeiShotFiredArt", "PulseCannonArt", "SakCastArt", "ShiftAttackArt",
    "ShiftCastArt", "SlasherAttackArt", "SlasherThrownArt", "SteelBarArt",
    "SwordArt", "TsuCastArt", "ZanAttackArt", "ZanCastArt",
]
INLINE_LABELS += EFFECT_ART

# BuildingScreen's Esper mansion case (loc_8364, ps2.asm:11915): Lutz,
# decompressed to VRAM $0020 (tile 1) under LutzPortraitTileInd (30x14 at
# $410A0003: plane A, row 2, column 5) with palette $3B (build 87).
INLINE_LABELS += ["LutzPortraitArt"]

# EndingScreen (ps2.asm:10795): the epilogue's pictures -- the six page
# portraits and the last picture the strip wipe opens -- at VRAM $0020
# (tile 1); the starfield (its first 50 tiles) and the ending UFO
# (object 8, the other 45) at $9000 (tile $480); the credits'
# 26-letter alphabet at $A000 (tile $500), over the font's first 26 tiles.
INLINE_LABELS += ["loc_AF82A", "loc_B6E30", "loc_B6C2C"]

# Unnamed in the disassembly; named here for what IntroScr_EventStartGame
# (ps2.asm:19528) does with them.
OUTPUT_NAMES = {
    "loc_6D7BA": "DreamBattleArt",     # the fight with Dark Force
    "loc_6FF22": "DreamWakingArt",     # Rolf waking
    # Building_TylerSpaceship's second picture (loc_CCE6, ps2.asm:18749):
    # decompressed to RAM and dissolved into VRAM $0020 (tile 1) by
    # loc_6BBE, 150 tiles, under nametable loc_70D42 -- "Help!!!" ($1903).
    "loc_6F040": "DreamHelpArt",
    # Building_Roof's flight (loc_C58A, ps2.asm:18105): the planet the
    # ship flies to, at VRAM $0020 (tile 1) under nametable loc_716BA, and
    # Obj_Spaceship's art at VRAM $8000 (tile $400, tile word $4400).
    "loc_71362": "SpaceshipPlanetArt",
    "loc_71702": "SpaceshipArt",
    # LevelScreen decompresses this to $FF3000; RenderCharSprites copies
    # eight tiles a frame out of it for each party member.
    "loc_2B1F0": "CharWalkArt",
    # BattleScreen loads this at VRAM $F020 (tile $781): the ground the
    # battle floor nametable (loc_75BD8) is built from.
    "loc_7567A": "battle_floor_art",
    # loc_7E02 cases 1 and 2 decompress this to VRAM $0020 (tile 1): the
    # picture of Nei's death on Climatrol F7 (nametables loc_AF4EA and
    # loc_AF7FA).
    "loc_AED00": "NeiDeathArt",
    # EndingScreen's three blobs (build 93a).
    "loc_AF82A": "EndingPicturesArt",
    "loc_B6E30": "EndingStarfieldUfoArt",   # the starfield's 50 tiles, then the UFO's 45
    "loc_B6C2C": "EndingCreditsLettersArt",
}


def output_name(label):
    if label in OUTPUT_NAMES:
        return OUTPUT_NAMES[label]
    if label.startswith("Battle_") and label.endswith("Art"):
        return "battle_" + label[len("Battle_"):-len("Art")].lower() + "_art"
    return label


# ---- the art/*.bin files (extract_art.py's, until build 217)

# A sheet's columns: a portrait is a true rectangle 8 tiles wide; battle art
# is assembled from sprite mappings, not laid out as a grid (several have
# prime tile counts), so the rest are strips 16 across.
WIDTH_HINTS = {
    "_portrait": 8,
    "_port": 8,
}


def guess_width(stem, tile_count):
    """A sheet's columns, for looking at: nothing's placement comes from
    here."""
    for suffix, width in WIDTH_HINTS.items():
        if stem.endswith(suffix) and tile_count % width == 0:
            return width
    return min(ps2png.SHEET_TILES, tile_count) if tile_count else 1


def art_files(rom):
    """(build 185) [(stem, file name)] of the disassembly's art/*.bin, in
    name order: the binclude'd files tools/rom_map.json places in the
    cartridge image (a RomMap); rom.file(name) is a file's bytes."""
    found = []
    for key in rom.files:
        folder, _, base = key.rpartition("/")
        if folder == "art" and base.endswith(".bin"):
            found.append((base[:-len(".bin")], key))
    return sorted(found)


# ---- (build 217) the levels' and the level sprites' art, as
# extract_levels.py and extract_npcs.py wrote it into assets/tiles/

LEVEL_ART = {"level_mist": "loc_412F8",         # loc_9222, tiles $181-$197
             "level_noah_stars": "loc_39E9C"}   # loc_923C, tiles $F1-$F6


class DisasmArt:
    """The art of the cartridge image, by name. `rom` is the image's path or
    a RomMap of it."""

    def __init__(self, rom):
        self.rom = rom if isinstance(rom, RomMap) else RomMap(rom)
        self._index = None
        self._sheets = {}
        self._counts = {}

    def index(self):
        """{name: (kind, key)}: ("bin", stem), ("inline", label), and
        (build 217) ("stream", label), a label's compressed stream however
        many labels point into it; ("nemesis", label); ("raw", (label, first
        tile, tiles))."""
        if self._index is None:
            # extract_levels reads the levels' records: it knows which
            # art each tileset is, and the animations.
            import extract_levels
            index = {}
            sources = [(asset_names.art_name(stem), ("bin", stem))
                       for stem, _ in art_files(self.rom)
                       if stem not in asset_names.ART_NOT_ART]
            sources += [(output_name(label), ("inline", label))
                        for label in INLINE_LABELS]
            sources += [(f"sprite_{name}", ("stream", label)) for label, name
                        in asset_names.SPRITE_ART_NAMES.items()]
            sets = extract_levels.tileset_pointers(self.rom)
            sources += [(f"tileset_{name}", ("nemesis", sets[n][0]))
                        for n, name in asset_names.TILESET_NAMES.items()]
            sources += [(name, ("stream", label))
                        for name, label in LEVEL_ART.items()]
            for a in extract_levels.TILE_ANIMS:
                name = asset_names.LEVEL_ANIM_NAMES[a["art"]]
                frames = len(self.rom.blob(a["art"])) // (a["tiles"] * 32)
                sources += [(f"anim_{name}_{f}",
                             ("raw", (a["art"], f * a["tiles"], a["tiles"])))
                            for f in range(frames)]
            for name, src in sources:
                if name in index:
                    raise ValueError(f"{name}: both {index[name]} and {src}")
                index[name] = src
            self._index = index
        return self._index

    def names(self):
        return sorted(self.index())

    def source(self, name):
        """Where block `name` is, in words."""
        kind, key = self.index()[name]
        if kind == "bin":
            return f"art/{key}.bin"
        if kind == "raw":
            return f"{key[0]}, tiles {key[1]}-{key[1] + key[2] - 1}"
        return key

    def _packed(self, name):
        """(the block's tiles, 32 bytes each; its columns)"""
        kind, key = self.index()[name]
        across = ps2png.SHEET_TILES
        if kind == "bin":
            tiles, _ = decompress(self.rom.file(f"art/{key}.bin"))
            across = guess_width(key, len(tiles))
        elif kind == "inline":
            tiles, _ = decompress(self.rom.blob(key))
        elif kind == "stream":
            tiles, _ = decompress(self.rom.rom, self.rom.addr(key))
        elif kind == "nemesis":
            tiles, _ = nemesis.decompress(self.rom.rom[self.rom.addr(key):])
        else:
            label, first, count = key
            raw = self.rom.blob(label)[first * 32:(first + count) * 32]
            tiles = [raw[i:i + 32] for i in range(0, len(raw), 32)]
        return tiles, across

    def sheet(self, name):
        """(tiles, across, rows): each tile its 64 indices, row by row, the
        last grid row padded with blank tiles, as a sheet's PNG holds
        them."""
        if name not in self._sheets:
            tiles, across = self._packed(name)
            across = max(1, min(across, len(tiles) or 1))
            rows = (len(tiles) + across - 1) // across
            px = [ps2png.tile_indices(t) for t in tiles]
            self._counts[name] = len(px)
            px += [[0] * 64] * (across * rows - len(px))
            self._sheets[name] = (px, across, rows)
        return self._sheets[name]

    def art_count(self, name):
        """(build 198) The art's own tiles, before the grid's padding:
        what the game puts in VRAM."""
        self.sheet(name)
        return self._counts[name]

    def tiles(self, name):
        """The sheet's tiles as 8 rows of 8 indices each."""
        return [[t[y * 8:y * 8 + 8] for y in range(8)]
                for t in self.sheet(name)[0]]

    def geometry(self, name):
        """(tile count, columns, image width, image height) of the sheet,
        padding included."""
        tiles, across, rows = self.sheet(name)
        return len(tiles), across, across * 8, rows * 8


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rom", type=Path, help="the cartridge image")
    ap.add_argument("names", nargs="*", metavar="NAME",
                    help="only these blocks")
    ap.add_argument("--sheets", type=Path, metavar="DIR",
                    help="write each as an indexed PNG into DIR")
    args = ap.parse_args()

    da = DisasmArt(args.rom)
    unknown = sorted(set(args.names) - set(da.names()))
    if unknown:
        ap.error(f"no art named {', '.join(unknown)}")
    if args.sheets is not None:
        args.sheets.mkdir(parents=True, exist_ok=True)
    names = args.names or da.names()
    for name in names:
        print(f"{name:<34} {da.art_count(name):5d} tiles  {da.source(name)}")
        if args.sheets is not None:
            tiles, across, _ = da.sheet(name)
            ps2png.write_tile_sheet(args.sheets / f"{name}.png",
                                    tiles[:da.art_count(name)],
                                    ps2png.grey_ramp(), across=across,
                                    packed=False)
    print(f"{len(names)} blocks, {sum(map(da.art_count, names))} tiles"
          + (f" -> {args.sheets}" if args.sheets is not None else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
