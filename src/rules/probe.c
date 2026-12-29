/* What is around a thing: the characters that it covers, then the moving
 * things. The result is in probe_flags and the variables after it. */
#include "rules/inside.h"

uint8_t probe_flags, probe_dx, probe_dy, stand_blocked;
uint16_t probe_y, move_y;
uint8_t move_frac;

/* The last probe of a body. A bomb's probe can go on with it. */
static uint8_t body_x, body_fall, body_deep;
static uint16_t body_y;

void move(uint16_t y, uint8_t frac, int16_t v)
{
    uint16_t low = (uint16_t)((uint8_t)y) << 8 | frac;
    uint16_t sum = low + (uint16_t)v;
    uint8_t high = (uint8_t)(y >> 8);

    if (sum < low)
        ++high;
    if (v < 0)
        --high;
    move_frac = (uint8_t)sum;
    move_y = (uint16_t)high << 8 | (sum >> 8);
}

/* One row of characters. col and the number of columns are the caller's. */
static uint8_t cols;

static void row_get(uint8_t row, uint8_t col)
{
    uint8_t *map, *block, i, r;

    if (row >= 0xC0) {                  /* above the map: a wall, but not in level 1 */
        probe_cell[0] = probe_cell[1] = probe_cell[2] = *OA(L_FLAGS + 1);
        return;
    }
    row += top;
    map = OA(room_map) + ((uint16_t)(row & 0xFC) << 1);
    r = (row & 3) << 2;
    for (i = 0; i != cols; ++i) {
        block = OA(L_BLOCKS) + ((uint16_t)map[(col >> 2) & 7] << 4);
        probe_cell[i] = *OA(L_FLAGS + block[r | (col & 3)]);
        if (!(++col & 31)) {            /* the row below is next in RAM */
            col = 0;
            ++row;
            map = OA(room_map) + ((uint16_t)(row & 0xFC) << 1);
            r = (row & 3) << 2;
        }
    }
}

uint8_t solid_at(uint16_t y, uint8_t x)
{
    object_t *o = objects;
    uint8_t i, right;

    for (i = OBJECTS; i; --i, ++o) {
        if ((o->type & 0xC0) != 0xC0 || o->x >= x)
            continue;
        right = o->x + o->w;
        if (right >= x && y >= o->y && y - o->y < o->h)
            return CH_WALL;
    }
    cols = 1;
    row_get((uint8_t)(y >> 3), x >> 3);
    return probe_cell[0];
}

static void things_from(uint8_t i)
{
    object_t *o = objects + i;

    for (; i != OBJECTS; ++i, ++o) {
        if (!(o->type & 0x80))
            continue;
        rx = body_x + 4;
        rw = 0x10;
        if (o->type & 0x40) {
            ry = body_y;
            rh = 0x15;
            if (hit_object(o) && o->y <= probe_y) {
                probe_y = o->y;
                probe_dx = probe_dy = 0;
                probe_flags |= ON_LIFT | CH_WALL;
            }
        } else if (!(body_fall & 0x80)) {
            o->h = body_deep;       /* as deep as the fall is fast */
            ry = body_y + 0x14;
            rh = 1;
            if (hit_object(o) && o->y <= probe_y) {
                probe_y = o->y;
                probe_dx = (uint8_t)o->dx;
                probe_dy = (uint8_t)o->dy;
                probe_flags |= ON_LIFT;
            }
        }
    }
}

static void body(uint8_t f, uint16_t y, uint8_t x, uint8_t fall)
{
    probe_flags = f;
    body_y = y;
    body_x = x;
    if (fall == FALL_NONE) {
        body_fall = 0;                  /* for a bomb that goes on from here */
        return;
    }
    body_fall = fall;
    body_deep = fall + 8;
    if (fall & 0x80)
        probe_flags &= ~CH_FLOOR;
    probe_y = 0xFFFF;
    probe_dx = probe_dy = 0;
    things_from(0);
}

void probe_body(uint16_t y, uint8_t x, uint8_t fall)
{
    uint8_t row = (uint8_t)(y >> 3), col = (uint8_t)(x + 4) >> 3;
    uint8_t n = ((uint8_t)y & 7) >= 4 ? 3 : 2, f = 0;

    if ((x + 4) & 7) {
        cols = 3;
        for (; n; --n) {
            row_get(row++, col);
            f |= ((probe_cell[0] | probe_cell[2]) & 0x22) | (probe_cell[1] & 0x2A);
        }
        row_get(row, col);
        f |= ((probe_cell[0] | probe_cell[2]) & 0x27) | (probe_cell[1] & 0x3F);
    } else {
        cols = 2;
        for (; n; --n) {
            row_get(row++, col);
            f |= (probe_cell[0] | probe_cell[1]) & 0x3A;
        }
        row_get(row, col);
        f |= (probe_cell[0] | probe_cell[1]) & 0x3F;
    }
    body(f, y, x, fall);
}

void probe_low(uint16_t y, uint8_t x, uint8_t fall)
{
    uint8_t row = (uint8_t)(y >> 3), col = (uint8_t)(x + 4) >> 3;
    uint8_t n = ((uint8_t)y & 7) >= 4 ? 2 : 1, f = 0;

    if ((x + 4) & 7) {
        cols = 3;
        row_get(row++, col);
        stand_blocked = (probe_cell[0] | probe_cell[1] | probe_cell[2]) & CH_WALL;
        for (; n; --n) {
            row_get(row++, col);
            f |= ((probe_cell[0] | probe_cell[2]) & 0x22) | (probe_cell[1] & 0x15);
        }
        row_get(row, col);
        f |= ((probe_cell[0] | probe_cell[2]) & 0x27) | (probe_cell[1] & 0x3F);
    } else {
        cols = 2;
        row_get(row++, col);
        stand_blocked = (probe_cell[0] | probe_cell[1]) & CH_WALL;
        for (; n; --n) {
            row_get(row++, col);
            f |= (probe_cell[0] | probe_cell[1]) & 0x3A;
        }
        row_get(row, col);
        f |= (probe_cell[0] | probe_cell[1]) & 0x3F;
    }
    body(f, y, x, fall);
}

/* A bomb is 8 pixels wide here. probe_y and probe_dx start from the last
 * probe of a body. When a lift is lower than that probe_y, the original goes on
 * with the test of that body for the things after it. */
void probe_bomb(uint16_t y, uint8_t x)
{
    uint8_t row = (uint8_t)(y >> 3), col, f = 0, i;
    uint8_t n = (y & 7) ? 2 : 1;
    object_t *o;

    col = (x >> 3) + 1;
    if (col == 32) {                    /* off the right edge: the row below */
        col = 0;
        ++row;
    }
    x += 8;
    cols = (x & 7) ? 2 : 1;
    probe_cell[1] = 0;
    for (; n; --n) {
        row_get(row++, col);
        f |= (probe_cell[0] | (cols == 2 ? probe_cell[1] : 0)) & 0x22;
    }
    row_get(row, col);
    f |= (probe_cell[0] | (cols == 2 ? probe_cell[1] : 0)) & 0x26;
    if (bomb_vy < 0)
        f &= ~CH_FLOOR;
    probe_flags = f;

    for (i = 0, o = objects; i != OBJECTS; ++i, ++o) {
        if (!(o->type & 0x80))
            continue;
        rx = x;
        rw = 8;
        if (o->type & 0x40) {
            ry = y;
            rh = 0x10;
            if (hit_object(o))
                probe_flags |= CH_WALL;
        } else if (bomb_vy >= 0) {
            o->h = (uint8_t)(bomb_vy >> 8) + 8;
            ry = y + 0x0F;
            rh = 1;
            if (hit_object(o)) {
                if (o->y > probe_y) {
                    things_from(i + 1);
                    return;
                }
                probe_y = o->y;
                probe_dx = (uint8_t)o->dx;
                probe_flags |= ON_LIFT;
            }
        }
    }
}
