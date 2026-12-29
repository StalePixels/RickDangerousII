/* The things that a room's records start: doors, lifts, darts, stones,
 * treasure. Each follows a script of movement and one of animation. */
#include "rules/inside.h"

uint8_t laser_spent;

#define OB_WAIT    0x02         /* until a zone starts it */
#define OB_LOCAL   0x20
#define OB_TOUCH   0x40         /* kills what it touches, or is a wall */
#define OB_BLAST   0x80         /* sets off a bomb */

#define OS_LAST    0x08
#define OS_ONCE    0x10
#define OS_REMOVE  0x20
#define OS_FREE    0x40         /* no zones */

static void latch_open(uint16_t record)
{
    if (record)
        *OA(record) &= 0x7F;
}

/* Away for good when its record says so. */
static void remove(object_t *o)
{
    if (o->trigger && !(*OA(o->trigger + 3) & 0x40))
        latch_open(o->trigger);
    o->type = 0;
}

static void drop(object_t *o)
{
    latch_open(o->trigger);
    o->type = 0;
}

static void swap(object_t *o)
{
    uint16_t w;
    uint8_t b;

    w = o->path;  o->path = o->path2;  o->path2 = w;
    b = o->anim_lo;  o->anim_lo = o->anim2_lo;  o->anim2_lo = b;
    b = o->anim_hi;  o->anim_hi = o->anim2_hi;  o->anim2_hi = b;
    b = o->type;  o->type = o->type2;  o->type2 = b;
    o->wait = 0;
    o->step = 0;
}

static void animate(object_t *o)
{
    uint8_t frame, v;
    uint16_t at;
    uint8_t *p;

    if (o->wait && --o->wait)
        return;
    if (!o->anim_hi) {
        frame = o->anim_lo;
    } else {
        at = (uint16_t)o->anim_hi << 8 | o->anim_lo;
        for (;;) {
            p = OA(at);
            v = *p;
            if (!(v & 0x80))
                break;
            if (v == 0xFD) {
                sound_seen(p[1], o->y);
                at += 2;
            } else if (v == 0xFF) {
                at = PTR16(at + 1);
            } else {
                o->wait = v & 0x7F;
                ++at;
                break;
            }
        }
        frame = *OA(at) & 0x7F;
        ++at;
        o->anim_lo = (uint8_t)at;
        o->anim_hi = at >> 8;
        if (frame == 0x7F) {
            o->sprite = SP_NONE;
            return;
        }
    }
    v = *OA(L_FRAMES + frame);
    if (v == 0x7F) {
        o->flip = 0;
        o->sprite = SP_NONE;
        return;
    }
    o->flip = v & 0x80;
    o->sprite = v & 0x7F;
}

static void touch(object_t *o)
{
    uint8_t i;
    enemy_t *e;

    if (bomb_time >= 10 && (o->type & OB_BLAST)) {
        rx = bomb_x + 8;
        ry = bomb_y;
        rw = 8;
        rh = 0x10;
        if (hit_object(o)) {
            sound(5);
            bomb_time = 9;
        }
    }
    rx = o->x;
    ry = o->y;
    rw = o->w;
    rh = o->h;
    for (i = ENEMIES, e = enemies; i; --i, ++e)
        if (e->type && !e->dead && hit_enemy(e))
            enemy_kill(e);
    if (!dying && hit_player())
        player_kill();
}

/* The next step of the script. 0: go on with the zones, 1: the thing is gone. */
static uint8_t follow(object_t *o)
{
    uint8_t *p, x;
    int8_t v;

    /* A lift in level 4 has no second script. The original then takes its
     * steps from the ROM. Here the lift stays where it is. */
    if (o->path < 0xA800) {
        o->dx = o->dy = 0;
        return 0;
    }
    for (;;) {
        p = OA(o->path);
        if (*p == 0xFF) {
            sound_seen(p[1], o->y);
            o->path += 2;
            continue;
        }
        if (*p)
            break;
        o->path = PTR16(o->path + 1);
        if (o->state & OS_REMOVE) {
            remove(o);
            return 1;
        }
        if (!(o->state & OS_ONCE))
            continue;
        if (o->state & OS_LAST)
            o->state &= ~OS_LAST;
        else
            o->state &= ~OS_ONCE;
        if ((o->type & 0x1C) == 0x14)
            o->state |= OS_REMOVE;
        swap(o);
        return 1;
    }
    v = (int8_t)p[1] >> 4;
    if (v == 7)
        v = 8;
    o->dx = v;
    x = o->x + (uint8_t)v;
    if (v < 0 ? x >= o->x : (x < o->x || x >= 0xE9)) {
        drop(o);
        return 1;
    }
    o->x = x;
    v = p[1] & 0x0F;
    if (v & 8)
        v |= 0xF0;
    else if (v == 7)
        v = 8;
    o->dy = v;
    o->y += (int16_t)v;
    if (GONE(o->y)) {
        drop(o);
        return 1;
    }
    if (++o->step >= *p) {
        o->step = 0;
        o->path += 2;
    }
    animate(o);
    if ((o->type & OB_TOUCH) && o->sprite != SP_NONE)
        touch(o);
    return 0;
}

static void pickup(object_t *o)
{
    uint8_t t = o->type & 0x3C;

    o->type &= 0x3F;
    o->w = 0x18;
    o->h = 0x15;
    if (!o->step) {
        if (!dying) {
            o->flip = 0;                    /* the original keeps bit 7; it is 0 here */
            o->sprite = t == 0x20 ? SP_TREASURE : t == 0x28 ? SP_AMMO : SP_BOMBS;
            rx = px + 4;
            ry = py;
            rw = 0x15;
            rh = 0x10;
            if (hit_object(o)) {
                if (t == 0x20) {
                    sound(7);
                    score_add(tables.scores[SC_TREASURE]);
                } else {
                    sound(6);
                    if (t == 0x28)
                        ammo = 6;
                    else
                        bombs = 6;
                }
                remove(o);
                return;
            }
        }
        if (t == 0x20)
            return;
        rx = o->x;
        ry = o->y;
        rw = o->w;
        rh = o->h;
        /* A bomb never sets one off: the original compares the wrong variable. */
        if (!laser_on || !hit_laser())
            return;
        laser_spent = 0xFF;
        sound(5);
        o->step = 10;
    }
    if (!--o->step) {
        remove(o);
        return;
    }
    o->sprite = tables.bang[o->step >> 1];
}

void object_pass(object_t *o)
{
    uint8_t t = o->type & 0x3F;

    if (t == 0x21 || t == 0x29 || t == 0x2D) {
        pickup(o);
        return;
    }
    if (!(t & OB_WAIT) && follow(o))
        return;
    if ((o->state & OS_FREE) || ((o->state & OS_ONCE) && (o->type & OB_LOCAL)))
        return;
    t = o->type & 0x1C;
    if (!zones_hit(o->trigger, o)) {
        if (t == 0x1C)
            remove(o);
        return;
    }
    if (!t) {
        o->type ^= OB_WAIT;
        return;
    }
    if (t == 0x1C)
        return;
    if (t == 0x0C) {
        remove(o);
        return;
    }
    if (t & 0x08) {
        o->state |= OS_FREE;
        if (t & 0x10)
            o->state |= OS_REMOVE;
        swap(o);
        return;
    }
    o->state |= OS_ONCE;
    if (o->type & OB_LOCAL)
        o->state |= OS_LAST;
}

void object_new(uint16_t record)
{
    object_t *o = objects;
    uint8_t i, *r = OA(record), *d, x;

    for (i = OBJECTS; o->type; ++o)
        if (!--i)
            return;
    d = OA(PTR16(PTR16(L_DEFS) + ((uint16_t)*r << 1)));
    o->state = 0;
    o->wait = 0;
    o->step = 0;
    o->trigger = record;
    o->w = d[0];
    o->h = d[1];
    i = r[3] & 0x3C;
    if (i == 0x10) {
        o->state = OS_FREE | OS_REMOVE;
        if (r[3] & 0x40)
            o->trigger = 0;
    }
    o->type = i | 1 | (d[2] & 0xC0);
    o->type2 = ((i | 1 | (d[2] & 0xC0)) & 0x3F) | (d[2] << 2);
    o->path = d[3] | (uint16_t)d[4] << 8;
    o->anim_lo = d[5];
    o->anim_hi = d[6];
    o->path2 = d[7] | (uint16_t)d[8] << 8;
    o->anim2_lo = d[9];
    o->anim2_hi = d[10];
    x = r[2] << 3;
    if (r[2] & 0x20)
        x += 4;
    o->x = x;
    o->y = (uint16_t)(uint8_t)(r[1] - top) << 3;
    if (r[2] & 0x40)
        o->y += 3;
    *r |= 0x80;
}

void slots_clear(void)
{
    uint8_t i;

    for (i = 0; i != OBJECTS; ++i)
        if (objects[i].type)
            drop(&objects[i]);
    for (i = 0; i != ENEMIES; ++i)
        if (enemies[i].type) {
            latch_open(enemies[i].trigger);
            enemies[i].type = 0;
        }
    laser_on = bomb_on = 0;
}
