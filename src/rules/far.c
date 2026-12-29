#include "rules/rules.h"
#include "rules/far.h"

void *far_pass(void)      { pass(); return 0; }
void *far_after(void)     { return (void *)(uint16_t)pass_after(); }
void *far_new(void)       { game_new(); return 0; }
void *far_ready(void)     { level_ready(); return 0; }
void *far_latches(void)   { latches_clear(); return 0; }
void *far_begin(void)     { level_begin(); return 0; }
void *far_respawn(void)   { respawn(); return 0; }
void *far_score(void *d)  { score_add((const uint8_t *)d); return 0; }
