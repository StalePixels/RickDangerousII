/* The room, its records, the score, and the order of a pass. */
#include "rules/inside.h"

#ifdef RULES_HOST
uint8_t level_mem[0x5500];
#endif

uint8_t exit_side;
uint16_t list_next;

static uint8_t timer_wait;
static uint16_t list_first, exits;

void sound(uint8_t n)
{
    if (sound_count != SOUNDS)
        sounds[sound_count++] = n;
}

void tune(uint8_t n)
{
    sound(n | 0x80);
}

void sound_seen(uint8_t n, uint16_t y)
{
    if (y < 0x100 && y >= 0x40)
        sound(n);
}

uint8_t random8(uint8_t a)
{
    uint16_t low = (uint16_t)rnd_ticks, h, d;

    h = rnd_seed + low;
    d = (uint16_t)(rnd_ticks >> 16);
    low = h + 13;
    h = low + d + (low < 13);
    a ^= (uint8_t)h ^ (uint8_t)(d >> 8) ^ (uint8_t)d ^ (uint8_t)(h >> 8);
    rnd_seed = (h & 0xFF00) | a;
    return a;
}

void score_add(const uint8_t *digits)
{
    uint8_t i = 6, d, carry = 0;

    do {
        --i;
        d = score[i] + digits[i] + carry;
        carry = d >= 10;
        if (carry)
            d -= 10;
        score[i] = d;
    } while (i);
}

/* --- the records that start things ----------------------------------------- */

static uint16_t record_next(uint16_t r)
{
    return r + 4 + ((*OA(r + 3) & 3) << 2);
}

/* The first record that is not above the window. */
static void list_seek(void)
{
    uint16_t r = list_first;

    list_next = r;
    for (; *OA(r); r = record_next(r))
        if (*OA(r + 1) >= top) {
            list_next = r;
            return;
        }
}

static void timer_start(void)
{
    if (timer_on)
        return;
    timer_on = 0xFF;
    timer_wait = 25;
    timer_score[2] = 2;
    timer_score[3] = 0;
    timer_score[4] = 0;
    tune(1);
}

static void timer_stop(void)
{
    if (!timer_on)
        return;
    timer_on = 0;
    score_add(timer_score);
    tune(1);
}

static void timer_pass(void)
{
    uint8_t i;

    if (--timer_wait)
        return;
    timer_wait = 25;
    for (i = 4; i; --i) {
        if (timer_score[i]--)
            return;
        timer_score[i] = 9;
    }
}

static void record_start(uint16_t r)
{
    uint8_t k = *OA(r);

    if (k < 0x74)
        object_new(r);
    else if (k == 0x78)
        timer_start();
    else if (k == 0x7C)
        timer_stop();
    else
        enemy_new(r);
}

/* first: the room has just been entered, and all of the window is new. */
static void records_pass(uint8_t first)
{
    uint16_t r;
    uint8_t *p, d;

    if (boss || !list_next)
        return;
    for (r = list_next; ; r = record_next(r)) {
        p = OA(r);
        if (!*p || p[1] >= (uint8_t)(top + 40))
            return;
        if (*p & 0x80)
            continue;
        if (p[2] & 0x80) {
            d = p[1] - top;
            if (!first && d >= 8 && d < 0x20)
                continue;
        } else if (!zones_hit(r, 0)) {
            continue;
        }
        record_start(r);
    }
}

/* --- rooms ----------------------------------------------------------------- */

static void things_pass(void)
{
    uint8_t i;

    if (boss) {
        boss_pass();
    } else {
        for (i = 0; i != OBJECTS; ++i)
            if (objects[i].type)
                object_pass(&objects[i]);
        for (i = 0; i != ENEMIES; ++i)
            if (enemies[i].type)
                enemy_pass(&enemies[i]);
    }
    player_pass();
    if (laser_on)
        laser_pass();
    if (bomb_on)
        bomb_pass();
    if (laser_spent)
        laser_spent = laser_on = 0;
    if (timer_on)
        timer_pass();
}

void enter(uint8_t new_room, uint8_t new_top, uint8_t x, uint16_t y)
{
    uint16_t rooms = PTR16(L_ROOMS), r = rooms + ((uint16_t)new_room << 3);

    room = back_room = new_room;
    top = back_top = new_top;
    px = back_x = x;
    py = back_y = y;
    back_facing = pfacing;
    back_climb = climb;
    back_crouch = crouch;
    back_flying = flying;
    dying = fallen = 0;

    room_map = PTR16(L_MAPS) + PAIR(r);
    top_max = *OA(r + 3);
    exits = rooms + PAIR(r + 4);
    list_first = rooms + PAIR(r + 6);

    slots_clear();
    list_seek();
    if (boss)
        boss_enter();
    else
        records_pass(1);
    things_pass();
    timer_on = 0;
    timer_wait = 0;
    exit_side = 0;
}

/* 0: no way out here, or another room. 1: the end of the level. */
static uint8_t leave(void)
{
    uint8_t row = (uint8_t)((py + 0x14) >> 3) + top, f;
    uint8_t *e;

    for (e = OA(exits); *e & 0x0B; e += 4) {
        if ((*e & 0x0B) != exit_side || e[1] != row)
            continue;
        flying = 0;
        f = *e & 0xF0;
        if (f) {
            if (!((cheat_through & 0x80) && (f & 0x10)) && (f & 0x80))
                return 1;
            if (f & 0x20)
                flying = 0xFF;
            if (f & 0x40)
                boss = 20;
        }
        enter(e[2], e[3] - (uint8_t)(row - top), (*e & 3) == 1 ? 0xE8 : 0, py);
        return 2;
    }
    return 0;
}

static void scroll(uint8_t down)
{
    int16_t d = down ? -0x40 : 0x40;
    uint8_t i;

    top += down ? 8 : 0xF8;
    list_seek();
    for (i = 0; i != OBJECTS; ++i)
        if (objects[i].type) {
            objects[i].y += d;
            if (GONE(objects[i].y)) {
                if (objects[i].trigger)
                    *OA(objects[i].trigger) &= 0x7F;
                objects[i].type = 0;
            }
        }
    for (i = 0; i != ENEMIES; ++i)
        if (enemies[i].type) {
            enemies[i].y += d;
            if (GONE(enemies[i].y)) {
                if (enemies[i].trigger)
                    *OA(enemies[i].trigger) &= 0x7F;
                enemies[i].type = 0;
            }
        }
    py += d;
    laser_y += d;
    if (GONE(laser_y))
        laser_on = 0;
    bomb_y += d;
    if (GONE(bomb_y))
        bomb_on = 0;
}

/* --- the game -------------------------------------------------------------- */

void game_new(void)
{
    uint8_t i;

    for (i = 0; i != 6; ++i)
        score[i] = 0;
    for (i = 0; i != OBJECTS; ++i) {
        objects[i].type = 0;
        objects[i].sprite = SP_NONE;
    }
    for (i = 0; i != ENEMIES; ++i) {
        enemies[i].type = 0;
        enemies[i].sprite = SP_NONE;    /* a stun from before the first picture shows none */
        enemies[i].stun = 0;
    }
    levels_done = 0;
    boss = 0;
    lives = 6;
}

/* Undoes the change that the disk has in a part of each level's map. */
void level_ready(void)
{
    uint16_t a = PTR16(L_MAPS) + 0x600, n;
    uint8_t *p = OA(a), k = 0;

    for (n = 0x300; n; --n) {
        *p++ ^= k;
        k = (k ^ (uint8_t)a++) + 1;
    }
}

/* Everything can start again: after a game that ended in this level. */
void latches_clear(void)
{
    uint16_t rooms = PTR16(L_ROOMS), r = rooms, a;
    uint16_t end = 0xFFFF;

    /* the records of the rooms are after the table of the rooms */
    for (; r < end; r += 8) {
        a = rooms + PAIR(r + 4);
        if (a < end)
            end = a;
        for (a = rooms + PAIR(r + 6); *OA(a) & 0x7F; a = record_next(a))
            *OA(a) &= 0x7F;
    }
}

void level_begin(void)
{
    uint8_t *s = tables.start[level - 1];

    if (lives != 6)
        ++lives;
    ammo = bombs = 6;
    flying = climb = crouch = 0;
    pfacing = s[5];
    enter(s[0], s[1], s[2], s[3] | (uint16_t)s[4] << 8);
}

void respawn(void)
{
    if (!cheat_infinite)
        --lives;
    pvy = 0x100;
    ammo = bombs = 6;
    pfacing = back_facing;
    climb = back_climb;
    crouch = back_crouch;
    flying = back_flying;
    enter(back_room, back_top, back_x, back_y);
}

void pass(void)
{
    records_pass(0);
    exit_side = 0;
    things_pass();
}

uint8_t pass_after(void)
{
    uint8_t r = AFTER_NOTHING;

    if (exit_side) {
        r = leave();
        if (r == 1)
            return AFTER_LEVEL;
        if (r)
            r = AFTER_ROOM;
    }
    if (!dying) {
        if (py < 0x60) {
            if (top) {
                scroll(0);
                r = r == AFTER_ROOM ? r : AFTER_UP;
            }
        } else if (py >= 0xCC && top < top_max) {
            scroll(1);
            r = r == AFTER_ROOM ? r : AFTER_DOWN;
        }
    }
    if (fallen)
        return lives == 1 ? AFTER_GAME_OVER : AFTER_DEATH;
    return r;
}
