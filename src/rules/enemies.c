/* The enemies. All walk, fall, climb and die by the same rules. The type says
 * how one chooses its way. */
#include "rules/inside.h"


static uint8_t lifted, landed;

static void enemy_drop(enemy_t *e)
{
    if (e->trigger)
        *OA(e->trigger) &= 0x7F;
    e->type = 0;
}

void enemy_kill(enemy_t *e)
{
    if (e->y < 0x100 && (uint8_t)e->y >= 0x40) {
        sound(10);
        score_add(tables.scores[SC_ENEMY]);
    }
    e->dead = 0xFF;
    e->vy = -0x500;
    e->dead_dx = e->x < 0x74 ? 2 : -2;
}

static void look(enemy_t *e, uint8_t sprite)
{
    e->sprite = (e->type & 4) ? sprite : sprite + 6;
}

static void dead_pass(enemy_t *e)
{
    int16_t v = e->vy + 0x80;

    if (v >= 0x700)
        v = 0x800;
    e->vy = v;
    move(e->y, e->frac, v);
    e->frac = move_frac;
    e->y = move_y;
    if (move_y >> 8) {
        if (e->trigger && !(*OA(e->trigger + 3) & 0x40))
            *OA(e->trigger) &= 0x7F;
        e->type = 0;
        return;
    }
    e->x += (uint8_t)e->dead_dx;
    e->anim = (e->anim + 1) & 1;
    if (!e->anim)
        e->dx ^= 0x80;                  /* its sign is the side it faces */
    look(e, SP_ENEMY_DEAD);
}

static void put(enemy_t *e, uint16_t y, uint8_t frac, int16_t v)
{
    e->y = y;
    e->frac = frac;
    e->vy = v;
}

/* Against a floor or a ceiling, or in the air. */
static void settle(enemy_t *e, uint8_t f, uint16_t y, uint8_t frac)
{
    if (!(f & (CH_WALL | CH_FLOOR))) {
        e->y = y;
        e->frac = frac;
        if (GONE(y))
            enemy_drop(e);
    } else if (!(f & CH_FLOOR) && e->vy < 0) {
        put(e, (y | 7) + 1, 0, 0x100);
    } else {
        landed = 0xFF;
        e->climb = 0;
        put(e, ((y + 12) | 7) - 20, 0,
            (probe_flags & CH_DEADLY) && level == 5 ? (int16_t)0xF781 : 0x100);
    }
}

static void climb_pass(enemy_t *e, uint8_t fall)
{
    uint16_t y = (e->y + 1) & 0xFFFE;

    *(uint8_t *)&e->y = (uint8_t)y;
    e->vy = y == py ? 0 : py < y ? -2 : 2;
    y += e->vy;
    probe_body(y, e->x, fall);
    fall = fall == FALL_NONE ? FALL_NONE : 0x18;
    if (probe_flags & CH_LADDER) {
        settle(e, probe_flags & 0xE2, y, fall);
    } else {
        e->climb = 0;
        settle(e, probe_flags, y, fall);
    }
}

static void fall_pass(enemy_t *e)
{
    int16_t v;
    uint8_t frac;
    uint16_t y;

    if (e->climb) {
        climb_pass(e, 0);
        return;
    }
    v = e->vy + 0x80;
    if (v >= 0x700)
        v = 0x800;
    e->vy = v;
    move(e->y, e->frac, v);
    y = move_y;
    frac = move_frac;
    probe_body(y, e->x, (uint8_t)(v >> 8));
    if (probe_flags & CH_DEADLY) {
        enemy_kill(e);
        return;
    }
    if (probe_flags & ON_LIFT) {
        lifted = 0xFF;
        y = probe_y - 21;
        probe_body(y, e->x, FALL_NONE);
        e->vy = 0x100;
        if (probe_flags & CH_DEADLY) {
            enemy_kill(e);
        } else if (probe_flags & (CH_WALL | CH_FLOOR)) {
            put(e, (y | 7) + 1, 0, 0x100);
        } else {
            probe_flags |= ON_LIFT | CH_WALL;
            settle(e, 0, y, FALL_NONE);
        }
        return;
    }
    if ((probe_flags & CH_TOP) && (e->type & 3) == 3 && (e->x & 15) == 4 && e->y < py) {
        e->climb = 0xFF;
        climb_pass(e, frac);
        return;
    }
    settle(e, probe_flags, y, frac);
}

static void walk_pass(enemy_t *e)
{
    uint8_t d = (uint8_t)e->dx, x;

    if (e->stun && --e->stun)
        return;
    if (e->climb)
        return;
    if (lifted) {
        landed = lifted;
        if (probe_dx) {
            d = 0;
            goto step;
        }
        if (probe_dy) {
            e->anim = 0;
            return;
        }
    }
    if (!landed) {
        e->anim = 0;
        return;
    }
step:
    d += probe_dx;
    x = e->x + d;
    if (d & 0x80) {
        if (x >= e->x) {
            e->dx = -e->dx;
            x = 0;
        }
    } else if (x < e->x || x >= 0xE8) {
        e->dx = -e->dx;
        x = 0xE8;
    }
    probe_body(e->y, x, FALL_SIDE);
    if (probe_flags & CH_WALL) {
        e->dx = -e->dx;
        e->x = (d & 0x80) ? ((x + 12) & 0xF8) - 4 : (uint8_t)((x + 11) | 7) - 19;
        return;
    }
    e->x = x;
    if ((probe_flags & CH_LADDER) && (x & 15) == 4 && (e->type & 3) == 3 && py < e->y)
        e->climb = 0xFF;
}

/* What the player's weapons do to it. 1: it dies. */
static uint8_t struck(enemy_t *e)
{
    rx = e->x + 4;
    ry = e->y;
    rw = 0x10;
    rh = 0x15;
    if (laser_on && hit_laser()) {
        laser_on = 0;
        return 1;
    }
    if (bomb_time < 10 && bomb_time >= 4) {
        rw = 0x18;
        if (hit_bomb()) {
            score_add(tables.scores[SC_ENEMY]);
            return 1;
        }
        rw = 0x10;
    }
    if (poke_time && hit_poke()) {
        sound(9);
        e->stun = 40;
    }
    /* hit_poke has changed the rectangle, as in the original */
    if (hit_player())
        player_kill();
    return 0;
}

static void body_pass(enemy_t *e)
{
    if (struck(e)) {
        enemy_kill(e);
        return;
    }
    if (e->stun)
        return;
    if (e->climb) {
        e->anim = (e->anim + 1) & 3;
        look(e, (e->anim & 2) ? SP_ENEMY_CLIMB : SP_ENEMY_CLIMB + 1);
        return;
    }
    look(e, tables.enemy_walk[(e->anim >> 2) & 3]);
    e->anim += 2;
    if (e->anim >= 12)
        e->anim -= 12;
}

void enemy_pass(enemy_t *e)
{
    uint8_t r, way = e->type & 3;       /* a fall out of the window clears type */

    if (e->dead) {
        dead_pass(e);
        return;
    }
    lifted = landed = 0;
    fall_pass(e);
    if (way == 1) {
        if ((probe_flags & (CH_WALL | CH_FLOOR)) || !(probe_flags & ON_LIFT)) {
            if (++e->dist >= e->dist_max) {
                e->dx = -e->dx;
                e->dist = 0;
            }
        }
        walk_pass(e);
        body_pass(e);
        return;
    }
    walk_pass(e);
    body_pass(e);
    if (way == 2) {
        if ((probe_flags & ON_LIFT) || !(probe_flags & (CH_WALL | CH_FLOOR)) || (e->x & 15) != 4)
            return;
        r = random8(4);
        if (r & 0x80) {                 /* to the player, or any way */
            e->dx = px < e->x ? -2 : 2;
        } else {
            e->dx = (random8(r) & 0x80) ? -2 : 2;
        }
        return;
    }
    if (e->climb || (e->x & 15) != 4 || (random8(4) & 3))
        return;
    e->dx = (random8(0) & 0x80) ? -2 : 2;
}

void enemy_new(uint16_t record)
{
    enemy_t *e = enemies;
    uint8_t i = ENEMIES, *r = OA(record);

    for (; e->type; ++e)
        if (!--i)
            return;
    /* stun stays from the enemy before, as in the original */
    e->dx = 2;
    e->anim = 0;
    e->vy = 0;
    e->frac = 0;
    e->dist = 0;
    e->climb = 0;
    e->dead = 0;
    e->type = *r & 0x7F;
    *r |= 0x80;
    e->x = r[2] << 3;
    e->y = ((uint16_t)(uint8_t)(r[1] - top) << 3) + 3;
    e->trigger = record;
    e->dist_max = (((r[3] >> 2) & 15) + 1) << 3;
}
