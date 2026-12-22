#!/usr/bin/env python3
"""(build 212) Every part of the windows' sheets, and both frames of the
title's text, drawn under the colour check (docs/asset_format.md, step 5;
docs/harness.md, "(build 212)").

    python3 tools/window_parts_check.py [--jobs N] [--out DIR] [--hold T]
                                        [--list] [--keep] [ROUTE ...]

Build 210 made the windows' sheets (assets/art/windows/<thing>/: the font,
192 parts, and the ending's 26 credits letters) and the title's text as a
sprite thing (assets/art/objects/title_text/), and build 211 drew from
them with the tiles still the reference: the colour check held every
sheet pixel the screen showed to the tile under it. The committed routes
show only the parts their windows use. This check draws every part, on
every screen that shows windows, so that each was held to its tile before
the tiles went. (build 214) The loader out: they are gone, the sheet alone
draws, and each part is held two ways -- its colours to its entry map
through the palette, by the colour check, on every screen; and the sheet's
own two files to the ROM's tile sheet (assets/tiles/, which the extractors
still write), here, every pixel of every part: the entry map the tiles'
indices, the picture their colours, drawn where they draw. Routes written
from the
sheets' descriptions into DIR/routes/ and run through route_probe under
PS2_COLOUR_CHECK and PS2_COLOUR_PARTS, their files in DIR, the tree
untouched --

* `level`, `building`, `intro`: the font whole, in line 0 as each of those
  screens loads it;
* `battle_gameover`: the font in the battle's line 0 (entry 6 $444, the
  field's $888); then, the party of one losing to Mother Brain, under the
  game over's erase (32 steps, each taking the same places from every
  part) and with its fill's entry cleared, as the message is placed;
* `ending` (routes/ending.route's way there): the font from its 27th part
  (the credits letters are over the first 26) with its fill cleared, on
  the epilogue's pages and over the credits, and the credits letters in
  line 0 and in line 1, whose entry 1 the ending makes $A44;
* `title_text`: a button touched on the finished title, which is what
  brings PUSH START BUTTON up (Obj_PushStartButton's quirk; until then
  its place shows the title's picture): the first drawn pixel of each cell
  of the prompt and of the copyright line come from the text's frames,
  then two of the prompt's blinks;
* (build 213) `face_<language>`, one for each language with a face of its
  own (assets/lang/<language>/, lang.json's "proportional"): its 256
  glyphs, sixteen a line, each at its advance after the one before, and a
  two-row face's marks beside them. There is no tile to hold them to: the
  shot is held, pixel for pixel, to what this script makes of the
  language's own files -- the face's PNG and lang.json's advances -- with
  the windows' fill under it. A language whose files are not made (the
  JAPANESE one without its cartridge) is said and left out.

A view is route_probe's `parts SHEET LINE [FIRST]`: the sheet as it lays
its parts out, as plane A's cells and as sprites, the font's going on past
its last part to the 256th, the last a window map's byte reaches, which
draw nothing. Each is held T ticks (16 by default), and in each a pixel of
the entries that differ by screen (1, 6 and the fill's) is held to its
colour word.

It passes when both sheets are their tiles, every route passes, no frame
differs (a sheet pixel whose colour is not its entry's in the palette
fails the tick), no part was on screen with no sheet named, every screen's
view had every part on screen whole, as a cell and as a sprite
(route_probe's `window parts:` line), and every face's glyphs are where
their advances put them. Each route's line carries its frames' colours
hash: build 213's, drawn over the tiles, are build 214's.

ROUTE names run only those routes (each is held to its own list);
`--list` writes the routes and runs nothing.

Prints a line a route and a total. Build route_probe first; on Windows
DIR must be on C: (route_probe cannot make a folder on another drive).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import jobs  # noqa: E402

TREE = Path(__file__).resolve().parent.parent
WINDOWS = TREE / "assets" / "art" / "windows"
TITLE_TEXT = TREE / "assets" / "art" / "objects" / "title_text"

HOLD = 16
# game.c's PARTS_VIEW_*: where the view puts the sheet, as cells and as
# sprites.
CELLS_AT = (16, 32)
SPRITES_AT = (176, 32)

# The colour words the entries hold (docs/asset_format.md, Windows and the
# font, as surveyed): 1 the text's, 6 the one the battle's line 0 has of
# its own, 11 the window fill's; a cleared one shows the backdrop.
FIELD_LINE = {1: 0xEEE, 6: 0x888, 11: 0x800}
BATTLE_LINE = {1: 0xEEE, 6: 0x444, 11: 0x800}
CLEARED_LINE = {1: 0xEEE, 6: 0x888, 11: 0x000}
LOWER_CASE = 0xA44

# (build 213) palette.c's DAC_LADDER: a colour word's channel as shown.
LADDER = (0, 52, 87, 116, 144, 172, 206, 255)
LANG = TREE / "assets" / "lang"
FACE_PREFIX = "face_"
FACE_ACROSS = 16

CREDITS_PARTS = 26      # over the font's first parts, on the ending

# Object places on the title (game.c's draw_copyright, draw_push_start):
# where the text's anchor stands, and the frame.
COPYRIGHT_AT = (224, 208, 0)
PUSH_START_AT = (125, 192, 1)


def probe_binary():
    exe = TREE / "route_probe.exe"
    return str(exe if exe.is_file() else TREE / "route_probe")


def sheet(thing):
    """(description, entry map) of assets/art/windows/<thing>/."""
    with open(WINDOWS / thing / f"{thing}.json", encoding="utf-8") as f:
        desc = json.load(f)
    entries = Image.open(WINDOWS / thing / desc["frames"]["1"]["entries"])
    entries.load()
    return desc, entries


# (build 214) The tile sheet each windows' sheet was made from.
TILE_SHEETS = {"font": "FontsIconsArt",
               "credits_letters": "EndingCreditsLettersArt"}


def sheet_differs(thing):
    """The pixels of `thing`'s parts that are not its tiles' (assets/tiles):
    an entry not the index, a drawn pixel where the index is 0 or none
    where it is not, a colour not the entry's in the description's
    palette."""
    desc, entries = sheet(thing)
    tiles = Image.open(TREE / "assets" / "tiles" / f"{TILE_SHEETS[thing]}.png")
    tiles.load()
    drawn = Image.open(WINDOWS / thing / desc["frames"]["1"]["file"]).convert(
        "RGBA")
    made = [tuple(int(c.lstrip("#")[i:i + 2], 16) for i in (0, 2, 4))
            for c in desc["palette"]]
    across = tiles.width // 8
    bad = 0
    for part in range(desc["cells"]):
        for i in range(64):
            at = (part % desc["across"] * 8 + i % 8,
                  part // desc["across"] * 8 + i // 8)
            index = tiles.getpixel((part % across * 8 + i % 8,
                                    part // across * 8 + i // 8))
            *rgb, alpha = drawn.getpixel(at)
            want = (made[index], 255) if index != 0 else (None, 0)
            bad += (entries.getpixel(at) != index or alpha != want[1]
                    or (index != 0 and tuple(rgb) != want[0]))
    return bad


def pixel_of(entries, entry, desc, first):
    """The first pixel of `entry` in the sheet's parts from `first` on, as
    (x, y) in the sheet."""
    across = desc["across"]
    for part in range(first, desc["cells"]):
        for i in range(64):
            x = part % across * 8 + i % 8
            y = part // across * 8 + i // 8
            if entries.getpixel((x, y)) == entry:
                return x, y
    raise SystemExit(f"{desc['thing']}: no part from {first} has entry "
                     f"{entry}")


def view(name, line, first, hold, colours):
    """The commands that show a sheet's parts and hold a pixel of each of
    `colours`' entries to its colour word, as a cell and as a sprite."""
    thing = {"font": "font", "credits": "credits_letters"}[name]
    desc, entries = sheet(thing)
    out = [f"parts {name} {line} {first}", f"wait ticks {hold}"]
    for entry, word in sorted(colours.items()):
        x, y = pixel_of(entries, entry, desc, first)
        for ox, oy in (CELLS_AT, SPRITES_AT):
            out.append(f"expect pixel {ox + x} {oy + y} ${word:03X}")
    return out


def shown(word):
    """A colour word ($BGR) as the screen shows it, RGB."""
    return tuple(LADDER[(word >> shift) >> 1 & 7] for shift in (0, 4, 8))


def faces():
    """The languages with a face whose files are here, and those whose
    files are not made."""
    have, missing = [], []
    with open(LANG / "languages.json", encoding="utf-8") as f:
        listed = [x["key"] for x in json.load(f)["languages"]]
    for key in listed[1:]:              # the first is the cartridge's own
        path = LANG / key / "lang.json"
        if not path.is_file():
            missing.append(key)
        elif json.loads(path.read_text(encoding="utf-8")).get(
                "proportional", False):
            have.append(key)
    return have, missing


def face_view(key):
    """What `parts face 0` has to show for language `key`, from its own
    files: the whole screen, RGB, the backdrop where nothing is drawn."""
    lang = json.loads((LANG / key / "lang.json").read_text(encoding="utf-8"))
    fill = shown(FIELD_LINE[11])
    ink = shown(FIELD_LINE[1])
    out = Image.new("RGB", (320, 224), (0, 0, 0))
    sheets = [(lang.get("font", "font.png"), CELLS_AT, False)]
    if lang.get("tall", False):
        sheets.append((lang.get("font_upper", "font_upper.png"), SPRITES_AT,
                       True))
    for file, (at_x, at_y), marks in sheets:
        face = Image.open(LANG / key / file)
        across = face.width // 8
        width = FACE_ACROSS * 8
        for line in range(256 // FACE_ACROSS):
            inked = set()
            x = 0
            for code in range(line * FACE_ACROSS, (line + 1) * FACE_ACROSS):
                for i in range(64):
                    gx = x + i % 8
                    if gx < width and face.getpixel(
                            (code % across * 8 + i % 8,
                             code // across * 8 + i // 8)) != 0:
                        inked.add((gx, i // 8))
                x += lang["advance"][code]
            for cell in range(FACE_ACROSS):
                own = {(px, py) for px, py in inked if px // 8 == cell}
                if marks and not own:
                    continue            # what is under it shows
                for i in range(64):
                    px, py = cell * 8 + i % 8, i // 8
                    out.putpixel((at_x + px, at_y + line * 8 + py),
                                 ink if (px, py) in own else fill)
    return out


def face_differs(key, shot):
    """The pixels of the face's shot that are not face_view's, -1 with no
    shot."""
    if not shot.is_file():
        return -1
    got = Image.open(shot).convert("RGB").tobytes()
    want = face_view(key).tobytes()
    return sum(got[i:i + 3] != want[i:i + 3] for i in range(0, len(want), 3))


def frame_pixels(place):
    """A drawn pixel of each cell of the title text's frame that draws,
    where the title puts it: [(x, y)]."""
    at_x, at_y, frame = place
    with open(TITLE_TEXT / "title_text.json", encoding="utf-8") as f:
        desc = json.load(f)
    im = Image.open(TITLE_TEXT / desc["frames"][str(frame)]["file"])
    alpha = im.convert("RGBA").getchannel("A")
    ax, ay = desc["anchor"]
    out = []
    for cx in range(0, alpha.width, 8):
        for i in range(64):
            x, y = cx + i % 8, i // 8
            if alpha.getpixel((x, y)) != 0:
                out.append((at_x - ax + x, at_y - ay + y))
                break
    return out


def ending_way():
    """routes/ending.route up to the ending screen: its commands, no
    shots."""
    out = []
    text = (TREE / "routes" / "ending.route").read_text(encoding="utf-8")
    for line in text.splitlines():
        command = line.split("#", 1)[0].strip()
        if command and not command.startswith("shot "):
            out.append(command)
        if command == "wait screen ending":
            return out
    raise SystemExit("routes/ending.route: no `wait screen ending`")


def plan_routes(hold):
    """[(name, text)] and name -> {(sheet, screen, line, state): parts}."""
    font, _ = sheet("font")
    letters, _ = sheet("credits_letters")
    whole, left = font["cells"], font["cells"] - CREDITS_PARTS
    if letters["cells"] != CREDITS_PARTS:
        raise SystemExit(f"credits_letters: {letters['cells']} parts, not "
                         f"{CREDITS_PARTS}")
    end = ["wait ticks 1", "expect no-stderr not ported",
           "expect no-stderr art:"]
    field = view("font", 0, 0, hold, FIELD_LINE)
    cleared = view("font", 0, CREDITS_PARTS, hold, CLEARED_LINE)
    prompt = frame_pixels(PUSH_START_AT)
    line = frame_pixels(COPYRIGHT_AT)
    routes = {
        "level": ["start level 0 40 40", "wait idle"] + field,
        "building": ["start building 5 13 5 18", "wait idle"] + field,
        "intro": ["start new", "wait screen title", "wait idle",
                  "press start", "wait screen intro", "wait idle"] + field,
        "battle_gameover":
            ["start battle $103", "party 1 1", "limit 4000", "wait idle"]
            + view("font", 0, 0, hold, BATTLE_LINE)
            + ["press c", "wait idle", "press c", "wait screen gameover",
               "wait ticks 60"]
            + view("font", 0, 0, hold, CLEARED_LINE),
        "ending":
            ending_way()
            + ["limit 12000", "wait ending page1_text"] + cleared
            + ["parts off", "wait ending credits", "wait ticks 60"]
            + cleared
            + view("credits", 0, 0, hold, {1: 0xEEE})
            + view("credits", 1, 0, hold, {1: LOWER_CASE}),
        "title_text":
            ["start new", "wait screen title", "wait idle"]
            + [f"expect picture {x} {y} frame" for x, y in line]
            + [f"expect picture {x} {y} title" for x, y in prompt[:1]]
            + ["press left"]
            + [f"expect picture {x} {y} frame" for x, y in prompt + line]
            + ["wait ticks 82"],
    }
    need = {
        "level": {("font", "level", 0, "whole"): whole},
        "building": {("font", "building", 0, "whole"): whole},
        "intro": {("font", "intro", 0, "whole"): whole},
        "battle_gameover": {
            ("font", "battle", 0, "whole"): whole,
            ("font", "gameover", 0, "erased"): whole,
            ("font", "gameover", 0, "cleared"): whole},
        "ending": {
            ("font", "ending", 0, "cleared"): left,
            ("credits", "ending", 0, "whole"): CREDITS_PARTS,
            ("credits", "ending", 1, "whole"): CREDITS_PARTS},
        "title_text": {},
    }
    for key in faces()[0]:
        routes[FACE_PREFIX + key] = (
            ["start level 0 40 40", f"language {key}", "wait idle",
             "parts face 0", f"wait ticks {hold}", "shot face"])
        need[FACE_PREFIX + key] = {}
    return ([(n, "\n".join(cmds + (["parts off"] if need[n] else []) + end)
              + "\n") for n, cmds in routes.items()], need)


def run_route(task):
    name, out = task
    out = Path(out)
    env = dict(os.environ, PS2_COLOUR_CHECK=str(out / "colour"),
               PS2_COLOUR_PARTS="1")
    env.pop("PS2_DRAW", None)
    route_out = (out / "route_out" / name).as_posix()
    subprocess.run([probe_binary(), "-o", route_out,
                    (out / "routes" / f"{name}.route").as_posix()],
                   cwd=TREE, env=env, capture_output=True, text=True)
    summary = out / "route_out" / name / "summary.txt"
    first = (summary.read_text().splitlines()[0]
             if summary.is_file() else "no summary")
    report_path = out / "colour" / f"{name}.txt"
    report = (report_path.read_text().strip()
              if report_path.is_file() else f"MISSING {name}: no report")
    face = (face_differs(name[len(FACE_PREFIX):],
                         out / "route_out" / name / "face.png")
            if name.startswith(FACE_PREFIX) else None)
    return name, first, report, face


PARTS_RE = re.compile(r"(\S+) (\S+) line (\d+) (\S+) (\d+) cells (\d+) "
                      r"sprites of (\d+)")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--jobs", type=int, default=1)
    ap.add_argument("--out", default="/tmp/window_parts",
                    help="the routes, their files and the colour reports")
    ap.add_argument("--hold", type=int, default=HOLD,
                    help="ticks each view is held")
    ap.add_argument("--list", action="store_true",
                    help="write the routes and list them; run nothing")
    ap.add_argument("--keep", action="store_true",
                    help="keep DIR's files (by default only the reports)")
    ap.add_argument("routes", nargs="*", help="routes (default: all)")
    args = ap.parse_args()

    routes, need = plan_routes(args.hold)
    unknown = sorted(set(args.routes) - set(need))
    if unknown:
        raise SystemExit(f"no such route: {', '.join(unknown)}")
    if args.routes:
        routes = [r for r in routes if r[0] in args.routes]
    out = Path(args.out).resolve()
    for sub in ("routes", "route_out", "colour"):
        if (out / sub).exists():
            shutil.rmtree(out / sub)
        (out / sub).mkdir(parents=True)
    for name, text in routes:
        (out / "routes" / f"{name}.route").write_text(text, newline="\n")
    if args.list:
        for name, _ in routes:
            print(name)
        print(f"{len(routes)} routes in {out / 'routes'}")
        return 0

    frames = differ = failed = pixels = no_sheet = views = done = 0
    drawn = right = 0
    short = []
    for thing in TILE_SHEETS:                               # (build 214)
        n = sheet_differs(thing)
        print(f"{'ok  ' if n == 0 else 'FAIL'} {thing}: {n} pixels not its "
              f"tiles' ({TILE_SHEETS[thing]})")
        if n != 0:
            short.append(f"{thing}: {n} pixels not its tiles'")
    for key in faces()[1]:
        print(f"({key}: its files are not made, its face left out)")
    for name, first, report, face in jobs.ordered(
            run_route, [(n, str(out)) for n, _ in routes], args.jobs):
        lines = report.splitlines()
        head = lines[0]
        words = head.split()
        try:
            frames += int(words[2])
            differ += int(words[4].rstrip(";"))
        except (IndexError, ValueError):
            differ += 1
        m = re.search(r"(\d+) pixels from window sheets", head)
        pixels += int(m.group(1)) if m else 0
        m = re.search(r"(\d+) window pixels with no sheet", head)
        no_sheet += int(m.group(1)) if m else 1
        parts = next((x for x in lines[1:]
                      if x.startswith("window parts:")), "window parts:")
        seen = {(t, s, int(ln), st): (int(c), int(sp))
                for t, s, ln, st, c, sp, _ in PARTS_RE.findall(parts)}
        for key, count in need[name].items():
            views += 1
            got = seen.get(key, (0, 0))
            if got == (count, count):
                done += 1
            else:
                short.append(f"{name}: {key[0]} on {key[1]}, line {key[2]}, "
                             f"{key[3]}: {got[0]} cells and {got[1]} sprites "
                             f"of {count} on screen whole")
        passed = first.startswith("PASS")
        if not passed:
            failed += 1
        if face is not None:
            drawn += 1
            right += face == 0
            if face != 0:
                short.append(f"{name}: " + ("no shot" if face < 0 else
                             f"{face} pixels not its face's"))
        print(f"{'PASS' if passed else 'FAIL'} {head}"
              + ("" if passed else f" -- {first}"))
        print(f"    {parts}")
        for x in lines[1:]:
            if not x.startswith("window parts:"):
                print(f"    {x}")

    ok = failed == 0 and differ == 0 and no_sheet == 0 and not short
    for s in short:
        print(f"    short: {s}")
    print(f"{'SAME' if ok else 'DIFF'}: {len(routes)} routes ({failed} "
          f"failed), {frames} frames composed both ways, {differ} differ; "
          f"{pixels} pixels from window sheets; {no_sheet} window pixels "
          f"with no sheet; {done} of the {views} views with every part on "
          f"screen whole; {right} of the {drawn} faces with every glyph its "
          f"own")
    if not args.keep:
        shutil.rmtree(out / "route_out", ignore_errors=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
