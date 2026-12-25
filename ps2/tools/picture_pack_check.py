#!/usr/bin/env python3
"""(build 216) A game whose pictures are one file (assets/art.pack, as its
first start makes them) against one whose pictures are files (docs/
first_start.md, "The pictures in one file").

    make headless route_probe
    python3 tools/picture_pack_check.py [--jobs N] [--routes SUMS]
    make ps2_extract
    python3 tools/picture_pack_check.py --image IMAGE
    make dist_headless
    python3 tools/picture_pack_check.py --dist build/dist/ps2_headless_packed

The pack is written here from this tree's assets/art/ (tools/packfile.py),
in a scratch game with no assets/art/, so nothing can be read from there:

  * the preload list tools/make_manifest.py writes is the tree's;
  * tools/mods_check.py --packed: every mod, taken or refused, over the pack
    as over the files;
  * `ps2_headless --originals` writes every picture out, the tree's bytes;
    with the pictures files already it writes none;
  * a pack cut short and a file that is no pack are said, and the game ends
    with an error, not a crash; with no preload list --originals says so;
  * --routes SUMS (a proof's routes_files.sha): every route, in the packed
    game, and every file they write as SUMS has it.

--image IMAGE (the US/European cartridge) instead holds the two ways of
making the files together: `ps2_extract assets IMAGE --pack` beside the
same without --pack, their lines, their files and the pack's the same, no
assets/art/ made; then the pictures as files made in the packed game, the
pack gone, and `make_manifest.py` in both.

--dist EXE (build 218) is `make dist`'s game, every file linked in, without
its window: what it writes to mods/originals/. Its first start everything
but the pictures, its second nothing; --originals the pictures too, and no
game; and after another program (its stamp, pack_id.txt, not this one's)
the files again, the pictures only where that one's were there. Every file
the tree's.

Exit 1 on any difference.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
TREE = HERE.parent
sys.path.insert(0, str(HERE))
import mods_check  # noqa: E402
import packfile  # noqa: E402

FAILED = []


def check(ok, what, why=""):
    print(f"{'ok  ' if ok else 'FAIL'} {what}" + ("" if ok or not why
                                                  else f" -- {why}"))
    if not ok:
        FAILED.append(what)


def program(name):
    exe = TREE / (name + ".exe")
    return str(exe if exe.exists() else TREE / name)


def files_under(root):
    return {p.relative_to(root).as_posix(): p
            for p in Path(root).rglob("*") if p.is_file()}


def headless(base, *args, frames=60, exe=None):
    """The headless game in `base`; what it said and its exit status."""
    env = dict(os.environ, PS2_FRAMES=str(frames),
               PS2_SAVES=str(base / "saves"),
               PS2_MODS=str(base / "mods"),
               PS2_WAV=str(base / "out.wav"), PS2_OUT=str(base / "out.ppm"))
    p = subprocess.run([exe or program("ps2_headless"), *args], cwd=base,
                       env=env,
                       capture_output=True, text=True, timeout=300)
    return p.returncode, p.stderr


def manifest(base):
    subprocess.run([sys.executable, str(HERE / "make_manifest.py")],
                   cwd=base, check=True, stdout=subprocess.DEVNULL)
    return (base / "assets/manifest.txt").read_bytes()


def originals(base, loose):
    rc, err = headless(base, "--originals")
    out = base / "mods/originals"
    got = files_under(out)
    want = files_under(TREE / "assets/art")
    bad = [r for r in want if f"art/{r}" not in got
           or got[f"art/{r}"].read_bytes() != want[r].read_bytes()]
    check(rc == 0 and not bad and len(got) == len(want),
          f"--originals: {len(got)} pictures written out, the tree's",
          f"exit {rc}, {len(bad)} not the tree's, {err[-200:]}")
    rc, err = headless(loose, "--originals")
    check(rc == 0 and "files already" in err
          and not (loose / "mods/originals").exists(),
          "--originals with the pictures files already: none written",
          f"exit {rc}, {err[-200:]}")


def broken(base, whole):
    pack = base / "assets" / packfile.PICTURES
    count = len(packfile.unpack_bytes(whole))
    for what, data, said in (
            ("a pack cut short", whole[:len(whole) // 2],
             f"of its {count} files are there"),
            ("a pack cut in its header", whole[:6], "is not a pack"),
            ("a file that is no pack", b"not a pack" * 10, "is not a pack"),
            ("an empty file", b"", "is not a pack")):
        pack.write_bytes(data)
        rc, err = headless(base)
        check(rc == 1 and said in err, f"{what}: said, exit 1",
              f"exit {rc}, {err[-200:]}")
    pack.write_bytes(whole)
    rc, err = headless(base)
    check(rc == 0 and "assetfs:" not in err, "the pack whole again: plays",
          f"exit {rc}, {err[-200:]}")
    # The program in a folder with no files: with none here either, the game
    # goes to its own folder (home_enter), which must not be the tree.
    alone = base / "alone"
    alone.mkdir()
    exe = shutil.copy2(program("ps2_headless"), alone)
    rc, err = headless(alone, "--originals", exe=str(exe))
    check(rc == 1 and "not made yet" in err,
          "--originals before the files are made: said, exit 1",
          f"exit {rc}, {err[-200:]}")


def routes(base, sums, jobs):
    """Every route in the packed game, its files held to `sums`."""
    want = {}
    for line in Path(sums).read_text().splitlines():
        digest, path = line.split(None, 1)
        want[path.lstrip("*")] = digest
    shutil.copytree(TREE / "routes", base / "routes")
    names = sorted(p.stem for p in (TREE / "routes").glob("*.route"))
    for n in names:                 # what the tree keeps there to read
        kept = TREE / "route_out" / n / "saves"
        if kept.is_dir():
            shutil.copytree(kept, base / "route_out" / n / "saves")

    def one(n):
        return subprocess.run([program("route_probe"), f"routes/{n}.route"],
                              cwd=base, capture_output=True, text=True,
                              timeout=900).returncode
    with ThreadPoolExecutor(jobs) as ex:
        codes = dict(zip(names, ex.map(one, names)))
    failed = [n for n in names if codes[n] != 0]
    bad = []
    for path, digest in want.items():
        p = base / path
        if not p.is_file() \
                or hashlib.sha256(p.read_bytes()).hexdigest() != digest:
            bad.append(path)
    check(not failed and not bad,
          f"routes: {len(names)} in the packed game, {len(want)} files the "
          f"same", f"failed {failed[:5]}, {len(bad)} files differ {bad[:5]}")


def tree_checks(a):
    with tempfile.TemporaryDirectory(prefix="picture_pack_") as scratch:
        base, loose = Path(scratch) / "packed", Path(scratch) / "loose"
        base.mkdir()
        loose.mkdir()
        mods_check.link_tree(base, packed=True)
        mods_check.link_tree(loose)
        whole = (base / "assets" / packfile.PICTURES).read_bytes()
        # make_manifest writes its list in place: not through a hard link
        (base / "assets/manifest.txt").unlink()
        check(not (base / "assets/art").exists()
              and manifest(base) == (TREE / "assets/manifest.txt")
              .read_bytes(), "the preload list: the tree's")
        originals(base, loose)
        broken(base, whole)
        if a.routes:
            routes(base, a.routes, a.jobs)
    p = subprocess.run([sys.executable, str(HERE / "mods_check.py"),
                        "--packed", "--jobs", str(a.jobs)], cwd=TREE,
                       capture_output=True, text=True)
    lines = p.stdout.splitlines()
    good = sum(1 for l in lines if l.startswith("ok"))
    check(p.returncode == 0 and good > 0,
          f"mods_check --packed: {good} ok",
          "; ".join(l for l in lines if l.startswith("FAIL"))
          + p.stderr[-300:])


def extract(game, image, *more):
    p = subprocess.run([program("ps2_extract"), "assets", str(image),
                        "--game", str(game), *more], capture_output=True,
                       text=True)
    log = (game / "make_assets.log").read_text(encoding="utf-8")
    here = [str(game), str(game).replace("\\", "/")]
    for h in here:
        log = log.replace(h, "GAME")
    return p.returncode, p.stdout, log


def image_checks(a):
    with tempfile.TemporaryDirectory(prefix="picture_pack_") as scratch:
        loose, packed = Path(scratch) / "loose", Path(scratch) / "packed"
        for game in (loose, packed):
            (game / "tools").mkdir(parents=True)
            shutil.copy2(HERE / "rom_map.json", game / "tools")
        lr = extract(loose, a.image)
        pr = extract(packed, a.image, "--pack")
        check(lr[0] == 0 and lr == pr, "made in one and as files: exit 0, "
              "the same lines, the same log", f"exits {lr[0]}, {pr[0]}")
        want = files_under(loose / "assets")
        got = files_under(packed / "assets")
        pack = packfile.pictures(packed / "assets")
        check(not (packed / "assets/art").exists() and packfile.PICTURES
              in got, f"the pictures: {len(pack)} in {packfile.PICTURES}, "
              "no assets/art")
        bad = [r for r, p in want.items()
               if p.read_bytes() != (pack.get(f"assets/{r}")
                                     if r not in got
                                     else got[r].read_bytes())]
        extra = (set(got) - {packfile.PICTURES} | {k[7:] for k in pack}) \
            - set(want)
        check(not bad and not extra,
              f"every file: {len(want)}, the same bytes",
              f"{len(bad)} differ {bad[:5]}, {len(extra)} more")
        listed = got["manifest.txt"].read_bytes()
        check(manifest(packed) == listed and manifest(loose) == listed,
              "tools/make_manifest.py's list: the same in both")
        # the pictures made as files in the packed game: the pack goes
        again = extract(packed, a.image)
        now = files_under(packed / "assets")
        check(again[0] == 0 and set(now) == set(want)
              and all(now[r].read_bytes() == want[r].read_bytes()
                      for r in want),
              "made again as files: the pack gone, every file the same")


def dist_checks(a):
    exe = a.dist if a.dist.exists() else Path(str(a.dist) + ".exe")
    exe = str(exe.resolve())
    tree = {r: p for r, p in files_under(TREE / "assets").items()}
    listed = {l[7:] for l in (TREE / "assets/manifest.txt").read_text()
              .splitlines() if l.startswith("assets/")}
    art = {r for r in listed if r.startswith("art/")}

    def wrong(out, want):
        """What of WANT is not in OUT, or not the tree's bytes."""
        return [r for r in sorted(want) if not (out / r).is_file()
                or (out / r).read_bytes() != tree[r].read_bytes()]

    with tempfile.TemporaryDirectory(prefix="picture_pack_") as scratch:
        base = Path(scratch)
        out = base / "mods/originals"
        song = "music/songs/phantasy.txt"
        picture = sorted(art)[0]

        def start(*args):
            t = time.perf_counter()
            rc, err = headless(base, *args, frames=1, exe=exe)
            return rc, err, time.perf_counter() - t

        rc, err, took = start()
        bad = wrong(out, listed - art)
        n = len(files_under(out))
        check(rc == 0 and not bad and not (out / "art").exists()
              and "--originals" in err,
              f"dist, the first start: {n} files, no pictures, {took:.1f} s",
              f"exit {rc}, {len(bad)} not the tree's {bad[:3]}, pictures "
              f"{(out / 'art').exists()}")
        rc, err, took = start()
        check(rc == 0 and "written out" not in err,
              f"dist, the second: nothing written, {took:.1f} s",
              f"exit {rc}, {err[-200:]}")

        def older(said, pictures):
            (out / "pack_id.txt").write_text("00000000")
            (out / song).write_bytes(b"an older game's")
            if pictures:
                (out / picture).write_bytes(b"an older game's")
            rc, err, _ = start()
            bad = wrong(out, listed if pictures else listed - art)
            check(rc == 0 and not bad and pictures == (out / "art").exists(),
                  f"dist, after another program, {said}",
                  f"exit {rc}, {len(bad)} not the tree's {bad[:3]}")

        older("no pictures there: none written", False)
        (base / "out.ppm").unlink(missing_ok=True)
        rc, err, took = start("--originals")
        bad = wrong(out, listed)
        check(rc == 0 and not bad and not (base / "out.ppm").exists(),
              f"dist --originals: {len(art)} pictures and the rest, no game, "
              f"{took:.1f} s", f"exit {rc}, {len(bad)} not the tree's "
              f"{bad[:3]}, {err[-200:]}")
        older("its pictures there: written again", True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--routes", default=None, metavar="SUMS")
    ap.add_argument("--image", type=Path, default=None)
    ap.add_argument("--dist", type=Path, default=None, metavar="EXE")
    a = ap.parse_args()
    if a.image is not None:
        image_checks(a)
    elif a.dist is not None:
        dist_checks(a)
    else:
        tree_checks(a)
    print("picture_pack: " + ("PASS" if not FAILED
                              else f"FAIL ({len(FAILED)})"))
    return 1 if FAILED else 0


if __name__ == "__main__":
    sys.exit(main())
