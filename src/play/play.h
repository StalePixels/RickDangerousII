/* The game on the Next: the pages, and what main memory does for the banks. */
#ifndef PLAY_H
#define PLAY_H

#include <stdint.h>
#include "spooge.h"

/* --- pages above 23 ---------------------------------------------------------
 * 31      the colours of the picture behind the menus
 * 32, 33  bank rules         34, 35  bank front        36  page audio
 * 48-50   the level, from 0xA800 of the original. In play it is at 0x0000
 * 51-53   the original's program, from 0x6000: tunes, tables, texts, font
 * 54, 55  the level's 256 characters, 64 bytes each
 * 56-60   the level's sprites, 512 bytes each: 4 patterns of 4-bit pixels
 * 61-63   the masks of the sprites, while a level loads
 * 64-69   the picture behind the menus, a Layer 2 screen of its own */
#define BANK_RULES   16
#define BANK_FRONT   17
#define PAGE_COLOURS 31
#define PAGE_AUDIO   36
#define PAGE_LEVEL   48
#define PAGE_MAIN    51
#define PAGE_CHARS   54
#define PAGE_SPRITES 56
#define PAGE_MASKS   61
#define PAGE_BACK    64

#define LEVEL_BYTES 0x5500
#define SPRITES_MAX 68

/* The things on the screen, in the order in which they are drawn. */
enum { TH_LASER, TH_PLAYER, TH_BOMB, TH_ENEMY, TH_OBJECT = TH_ENEMY + 4, THINGS = TH_OBJECT + 6 };

typedef struct {
    uint8_t on;
    uint8_t sprite;             /* of the level, 0xFF: none */
    uint8_t flip;
    uint8_t x;
    int16_t y;                  /* row of the window in RAM; the view starts at 72 */
    uint8_t old_x;
    int16_t old_y;
    uint16_t who;               /* the same thing as in the last pass? */
    /* pattern RAM */
    uint8_t side;               /* which half of its 8 patterns shows */
    uint8_t has[2];             /* the sprite in each half */
} thing_t;

extern thing_t things[THINGS];

extern volatile uint8_t frames;         /* counts video frames */
extern volatile uint8_t ticks;          /* counts 50ths of a second */
extern uint8_t sixty;                   /* the video runs at 60 Hz */
extern uint8_t control;                 /* 0 keyboard, 1 Kempston, 2 cursor, 3 Sinclair */
extern uint8_t loaded;                  /* the level in the pages */

/* Main memory: view.c */
void view_open(void);                   /* registers, once */
void view_room(void);                   /* draws the room at `top` */
void view_things(uint8_t part, int8_t down);    /* part / 256 of the way from the last pass */
void view_scroll(uint8_t down);         /* 8 rows, after the rules moved all */
void view_back(uint8_t on);             /* the picture behind the menus */
void view_clear(void);                  /* no things */
void frame(void);                       /* waits for the end of the picture */
void things_take(uint8_t fresh);        /* from the rules */

/* Text: tiles of the original's font. The code of a letter is ASCII - 0x34. */
#define INK_TEXT 0x00
#define INK_SCORE 0x10
#define INK_AMMO 0x20
#define INK_BOMBS 0x30
#define INK_LIFE 0x40
#define GL_AMMO 10
#define GL_BOMB 11
#define GL_LIFE 12
void put_glyph(uint8_t row, uint8_t col, uint8_t glyph, uint8_t ink);   /* 32 x 24, 0xFF: blank */
void status_draw(void);
void text_clear(void);
void box_draw(uint8_t row, uint8_t col, uint8_t rows, uint8_t cols);

/* Main memory: main.c */
void keys_read(void);
uint8_t key(uint8_t half_row, uint8_t bit);     /* 1: pressed */
void level_map(void);                   /* the level at 0x0000, for the rules */
void level_unmap(void);                 /* the ROM and the system variables, for files */
uint8_t level_load(uint8_t n);
void play_tune(uint8_t n);
void play_effect(uint8_t n);
void sprites_palette(void);
void back_colours(void);                /* of the picture behind the menus */
void colours_flat(void);                /* nothing in front of the text */
extern uint8_t sprite_group[];          /* attribute 2: the 16 colours of each sprite */

/* Bank front. All take and return void pointers, for sp_far16. */
void *front_open(void);                 /* copies the texts */
void *front_title(void);
void *front_level(void);                /* returns the level */
void *front_over(void);                 /* the box GAME OVER */
void *front_end(void *all);             /* all: every level is done */

#endif
