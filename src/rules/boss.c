/* The Fat Guy. He is objects 0 to 4: the first follows the script, the others
 * keep their places round it. His shot is in the first enemy's slot. Outside
 * this file, boss has his strength.
 *
 * The level has his numbers in code of its own, which the level's file number
 * 5 always has at these places. */
#include "rules/inside.h"

#define B_PARTS 0xF83C          /* 8 bytes a part: dx, dy, sprite, path, animation */
#define B_PATH  0xFAF4
#define B_DEAD_PATH 0xF864
#define B_DEAD_ANIM 0xF8C5

#define SP_CLOAK   ((0xD7ED - L_SPRITES) >> 7)
#define SP_SHOT    ((0xE16D - L_SPRITES) >> 7)

#define B_RELOAD 0xF9F8         /* passes until the next shot */

static uint8_t sprite_of(uint16_t a)
{
    return (uint8_t)((a - L_SPRITES) >> 7);
}

void boss_enter(void)
{
    uint8_t i;
    uint8_t *d = OA(B_PARTS);
    object_t *o = objects;

    for (i = 5; i; --i, ++o, d += 8) {
        o->type = 0x11;
        o->state = 0x60;
        o->step = 0;
        o->flip = 0;
        o->w = d[0];
        o->h = d[1];
        o->sprite = sprite_of(d[2] | (uint16_t)d[3] << 8);
        o->path = d[4] | (uint16_t)d[5] << 8;
        o->anim_lo = d[6];
        o->anim_hi = d[7];
    }
    objects[0].x = 0xB0;
    objects[0].y = 0x90;
    objects[0].path = B_PATH;
}

static void fly(object_t *o)
{
    uint8_t *p = OA(o->path);
    int8_t v;

    if (o->step >= *p) {
        o->path += 2;
        p += 2;
        if (!*p) {
            o->path = PTR16(o->path + 1);
            p = OA(o->path);
        }
        o->step = 0;
    }
    ++o->step;
    v = (int8_t)p[1] >> 4;
    if (v == 7)
        v = 8;
    o->x += (uint8_t)v;
    v = p[1] & 0x0F;
    if (v & 8)
        v |= 0xF0;
    else if (v == 7)
        v = 8;
    o->y += (int16_t)v;
}

static void hurt(void)
{
    enemy_t *e = enemies;

    sound(9);
    if (--boss)
        return;
    score_add(tables.scores[SC_AMMO]);
    sound(5);
    sound(10);
    objects[0].path = B_DEAD_PATH;
    objects[0].anim_lo = (uint8_t)B_DEAD_ANIM;
    objects[0].anim_hi = B_DEAD_ANIM >> 8;
    e->x = objects[0].x;
    e->y = objects[0].y;
    e->dead = 0xFF;
    e->type = 1;
    e->vy = -0x500;
}

static uint8_t aimed(int8_t dy)
{
    return dy >= 0 ? dy < 4 : dy >= -4;
}

/* The original takes x for y when it aims. */
static void aim(void)
{
    enemy_t *e = enemies;
    uint8_t x, y, d;
    int8_t dx, dy;

    if (*OA(B_RELOAD)) {
        --*OA(B_RELOAD);
        return;
    }
    if (e->type)
        return;
    *OA(B_RELOAD) = 50;
    y = (uint8_t)objects[0].y + 0x34;
    x = objects[0].x - 0x18;
    e->type = 1;
    e->x = x;
    e->y = y;
    e->sprite = SP_SHOT;
    dy = (int8_t)((uint8_t)py + 10 - x);
    d = px + 12;
    dx = (int8_t)(d - y);
    if (dx >= 0 && d < y) {
        dy >>= 1;
        dx = (int8_t)((dx >> 1) | 0x80);
    }
    while (!((dx >= 0 ? dx < 4 : dx >= -4) && aimed(dy))) {
        dy >>= 1;
        dx >>= 1;
    }
    e->shot_dx = dx;
    e->shot_dy = dy;
}

static void shot_pass(void)
{
    enemy_t *e = enemies;
    uint8_t x, y;

    if (!e->type)
        return;
    x = e->x + (uint8_t)e->shot_dx;
    if (x >= 0xF8) {
        e->type = 0;
        return;
    }
    e->x = x;
    y = (uint8_t)e->y + (uint8_t)e->shot_dy;
    *(uint8_t *)&e->y = y;
    rx = x + 4;
    ry = y + 4;
    rw = rh = 1;
    if (hit_player())
        player_kill();
    if (solid_at((uint16_t)y + 4, x + 4) & CH_WALL)
        e->type = 0;
}

void boss_pass(void)
{
    uint8_t i;
    object_t *o = objects;

    fly(o);
    for (i = 1; i != 5; ++i) {
        ++o;
        o->x = objects[0].x + o->w;
        o->y = objects[0].y + o->h;
    }
    o->wait ^= 1;
    o->sprite = o->wait ? SP_CLOAK + 1 : SP_CLOAK;

    rx = objects[1].x;
    ry = objects[1].y;
    rw = 0x30;
    rh = 0x2A;
    if (laser_on && hit_laser()) {
        laser_on = 0;
        hurt();
    }
    if (bomb_time < 10 && bomb_time >= 4 && hit_bomb())
        hurt();
    if (hit_player()) {
        player_kill();
        return;
    }
    aim();
    shot_pass();
}
