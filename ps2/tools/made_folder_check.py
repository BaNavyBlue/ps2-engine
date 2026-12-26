#!/usr/bin/env python3
"""(build 219) A game whose own folder cannot be written, its files made in
the player's data folder (docs/first_start.md, "A game folder that cannot be
written"), against the same game in one folder.

    make headless
    python3 tools/made_folder_check.py
    make ps2_extract
    python3 tools/made_folder_check.py --image IMAGE [--retranslation R]

Two scratch games from this tree's files, the pictures in one file as a
game's first start makes them. One is whole; the other's folder has only
what the game ships with (SHIPPED below), the rest of assets/ in the folder
the game says it reads. That game's folder is then locked: nobody may
make a file in it (Windows: an access rule; elsewhere its modes). In it the
headless game:

  * with nothing made says where the files go, and how, and ends;
  * plays the attract loop as the whole game does, its sound and its
    picture byte for byte, and as many files held in RAM;
  * takes a mod, and refuses a broken one for the made folder's file;
  * runs COMPUTER PLAYS as the whole game does, its log and its story;
  * another map of the cartridge, or a list of proved files, and it asks
    again, in a folder of its own;
  * whole itself, and locked, it plays with nothing made anywhere;
  * PS2_FILES names the folder, whether the game's can be written or not;

and nothing in the locked folder changes.

--image IMAGE (the US/European cartridge) makes the files instead:
`ps2_extract assets IMAGE --pack --out DIR` from a locked game against the
same in one that is not: the same lines, the same files, the same preload
list, and the locked folder as it was. With --retranslation R (and the
stand-in for the Japanese cartridge, japanese_c_check.py's, which needs
assets/lang/ja) the JAPANESE language too, into the made folder of a game
that has its files there, and of one whole and locked.

Exit 1 on any difference, 2 when no folder can be locked here (run as root).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
TREE = HERE.parent
sys.path.insert(0, str(HERE))
import computer_check  # noqa: E402
import packfile  # noqa: E402

# What the game ships with under assets/: no extractor makes it.
SHIPPED = ("icon/", "lang/languages.json", "lang/retranslation/",
           "music/q_patches.json")
EVERYONE = "*S-1-1-0"           # Windows' name for it is translated
SONG = "assets/music/songs/phantasy.txt"
FAST = "fast"
CAP = 20000
FAILED = []


def check(ok, what, why=""):
    print(f"{'ok  ' if ok else 'FAIL'} {what}" + ("" if ok or not why
                                                  else f" -- {why}"),
          flush=True)
    if not ok:
        FAILED.append(what)


def program(name):
    exe = TREE / (name + ".exe")
    return exe if exe.exists() else TREE / name


def files_under(root):
    return {p.relative_to(root).as_posix(): p
            for p in Path(root).rglob("*") if p.is_file()}


def link(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(src, dst)
    except OSError:
        shutil.copy2(src, dst)


def copy(src, dst):
    """For a folder that is locked: on Windows the lock reaches the files
    in it, and a hard link's is the tree's own file's."""
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(src, dst)


# ---- a folder nobody can write ----

def icacls(*args):
    subprocess.run(["icacls", *map(str, args)], check=True,
                   stdout=subprocess.DEVNULL)


def lock(folder):
    if os.name == "nt":
        icacls(folder, "/deny", EVERYONE + ":(OI)(CI)(WD,AD)")
    else:
        for p in [folder, *folder.rglob("*")]:
            if p.is_dir():
                p.chmod(stat.S_IRUSR | stat.S_IXUSR)


def unlock(folder):
    if os.name == "nt":
        icacls(folder, "/remove:d", EVERYONE)
    else:
        for p in [folder, *folder.rglob("*")]:
            if p.is_dir():
                p.chmod(stat.S_IRWXU)


def can_write(folder):
    try:
        (folder / "probe").write_bytes(b"")
    except OSError:
        return False
    (folder / "probe").unlink()
    return True


class Game:
    """A scratch game and its player's data folder."""

    def __init__(self, base):
        self.base = base
        self.dir = base / "game"
        self.user = base / "user"
        (self.dir / "tools").mkdir(parents=True)
        self.user.mkdir()
        self.locked = False
        self.start = []         # (220) what starts its programs, if not they
        for name in ("ps2_headless", "ps2_extract"):
            if program(name).exists():
                shutil.copy2(program(name), self.dir)
        shutil.copy2(HERE / "rom_map.json", self.dir / "tools")

    def for_computer(self):
        """What COMPUTER PLAYS reads beside assets/."""
        for sub in ("tools", "routes"):
            for rel, p in files_under(TREE / sub).items():
                if "__pycache__" not in rel and rel not in (
                        "rom_map.json", "assets.sha256"):
                    copy(p, self.dir / sub / rel)
        copy(TREE / "src/game/script_ids.h",
             self.dir / "src/game/script_ids.h")

    def lock(self):
        lock(self.dir)
        self.locked = True
        self.before = {r: p.stat().st_mtime_ns
                       for r, p in files_under(self.dir).items()}
        if can_write(self.dir) or can_write(self.dir / "tools"):
            print("made_folder: this folder is still written when locked "
                  "(run as root?); nothing checked")
            sys.exit(2)

    def unlock(self):
        if self.locked:
            unlock(self.dir)
            self.locked = False

    def unchanged(self):
        return self.before == {r: p.stat().st_mtime_ns
                               for r, p in files_under(self.dir).items()}

    def env(self, **more):
        env = {k: v for k, v in os.environ.items()
               if not k.startswith("PS2_")}
        env.update(LOCALAPPDATA=str(self.user), XDG_DATA_HOME=str(self.user),
                   HOME=str(self.user), **more)
        return env

    def play(self, tag, frames=600, cwd=None, **more):
        """The headless game: its exit, what it said, its sound and its
        last picture."""
        out = self.base / tag
        out.mkdir()
        more.setdefault("PS2_SAVES", str(out / "saves"))
        exe = self.dir / program("ps2_headless").name
        p = subprocess.run([*map(str, self.start), str(exe)],
                           cwd=cwd or self.dir, capture_output=True,
                           text=True, encoding="utf-8", errors="replace",
                           timeout=600,
                           env=self.env(PS2_FRAMES=str(frames),
                                        PS2_WAV=str(out / "out.wav"),
                                        PS2_OUT=str(out / "out.ppm"),
                                        **more))
        return Run(p.returncode, p.stderr, out)

    def extract(self, *args):
        exe = self.dir / program("ps2_extract").name
        p = subprocess.run([str(exe), "assets", *map(str, args)],
                           cwd=self.dir, capture_output=True, text=True,
                           encoding="utf-8", errors="replace",
                           env=self.env())
        return p.returncode, p.stdout + p.stderr


class Run:
    def __init__(self, rc, err, out):
        self.rc, self.err, self.out = rc, err, out

    def file(self, name):
        p = self.out / name
        return p.read_bytes() if p.is_file() else None

    def same(self, other):
        return (self.rc == other.rc == 0
                and all(self.file(n) is not None
                        and self.file(n) == other.file(n)
                        for n in ("out.wav", "out.ppm")))

    def said(self, pattern):
        m = re.search(pattern, self.err, re.M)
        return m.group(1) if m else None

    def tail(self):
        return f"exit {self.rc}, {self.err[-300:]}"


FILES = r"^files: (.*) \(the game's own folder cannot be written\)"
HELD = r"^assets: (\d+) files"


def is_shipped(rel):
    return rel.startswith(SHIPPED)


def shipped(game):
    for rel, p in files_under(TREE / "assets").items():
        if is_shipped(rel):
            copy(p, game.dir / "assets" / rel)


def split(made, put=link):
    """This tree's assets/ in MADE, the pictures in one file, less what the
    game ships with."""
    art = []
    for rel, p in sorted(files_under(TREE / "assets").items()):
        if is_shipped(rel):
            continue
        if rel.startswith("art/"):
            art.append(("assets/" + rel, p.read_bytes()))
        elif rel != packfile.PICTURES:
            put(p, made / "assets" / rel)
    pack = made / "assets" / packfile.PICTURES
    if art:
        pack.write_bytes(packfile.pack_bytes(art))
    else:                               # a tree with its own in one file
        put(TREE / "assets" / packfile.PICTURES, pack)


def write_list(game, to):
    """tools/assets.sha256, the list of proved files, in each game of TO,
    from GAME's own, the shipped ones too. No PNG: those are listed by
    their pictures, which make_assets_c_check.py holds. Nor the preload
    list, which JAPANESE changes."""
    files = {r: p.read_bytes() for r, p in
             files_under(game.dir / "assets").items()
             if r not in (packfile.PICTURES, "manifest.txt")}
    files.update((k[len("assets/"):], v) for k, v in
                 packfile.pictures(game.dir / "assets").items())
    lines = ["# section us"] + [
        f"{hashlib.sha256(files[r]).hexdigest()}  assets/{r}"
        for r in sorted(files) if not r.endswith(".png")]
    for g in to:
        (g.dir / "tools/assets.sha256").write_text(
            "\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return len(lines) - 1


def computer(game, tag, saves=None, cwd=None):
    """COMPUTER PLAYS to Arima, at FAST, through the headless game's menus.
    CAP is far past its end: a run that never starts ends too. (220) SAVES:
    the folder the game is to find for its saves by itself."""
    found = saves is not None
    saves = saves or game.base / (tag + "_saves")
    saves.mkdir(parents=True)
    (saves / "settings.json").write_text(
        json.dumps({"computer_speed": FAST}) + "\n")
    log = game.base / (tag + ".log")
    r = game.play(tag, frames=CAP, cwd=cwd, PS2_PAD=computer_check.PAD,
                  PS2_COMPUTER_QUIT="1",
                  PS2_COMPUTER_ARGS="--seed 1 --to arima",
                  PS2_COMPUTER_LOG=str(log),
                  PS2_SAVES="" if found else str(saves))
    texts = []
    for p in (log, saves / "computer/story.txt"):
        text = p.read_text(encoding="utf-8", errors="replace") \
            if p.is_file() else ""
        texts.append(text.replace("\\", "/").replace(
            str(game.base).replace("\\", "/"), "GAME"))
    return r, *texts


def tree_checks(scratch):
    whole, apart = Game(scratch / "whole"), Game(scratch / "apart")
    try:
        for g in (whole, apart):
            shipped(g)
            g.for_computer()
        split(whole.dir, copy)
        apart.lock()

        r = apart.play("nothing", frames=60)
        made = r.said(FILES)
        check(r.rc != 0 and made is not None
              and Path(made).is_relative_to(apart.user)
              and f'--out "{made}"' in r.err and not Path(made).exists(),
              "nothing made: the folder said, and how to make them there",
              r.tail())
        if made is None:
            return
        made = Path(made)
        split(made)

        with ThreadPoolExecutor(4) as ex:
            runs = {k: ex.submit(*v) for k, v in {
                "want": (whole.play, "attract"),
                "got": (apart.play, "attract"),
                "want_cp": (computer, whole, "computer"),
                "got_cp": (computer, apart, "computer")}.items()}
            got = {k: f.result() for k, f in runs.items()}
        want, r = got["want"], got["got"]
        check(r.same(want) and r.said(HELD) is not None
              and r.said(HELD) == want.said(HELD),
              f"the attract loop, {r.said(HELD)} files held: its sound and "
              "picture the whole game's", f"{want.said(HELD)} held in the "
              f"whole game, {want.tail()} / {r.tail()}")
        (a, alog, astory), (b, blog, bstory) = got["want_cp"], got["got_cp"]
        check(a.rc == b.rc == 0 and alog and alog == blog and astory
              and astory == bstory, f"COMPUTER PLAYS: {len(blog.splitlines())}"
              " lines of its log and its story the whole game's",
              f"{len(alog)} and {len(blog)} characters, the stories "
              f"{'the same' if astory == bstory else 'not'}, {a.tail()} / "
              f"{b.tail()}")

        mods = scratch / "mods"
        song = mods / SONG[len("assets/"):]
        song.parent.mkdir(parents=True)
        text = (TREE / SONG).read_text(encoding="utf-8")
        faster = re.sub(r"^(song phantasy  tempo) \d+", r"\1 0", text,
                        flags=re.M)
        song.write_text(faster, encoding="utf-8", newline="\n")
        a = whole.play("mod", PS2_MODS=str(mods))
        b = apart.play("mod", PS2_MODS=str(mods))
        check(b.same(a) and b.file("out.wav") != r.file("out.wav"),
              "a mod: taken as the whole game takes it (a song's tempo)",
              f"{a.tail()} / {b.tail()}")
        song.write_bytes(b"\xff no song\n")
        b = apart.play("broken", PS2_MODS=str(mods))
        check(b.same(r) and "refused" in b.err.lower(),
              "a broken mod: refused, the made folder's file in its place",
              b.tail())

        by_name = apart.play("by_name", PS2_FILES=str(made))
        there = whole.play("elsewhere", frames=60,
                           PS2_FILES=str(scratch / "none"))
        check(by_name.same(r) and "(PS2_FILES)" in by_name.err
              and there.rc == 0, "PS2_FILES: read from there, and the "
              "game's own where it has none", by_name.tail())
        check(apart.unchanged(), "the locked folder: as it was")

        ids = [made]
        for name, data in (("rom_map.json", b"\n"),
                           ("assets.sha256", b"# another list\n")):
            apart.unlock()
            with open(apart.dir / "tools" / name, "ab") as f:
                f.write(data)
            apart.lock()
            b = apart.play("id_" + name, frames=60)
            asked = b.said(FILES)
            check(b.rc != 0 and asked is not None and Path(asked) not in ids,
                  f"another {name}: asked again, in a folder of its own",
                  b.tail())
            ids.append(Path(asked or "."))

        whole.lock()
        b = whole.play("locked")
        check(b.same(want) and not (whole.user / "x").exists()
              and whole.unchanged()
              and not any(p.name == "assets"
                          for p in whole.user.rglob("*")),
              "whole and locked: plays, nothing made", b.tail())
    finally:
        whole.unlock()
        apart.unlock()


def image_checks(scratch, image, retranslation):
    plain, apart = Game(scratch / "plain"), Game(scratch / "apart")
    try:
        for g in (plain, apart):
            shipped(g)
        rc, lines = plain.extract(image, "--pack")
        listed = write_list(plain, (plain, apart))
        shutil.rmtree(plain.dir / "assets")
        shipped(plain)
        apart.lock()
        made = Path(apart.play("nothing", frames=60).said(FILES) or "none")

        def both(what, *args):
            with ThreadPoolExecutor(2) as ex:
                a = ex.submit(plain.extract, *args)
                b = ex.submit(apart.extract, *args, "--out", made)
                (ra, la), (rb, lb) = a.result(), b.result()
            lb = lb.replace(str(made), "").replace(str(made).replace(
                "\\", "/"), "")
            strip = re.compile(r"(?<![\w.])[/\\]+(?=assets|make_assets)")
            check(ra == rb == 0 and strip.sub("", la) == strip.sub("", lb),
                  f"{what}: exit 0, the same lines", f"exits {ra}, {rb}: "
                  f"{la[-200:]} / {lb[-300:]}")
            want = files_under(plain.dir / "assets")
            got = files_under(made / "assets")
            bad = [r for r in want if not is_shipped(r) and (
                r not in got or got[r].read_bytes() != want[r].read_bytes())]
            extra = [r for r in got if r not in want or is_shipped(r)]
            check(not bad and not extra and len(got) > 700,
                  f"{what}: {len(got)} files, the same bytes, none of them "
                  "the game's own", f"{len(bad)} differ {bad[:4]}, "
                  f"{len(extra)} more {extra[:4]}")
            check(apart.unchanged(), f"{what}: the locked folder as it was")
            return lb

        lines = both("the cartridge", image, "--pack")
        check(rc == 0 and f"checked: {listed} of {listed} files" in lines,
              f"the list of proved files: {listed} of {listed}, the made and "
              "the shipped", lines[-300:])
        if FAILED:
            return
        a, b = plain.play("attract"), apart.play("attract")
        check(b.same(a) and a.said(HELD) == b.said(HELD),
              f"played: {b.said(HELD)} files held, sound and picture the "
              "same", f"{a.tail()} / {b.tail()}")
        if retranslation is None:
            return
        import japanese_c_check
        if not japanese_c_check.stand_in_ready():
            print("made_folder: no assets/lang/ja here, so no stand-in: "
                  "JAPANESE not checked")
            return
        jp = scratch / "jp.bin"
        japanese_c_check.stand_in(image, jp)
        both("JAPANESE", jp, retranslation, "--pack")
        c = apart.play("ja")
        # The same into a game whole and locked: its own files are read.
        plain.unlock()
        for rel in list(files_under(plain.dir / "assets/lang/ja")):
            (plain.dir / "assets/lang/ja" / rel).unlink()
        plain.lock()
        asked = Path(plain.play("whole", frames=60).said(FILES) or "none")
        plain.extract(jp, retranslation, "--pack", "--out", asked)
        # ... and once more, the made folder then holding only a language
        rc, lines = plain.extract(jp, retranslation, "--pack", "--out", asked)
        got = files_under(asked / "assets")
        want = {r: p for r, p in files_under(made / "assets").items()
                if r.startswith("lang/ja/") or r == "manifest.txt"}
        bad = [r for r in want if r not in got
               or got[r].read_bytes() != want[r].read_bytes()]
        check(rc == 0 and not bad and set(got) == set(want)
              and plain.unchanged(), f"JAPANESE into a whole, locked game, "
              f"twice: {len(got)} files, the same", f"exit {rc}, {bad[:4]}, "
              f"{len(set(got) ^ set(want))} not in both, {lines[-300:]}")
        b = plain.play("whole_ja")
        check(b.same(a) and c.same(a) and a.said(HELD) != b.said(HELD)
              and b.said(HELD) == c.said(HELD), f"played, both: "
              f"{b.said(HELD)} files held", f"{b.tail()} / {c.tail()}")
    finally:
        plain.unlock()
        apart.unlock()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--image", type=Path, default=None)
    ap.add_argument("--retranslation", type=Path, default=None)
    a = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix="made_folder_") as scratch:
        if a.image is not None:
            image_checks(Path(scratch), a.image.resolve(),
                         a.retranslation and a.retranslation.resolve())
        else:
            tree_checks(Path(scratch))
    print("made_folder: " + ("PASS" if not FAILED
                             else f"FAIL ({len(FAILED)})"))
    return 1 if FAILED else 0


if __name__ == "__main__":
    sys.exit(main())
