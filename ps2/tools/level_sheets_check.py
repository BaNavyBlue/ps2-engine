#!/usr/bin/env python3
"""(build 207) Every block of every level sheet, drawn under the colour
check (docs/asset_format.md, step 4; docs/harness.md, "(build 207)").

    python3 tools/level_sheets_check.py [--jobs N] [--out DIR] [--hold T]
                                        [--list] [--keep] [THING ...]

Build 205 made the world maps' block sheets (assets/art/levels/<thing>/:
a sheet each of the 24 level palettes, Motavia's sea two and the
underwater passage's three, one for each frame of the tile animation:
27), and build 206 draws the levels' planes from them with the tiles
still the reference: the colour check holds every sheet pixel the screen
shows to the tile under it. The committed routes draw 25 of the 27
sheets, and of those only the blocks their maps put on screen. This
check draws every block of every sheet, so that each is held to its
tiles before the tiles go (the loader out, step 4's next build): a route
for each sheet's thing, written from the game's tables into DIR/routes/
and run through route_probe under PS2_COLOUR_CHECK and
PS2_COLOUR_BLOCKS, its files in DIR, the tree untouched --

* `start level L CX CY` on the first of the thing's levels a door leads
  into, at the first such door's cell (the levels' doors.json, in file
  order): the level loaded as the game loads it -- its tileset, the
  mist, Noah's stars, the tile animation, its palette and the palette's
  animation;
* `blocks FIRST X Y`: the level screen shows the level's blocks as the
  sheet lays them out (16 across, 8 rows a plane, plane A alone, nobody
  drawn and no window), a plane from block 0, then from 128 where there
  are more, each plane in the views that show all of it (plane A
  scrolled by whole cells to x 0 and 192, y 0 and 32), each view held
  T ticks (128 by default: the longest of the palette's animations, 16
  steps of 8 ticks, and of the tile animations, the passage's four of
  32), so each block is drawn in every state of the level's colours and
  in each frame of its tile animation.

It passes when every route passes, no frame differs (a sheet pixel
whose drawing or colour is not its tile's, or whose entry map is not the
tile's line and index, fails the tick: docs/harness.md, "(build 206)"),
no level pixel was drawn from its tiles for want of a sheet, and every
sheet of every thing (each frame of the two animated ones) had all of
its blocks on screen whole (route_probe's `level blocks:` line). Each
route's line carries its frames' colours hash: the loader out must give
the same.

THING names run only those things' routes (the sheets are not held to
the list then); `--list` writes the routes and runs nothing.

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

sys.path.insert(0, str(Path(__file__).resolve().parent))
import jobs  # noqa: E402

TREE = Path(__file__).resolve().parent.parent
LEVELS = TREE / "assets" / "art" / "levels"

PLANE_W, PLANE_H = 512, 256    # a plane, 64 x 32 cells: 16 x 8 blocks
SCREEN_W, SCREEN_H = 320, 224
BLOCK = 32
ACROSS = PLANE_W // BLOCK      # 16, the sheet's own
PAGE = ACROSS * (PLANE_H // BLOCK)
HOLD = 128


def probe_binary():
    exe = TREE / "route_probe.exe"
    return str(exe if exe.is_file() else TREE / "route_probe")


def sheets():
    """thing -> its description (assets/art/levels/<thing>/<thing>.json),
    every thing levels.json names."""
    with open(LEVELS / "levels.json", encoding="utf-8") as f:
        index = json.load(f)["levels"]
    out = {}
    for thing in sorted(set(index.values())):
        with open(LEVELS / thing / f"{thing}.json", encoding="utf-8") as f:
            out[thing] = json.load(f)
    return out


# Levels no door leads into, and a cell the committed routes start on.
NO_DOOR = {
    65: (3, 5),     # Gaira, reached by the teleport (routes/map_wipeout's)
}


def arrivals():
    """level -> (cell x, cell y) of the first door into it, the doors.json
    files in name order and each one's entries in order (a building's
    door leads to no level); NO_DOOR's for the rest."""
    out = {}
    for p in sorted((TREE / "assets" / "levels").glob("*.doors.json")):
        with open(p, encoding="utf-8") as f:
            for e in json.load(f)["entries"]:
                if "to_level" in e:
                    out.setdefault(e["to_level"], (e["to_x"], e["to_y"]))
    for level, cell in NO_DOOR.items():
        out.setdefault(level, cell)
    return out


def views(count):
    """(first, x, y) for each view of the planes that lay `count` blocks:
    a plane a PAGE of blocks, and the scrolls that show every cell of it
    the page fills, each by whole cells."""
    out = []
    for first in range(0, count, PAGE):
        n = min(PAGE, count - first)
        rows = (n + ACROSS - 1) // ACROSS
        wide = (ACROSS if rows > 1 else n) * BLOCK
        xs = [0] + ([PLANE_W - SCREEN_W] if wide > SCREEN_W else [])
        ys = [0] + ([PLANE_H - SCREEN_H] if rows * BLOCK > SCREEN_H else [])
        for y in ys:
            for x in xs:
                out.append((first, x, y))
    return out


def route_text(thing, desc, level, cell, hold):
    lines = [f"# {thing}: every block of its sheet ({desc['blocks']} blocks,"
             f" frames {', '.join(sorted(desc['frames']))}) drawn under the",
             f"# colour check, on level {level} (a door's cell {cell[0]},"
             f" {cell[1]}), each view {hold} ticks.",
             f"start level {level} {cell[0]} {cell[1]}",
             "wait idle",
             "limit 3600"]
    for first, x, y in views(desc["blocks"]):
        lines += [f"blocks {first} {x} {y}", f"wait ticks {hold}"]
    lines += ["blocks off", "wait ticks 1",
              "expect no-stderr not ported", ""]
    return "\n".join(lines)


def plan_routes(hold):
    descs = sheets()
    into = arrivals()
    routes = []
    for thing, desc in descs.items():
        level = next((lv for lv in sorted(desc["levels"]) if lv in into),
                     None)
        if level is None:
            raise SystemExit(f"{thing}: no door leads into its levels "
                             f"{desc['levels']}")
        routes.append((thing, route_text(thing, desc, level, into[level],
                                         hold)))
    need = {(thing, int(k)): desc["blocks"]
            for thing, desc in descs.items() for k in desc["frames"]}
    return routes, need


def run_route(task):
    name, out = task
    out = Path(out)
    env = dict(os.environ, PS2_COLOUR_CHECK=str(out / "colour"),
               PS2_COLOUR_BLOCKS="1")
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
    return name, first, report


BLOCKS_RE = re.compile(r"(\S+) (\d+) (\d+) of (\d+)")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--jobs", type=int, default=1)
    ap.add_argument("--out", default="/tmp/level_sheets",
                    help="the routes, their files and the colour reports")
    ap.add_argument("--hold", type=int, default=HOLD,
                    help="ticks each view is held")
    ap.add_argument("--list", action="store_true",
                    help="write the routes and list them; run nothing")
    ap.add_argument("--keep", action="store_true",
                    help="keep DIR's files (by default only the reports)")
    ap.add_argument("things", nargs="*", help="things (default: all)")
    args = ap.parse_args()

    routes, need = plan_routes(args.hold)
    if args.things:
        routes = [r for r in routes if r[0] in args.things]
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

    frames = differ = failed = level_pixels = covered = from_tiles = 0
    whole = {}
    for name, first, report in jobs.ordered(
            run_route, [(n, str(out)) for n, _ in routes], args.jobs):
        lines = report.splitlines()
        head = lines[0]
        words = head.split()
        try:
            frames += int(words[2])
            differ += int(words[4].rstrip(";"))
        except (IndexError, ValueError):
            differ += 1
        m = re.search(r"(\d+) pixels from level sheets", head)
        if m:
            level_pixels += int(m.group(1))
        m = re.search(r"(\d+) frames covered over tiles not their sheets'",
                      head)
        if m:
            covered += int(m.group(1))
        m = re.search(r"(\d+) level pixels from tiles", head)
        from_tiles += int(m.group(1)) if m else 1
        blocks = next((x for x in lines[1:]
                       if x.startswith("level blocks:")), "level blocks:")
        for thing, frame, n, total in BLOCKS_RE.findall(blocks):
            key = (thing, int(frame))
            whole[key] = max(whole.get(key, 0), int(n))
        passed = first.startswith("PASS")
        if not passed:
            failed += 1
        print(f"{'PASS' if passed else 'FAIL'} {head}"
              + ("" if passed else f" -- {first}"))
        print(f"    {blocks}")
        for x in lines[1:]:
            if not x.startswith("level blocks:"):
                print(f"    {x}")

    short = []
    if not args.things:
        for key in sorted(need):
            if whole.get(key, 0) != need[key]:
                short.append(f"{key[0]} {key[1]}: {whole.get(key, 0)} of "
                             f"{need[key]} blocks on screen whole")
    unknown = sorted(f"{k[0]} {k[1]}" for k in set(whole) - set(need))
    ok = (failed == 0 and differ == 0 and from_tiles == 0 and not short
          and not unknown)
    for s in short:
        print(f"    short: {s}")
    for s in unknown:
        print(f"    drawn, but no description has it: {s}")
    done = sum(1 for k in need if whole.get(k, 0) == need[k])
    print(f"{'SAME' if ok else 'DIFF'}: {len(routes)} routes ({failed} "
          f"failed), {frames} frames composed both ways, {differ} differ; "
          f"{level_pixels} pixels from level sheets; {covered} frames "
          f"covered over tiles not their sheets'; {from_tiles} level pixels "
          f"from tiles; {done} of the {len(need)} sheets with every block "
          f"on screen whole ({sum(need.values())} blocks)")
    if not args.keep:
        shutil.rmtree(out / "route_out", ignore_errors=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
