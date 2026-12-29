/* Rick, his laser and his bomb. */
#include "rules/inside.h"

uint8_t poke_time, poke_x, anim_phase;
uint8_t bomb_yfrac, bomb_xfrac;
int8_t laser_dx;

static uint8_t poke_dir, fired, dead_dx;
static uint8_t on_floor, shooting, bombing, sliding, stride;

#define PRESSED(k) (!(keys & (k)))
#define SIDE (keys & (K_LEFT | K_RIGHT))        /* the value when one is pressed: */
#define SIDE_LEFT  K_RIGHT
#define SIDE_RIGHT K_LEFT

static void feel(uint16_t y, uint8_t x, uint8_t fall)
{
    if (crouch)
        probe_low(y, x, fall);
    else
        probe_body(y, x, fall);
}

static void die_pass(void)
{
    pvy += 0x80;
    move(py, pfrac, pvy);
    py = move_y;
    pfrac = move_frac;
    px += dead_dx;
    if (py >> 8)
        fallen = 0xFF;
    anim_phase = (anim_phase + 1) & 3;
    psprite = (anim_phase & 2) ? SP_DEAD2 : SP_DEAD1;
}

void player_kill(void)
{
    if (dying)
        return;
    dying = 0xFF;
    if (boss)
        boss = 20;
    sound(10);
    pvy = -0x500;
    dead_dx = px >= 0x74 ? 0xFE : 2;
    die_pass();
}

/* side: SIDE_LEFT, SIDE_RIGHT, or another value for the way he faces. */
static void shoot(uint8_t side)
{
    if (!cheat_infinite) {
        if (!ammo)
            return;
        --ammo;
    }
    sound(4);
    laser_on = 1;
    laser_y = py + 8;
    if (side == SIDE_LEFT || (side != SIDE_RIGHT && (pfacing & 0x80))) {
        pfacing = 0x80;
        laser_dx = -8;
    } else {
        pfacing = 0;
        laser_dx = 8;
    }
    laser_x = px;
    fired = 0xFF;
}

static void bomb_set(void)
{
    bombing = 0xFF;
    if (bomb_on)
        return;
    if (!cheat_infinite) {
        if (!bombs)
            return;
        --bombs;
    }
    bomb_x = px;
    bomb_y = py + 5;
    bomb_on = 1;
    bomb_time = 0x40;
    bomb_vy = 0x100;
    bomb_vx = SIDE == (K_LEFT | K_RIGHT) ? 0 : SIDE == SIDE_LEFT ? -0x200 : 0x200;
}

static uint8_t beside_wall(uint8_t left, uint8_t x)
{
    return left ? ((x + 12) & 0xF8) - 4 : ((x + 3) & 0xF8) - 4;
}

/* With the jet pack. */
static void fly_pass(void)
{
    int16_t v = pvy + 0x40;
    uint8_t x, left;

    if (v >= 0x400)
        v = 0x400;
    switch (keys & (K_UP | K_DOWN)) {
    case K_UP | K_DOWN:
        break;
    case K_DOWN:                        /* up is pressed */
        v -= 0xC0;
        if (v < -0x400)
            v = -0x400;
        break;
    default:
        v += 0x80;
        if (v >= 0x400)
            v = 0x400;
    }
    pvy = v;
    move(py, pfrac, v);
    py = move_y;
    pfrac = move_frac;
    probe_body(py, px, (uint8_t)(v >> 8));
    if (probe_flags & (CH_WALL | CH_FLOOR)) {
        if ((probe_flags & CH_WALL) && pvy < 0)
            py = (move_y | 7) + 1;
        else
            py = ((move_y + 12) | 7) - 20;
        pfrac = 0;
        pvy = 0;
    }
    if (SIDE != (K_LEFT | K_RIGHT)) {
        left = SIDE == SIDE_LEFT;
        if (left) {
            pfacing = 0x80;
            x = px - 4;
            if (px < 4) {
                exit_side = 1;
                x = 0;
            }
        } else {
            pfacing = 0;
            x = px + 4;
            if (x >= 0xE8) {
                exit_side = 2;
                x = 0xE8;
            }
        }
        probe_body(py, x, FALL_SIDE);
        px = (probe_flags & CH_WALL) ? beside_wall(left, x) : x;
    }
    psprite = SP_FLY;
    if (!PRESSED(K_FIRE))
        fired = 0;
    else if (!fired && !laser_on)
        shoot(0);
}

static void choose_sprite(void)
{
    uint8_t n, *walk;

    if (climb) {
        psprite = ((px ^ (uint8_t)py) & 4) ? SP_CLIMB2 : SP_CLIMB1;
        return;
    }
    if (!on_floor) {
        if (!crouch) {
            psprite = SP_JUMP;
            return;
        }
    } else if (poke_dir) {
        psprite = poke_time ? SP_POKE : 1;
        return;
    } else if (shooting) {
        psprite = SP_HANDS;
        return;
    } else if (bombing) {
        psprite = bomb_vx ? SP_BOMBING : SP_STAND;
        return;
    } else if (sliding) {
        psprite = SP_STAND;
        return;
    }
    if (anim_phase == 0xFF) {
        anim_phase = 0;
        psprite = crouch ? SP_CROUCH : SP_STAND;
        return;
    }
    walk = tables.walk;
    n = 20;
    if (crouch) {
        walk += 5;
        n = 8;
    }
    anim_phase += stride;
    if (anim_phase >= n)
        anim_phase = 0;
    psprite = walk[(anim_phase >> 2) & 7];
    if (!(anim_phase & 7))
        sound(0);
}

/* Left and right. still: the keys do not count. */
static void side_pass(uint8_t still)
{
    uint8_t d = 0, x, special = probe_flags & CH_SPECIAL;

    if (!still && SIDE == SIDE_LEFT) {
        pfacing = 0x80;
        d = 0xFE;
    } else if (!still && SIDE == SIDE_RIGHT) {
        pfacing = 0;
        d = 2;
    } else {
        anim_phase = 0xFF;
        if (special && level == 2) {            /* ice */
            sliding = 0xFF;
            d = (pfacing & 0x80) ? 0xFE : 2;
        }
        special = 0;
    }
    if (special) {
        if (level == 4) {                       /* mud */
            stride = 1;
            d = (d & 0x80) ? 0xFF : 1;
        } else if (level == 2) {
            stride = 4;
        }
    }
    d += probe_dx;
    x = px + d;
    if (d & 0x80) {
        if (x >= px) {
            exit_side = 1;
            x = 0;
        }
    } else if (x >= 0xE9) {
        exit_side = 2;
        x = 0xE8;
    }
    feel(py, x, FALL_SIDE);
    if (probe_flags & CH_DEADLY) {
        player_kill();
        return;
    }
    if (probe_flags & CH_WALL) {
        px = beside_wall(d & 0x80, x);
    } else {
        px = x;
        if (climb && !(probe_flags & CH_LADDER))
            climb = 0;
    }
    choose_sprite();
}

static void ladder_side(void)
{
    if (climb && !(probe_flags & CH_LADDER)) {
        climb = 0;
        if (pvy < 0)
            pvy = -0x200;
    }
    side_pass(0);
}

/* With fire, he stands: a poke, a shot, or a bomb. */
static void fire_pass(void)
{
    if (PRESSED(K_UP)) {
        anim_phase = 0xFF;
        psprite = SP_SHOOT;
        shooting = 0xFF;
        if (!fired && !laser_on)
            shoot(SIDE);
    } else {
        fired = 0;
        if (PRESSED(K_DOWN)) {
            bomb_set();
        } else if (SIDE == (K_LEFT | K_RIGHT)) {
            poke_dir = 0;
            poke_time = 0;
            ladder_side();
            return;
        } else if (poke_dir != SIDE) {
            poke_dir = SIDE;
            poke_time = 10;
            if (poke_dir == SIDE_RIGHT) {
                pfacing = 0;
                poke_x = px + 0x18;
            } else {
                pfacing = 0x80;
                poke_x = px;
            }
            poke_y = py + 8;
        }
    }
    if (probe_dx)
        side_pass(1);
    else if (!(probe_flags & CH_SPECIAL) || level != 2)
        choose_sprite();
    else
        ladder_side();
}

/* On a floor. v is the speed downwards that he keeps. */
static void floor_pass(int16_t v)
{
    int16_t jump = -0x600;

    pvy = v;
    if ((probe_flags & CH_SPECIAL)) {
        if (level == 1) {
            jump = -0x200;
        } else if (level == 5) {
            pvy = (int16_t)0xF781;
            ladder_side();
            return;
        }
    }
    if (crouch) {
        if (stand_blocked) {
            ladder_side();
            return;
        }
        crouch = 0;
    } else {
        if (PRESSED(K_FIRE)) {
            fire_pass();
            return;
        }
        poke_dir = 0;
        poke_time = 0;
        if (PRESSED(K_UP)) {
            pvy = jump;
            if (!(probe_flags & CH_FLOOR) && (probe_flags & CH_LADDER))
                climb = 0xFF;
            ladder_side();
            return;
        }
    }
    if (PRESSED(K_DOWN))
        crouch = 0xFF;
    ladder_side();
}

/* In the air or on a ladder. */
static void air_pass(uint16_t y, uint8_t frac)
{
    py = y;
    pfrac = frac;
    if (crouch && !stand_blocked)
        crouch = 0;
    if ((probe_flags & CH_LADDER) && (keys & (K_UP | K_DOWN)) != (K_UP | K_DOWN))
        climb = 0xFF;
    ladder_side();
}

static void head(uint16_t y)
{
    if (climb && (px & 15) < 12)
        px = (px & 0xF0) | 4;
    pvy = 0x100;
    air_pass((y | 7) + 1, 0);
}

static void land(uint16_t y, uint8_t frac)
{
    uint8_t f = probe_flags;

    if (f & CH_DEADLY) {
        player_kill();
        return;
    }
    if (f & ON_LIFT) {
        y = probe_y - 21;
        py = y;
        pfrac = 0;
        on_floor = 0xFF;
        feel(y, px, FALL_NONE);
        if (probe_flags & CH_DEADLY)
            player_kill();
        else if (probe_flags & (CH_WALL | CH_FLOOR))
            head(y);
        else
            floor_pass(0x100);
        return;
    }
    if (!(f & CH_FLOOR)) {
        if (!(f & CH_WALL)) {
            air_pass(y, frac);
            return;
        }
        if (pvy < 0) {
            head(y);
            return;
        }
    }
    if ((f & (CH_TOP | CH_FLOOR)) == (CH_TOP | CH_FLOOR) && !crouch) {
        if (climb) {
            air_pass(y, frac);
            return;
        }
        if (!PRESSED(K_FIRE) && PRESSED(K_DOWN) && (px & 0x1F) < 10) {
            px = (px & 0xF0) | 4;
            climb = 0xFF;
            air_pass(y, frac);
            return;
        }
    }
    climb = 0;
    on_floor = 0xFF;
    py = ((y + 12) | 7) - 20;
    pfrac = 0;
    if ((f & CH_SPECIAL) && level == 3) {       /* springs */
        int16_t jump = -0x600;
        if (pvy >= 0x200) {
            pvy = ~pvy + 0x60;
            jump = (int16_t)0xF781;
        } else {
            pvy = 0x100;
        }
        if (crouch) {
            if (!stand_blocked) {
                crouch = 0;
                if (PRESSED(K_DOWN))
                    crouch = 0xFF;
            }
            ladder_side();
        } else if (PRESSED(K_FIRE)) {
            fire_pass();
        } else {
            poke_dir = 0;
            poke_time = 0;
            if (PRESSED(K_UP)) {
                pvy = jump;
                if (!(f & CH_FLOOR) && (f & CH_LADDER))
                    climb = 0xFF;
            } else if (PRESSED(K_DOWN)) {
                crouch = 0xFF;
            }
            ladder_side();
        }
        return;
    }
    floor_pass(0x100);
}

void player_pass(void)
{
    uint8_t fall;
    uint16_t y;

    if (dying) {
        die_pass();
        return;
    }
    if (flying) {
        fly_pass();
        return;
    }
    if (climb) {
        y = py & 0xFFFE;
        switch (keys & (K_UP | K_DOWN)) {
        case K_UP | K_DOWN: pvy = 0; break;
        case K_UP: pvy = 2; break;              /* down is pressed */
        default: pvy = -2;
        }
        y += pvy;
        probe_body(y, px, (uint8_t)pvy);
        land(y, 0);
        return;
    }
    on_floor = shooting = bombing = sliding = 0;
    stride = 2;
    if (poke_time)
        --poke_time;
    pvy += 0x80;
    if (pvy >= 0x800)
        pvy = 0x800;
    fall = (uint8_t)(pvy >> 8);
    move(py, pfrac, pvy);
    y = move_y;
    {
        uint8_t frac = move_frac;
        feel(y, px, fall);
        land(y, frac);
    }
}

void laser_pass(void)
{
    uint8_t x;

    if (solid_at(laser_y + 4, laser_x + 4) & CH_WALL) {
        laser_on = 0;
        return;
    }
    x = laser_x + (uint8_t)laser_dx;
    if (laser_dx < 0 ? x >= laser_x : (x < laser_x || x >= 0xF8))
        laser_on = 0;
    else
        laser_x = x;
}

/* The bomb rolls and falls. 1: something deadly sets it off. */
static uint8_t bomb_move(void)
{
    uint16_t y;
    uint8_t frac, x, dx;
    int8_t slow = 8;
    int16_t v;

    bomb_vy += 0x80;
    if (bomb_vy >= 0x700)
        bomb_vy = 0x800;
    move(bomb_y, bomb_yfrac, bomb_vy);
    y = move_y;
    frac = move_frac;
    probe_bomb(y, bomb_x);
    if (probe_flags & CH_DEADLY)
        return 1;
    if (probe_flags & ON_LIFT) {
        y = probe_y - 16;
        bomb_y = y;
        dx = probe_dx;
        probe_bomb(y, bomb_x);
        probe_dx = dx;
        if (probe_flags & CH_DEADLY)
            return 1;
        if (!(probe_flags & CH_WALL)) {
            bomb_vy = 0x100;
            goto roll;
        }
        y = (y + 8) & 0xFFF8;
    } else if (!(probe_flags & (CH_WALL | CH_FLOOR))) {
        bomb_yfrac = frac;
        bomb_y = y;
        goto roll;
    } else if (bomb_vy < 0) {
        y = (y + 8) & 0xFFF8;
    } else {
        y = (y - 1) & 0xFFF8;
    }
    bomb_y = y;
    v = 0x100;
    if (probe_flags & CH_SPECIAL) {
        if (level == 3 && bomb_vy >= 0x200) {
            v = ~bomb_vy + 0x60;
            if (v >= -0x300)
                v = 0x100;
        } else if (level == 5) {
            v = (int16_t)0xF781;
        }
    }
    bomb_vy = v;
roll:
    if (probe_flags & CH_SPECIAL) {
        if (level == 1) {
            bomb_vx = 0;
            slow = 0;
        } else if (level == 2) {
            slow = 0;
        } else if (level == 4) {
            slow = 16;
        }
    }
    if (slow) {
        if (bomb_vx < 0) {
            bomb_vx += slow;
            if (bomb_vx > 0)
                bomb_vx = 0;
        } else {
            bomb_vx -= slow;
            if (bomb_vx < 0)
                bomb_vx = 0;
        }
    }
    v = ((uint16_t)bomb_x << 8 | bomb_xfrac) + bomb_vx;
    x = (uint8_t)((uint16_t)v >> 8) + probe_dx;
    probe_bomb(bomb_y, x);
    if (probe_flags & CH_DEADLY)
        return 1;                       /* the fraction stays for the next bomb */
    bomb_xfrac = (uint8_t)v;
    if (probe_flags & CH_WALL) {
        bomb_xfrac = 0;
        if ((uint8_t)((bomb_vx >> 8) + probe_dx) & 0x80)
            x += 8;
        x &= 0xF8;
    }
    bomb_x = x;
    return 0;
}

void bomb_pass(void)
{
    if (bomb_time >= 11 && bomb_move()) {
        bomb_time = 10;
    } else if (!--bomb_time) {
        bomb_on = 0;
        return;
    }
    if (bomb_time < 10) {
        bomb_sprite = tables.bang[bomb_time >> 1];
        if (bomb_time < 4)
            return;
        rx = bomb_x < 4 ? 0 : bomb_x - 4;
        ry = bomb_y;
        rw = 0x20;
        rh = 0x15;
        if (hit_player())
            player_kill();
        return;
    }
    if (bomb_time == 10)
        sound(5);
    if (!(bomb_time & 3))
        sound(2);
    bomb_sprite = bomb_time < 20 ? SP_BOMB2 : SP_BOMB1;
}
