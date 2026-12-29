/* The rules for main memory: sp_far16(fn, SP_BANK16(BANK_RULES)). */
#ifndef FAR_H
#define FAR_H
void *far_pass(void);
void *far_after(void);          /* AFTER_* */
void *far_new(void);
void *far_ready(void);
void *far_latches(void);
void *far_begin(void);
void *far_respawn(void);
void *far_score(void *digits);  /* in main memory */
#endif
