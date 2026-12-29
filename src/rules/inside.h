/* Between the files of the rules. */
#ifndef INSIDE_H
#define INSIDE_H

#include "rules/rules.h"

#define PTR16(a) ((uint16_t)(*OA(a) | (uint16_t)*OA((a) + 1) << 8))     /* low byte first */
#define PAIR(a)  ((uint16_t)((uint16_t)*OA(a) << 8 | *OA((a) + 1)))     /* high byte first */

/* A rectangle for the tests in hit.c. */
extern uint8_t rx, rw, rh;
extern uint16_t ry;

uint8_t hit_player(void);
uint8_t hit_laser(void);
uint8_t hit_bomb(void);
uint8_t hit_poke(void);         /* changes rx and ry when x fits */
uint8_t hit_object(object_t *o);
uint8_t hit_enemy(enemy_t *e);
uint8_t zones_hit(uint16_t record, object_t *self);

/* probe.c: what is at the feet, body and head. */
extern uint8_t probe_flags, probe_cell[3];
extern uint16_t probe_y;        /* the highest moving thing under the feet */
extern uint8_t probe_dx, probe_dy;
extern uint8_t stand_blocked;   /* no room to stand up */
void probe_body(uint16_t y, uint8_t x, uint8_t fall);
void probe_low(uint16_t y, uint8_t x, uint8_t fall);
void probe_bomb(uint16_t y, uint8_t x);
uint8_t solid_at(uint16_t y, uint8_t x);

#define FALL_NONE 0x80          /* no test of the moving things */
#define FALL_SIDE 0xFF          /* no test of floors and lifts */

/* A height with a fraction moves by a speed. The result is in move_y and move_frac. */
extern uint16_t move_y;
extern uint8_t move_frac;
void move(uint16_t y, uint8_t frac, int16_t v);

extern uint8_t back_room, back_x, back_top, back_facing, back_climb, back_crouch, back_flying;
extern uint16_t back_y;
extern uint8_t exit_side;       /* 1 left, 2 right */
extern int16_t bomb_vy, bomb_vx;
extern uint8_t bomb_yfrac, bomb_xfrac;
extern int8_t laser_dx;
extern uint8_t laser_spent;
extern uint8_t poke_x;
extern uint16_t poke_y;
extern uint8_t anim_phase;
extern uint16_t list_next;      /* the first record that can still start */

void player_kill(void);
void player_pass(void);
void laser_pass(void);
void bomb_pass(void);
void object_pass(object_t *o);
void enemy_pass(enemy_t *e);
void enemy_kill(enemy_t *e);
void enemy_new(uint16_t record);
void object_new(uint16_t record);
void slots_clear(void);
void boss_enter(void);
void boss_pass(void);
void sound_seen(uint8_t n, uint16_t y);
uint8_t random8(uint8_t a);
void enter(uint8_t new_room, uint8_t new_top, uint8_t x, uint16_t y);

/* Outside the window in RAM. */
#define GONE(y) ((y) > 0x138)

#endif
