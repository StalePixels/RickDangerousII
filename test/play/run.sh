#!/bin/bash
# Runs a plan of probe.lua against a build of the game.
# usage: run.sh PLAN SECONDS [BUILD]      BUILD is release (default) or debug
# PINESY_HARNESS_DIR: the pinesy-harness folder. PINESY_HARNESS_IMAGES: where SD images go.
# DOWNLOAD=1: without the original, at real speed, so the game gets it from the server.
set -e
: "${PINESY_HARNESS_DIR:?the folder of pinesy-harness}"
: "${PINESY_HARNESS_IMAGES:?a folder for SD card images}"
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
plan=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
kind=${3:-release}
name=$(basename "$plan" .plan)
out=$root/build/test/$name
rm -rf "$out"
mkdir -p "$out"
export PINESY_HARNESS_RUNS=$out RICK_PLAN=$plan RICK_LOG=$out/log.txt PINESY_HARNESS_PROBE=$here/probe.lua
RICK_MAP=$(ls "$root/build/$kind/tmp/"*.map | head -1)
export RICK_MAP
# put takes no spaces, so BASIC gives the original its name
ln -s "$root/original/Rick Dangerous 2.dsk" "$out/original.dsk"
cat > "$out/$name.scn" <<SCN
put $root/build/$kind/RickDangerousII.nex /games/RickDangerousII.nex
put $out/original.dsk /games/original.dsk
autostart CD "/games"
autostart COPY "original.dsk" TO "Rick Dangerous 2.dsk"
autostart .nexload RickDangerousII.nex
no-network
mame -nothrottle
seconds $2
SCN
if [ "$DOWNLOAD" ]; then
    sed -i.bak -e '/original/d' -e '/^no-network/d' -e '/nothrottle/d' "$out/$name.scn"
    echo "live cdn.nextbestnetwork.com" >> "$out/$name.scn"
fi
"$PINESY_HARNESS_DIR/run.py" "$out/$name.scn" > "$out/run.txt" 2>&1 || tail -15 "$out/run.txt"
mv "$out/$name/latest/snap" "$out/snap" 2>/dev/null || true
