# The map of the original

Where everything is in `Rick Dangerous 2.dsk`, how to decode it, and how the game works. `tools/map/map.json` has every item with its place in the file. `tools/map/check.py` decodes them all, and stops when a pointer or a script leads to the wrong place. Bytes that are in no item are blank sectors.

Addresses are those of the original in memory, in hexadecimal with `0x`.

## The disk

40 tracks with data, one side, 10 sectors of 512 bytes a track. Track 0 has 9. The sectors are in order, and the data is plain.

| From | Bytes | To | What |
|---|---|---|---|
| track 0, sector 1 | 512 | `0xFE00` | the boot sector |
| track 1, sector 1 | 6912 | `0x4000` | the loading screen |
| track 40, sector 10 | 512 | `0x5B00` | the second loader |
| track 4, sector 4 | `0x9EFE` | `0x6000` | the program. The start is `0x7B7E` |
| 14/5, 19/8, 25/1, 30/4, 35/7 | `0x5500` each | `0xA800` | levels 1 to 5 (the table is at `0x840E`) |

On a 128K machine, the first `0x1080` bytes of the program go to bank 1 at `0xC000`: the player for the AY and its music. In the file they are at `0x6000`. On a 48K machine the game has only beeper sounds.

## A level

| Address | What |
|---|---|
| `0xA800` | what each of the 256 characters is, a byte of flags |
| `0xA900` | the characters, 8 bytes each |
| `0xB100` | an attribute for each character |
| `0xB200` | 256 blocks of 4 x 4 characters |
| `0xC200` | pointers: things, rooms, maps. Then two jumps (level 5 only) and, at `0xC20C`, the level's number |
| `0xC20D` | 96 bytes: the sprite of each frame of an animation. Bit 7 mirrors it. `0x7F` is no sprite |
| `0xC26D` | the sprites, 128 bytes each |

The maps, the rooms, the records, the things and the scripts come after the sprites, in this order. The pointers say where.

**Flags of a character:** bit 0 special (what it does depends on the level), 1 wall, 2 floor from above only, 3 ladder, 4 the top of a ladder, 5 deadly, 7 in front of the sprites. A sprite is not drawn over a character with bit 7, not even over its paper.

**Special:** in level 1 a thing that sticks (a low jump), in level 2 ice, in level 3 a spring, in level 4 mud, in level 5 a trampoline that always throws.

**Maps:** a room is 8 blocks wide. In each level, `0x300` bytes from `0x600` after the start of the maps are changed in place. The key starts at 0. Each byte is XORed with the key, and the next key is ((key XOR the low byte of the address) + 1).

**Rooms:** 8 bytes each, high byte first in a pair: the place of the map from the start of the maps, a 0, the last row that can be at the top of the window, the place of the ways out, and the place of the records. Both places are from the start of this table.

**Ways out:** 4 bytes each, until a byte with bits 0, 1 and 3 clear. Byte 0: bits 0 and 1 are the side, 1 left and 2 right. Bit 5: the next room is flown with the jet pack. Bit 6: the last fight. Bit 7: the end of the level. Bit 4: a secret chord can switch off bit 7. Then the row of Rick's feet, the next room, and an offset for the top of the window: top = offset - (row - old top).

**Sprites:** 24 x 21. Byte 0 is the first row and byte 1 the number of rows. Each row has 6 bytes: pixels right, middle, left, then masks left, right, middle. A set mask bit shows what is behind. Sprites 0 to 26 are the same in every level: Rick (0 to 16), the laser, the bomb, the explosion (20 to 24), the box of charge and the box of bombs. 27 is the treasure. 28 to 33 and 34 to 39 are the two enemies: three to walk, one dead, two to climb.

### Records

A room's records are in the order of their rows. Each has 4 bytes and up to 3 zones of 4 bytes. A 0 ends the list.

| Byte | What |
|---|---|
| 0 | the kind: below `0x74` a thing, `0x78` starts the bonus clock, `0x7C` stops it, another is an enemy. Bit 7: it is active. The game writes this bit |
| 1 | the row of characters |
| 2 | bits 0 to 4 the column, bit 5 half a column more, bit 6 3 pixels lower, bit 7 it starts by itself when its row comes into the window |
| 3 | bits 0 and 1 the number of zones, bits 2 to 5 the way it works, bit 6 it comes once only. For an enemy, bits 2 to 5 are the length of its walk |

**A zone:** x in pixels, row, then height - 1 and width - 1 in characters (4 bits each), then what it reacts to: bit 0 Rick, 1 the laser, 2 an exploding bomb, 3 a poke, 4 an enemy, 5 a thing. It reacts once for each time that something enters it. With bit 6 it always reacts. Bit 7 is the game's.

**Things:** the pointer at `0xC200` leads to a table of pointers. A thing has 7 bytes, or 11 with a second script: width, height, flags, movement, animation, then movement and animation of the second script. Flag bit 7 without bit 6 is a lift. With bit 6 it is a wall that kills, and with both it also sets off a bomb. Bits 0 to 5, times 4, are the way that the second script works.

**The way it works** (`W`, byte 3 AND `0x3C`):

| W | What |
|---|---|
| `0x00` | a zone stops and starts it |
| `0x04`, `0x14`, `0x24`, `0x34` | a zone starts the second script when the first is at its end. With `0x10` it is then gone |
| `0x08`, `0x18` | a zone starts the second script at once. With `0x10` it is gone at the end |
| `0x0C` | a zone removes it |
| `0x10` | no zones. It is gone at the end of its script |
| `0x1C` | it is there while something is in the zone |
| `0x20`, `0x28`, `0x2C` | treasure, charge, bombs |

**Movement:** pairs of a number of passes and a step, dx in the high 4 bits and dy in the low 4 bits. 7 means 8. `0xFF n` plays effect n. `0x00` and an address goes on there, and ends the script when something waits for the end.

**Animation:** a frame number for each pass. `0x80` + n holds the next frame for n passes. `0xFD n` plays effect n, `0xFF` and an address goes on there, `0x7F` is no sprite. With a high byte of 0 the thing has one frame, the low byte.

Record `24 19 8C 09` in level 4 has a second script that its thing does not have. The original then reads its steps from the ROM. The new game leaves that lift where it is.

## Time

The interrupt comes 50 times a second. It reads the keys, counts, and plays the sound. A pass of the game waits for at least two interrupts, so there are 25 passes a second at most. With much on the screen a pass takes longer: about (38000 + 12500 for each sprite + 10500 for each enemy) T-states, plus what the slow memory costs. 2 to 4 frames are normal. The new game always takes 2.

A scroll is 8 rows of characters, in 4 steps. The game stands still for about 11 frames.

## Order of a pass

1. Start the records of the rows that have come into the window, or of which a zone reacts.
2. The things, slot 0 to 5. Each moves, takes its frame, kills what it touches, and looks at its zones.
3. The enemies, slot 0 to 3.
4. Rick, the laser, the bomb, the bonus clock.
5. A way out, if Rick is at a side. Then a scroll: up when y is below `0x60`, down when it is `0xCC` or more. Then his death.

y counts from the first row of the window in RAM, which has 44 rows of characters. The screen shows rows 9 to 31 of it, below a line with the score.

## Rick

- **Walk:** 2 pixels a pass. In mud 1. On ice he slides on by himself, and each step of the animation is faster.
- **Fall:** the speed grows by `0x80`, up to `0x800`, in 256ths of a pixel a pass. A jump starts at `-0x600`, from the sticky thing at `-0x200`. A spring gives back his speed of 2 pixels or more, less `0x60`, and `-0x87F` with a jump.
- **Crouch:** on a floor, with down. He stands up when no wall is above.
- **Ladder:** up or down, 2 pixels a pass, only where his middle is on the ladder. From the top he goes down with down, when x is in the first 10 pixels of a pair of blocks' columns.
- **Fire** with a side pokes: the poke lasts 10 passes, 8 below his head and at the side. Fire with up shoots: 8 pixels a pass, one shot at a time. Fire with down lays a bomb: it rolls at 2 pixels a pass when a side is pressed.
- **The bomb** lasts 64 passes, the last 10 are the explosion. It kills in passes 9 to 4. It rolls and falls like a thing 16 pixels high.
- **Jet pack:** the speed changes by `0x40` a pass, and by `-0xC0` more with up, `0x80` with down, up to 4 pixels a pass. 4 pixels to a side.
- **Death:** he flies up at `-0x500` and to the middle of the screen, and falls until he is out of the picture. He comes back where he entered the room, with 6 shots and 6 bombs.
- 6 lives. Each new level gives one back.

## Enemies

They walk 2 pixels a pass, turn at walls and at the sides, and fall. The low 2 bits of the kind say how they choose: 1 turns after its distance, 2 turns at random or to Rick at each second column, 0 turns at random, 3 as 0 and also climbs ladders to reach Rick. Bit 2 is the first or the second enemy of the level. A poke holds one for 40 passes. A laser, a bomb, a thing or a deadly character kills it.

## The last fight

The Fat Guy's ship is things 0 to 4. It has a strength of 20. Each hit of a laser takes 1, and an exploding bomb takes 1 a pass. It follows a script of its own at `0xFAF4`, and shoots every 50 passes, when no shot is in flight. The aim takes his x for y and y for x, a fault of the original. The routines are at `0xF7E6` and `0xF8D0`, the tables at `0xF83C`.

## Random numbers

`0x81B6` has a 16-bit seed, and `0x81B8` a 32-bit count of interrupts. h = seed + low count + 13 + high count, the last with the carry of the addition of 13. The result is A XOR the bytes of h and of the high count, where A is the value of the register at the call: 4 for the first number of an enemy, then the last result. It becomes the low byte of the seed, and the high byte is that of h.

## Score

Six digits. The table is at `0x7EDB`: an enemy 50, 10 that nothing uses, treasure 500, charge 50, bomb 100, life 10000. An enemy that a bomb kills counts twice. The bonus clock starts at 2000 and loses 1 every 25 passes. After all five levels, what is left of charge, bombs and lives gives points.

Level 5 can be chosen when four levels are done in one game.

## Sound

Addresses are those in bank 1, from `0xC000`. In the file they are `0x6000` lower than this in the program's block.

- `0xC2C0`: 11 tunes, each with the orders of 3 channels. 0 title, 1 a secret or the clock, 2 the end of a game, 4 silence, 5 to 9 the levels, 10 the end.
- **Orders:** a pattern below `0x80`. `0x80` to `0xBF`: repeat the next one. `0xC0` + n: voice n of the channel. `0xFE`: transpose. `0xFF`: the end.
- **Patterns:** a note and its length. `0x7F` is a pause and `0x7E` a pitch. `0x80` + n takes voice n, `0x88` and up an ornament, `0xFF` ends it.
- **Voices** (`0xC4C0`, 10 bytes): attack, decay, sustain, release, peak, wait before the swing, its length, its step, flags. The volume on the chip is an eighth.
- **Effects** (`0xC506`, 13 bytes): a voice, a pitch and a length. While a tune plays, all effects are lost. Effects 0 and 2 do not take a voice from another.

| Effect | When |
|---|---|
| 0 | a step |
| 2 | the bomb ticks |
| 4 | a shot |
| 5 | an explosion |
| 6, 7 | a box, treasure |
| 9 | a poke, or a hit on the ship |
| 10 | a death |

## Menus

The texts are at `0x7EB0` to `0x87DD`, and the font at `0x7080`: 39 characters, digits, three signs and letters. The code of a character is its number + `0x34`. So `4` to `=` are the digits. `0xFF` ends a text. The letters fall one after the other, 6 frames apart, with a speed that grows by `0x60`, and bounce with half of it.

The secrets: C, S and 3 together give endless charge, bombs and lives. J, ENTER, N, SPACE and Y, when level 5 can be chosen, open the ways out with bit 4.
