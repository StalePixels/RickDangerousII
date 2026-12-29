#!/bin/bash
# Compares the rules and the sound with the original. test/README.md.
# usage: run.sh [LEVEL:SEED ...]     without any: each level once, and the sound
# PYTHON: a Python with the packages z80 and pillow.
set -e
cd "$(dirname "$0")/../.."
: "${PYTHON:=python3}"
mkdir -p build/test
cc -shared -fPIC -O1 -w -DRULES_HOST -Isrc -o build/test/rules.so src/rules/*.c test/rules/host.c
cc -shared -fPIC -O1 -w -DSOUND_HOST -Isrc -o build/test/sound.so src/audio/audio.c test/rules/sound_host.c
if [ $# = 0 ]; then
    set -- 1:1 2:1 3:1 4:1 5:1
    "$PYTHON" test/rules/compare_sound.py &
    BOSS=1 "$PYTHON" test/rules/compare.py 5 2 &
fi
for a in "$@"; do
    "$PYTHON" test/rules/compare.py "${a%:*}" "${a#*:}" &
done
wait
