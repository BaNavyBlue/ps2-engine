#!/bin/bash
# (build 128; the scratch /tmp/proof.sh of builds 113-127) The proofs of
# CLAUDE.md, taken on this machine into /tmp/proofs/NAME/, each stage timed
# in /tmp/proofs/NAME.times.txt.
#
#     tools/proofs/proof.sh NAME [JOBS]
#     PROOF_COLOUR=1 tools/proofs/proof.sh NAME [JOBS]   # (142a) + colour_check
#                                     # (200) + sprite_things_check
#                                     # (207) + level_sheets_check
#                                     # (212) + window_parts_check
#     python3 tools/proofs/compare.py /tmp/proofs/OLD /tmp/proofs/NAME
#
# From the tree's top or anywhere: the tree is found from this script's
# place. On Windows run it in MSYS2's UCRT64 shell (CLAUDE.md, Machine).
# Builds the plain targets first. The routes run in the tree (each clears
# only its own route_out/<name>/); main.c's headless runs and boss_trials
# run in /tmp/ps2_proof, a copy with no saves/.
#
# (build 212) After the build the stages are three chains that share no
# file: the routes with what reads them (colour_check, sprite_things_check);
# the sheets' checks and the CRT's; and the runs in the copy. They run side
# by side where the machine has the threads for all three (3 x JOBS), one
# after another where it has not or under PROOF_SERIAL=1. The files are the
# same either way: every stage writes its own, and the runners give the
# same output at any job count.
set -u
NAME=${1:?name}
JOBS=${2:-$(nproc 2>/dev/null || echo 4)}
T="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
P=/tmp/proofs/$NAME
S=/tmp/ps2_proof
rm -rf "$P"; mkdir -p "$P"
TIMES=/tmp/proofs/$NAME.times; rm -f "$TIMES".*; : > "$TIMES"
CHAIN=""        # (212) each chain stamps a file of its own: $TIMES.CHAIN
stamp() { echo "$1 $EPOCHREALTIME" >> "$TIMES$CHAIN"; }
stamp start
cd "$T" || exit 1

make -j"$JOBS" headless route_probe crt_ref patches_check as_codepage \
    > "$P/build.log" 2>&1 \
    || { echo "build failed: $P/build.log"; exit 1; }
X=""
[ -f ps2_headless.exe ] && X=".exe"     # Windows's binaries
stamp built
grep -E "warning|error" "$P/build.log" > "$P/build_warnings.txt"

chain_routes() {
CHAIN=.routes; stamp start
# Routes: PASS lines in route order, then every file they wrote by checksum.
# (build 114) `make -j routes` (route_probe was built just above); each
# route's PASS line is its summary.txt's first.
make -j"$JOBS" -o route_probe routes > "$P/make_routes.log" 2>&1
for r in routes/*.route; do
    head -1 "route_out/$(basename "$r" .route)/summary.txt"
done > "$P/routes_pass.txt"
stamp routes_run
for r in routes/*.route; do
    n=$(basename "$r" .route)
    find "route_out/$n" -type f | sort
done | xargs -d '\n' sha256sum > "$P/routes_files.sha"

stamp routes_summed

# (build 142a) PROOF_COLOUR=1: tools/colour_check.py over every route, JOBS
# at a time -- every tick's colour plane held to the palette path and every
# shot read back both ways (docs/harness.md). Long on few cores (six
# minutes on one, build 142a), so only when asked; server_proof.sh asks.
# It runs the routes again after their files are summed above (they write
# the same files). colour_check.txt is the verdict alone, so adding a route
# does not make two runs differ; colour_check_full.txt has every route's
# line.
if [ "${PROOF_COLOUR:-0}" = 1 ]; then
    rm -rf "/tmp/proofs/$NAME.colour"
    python3 tools/colour_check.py --jobs "$JOBS" \
        --out "/tmp/proofs/$NAME.colour" > "$P/colour_check_full.txt" 2>&1
    tail -1 "$P/colour_check_full.txt" | sed -E \
        's/^(SAME|DIFF): [0-9]+ routes \(([0-9]+) failed\), [0-9]+ frames composed both ways, ([0-9]+) differ; [0-9]+ shots read back both ways, ([0-9]+) differ.*/\1: \2 routes failed, \3 frames differ, \4 shots differ/' \
        > "$P/colour_check.txt"
    rm -rf "/tmp/proofs/$NAME.colour"
    stamp colour_check
    # (build 200) Every sprite thing the game can show drawn from its
    # frames: tools/sprite_things_check.py's own routes (a battle for each
    # formation of a cover of the placed enemies, every weapon's and
    # technique's effect, the doors and Hugh's walk no route shows) under
    # the colour check, the things the routes above drew counted with
    # theirs. sprite_things.txt is the verdict alone; the full output
    # carries each of its routes' colour hash, as colour_check_full.txt
    # does.
    rm -rf "/tmp/proofs/$NAME.things"
    python3 tools/sprite_things_check.py --jobs "$JOBS" \
        --out "/tmp/proofs/$NAME.things" --with "$P/colour_check_full.txt" \
        > "$P/sprite_things_full.txt" 2>&1
    tail -1 "$P/sprite_things_full.txt" | sed -E \
        's/^(SAME|DIFF): [0-9]+ routes \(([0-9]+) failed\), [0-9]+ frames composed both ways, ([0-9]+) differ;.* ([0-9]+) of ([0-9]+) in all.*/\1: \2 routes failed, \3 frames differ, \4 of \5 things drawn from their frames/' \
        > "$P/sprite_things.txt"
    rm -rf "/tmp/proofs/$NAME.things"
    stamp sprite_things
fi
}

chain_sheets() {
CHAIN=.sheets; stamp start
if [ "${PROOF_COLOUR:-0}" = 1 ]; then
    # (build 207) Every block of every level sheet drawn from its sheet:
    # tools/level_sheets_check.py's own routes (each sheet's blocks laid
    # out as the sheet is, on a level of its thing) under the colour
    # check. level_sheets.txt is the verdict alone; the full output carries
    # each of its routes' colour hash.
    rm -rf "/tmp/proofs/$NAME.sheets"
    python3 tools/level_sheets_check.py --jobs "$JOBS" \
        --out "/tmp/proofs/$NAME.sheets" > "$P/level_sheets_full.txt" 2>&1
    tail -1 "$P/level_sheets_full.txt" | sed -E \
        's/^(SAME|DIFF): [0-9]+ routes \(([0-9]+) failed\), [0-9]+ frames composed both ways, ([0-9]+) differ;.* ([0-9]+) level pixels with no sheet; ([0-9]+) of the ([0-9]+) sheets.*/\1: \2 routes failed, \3 frames differ, \4 level pixels with no sheet, \5 of \6 sheets whole/' \
        > "$P/level_sheets.txt"
    rm -rf "/tmp/proofs/$NAME.sheets"
    stamp level_sheets
    # (build 212) Every part of the windows' sheets on every screen that
    # shows windows, and the title's text: tools/window_parts_check.py's
    # own routes under the colour check. window_parts.txt is the verdict
    # alone; the full output carries each of its routes' colour hash.
    rm -rf "/tmp/proofs/$NAME.parts"
    python3 tools/window_parts_check.py --jobs "$JOBS" \
        --out "/tmp/proofs/$NAME.parts" > "$P/window_parts_full.txt" 2>&1
    tail -1 "$P/window_parts_full.txt" | sed -E \
        's/^(SAME|DIFF): [0-9]+ routes \(([0-9]+) failed\), [0-9]+ frames composed both ways, ([0-9]+) differ;.* ([0-9]+) window pixels with no sheet; ([0-9]+) of the ([0-9]+) views[^;]*; ([0-9]+) of the ([0-9]+) faces.*/\1: \2 routes failed, \3 frames differ, \4 window pixels with no sheet, \5 of \6 views whole, \7 of \8 faces right/' \
        > "$P/window_parts.txt"
    rm -rf "/tmp/proofs/$NAME.parts"
    stamp window_parts
fi
# (build 216) The game with its pictures in one file, as its first start
# makes them: tools/picture_pack_check.py, mods_check's cases among it.
python3 tools/picture_pack_check.py --jobs "$JOBS" \
    > "$P/picture_pack.txt" 2>&1
stamp picture_pack
# (build 219) The same in a game whose own folder is locked, its files in the
# player's data folder: tools/made_folder_check.py.
python3 tools/made_folder_check.py > "$P/made_folder.txt" 2>&1
stamp made_folder
# (build 220) A player whose name the system's code page cannot hold:
# tools/codepage_check.py.
python3 tools/codepage_check.py > "$P/codepage.txt" 2>&1
stamp codepage
make crt_check 2>&1 | tail -1 > "$P/crt_check.txt"
make crt_sim_check 2>&1 | tail -1 > "$P/crt_sim_check.txt"
./patches_check$X > "$P/patches_check_full.txt" 2>/dev/null
{ grep -c '^ok' "$P/patches_check_full.txt"; tail -1 "$P/patches_check_full.txt"; } \
    > "$P/patches_check.txt"

stamp crt_patches
}

chain_copy() {
CHAIN=.copy; stamp start
rm -rf "$S"; mkdir -p "$S"
cp -r assets tools routes "$S/"; cp "ps2_headless$X" "route_probe$X" "$S/"
cd "$S" || return 1
stamp copied
python3 tools/audio_level_check.py 2>&1 | tail -1 > "$P/audio_check.txt"
stamp audio_check
PS2_FRAMES=2400 PS2_WAV="$P/attract.wav" PS2_OUT="$P/attract.ppm" \
    "./ps2_headless$X" > "$P/attract.log" 2>&1
stamp attract
python3 tools/boss_trials.py --boss dark_force --policy both --repeats 10 \
    --jobs "$JOBS" > "$P/boss_trials.txt" 2>&1
stamp boss_trials
python3 tools/probe_check.py > "$P/probe_check.txt" 2>&1
stamp probe_check
# (build 157d) A refused mod set aside: the headless game with a broken
# file in a scratch mods folder, case by case (tools/mods_check.py).
python3 tools/mods_check.py --jobs "$JOBS" > "$P/mods_check.txt" 2>&1
stamp mods_check
cp route_out/boss_trials_dark_force.json route_out/boss_trials_dark_force.md "$P/"
test ! -e saves || echo "WARNING: something wrote $S/saves"
}

# (build 212) Each chain in a shell of its own (its CHAIN, its folder).
if [ "${PROOF_SERIAL:-0}" != 1 ] \
   && [ $((3 * JOBS)) -le "$(nproc 2>/dev/null || echo 1)" ]; then
    HOW="side by side"
    (chain_routes) &
    (chain_sheets) &
    (chain_copy) &
    wait
else
    HOW="one after another"
    (chain_routes)
    (chain_sheets)
    (chain_copy)
fi
stamp end

# Each stage's seconds, chain by chain, then the whole run's by the clock.
for f in "$TIMES" "$TIMES.routes" "$TIMES.sheets" "$TIMES.copy"; do
    awk 'NR > 1 && $1 != "end" { printf "%-14s %6.1f s\n", $1, $2 - p }
         { p = $2 }' "$f"
done > "$TIMES.txt"
awk -v how="$HOW" 'NR == 1 { s = $2 } { p = $2 }
     END { printf "%-14s %6.1f s (the chains %s)\n", "total", p - s, how }' \
    "$TIMES" >> "$TIMES.txt"
rm -f "$TIMES.routes" "$TIMES.sheets" "$TIMES.copy"
cd "$P"
echo "$NAME: $(grep -c '^PASS' routes_pass.txt) PASS of $(wc -l < routes_pass.txt) routes," \
     "$(wc -l < routes_files.sha) files; crt $(cat crt_check.txt);" \
     "sim $(cat crt_sim_check.txt); patches $(head -1 patches_check.txt) ok," \
     "$(tail -1 patches_check.txt)"
echo "audio: $(cat audio_check.txt)"
echo "probe_check: $(grep -c '^ok' probe_check.txt) ok, $(tail -1 probe_check.txt)"
echo "mods_check: $(grep -c '^ok' mods_check.txt) ok, $(tail -1 mods_check.txt)"
echo "picture_pack: $(tail -1 picture_pack.txt)"
echo "made_folder: $(tail -1 made_folder.txt)"
echo "codepage: $(tail -1 codepage.txt)"
if [ -f colour_check.txt ]; then
    echo "colour: $(cat colour_check.txt)"
fi
if [ -f sprite_things.txt ]; then
    echo "sprite things: $(cat sprite_things.txt)"
fi
if [ -f level_sheets.txt ]; then
    echo "level sheets: $(cat level_sheets.txt)"
fi
if [ -f window_parts.txt ]; then
    echo "window parts: $(cat window_parts.txt)"
fi
sha256sum attract.wav boss_trials_dark_force.json
