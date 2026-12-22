#!/usr/bin/env python3
"""(build 200) Every sprite thing the game can show, drawn from its frames
under the colour check (docs/asset_format.md, step 3; docs/harness.md).

    python3 tools/sprite_things_check.py [--jobs N] [--out DIR]
                                         [--with COLOUR_CHECK_FULL]
                                         [--list] [--keep] [ROUTE ...]

Builds 195-199 made every sprite a picture set (assets/art/sprites.json:
the map's party, people and objects, the monsters, the party's battle
poses, the weapons' and techniques' effects), each frame with its entry
map, and the colour check holds every frame pixel drawn to the tiles under
it. The committed routes draw 83 of the 219 things. This check draws the
rest, so that every thing is held to its tiles before the tiles go (the
loader out, asset_format.md's step 3): routes it writes from the game's
own tables into DIR/routes/, run through route_probe under
PS2_COLOUR_CHECK, their files in DIR, the tree untouched --

* monsters_F: `start battle F` with four members at level 12, FIGHT and
  700 ticks (the dissolve in, the idle, the attacks with their overlays
  and hits, a game over's erase where the party falls), for a set of
  formations that places every enemy some formation places (the fewest a
  greedy cover finds: the formation placing the most enemies not yet
  placed, the lowest number among equals);
* weapons_N: four members at level 50, each holding a weapon by
  `outfit`, FIGHT against formation 1 with the ants' HP kept up: one
  weapon for each way of drawing an attack (battle.json's weapon_props:
  its maps, lines and art sets), held by a character whose equip mask
  takes it; the routes between them have all eight characters, for
  their poses;
* techs_NAME_N: one member at level 50 casting a technique a round
  (STGY, ORDR, TECH, its page and row in the character's list, the
  target where it asks for one, FIGHT, then C to end the repeats): one
  technique for each way of drawing a cast (tech_props likewise);
* field: from routes/saves/jet_scooter.json, Hugh made the leader, a
  warp beside the door of the yellow, blue and green dams and of the
  Biosystems Lab (the four doors' colour sets no committed route shows),
  a few ticks at each.

It passes when every route passes, no frame differs (a frame pixel whose
entry map is not the tile under it, on a tick the screen shows, fails
the tick as a colour difference does) and every thing it is to show was
drawn from its frames: the monsters some formation places, the eight
poses, every effect, the four doors and Hugh's walk. With `--with`, a
colour_check.py output (proof.sh's colour_check_full.txt) whose last
line lists the things every committed route drew: then every thing the
game can show must be among the two together. A thing the game never
shows (an enemy no formation places; the people below) must be among
neither: such a thing's frames are held to its tiles by the extractor
alone. (build 211) A thing the game draws by its path and sprites.json
does not list (BY_PATH: the title's text) is one of the things to show;
a thing drawn that is in neither fails.

ROUTE names run only those routes (the things they draw are not held to
the lists then); `--list` writes the routes and runs nothing.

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

CHARACTERS = ["Rolf", "Nei", "Rudo", "Amy", "Hugh", "Anna", "Kain", "Shir"]

# Things the game has frames for and never shows. Checked against the
# game's tables where they say so (an enemy no formation places is found
# from battle.json); this one is not in a table the port reads.
NEVER_SHOWN = {
    "people/motavian_young_man_2":
        "object $1D (Obj_MotaYoungMan2) is placed by no town or level: "
        "the towns' third young man, $1E, runs its code and is drawn from "
        "its own folder, the same frames",
}

# (build 211) Sprite things the game draws by their path, which
# sprites.json does not list (art.c's art_thing_frame): each is one of the
# things the routes must show, as the listed ones are.
BY_PATH = {
    "objects/title_text":
        "the title's copyright line (frame 0) and PUSH START BUTTON "
        "(frame 1): game.c's title_text_piece",
}

# The field's things no committed route shows: each door where it stands
# (level, cell beside it), Hugh's walk on the way.
DOORS = [
    (36, 17, 29, "objects/openable_door_yellow_dam"),
    (43, 53, 29, "objects/openable_door_blue_dam"),
    (48, 95, 27, "objects/openable_door_green_dam"),
    (51, 47, 75, "objects/destroyable_door_biosystems_lab"),
]
FIELD_THINGS = [d[3] for d in DOORS] + ["party/hugh"]

FIGHT_TICKS = 700          # a monster formation's fight, build 197's
WEAPON_TICKS = 900         # a weapons fight: each member attacks
CAST_TICKS = 300           # a round of one cast, before C ends repeats
TECH_FORMATION = 1         # three Fire Ants, one group
ENEMY_HP = 30000


def probe_binary():
    exe = TREE / "route_probe.exe"
    return str(exe if exe.is_file() else TREE / "route_probe")


def load(path):
    with open(TREE / path, encoding="utf-8") as f:
        return json.load(f)


def every_thing(sprites):
    """kind/name of every sprite thing sprites.json lists."""
    things = set("party/" + n for n in sprites["party"])
    things.add(sprites["gaira_ring"])
    for v in sprites["objects"].values():
        things.update(v if isinstance(v, list) else [v])
    things.update(sprites["monsters"].values())
    things.update(sprites["battle_party"])
    for v in sprites["effects"].values():
        things.update(v)
    return things


def formation_cover(battle):
    """The formations to fight (numbers as `start battle` takes them, 1 on)
    and the enemies no formation places."""
    placed_by = []
    every = set()
    for f in battle["formations"]:
        e = set()
        if f["enemy1"] and f["count1"]:
            e.add(f["enemy1"])
        if f["enemy2"] and f["count2"]:
            e.add(f["enemy2"])
        placed_by.append(e)
        every |= e
    left = set(every)
    chosen = []
    while left:
        best = max(range(len(placed_by)),
                   key=lambda i: (len(placed_by[i] & left), -i))
        chosen.append(best + 1)
        left -= placed_by[best]
    unplaced = set(e["id"] for e in battle["enemies"]) - every
    return sorted(chosen), unplaced, every


def item_keys(items):
    return {x["key"].lower(): x for x in items}


def weapon_plan(battle, items):
    """One weapon for each way an attack is drawn, packed four to a fight
    with a holder its equip mask takes (bit n the nth character)."""
    by_key = item_keys(items)
    seen = {}
    for w in battle["weapon_props"]:
        if not w["map"]:
            continue
        way = (w["map"], w["pal"], w["map2"], w["pal2"], w["art"], w["art2"])
        if way not in seen:
            key = w["label"].split("_", 1)[1].lower()
            seen[way] = by_key[key]
    fights = []                             # character -> item, four a fight
    for item in seen.values():
        mask = item["equip_mask"]
        takes = [c for i, c in enumerate(CHARACTERS) if mask & (1 << i)]
        takes = takes or CHARACTERS
        for fight in fights:
            free = [c for c in takes if c not in fight]
            if free and len(fight) < 4:
                fight[free[0]] = item
                break
        else:
            fights.append({takes[0]: item})
    # Every character fights in one of them, for the poses.
    for c in CHARACTERS:
        if not any(c in f for f in fights):
            for f in fights:
                if len(f) < 4:
                    f[c] = None
                    break
            else:
                fights.append({c: None})
    return fights


def tech_plan(battle, techniques):
    """(character, [technique key ...]) casts: one technique for each way a
    cast is drawn, cast by the first character who knows it in battle,
    at most four a route (the TP of a character at level 50)."""
    keys = {x["id"]: x["key"] for x in techniques["techniques"]}
    lists = {c: [t for t in techniques["available"][c]["battle"]
                 if t != "None"] for c in CHARACTERS}
    ways = {}
    for i, t in enumerate(battle["tech_props"]):
        if not t["map"]:
            continue
        way = (t["map"], t["pal"], t["map2"], t["pal2"], t["art"], t["art2"])
        key = keys.get(i + 1)
        if key is None or way in ways:
            continue
        if any(key in lists[c] for c in CHARACTERS):
            ways[way] = key
    casts = {}
    for key in ways.values():
        caster = next(c for c in CHARACTERS if key in lists[c])
        casts.setdefault(caster, []).append(key)
    plan = []
    for c in CHARACTERS:
        mine = casts.get(c, [])
        for n in range(0, len(mine), 4):
            plan.append((c, mine[n:n + 4], lists[c]))
    return plan


def tech_target(tech):
    """Whether choosing the technique asks for a target in these fights:
    one member, on the party's triangle (techniques.json's flags $11 and
    $19: Shu, Res, Sak), even with one in the party; not the whole party's
    ($14, Deban). A technique on one enemy group asks nothing where the
    formation has one group, as TECH_FORMATION has (found by running them:
    the C meant for a target was FIGHT)."""
    return (tech["flags"] & 0xF0) == 0x10 and (tech["flags"] & 0x01) != 0


def route_monsters(f):
    return "\n".join([
        f"# Formation {f}: four at level 12, FIGHT, {FIGHT_TICKS} ticks.",
        f"start battle {f}",
        "party 4 12",
        "wait idle",
        "limit 3600",
        "press c                      # FIGHT",
        f"wait ticks {FIGHT_TICKS}",
        "expect no-stderr not ported",
        "",
    ])


def route_weapons(n, fight):
    lines = [f"# Weapons fight {n}: each member at level 50 with a weapon,",
             f"# FIGHT against formation {TECH_FORMATION} with the ants' "
             f"HP kept up.",
             f"start battle {TECH_FORMATION}",
             "members " + " ".join(fight)]
    for c, item in fight.items():
        lines.append(f"member {c} 50")
    for c, item in fight.items():
        if item is None:
            continue
        two = (item["action_flags"] & 7) == 3
        k = item["key"]
        lines.append(f"outfit {c} - {k} {k if two else '-'} - -")
    lines += ["wait idle", f"enemy-hp {ENEMY_HP}", "limit 3600",
              "press c                      # FIGHT",
              f"wait ticks {WEAPON_TICKS}",
              "expect command attack",
              "expect no-stderr not ported", ""]
    return "\n".join(lines)


def route_techs(caster, casts, known, by_key):
    lines = [f"# {caster} at level 50 casting " + ", ".join(casts)
             + f", a round each, against formation {TECH_FORMATION}.",
             f"start battle {TECH_FORMATION}",
             f"members {caster}",
             f"member {caster} 50",
             "wait idle",
             "limit 3600"]
    for key in casts:
        p = known.index(key)
        lines += [f"# {key}: page {p // 4 + 1}, row {p % 4 + 1}",
                  f"enemy-hp {ENEMY_HP}",
                  "press down                   # STGY", "press c",
                  "wait idle",
                  "press c                      # ORDR", "wait idle",
                  f"press c                      # {caster}", "wait idle",
                  "press right                  # TECH", "wait ticks 3",
                  "press c", "wait idle"]
        for _ in range(p // 4):
            lines += ["press up                     # NEXT", "wait ticks 3",
                      "press c", "wait idle"]
        for _ in range(p % 4):
            lines += ["press down", "wait ticks 3"]
        lines += [f"press c                      # {key.upper()}",
                  "wait idle"]
        if tech_target(by_key[key]):
            lines += ["press c                      # the target",
                      "wait idle"]
        lines += [f"expect menu ${0x60:02X}                # FIGHT / STGY",
                  "press c                      # FIGHT",
                  f"wait ticks {CAST_TICKS}",
                  "press c                      # the repeats ended",
                  "wait idle",
                  "expect command tech"]
    lines += ["expect no-stderr not ported", ""]
    return "\n".join(lines)


def route_field():
    lines = ["# Hugh leading, beside each door no committed route shows.",
             "start slot 1 routes/saves/jet_scooter.json",
             "wait idle",
             "members Hugh Rolf"]
    for level, cx, cy, thing in DOORS:
        lines += [f"warp {level} {cx} {cy}               # {thing}",
                  "wait ticks 90",
                  "press left", "wait ticks 30"]
    lines += ["expect no-stderr not ported", ""]
    return "\n".join(lines)


def plan_routes():
    sprites = load("assets/art/sprites.json")
    battle = load("assets/data/battle.json")
    items = load("assets/data/items.json")
    techniques = load("assets/data/techniques.json")
    by_tech = {x["key"]: x for x in techniques["techniques"]}

    things = every_thing(sprites) | set(BY_PATH)
    formations, unplaced, placed = formation_cover(battle)
    monsters = sprites["monsters"]
    never = dict(NEVER_SHOWN)
    for e in sorted(unplaced):
        never[monsters[str(e)]] = f"enemy {e}: no formation places it"
    own = set(monsters[str(e)] for e in placed)
    own |= set(sprites["battle_party"])
    for v in sprites["effects"].values():
        own.update(v)
    own |= set(FIELD_THINGS)

    routes = []
    for f in formations:
        routes.append((f"monsters_{f:03d}", route_monsters(f)))
    for n, fight in enumerate(weapon_plan(battle, items), 1):
        routes.append((f"weapons_{n}", route_weapons(n, fight)))
    seen_names = {}
    for caster, casts, known in tech_plan(battle, techniques):
        k = seen_names.get(caster, 0) + 1
        seen_names[caster] = k
        routes.append((f"techs_{caster.lower()}_{k}",
                       route_techs(caster, casts, known, by_tech)))
    routes.append(("field", route_field()))
    return routes, things, own, never


def run_route(task):
    name, out = task
    out = Path(out)
    env = dict(os.environ, PS2_COLOUR_CHECK=str(out / "colour"))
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


THINGS_RE = re.compile(r"(\d+) pixels from sprite frames in (\d+) frames"
                       r"(?: \(([^)]*)\))?")


def things_of(text):
    m = THINGS_RE.search(text)
    if not m or not m.group(3):
        return set()
    return set(t.strip() for t in m.group(3).split(","))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--jobs", type=int, default=1)
    ap.add_argument("--out", default="/tmp/sprite_things",
                    help="the routes, their files and the colour reports")
    ap.add_argument("--with", dest="with_", metavar="COLOUR_CHECK_FULL",
                    help="colour_check.py's output over every route")
    ap.add_argument("--list", action="store_true",
                    help="write the routes and list them; run nothing")
    ap.add_argument("--keep", action="store_true",
                    help="keep DIR's files (by default only the reports)")
    ap.add_argument("routes", nargs="*", help="route names (default: all)")
    args = ap.parse_args()

    routes, things, own, never = plan_routes()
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

    frames = differ = failed = sprite_pixels = no_set = 0
    seen = set()
    for name, first, report in jobs.ordered(
            run_route, [(n, str(out)) for n, _ in routes], args.jobs):
        head = report.splitlines()[0]
        words = head.split()
        try:
            frames += int(words[2])
            differ += int(words[4].rstrip(";"))
        except (IndexError, ValueError):
            differ += 1
        m = THINGS_RE.search(head)
        if m:
            sprite_pixels += int(m.group(1))
        seen |= things_of(head)
        m = re.search(r"(\d+) sprites in no colour set", head)
        if m:
            no_set += int(m.group(1))
        passed = first.startswith("PASS")
        if not passed:
            failed += 1
        print(f"{'PASS' if passed else 'FAIL'} {head}"
              + ("" if passed else f" -- {first}"))
    own_seen = set(seen)
    need = set(own)
    if args.with_:
        last = Path(args.with_).read_text().strip().splitlines()[-1]
        m = re.search(r"sprite things: ([^)]*)\)", last)
        if m:
            seen |= set(t.strip() for t in m.group(1).split(","))
        need = things - set(never)
    missing = sorted(need - seen) if not args.routes else []
    shown_never = sorted(set(never) & seen)
    unknown = sorted(seen - things)
    ok = (failed == 0 and differ == 0 and not missing and not shown_never
          and not unknown)
    for t in missing:
        print(f"    not drawn from its frames: {t}")
    for t in shown_never:
        print(f"    drawn, but listed as never shown: {t} ({never[t]})")
    for t in unknown:
        print(f"    drawn, but not in sprites.json or BY_PATH: {t}")
    print(f"{'SAME' if ok else 'DIFF'}: {len(routes)} routes ({failed} "
          f"failed), {frames} frames composed both ways, {differ} differ; "
          f"{sprite_pixels} pixels from sprite frames; {no_set} sprites in "
          f"no colour set; {len(own_seen & own)} of the {len(own)} things this "
          f"check draws, {len(seen & things)} of {len(things)} in all"
          + (" with the routes'" if args.with_ else "")
          + f"; {len(never)} never shown ("
          + ", ".join(sorted(never)) + ")")
    if not args.keep:
        shutil.rmtree(out / "route_out", ignore_errors=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
