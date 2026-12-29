# The tests

Neither test has anything of the original in it. Both read the disk image in `original/`.

## The rules and the sound, against the original

```
PYTHON=path/to/python test/rules/run.sh
```

It needs a C compiler, and a Python with the packages `z80` and `pillow`. It builds `src/rules` and `src/audio` for this computer. `original.py` runs the original in an emulator of the Z80, and `compare.py` gives both the same random keys. After every pass it compares the position, speed and picture of Rick, his weapons, the things, the enemies, the score, the random number, the sounds, and the records of the level. `compare_sound.py` compares the registers of the AY in every frame, for each tune and for a row of random effects.

`test/rules/run.sh 3:7` runs level 3 with the random numbers of seed 7. `SECS` is the time for each run. `BOSS=1` stays in the last fight.

Two things are not compared. Below the 44th row and above the first, the original reads other memory as if it were the map. And the lift of level 4 that `docs/map.md` names takes its way from the ROM.

## The game, on an emulated Next

```
export PINESY_HARNESS_DIR=...       the folder of pinesy-harness
export PINESY_HARNESS_IMAGES=...    a folder for SD card images
test/play/run.sh test/play/start.plan 50 release
```

A plan says when to press a key, change a variable, or take a picture. `test/play/probe.lua` does it, and logs the game's variables by the names in the link map. The results are in `build/test/NAME`.

A trace has the state after every pass. `test/play/replay.py TRACE` gives the same keys to the rules on this computer and compares each pass. So what the compiler made for the Next does the same as what was compared with the original.

| Plan | What it is for | Seconds |
|---|---|---|
| `start.plan` | the start-up, the menus, and play in level 1 | 44 |
| `level1.plan` to `level5.plan` | some rooms of each level, and the last fight | 48 |
| `busy.plan` | the speed with ten things and Rick. `late` stays the same, and `passes` goes up by 250 in 10 seconds | 45 |
| `ends.plan` | the end of a level, and the end of a game | 52 |
| `end_all.plan`, `end_part.plan` | the two ends after the last level | 66, 70 |
| `hz60.plan` | level 3 at 60 Hz. `ticks` counts 50 in a second and `frames` 60 | 48 |
| `controls.plan` | the variable `keys` for each key of three layouts | 40 |
| `tune.plan` | the title tune. `tune.py build/test/tune/ay.txt` compares it with the original's | 50 |
| `download.plan` | with `DOWNLOAD=1`: the original comes from the server, at real speed. `loaded` becomes 1 | 100 |
