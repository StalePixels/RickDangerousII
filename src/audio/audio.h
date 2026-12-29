/* Tunes and effects, from the player's file. docs/map.md has their format. */
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

#define TUNE_LIFE 1
#define TUNE_OVER 2
#define TUNE_LEVEL 4            /* and the number of the level */
#define TUNE_END 0
#define TUNE_DONE 10

/* Page audio. All return 0. The page with the data must be in MMU7. */
void *sound_tune(void *n);      /* starts a tune, and stops all else */
void *sound_effect(void *n);    /* lost while a tune plays, as in the original */
void *sound_quiet(void);
void *sound_tick(void);         /* 50 times a second */

extern uint8_t ay[14];          /* the registers of the chip, as last sent */
extern uint8_t tune_on;

#endif
