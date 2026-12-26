#!/usr/bin/env python3
"""(build 220) A player whose name the system's code page cannot hold: the
game's data folder, and then the game itself, in a folder named NAME below
(docs/first_start.md, "Names outside the code page"), on a Windows of code
page 1252 and of 932, against the same game in folders of plain letters.

    make headless as_codepage
    python3 tools/codepage_check.py [--image IMAGE] [--programs DIR]
                                    [--carries PROGRAM ...]

Windows' narrow calls (fopen, getenv, _mkdir) read a name in the system's
ANSI code page. as_codepage (tools/as_codepage.c) starts the game under
another page than this machine's, so what is checked is what a player's
machine does, whatever this one is set to. For each page:

  * a game whose own folder is locked, its files, saves and mods in the
    player's data folder (LOCALAPPDATA), which is NAME: it says the folder
    by its right name, plays the attract loop as the plain game does, its
    sound and picture byte for byte, takes a mod from there, and runs
    COMPUTER PLAYS as the plain game does, its files kept there;
  * a game in a folder NAME, started from another: it says its folder,
    finds its files, and COMPUTER PLAYS the same, saved beside it;
  * no other folder is made (1252 turns the name into "Lukasz ?? ???");
  * with --image, `ps2_extract assets IMAGE --pack --out` NAME makes the
    same files as in a plain folder.

And each program carries one manifest, which names UTF-8 as its code page:
the headless game, and those named after --carries.

Elsewhere a name is its bytes: the same games are played there once, in the
C locale, with nothing to start them under.

--programs DIR takes the programs from DIR (an older build's, to see them
fail). Exit 1 on any difference; 2 when the folder cannot be locked, or a
program cannot be started under another code page here."""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import made_folder_check as m  # noqa: E402

WINDOWS = os.name == "nt"
# 1252 has none of these but the plain letters (and an L for the first);
# 932, Japan's, has all but the first.
NAME = "\u0141ukasz \u65e5\u672c \u0417\u043e\u044f"
PAGES = ("1252", "932") if WINDOWS else (None,)
USER_FOLDER = "PhantasyStarII" if WINDOWS else (
    "Library/Application Support/PhantasyStarII"
    if sys.platform == "darwin" else "phantasy-star-ii")
HOME_SAID = r"^home: the game's folder, (.*)$"
MANIFEST_TYPE, MANIFEST_ID = 24, 1


def manifests(program):
    """Every manifest a Windows program carries under a process's id."""
    import ctypes
    from ctypes import wintypes as w
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    P = ctypes.c_void_p
    k.LoadLibraryExW.restype = w.HMODULE
    k.LoadLibraryExW.argtypes = [w.LPCWSTR, w.HANDLE, w.DWORD]
    k.FindResourceExW.restype = P
    k.FindResourceExW.argtypes = [w.HMODULE, P, P, w.WORD]
    k.LoadResource.restype = P
    k.LoadResource.argtypes = [w.HMODULE, P]
    k.LockResource.restype = P
    k.LockResource.argtypes = [P]
    k.SizeofResource.argtypes = [w.HMODULE, P]
    k.FreeLibrary.argtypes = [w.HMODULE]
    each = ctypes.WINFUNCTYPE(w.BOOL, w.HMODULE, P, P, w.WORD, P)
    k.EnumResourceLanguagesW.argtypes = [w.HMODULE, P, P, each, P]
    h = k.LoadLibraryExW(str(program), None, 2)     # as a data file
    if not h:
        return []
    langs, out = [], []

    @each
    def one(_h, _type, _name, lang, _p):
        langs.append(lang)
        return True

    k.EnumResourceLanguagesW(h, MANIFEST_TYPE, MANIFEST_ID, one, None)
    for lang in langs:
        r = k.FindResourceExW(h, MANIFEST_TYPE, MANIFEST_ID, lang)
        out.append(ctypes.string_at(k.LockResource(k.LoadResource(h, r)),
                                    k.SizeofResource(h, r)).decode("utf-8"))
    k.FreeLibrary(h)
    return out


def carries(program):
    if not WINDOWS:
        return
    found = manifests(program)
    m.check(len(found) == 1
            and re.search(r"<activeCodePage[^>]*>UTF-8</activeCodePage>",
                          found[0]) is not None
            and "supportedOS" in found[0],
            f"{Path(program).name}: one manifest, its code page UTF-8",
            f"{len(found)} manifests: {found}")


def starter(page):
    return [] if page is None else [m.program("as_codepage"), page]


def pages_work():
    """as_codepage held to itself: started under a page, it says that one."""
    for page in PAGES:
        if page is None:
            continue
        said = subprocess.run([*map(str, starter(page)),
                               str(m.program("as_codepage"))],
                              capture_output=True, text=True).stdout.strip()
        if said != page:
            print(f"codepage: a program started under {page} says {said!r}: "
                  "nothing checked")
            return False
    return True


def same_computer(want, got):
    """The log and the story the same, less the saves folder each names:
    m.computer read both from the folder they belong in."""
    (a, alog, astory), (b, blog, bstory) = want, got
    astory, bstory = (re.sub(r"^checkpoint: .*?(?=computer/checkpoints/)",
                             "checkpoint: ", s, flags=re.M)
                      for s in (astory, bstory))
    return (a.rc == b.rc == 0 and bool(alog) and alog == blog
            and bool(astory) and astory == bstory)


def tell(run):
    return run.tail().encode("ascii", "backslashreplace").decode()


def slower_song(mods):
    """A mod: the title's song at another tempo."""
    song = mods / m.SONG[len("assets/"):]
    song.parent.mkdir(parents=True)
    text = (m.TREE / m.SONG).read_text(encoding="utf-8")
    song.write_text(re.sub(r"^(song phantasy  tempo) \d+", r"\1 0", text,
                           flags=re.M), encoding="utf-8", newline="\n")


def everywhere(root):
    """Every folder and file under ROOT but what a run's own tag holds."""
    return {p.name for p in root.iterdir()}


def told(job, *args):
    """JOB(say, *ARGS), what it had to say kept: the jobs run side by side,
    and their lines come out one job after another."""
    kept = []
    job(lambda *line: kept.append(line), *args)
    return kept


def data_folder(say, scratch, page, made, want):
    """The game locked, its player's data folder named NAME."""
    label = page or "C locale"
    base = scratch / f"data_{page}"
    base.mkdir()
    game = m.Game(base)
    game.user = base / "users" / NAME
    game.user.mkdir(parents=True)
    game.start = starter(page)
    if not WINDOWS:
        more = {"LC_ALL": "C"}
    else:
        more = {}
    try:
        m.shipped(game)
        game.for_computer()
        game.lock()
        r = game.play("nothing", frames=60, **more)
        said = r.said(m.FILES)
        home = game.user / USER_FOLDER
        say(said is not None and Path(said).parent == home / "made",
            f"{label}: the data folder said by its name", tell(r))
        # where the right name has them, whatever was said
        there = home / "made" / Path(said or "none").name
        for rel, p in m.files_under(made).items():
            m.link(p, there / rel)
        with ThreadPoolExecutor(2) as ex:
            loop = ex.submit(game.play, "attract", PS2_SAVES="", **more)
            comp = ex.submit(m.computer, game, "computer",
                             saves=home / "saves")
            r, c = loop.result(), comp.result()
        say(r.same(want["loop"])
            and r.said(m.HELD) == want["loop"].said(m.HELD),
            f"{label}: the attract loop from there, "
            f"{r.said(m.HELD)} files held, as the plain game", tell(r))
        say(same_computer(want["computer"], c),
            f"{label}: COMPUTER PLAYS from there, its "
            f"{len(c[1].splitlines())} lines and its story the plain "
            "game's, saved there", tell(c[0]))
        slower_song(home / "mods")
        r = game.play("mod", PS2_SAVES="", **more)
        say(r.same(want["mod"]), f"{label}: a mod from there, as the "
            "plain game takes it", tell(r))
        say(everywhere(base / "users") == {NAME} and game.unchanged()
            and everywhere(game.user) == {USER_FOLDER.split("/")[0]},
            f"{label}: no other folder made",
            ascii(everywhere(base / "users") | everywhere(game.user)))
    finally:
        game.unlock()


def own_folder(say, scratch, page, made, want):
    """The game in a folder named NAME, whole, started from another."""
    label = page or "C locale"
    root = scratch / f"own_{page}"
    base = root / NAME
    base.mkdir(parents=True)
    elsewhere = root / "elsewhere"
    elsewhere.mkdir()
    game = m.Game(base)
    game.start = starter(page)
    m.shipped(game)
    game.for_computer()
    for rel, p in m.files_under(made).items():
        m.link(p, game.dir / rel)
    c = m.computer(game, "computer", saves=game.dir / "saves",
                   cwd=elsewhere)
    said = c[0].said(HOME_SAID)
    say(said is not None and Path(said) == game.dir,
        f"{label}: the game's own folder so named, said by its name",
        tell(c[0]))
    say(same_computer(want["computer"], c)
        and not any(elsewhere.iterdir())
        and everywhere(root) == {NAME, "elsewhere"},
        f"{label}: and COMPUTER PLAYS in it, saved beside it, its log "
        "where PS2_COMPUTER_LOG says", tell(c[0]))


def extraction(scratch, tag, page, image, folder):
    """The cartridge's files made in FOLDER by a game with only what it
    ships with."""
    base = scratch / f"extract_{tag}"
    base.mkdir()
    game = m.Game(base)
    game.start = starter(page)
    m.shipped(game)
    rc, lines = game.extract(image, "--pack", "--out", base / folder)
    return rc, lines, {r: p.read_bytes() for r, p in
                       m.files_under(base / folder).items()
                       if r.startswith("assets/")}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--image", type=Path, default=None)
    ap.add_argument("--programs", type=Path, default=None)
    ap.add_argument("--carries", type=Path, nargs="*", default=[])
    a = ap.parse_args()
    if a.programs is not None:
        of_tree = m.program

        def program(name):
            for p in (a.programs / (name + ".exe"), a.programs / name):
                if p.exists():
                    return p.resolve()
            return of_tree(name)
        m.program = program
    if not pages_work():
        return 2
    for p in (m.program("ps2_headless"), *a.carries):
        carries(p)

    with tempfile.TemporaryDirectory(prefix="codepage_") as scratch:
        scratch = Path(scratch)
        plain = m.Game(scratch / "plain")
        m.shipped(plain)
        plain.for_computer()
        made = scratch / "made"
        m.split(made)
        for rel, p in m.files_under(made).items():
            m.link(p, plain.dir / rel)
        slower_song(scratch / "mods")
        with ThreadPoolExecutor(3) as ex:
            runs = {"loop": ex.submit(plain.play, "attract"),
                    "mod": ex.submit(plain.play, "mod",
                                     PS2_MODS=str(scratch / "mods")),
                    "computer": ex.submit(m.computer, plain, "computer")}
            want = {k: f.result() for k, f in runs.items()}
        m.check(want["loop"].rc == want["mod"].rc == 0
                and want["computer"][0].rc == 0 and want["computer"][2] != ""
                and want["loop"].file("out.wav")
                != want["mod"].file("out.wav"),
                "the plain game: plays, its mod heard", tell(want["loop"]))
        jobs = [(f, page) for page in PAGES
                for f in (data_folder, own_folder)]
        with ThreadPoolExecutor(4) as ex:
            for f in [ex.submit(told, f, scratch, page, made, want)
                      for f, page in jobs]:
                for line in f.result():
                    m.check(*line)
        if a.image is not None:
            image = a.image.resolve()
            with ThreadPoolExecutor(3) as ex:
                made_by = {page: ex.submit(extraction, scratch, page, page,
                                           image, NAME) for page in PAGES}
                rc, lines, plain_files = extraction(scratch, "plain", None,
                                                    image, "plain")
            m.check(rc == 0 and len(plain_files) > 700,
                    "the cartridge's files made in a plain folder",
                    ascii(lines[-300:]))
            for page, f in made_by.items():
                rc, lines, got = f.result()
                other = sorted(r for r in set(got) | set(plain_files)
                               if got.get(r) != plain_files.get(r))
                m.check(rc == 0 and not other, f"{page or 'C locale'}: the "
                        f"cartridge's {len(got)} files made there, the same",
                        f"exit {rc}, {len(other)} differ {other[:4]}, "
                        f"{ascii(lines[-200:])}")
    print("codepage: " + ("PASS" if not m.FAILED
                          else f"FAIL ({len(m.FAILED)})"))
    return 1 if m.FAILED else 0


if __name__ == "__main__":
    sys.exit(main())
