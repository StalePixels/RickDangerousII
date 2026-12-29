/* The rules of the game. They change the state below and never the screen.
 * docs/map.md has the numbers. A pass is one turn of the rules.
 *
 * The level's data is in place, at 0x0000 to 0x5FFF: OA turns an address of
 * the original into a pointer. test/rules compiles the same files on a
 * computer, with its own OA. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

#ifdef RULES_HOST
extern uint8_t level_mem[0x5500];
#define OA(a) (level_mem + (uint16_t)((a) - 0xA800))
#else
#define OA(a) ((uint8_t *)((uint16_t)(a) - 0xA800))
#endif

/* Fixed places in a level. */
#define L_FLAGS   0xA800        /* what each character is: CH_* */
#define L_CHARS   0xA900
#define L_ATTRS   0xB100
#define L_BLOCKS  0xB200        /* 4 x 4 characters each */
#define L_DEFS    0xC200        /* pointers */
#define L_ROOMS   0xC202
#define L_MAPS    0xC204
#define L_NUMBER  0xC20C
#define L_FRAMES  0xC20D        /* script frame to sprite, bit 7 mirrored */
#define L_SPRITES 0xC26D

#define CH_SPECIAL 0x01         /* ice, spring, belt: by level */
#define CH_WALL    0x02
#define CH_FLOOR   0x04         /* only from above */
#define CH_LADDER  0x08
#define CH_TOP     0x10         /* the top of a ladder */
#define CH_DEADLY  0x20
#define CH_FRONT   0x80         /* in front of the sprites */
#define ON_LIFT    0x40         /* in probe_flags only: on a moving thing */

/* Keys, 0 when pressed. */
#define K_RIGHT 0x01
#define K_LEFT  0x02
#define K_DOWN  0x04
#define K_UP    0x08
#define K_FIRE  0x10

/* Sprites that every level has. */
enum { SP_STAND = 0, SP_CROUCH = 6, SP_SHOOT, SP_JUMP, SP_HANDS, SP_POKE, SP_BOMBING,
       SP_FLY, SP_CLIMB1, SP_CLIMB2, SP_DEAD1, SP_DEAD2, SP_LASER, SP_BOMB1, SP_BOMB2,
       SP_BANG, SP_AMMO = 25, SP_BOMBS, SP_TREASURE, SP_ENEMY, SP_ENEMY_DEAD = 31,
       SP_ENEMY_CLIMB = 32, SP_NONE = 0xFF };

typedef struct {
    uint8_t type;               /* 0: free. OB_* */
    uint8_t x;
    uint16_t y;                 /* from the top of the window in RAM */
    uint8_t sprite, flip;
    uint8_t w, h;
    uint8_t state;              /* OS_* */
    uint8_t wait;               /* until the next frame of the animation */
    uint8_t anim_lo, anim_hi;   /* a frame, or with hi the place of a script */
    uint16_t trigger;           /* its record in the level, or 0 */
    uint8_t step;
    uint16_t path;              /* place in the script of movement */
    uint16_t path2;
    uint8_t anim2_lo, anim2_hi;
    uint8_t type2;
    int8_t dx, dy;
} object_t;

#define OBJECTS 6

typedef struct {
    uint8_t type;
    uint8_t x;
    uint16_t y;
    uint8_t sprite;
    int8_t dx;                  /* below 0: it faces left */
    uint8_t anim;
    uint16_t trigger;
    int16_t vy;
    uint8_t frac;
    uint8_t climb;
    uint8_t dist, dist_max;
    uint8_t dead;
    int8_t dead_dx;
    uint8_t stun;
    int8_t shot_dx, shot_dy;    /* when the slot is the boss's shot */
} enemy_t;

#define ENEMIES 4

/* Tables that come from the player's file (rules_tables in game code). */
typedef struct {
    uint8_t start[5][6];        /* room, top, x, y low, y high, facing */
    uint8_t scores[7][6];       /* SC_* : digits */
    uint8_t bang[6];            /* sprites of an explosion */
    uint8_t walk[7];            /* 5 of the walk, then 2 of the crawl */
    uint8_t enemy_walk[3];
} tables_t;

enum { SC_ENEMY, SC_10, SC_TREASURE, SC_AMMO, SC_BOMB, SC_LIFE, SC_TIMER };

extern tables_t tables;

/* The game. */
extern uint8_t level;           /* 1 to 5 */
extern uint8_t levels_done, all_levels;     /* all_levels: the fifth can be chosen */
extern uint8_t cheat_infinite, cheat_through;
extern uint8_t score[6], timer_score[6];
extern uint8_t lives, ammo, bombs;
extern uint8_t keys;
extern uint16_t rnd_seed;
extern uint32_t rnd_ticks;      /* one for each interrupt of the original */

/* The room. top: the first row in RAM. The view starts 9 rows below it. */
extern uint8_t room, top, top_max;
extern uint16_t room_map;
extern uint8_t timer_on;
extern uint8_t boss;            /* its strength, 0: no boss here */

/* The player. */
extern uint8_t px, pfrac, pfacing;      /* facing 0x80: left */
extern uint16_t py;
extern int16_t pvy;
extern uint8_t crouch, climb, flying, dying, fallen;
extern uint8_t psprite;
extern uint8_t poke_time;

extern uint8_t laser_on, laser_x;
extern uint16_t laser_y;
extern uint8_t bomb_on, bomb_x, bomb_time, bomb_sprite;    /* the laser's sprite is SP_LASER */
extern uint16_t bomb_y;

extern object_t objects[OBJECTS];
extern enemy_t enemies[ENEMIES];

/* What a pass asked for. */
#define SOUNDS 8
extern uint8_t sounds[SOUNDS], sound_count;     /* bit 7: a tune */
void sound(uint8_t n);
void tune(uint8_t n);

enum { AFTER_NOTHING, AFTER_LEVEL, AFTER_UP, AFTER_DOWN, AFTER_DEATH, AFTER_GAME_OVER, AFTER_ROOM };

void game_new(void);            /* score, lives */
void level_begin(void);         /* the level is in place */
void latches_clear(void);
void level_ready(void);         /* undoes the change of a new level's map */
void pass(void);
uint8_t pass_after(void);       /* AFTER_*. The scroll of 8 rows is done */
void respawn(void);
void score_add(const uint8_t *digits);

#endif
