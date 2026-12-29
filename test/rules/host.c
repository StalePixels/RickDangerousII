/* The rules on this computer, as a library for compare.py. */
#include "../../src/rules/inside.h"
void host_enter(uint8_t r, uint8_t t, uint8_t x, uint16_t y) { enter(r, t, x, y); }
int host_object_size(void) { return sizeof(object_t); }
int host_enemy_size(void) { return sizeof(enemy_t); }
uint8_t host_exit(void) { return exit_side; }
