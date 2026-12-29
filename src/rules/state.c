/* The state of the rules. It is in main memory, for the picture and the tests. */
#include "rules/inside.h"

tables_t tables;
uint8_t level = 1, levels_done, all_levels, cheat_infinite, cheat_through;
uint8_t score[6], timer_score[6];
uint8_t lives, ammo, bombs, keys = 0xFF;
uint16_t rnd_seed;
uint32_t rnd_ticks;
uint8_t room, top, top_max, timer_on, boss;
uint16_t room_map;
uint8_t sounds[SOUNDS], sound_count;
uint8_t px, pfrac, pfacing, crouch, climb, flying, dying, fallen, psprite;
uint16_t py, poke_y, laser_y, bomb_y;
int16_t pvy, bomb_vy, bomb_vx;
uint8_t laser_on, laser_x, bomb_on, bomb_x, bomb_time, bomb_sprite;
object_t objects[OBJECTS];
enemy_t enemies[ENEMIES];
/* Where he comes back after a death. */
uint8_t back_room, back_x, back_top, back_facing, back_climb, back_crouch, back_flying;
uint16_t back_y;
/* probe.c: what the characters of a row are. In a bank, z80asm warns at it. */
uint8_t probe_cell[3];
