/* Which things touch. A test takes the rectangle rx, ry, rw, rh. The limits
 * are the original's, with its faults at the edges. */
#include "rules/inside.h"

uint8_t rx, rw, rh;
uint16_t ry;

/* d is a difference of heights. Is it below zero by less than n? A difference
 * of exactly -256 counts, as in the original. */
static uint8_t above(uint16_t d, uint8_t n)
{
    return (d >> 8) == 0xFF && (uint8_t)-(uint8_t)d < n;
}

/* The x of a thing against rx: right of it by less than rw, or left by less than n. */
static uint8_t beside(uint8_t x, uint8_t n)
{
    if (x >= rx)
        return x == rx || (uint8_t)(x - rx) < rw;
    return (uint8_t)(rx - x) < n;
}

uint8_t hit_player(void)
{
    uint16_t d;

    if (!beside(px + 4, 0x10))
        return 0;
    d = ry - py - (crouch ? 5 : 0);
    if (d < 0x100 && ry >= py + (crouch ? 5 : 0))
        return (uint8_t)d <= (crouch ? 15 : 20);
    return above(d, rh);
}

uint8_t hit_enemy(enemy_t *e)
{
    uint16_t d;

    if (!beside(e->x + 4, 0x10))
        return 0;
    d = ry - e->y;
    if (ry >= e->y)
        return d < 0x15;
    return above(d, rh);
}

uint8_t hit_object(object_t *o)
{
    uint16_t d;

    if (!beside(o->x, o->w))
        return 0;
    d = ry - o->y;
    if (ry >= o->y)
        return d < o->h;
    return above(d, rh);
}

static uint8_t point_in(uint8_t x, uint16_t y)
{
    if (x < rx || (x != rx && (uint8_t)(x - rx) >= rw))
        return 0;
    return y >= ry && y - ry < rh;
}

uint8_t hit_laser(void)
{
    return point_in(laser_x, laser_y);
}

uint8_t hit_poke(void)
{
    uint16_t y = ry;

    if (poke_x < rx || (poke_x != rx && (uint8_t)(poke_x - rx) >= rw))
        return 0;
    ry = poke_y - y;
    rx = (uint8_t)y;
    return poke_y >= y && ry < rh;
}

uint8_t hit_bomb(void)
{
    uint16_t y = bomb_y - 4, d;

    if (!beside(bomb_x, 0x18))
        return 0;
    d = y - ry;
    if (y >= ry)
        return d < rh;
    return above(d, 0x1D);
}

/* The zones that follow a record, 4 bytes each: x, row, height and width in
 * characters, and what the zone reacts to. A zone works once each time that
 * something enters it, unless bit 6 is set. */
uint8_t zones_hit(uint16_t record, object_t *self)
{
    uint8_t *z = OA(record) + 3;
    uint8_t n, react, h, row, i;
    object_t *o;
    enemy_t *e;

    for (n = *z & 3; n; --n) {
        z += 4;
        react = *z;
        h = (z[-1] >> 4) + 1;
        row = z[-2] - top;
        if (row & 0x80) {
            row += h;
            if ((row & 0x80) || !row)
                return 0;
            h = row;
            row = 0;
        }
        if (row >= 0x20)
            return 0;
        rx = z[-3];
        ry = (uint16_t)row << 3;
        rh = h << 3;
        rw = ((z[-1] & 0x0F) + 1) << 3;

        if ((react & 0x01) && !dying && hit_player())
            goto hit;
        if ((react & 0x02) && laser_on && hit_laser()) {
            laser_spent = 0xFF;
            goto hit;
        }
        if ((react & 0x04) && bomb_on && bomb_time < 11 && bomb_time >= 5 && hit_bomb())
            goto hit;
        if ((react & 0x08) && poke_time) {
            uint8_t x = rx;
            uint16_t y = ry;
            if (hit_poke())
                goto hit;
            rx = x;
            ry = y;
        }
        if (react & 0x10)
            for (i = 0, e = enemies; i != ENEMIES; ++i, ++e)
                if (e->type && !e->dead && hit_enemy(e))
                    goto hit;
        if (react & 0x20)
            for (i = 0, o = objects; i != OBJECTS; ++i, ++o)
                if (o->type && o != self && hit_object(o))
                    goto hit;
        *z &= 0x7F;
        continue;
hit:
        if (*z & 0x80)
            continue;
        if (!(*z & 0x40))
            *z |= 0x80;
        return 1;
    }
    return 0;
}
