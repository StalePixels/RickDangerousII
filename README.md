# Rick Dangerous II for the ZX Spectrum Next

Rick is back, and so is the Fat Guy. This is a new engine for Rick Dangerous II, made with [SPO/OGE](https://github.com/StalePixels/SPOOGE), that plays your own copy of the Spectrum +3 disk on a ZX Spectrum Next. The rooms and everyone in them are in many colours, all that moves is on hardware sprites, and it moves on every frame. The rules are those of the original, at its full speed: it does not slow down when the screen is busy.

There is nothing of the original in this program. It reads the levels, the pictures, the texts and the music from the disk image, and does not start without it.

## Play

Put `RickDangerousII.nex` in a folder on the SD card and start it. When `Rick Dangerous 2.dsk` is not in the same folder, the program downloads it, if the Next is on a WiFi network. To put it there yourself, use the +3 disk image with 220160 bytes and the CRC32 `2D5AA66B`.

It needs a Next with 1 MB or more.

## Controls

In the title, 1 to 4 choose the controls, and 0 starts. Then choose a level, 1 to 4.

| | Keyboard | Kempston | Cursor | Sinclair |
|---|---|---|---|---|
| Left, right | Z, X | joystick | 5, 8 | 6, 7 |
| Up, down | O, K | | 7, 6 | 9, 8 |
| Fire | ENTER or SPACE | | 0 | 0 |

- Up jumps, and climbs a ladder. Down crouches, and climbs down.
- Fire and up shoots.
- Fire and down lays a bomb. With left or right it rolls.
- Fire and left or right pokes. That holds an enemy for a moment, and works switches.
- P is a pause. E ends the game.

Kempston is the joystick port of the Next in its Kempston mode.

Do levels 1 to 4 in one game, and the fifth can be chosen too.

## Build

You need git, GNU make, Python 3.9 or later, and Docker.

```
git submodule update --init
make release
```

The NEX is `build/release/RickDangerousII.nex`. The build does not need the original. The programs that paint and check do: they need Pillow, and the disk image in `original/`.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
