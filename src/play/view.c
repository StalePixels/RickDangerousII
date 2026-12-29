/* The picture: the room on Layer 2, the things on sprites, the text on the
 * tilemap. Layer 2 is a ring of 24 rows of characters: 23 show, and one is
 * free to draw in. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "irq/irq.h"
#include "mem/mem.h"
#include "dma/dma.h"
#include "sprite/sprite.h"
#include "tilemap/tilemap.h"
#include "rules/rules.h"
#include "play/play.h"

thing_t things[THINGS];

#define L2_CLIP(x1, x2, y1, y2) { ZXN_NEXTREG(0x1C, 0x01); ZXN_NEXTREG(0x18, x1); \
    ZXN_NEXTREG(0x18, x2); ZXN_NEXTREG(0x18, y1); ZXN_NEXTREG(0x18, y2); }

#define TMAP ((uint8_t *)SPO_TMAP_MAP)

static uint8_t scroll_y;                /* NextReg 0x17 */
uint8_t attributes[THINGS * 20];
uint8_t row_codes[32];
uint8_t *row_to;

void frame(void)
{
    sp_scanline_wait(192);
}

void view_open(void)
{
    ZXN_NEXTREG(0x43, 0x00);
    sp_spr_hide_all(0, 0);
    sp_spr_transparency_set(0);
    sp_spr_clip_set(0, 255, 8, 191);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_USL);
    sp_tmap_transparency_set(0);
    ZXN_NEXTREG(0x68, 0x80);            /* no ULA */
    ZXN_NEXTREG(0x4A, 0x00);            /* black behind all */
    ZXN_NEXTREG(0x14, 0xE3);
    ZXN_NEXTREG(0x6E, 0x20);
    ZXN_NEXTREG(0x6F, 0x2C);
    text_clear();
    ZXN_NEXTREG(0x1C, 0x08);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 159);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 255);
    ZXN_NEXTREG(0x6B, 0x80);
}

/* --- the room ------------------------------------------------------------- */

/* Copies 32 characters of 8 x 8 pixels, from 0xC000 + 64 * code, to a row of
 * Layer 2 at row_to. In C:
 *
 *     for (n = 0; n != 32; ++n)
 *         for (y = 0; y != 8; ++y)
 *             memcpy(row_to + n * 8 + y * 256, (uint8_t *)0xC000 + row_codes[n] * 64 + y * 8, 8);
 */
static void row_copy(void) __naked __preserves_regs(iyl, iyh)
{
__asm
    ld hl,_row_codes
    ld de,(_row_to)
    ld b,32
row_copy_char:
    push bc
    ld a,(hl)
    inc hl
    push hl
    rrca
    rrca
    ld l,a
    and 0x3F
    or 0xC0
    ld h,a
    ld a,l
    and 0xC0
    ld l,a
    push de
    ld a,8
row_copy_line:
    push de
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    pop de
    inc d
    dec a
    jr nz,row_copy_line
    pop de
    ld a,e
    add a,8
    ld e,a
    pop hl
    pop bc
    djnz row_copy_char
    ret
__endasm;
}

/* Draws row r of the map to its place in the ring. */
static void row_draw(uint8_t r)
{
    uint8_t *map = OA(room_map) + ((uint16_t)(r & 0xFC) << 1);
    uint8_t *block, *to = row_codes;
    uint8_t part = (r & 3) << 2, i, ring = r % 24, six, seven;

    for (i = 8; i; --i) {
        block = OA(L_BLOCKS) + (((uint16_t)*map++ << 4) | part);
        *to++ = *block++;
        *to++ = *block++;
        *to++ = *block++;
        *to++ = *block;
    }
    six = sp_mmu_slot_get(6);
    seven = sp_mmu_slot_get(7);
    i = sp_mmu_slot_get(3);
    ZXN_NEXTREGA(0x56, PAGE_CHARS);     /* sp_mmu_slot_map refuses slot 6 */
    sp_mmu_slot_map(7, PAGE_CHARS + 1);
    sp_mmu_slot_map(3, SPO_PAGE_L2 + (ring >> 2));
    row_to = (uint8_t *)0x6000 + ((uint16_t)(ring & 3) << 11);
    row_copy();
    sp_mmu_slot_map(3, i);
    ZXN_NEXTREGA(0x56, six);
    sp_mmu_slot_map(7, seven);
}

void view_room(void)
{
    uint8_t i;

    view_clear();
    ZXN_NEXTREG(0x69, 0x00);            /* Layer 2 off */
    ZXN_NEXTREG(0x12, SPO_L2_BANK);
    L2_CLIP(0, 255, 8, 191);
    for (i = 9; i != 32; ++i)
        row_draw(top + i);
    scroll_y = ((top + 8) % 24) << 3;
    ZXN_NEXTREGA(0x17, scroll_y);
    frame();
    ZXN_NEXTREG(0x69, 0x80);
}

/* --- the things ----------------------------------------------------------- */

static void thing_put(uint8_t n, uint8_t on, uint8_t sprite, uint8_t flip, uint8_t x, uint16_t y,
                      uint16_t who, uint8_t fresh)
{
    thing_t *t = &things[n];
    int16_t d;

    if (!on || sprite >= SPRITES_MAX) {
        t->on = 0;
        t->who = 0;
        return;
    }
    if (fresh || !t->on || t->who != who) {
        t->old_x = x;
        t->old_y = y;
    } else {
        t->old_x = t->x;
        t->old_y = t->y;
        d = (int16_t)x - (int16_t)t->old_x;
        if (d > 24 || d < -24)
            t->old_x = x;
        d = (int16_t)y - t->old_y;
        if (d > 24 || d < -24)
            t->old_y = y;
    }
    t->on = 1;
    t->who = who;
    t->sprite = sprite;
    t->flip = flip & 0x80;
    t->x = x;
    t->y = y;
}

void things_take(uint8_t fresh)
{
    uint8_t i;
    enemy_t *e = enemies;
    object_t *o = objects;

    thing_put(TH_LASER, laser_on, SP_LASER, 0, laser_x, laser_y, 1, fresh);
    thing_put(TH_PLAYER, 1, psprite, pfacing, px, py, 1, fresh);
    thing_put(TH_BOMB, bomb_on, bomb_sprite, 0, bomb_x, bomb_y, 1, fresh);
    for (i = 0; i != 4; ++i, ++e)
        thing_put(TH_ENEMY + i, e->type, e->sprite, (uint8_t)e->dx, e->x, e->y, boss ? 1 : e->trigger, fresh);
    for (i = 0; i != 6; ++i, ++o)
        thing_put(TH_OBJECT + i, o->type, o->sprite, o->flip, o->x, o->y, boss ? 1 : o->trigger, fresh);
}

/* Four patterns of a sprite, to the half that does not show. */
static void thing_load(uint8_t n, thing_t *t)
{
    uint8_t old;

    if (t->has[t->side] == t->sprite)
        return;
    t->side ^= 1;
    if (t->has[t->side] == t->sprite)
        return;
    t->has[t->side] = t->sprite;
    old = sp_mmu_slot_get(3);
    sp_mmu_slot_map(3, PAGE_SPRITES + (t->sprite >> 4));
    sp_spr_4bpp_pattern_upload((n << 3) | (t->side << 2), 4,
                               (uint8_t *)0x6000 + ((uint16_t)(t->sprite & 15) << 9));
    sp_mmu_slot_map(3, old);
}

/* In C: IO_SPRITE_SLOT = 0, then every byte to IO_SPRITE_ATTRIBUTE. */
static void attributes_send(void) __naked __preserves_regs(d, e, iyl, iyh)
{
__asm
    ld bc,0x303B
    xor a
    out (c),a
    ld hl,_attributes
    ld bc,0x0057
    otir
    ld b,4                      ; THINGS * 20 is 260
    otir
    ret
__endasm;
}

void view_things(uint8_t part, int8_t down)
{
    uint8_t n, i, pattern, group;
    uint16_t x, xx;
    int16_t y, yy, d;
    thing_t *t = things;
    uint8_t *a = attributes;

    for (n = 0; n != THINGS; ++n, ++t) {
        if (!t->on) {
            for (i = 4; i; --i, a += 5) {
                a[3] = 0x40;
                a[4] = 0x80;
            }
            continue;
        }
        thing_load(n, t);
        d = (int16_t)t->x - (int16_t)t->old_x;
        x = (part == 255 ? t->x : t->old_x + ((d * part) >> 8)) + 32;
        d = t->y - t->old_y;
        y = (part == 255 ? t->y : t->old_y + ((d * part) >> 8)) - 32 + down;
        pattern = (n << 3) | (t->side << 2);
        group = sprite_group[t->sprite];
        if (t->flip)
            group |= 0x08;
        for (i = 0; i != 4; ++i) {
            xx = x;
            if (t->flip)
                xx += (i & 1) ? -8 : 8;
            else if (i & 1)
                xx += 16;
            yy = y;
            if (i & 2)
                yy += 16;
            *a++ = (uint8_t)xx;
            *a++ = (uint8_t)yy;
            *a++ = group | ((xx >> 8) & 1);
            *a++ = (yy > 16 && yy < 256) ? 0xC0 | (pattern >> 1) : 0x40;
            *a++ = 0x80 | ((pattern & 1) << 6);
            ++pattern;
        }
    }
    frame();
    attributes_send();
}

void view_clear(void)
{
    uint8_t n;

    for (n = 0; n != THINGS; ++n) {
        things[n].on = 0;
        things[n].who = 0;
    }
    sp_spr_hide_all(0, 0);
}

/* The rules have moved everything by 64 pixels. The picture follows in as
 * many frames as the original takes. */
#define SCROLL_FRAMES 11

void view_scroll(uint8_t down)
{
    uint8_t n, last = 0, at, r, row;
    uint8_t steps = sixty ? 13 : SCROLL_FRAMES;

    row = down ? top + 24 : top + 16;           /* the last row drawn, below or above */
    for (n = 1; n <= steps; ++n) {
        at = (uint8_t)(((uint16_t)n << 6) / steps);
        view_things(255, down ? 64 - at : at - 64);
        for (r = (uint8_t)(last + 7) >> 3; r < (uint8_t)(at + 7) >> 3; ++r) {
            if (down)
                row_draw(row + r);
            else
                row_draw(row - r);
        }
        last = at;
        if (down)
            r = (uint8_t)((((uint16_t)(top) << 3) + at) % 192);
        else
            r = (uint8_t)((((uint16_t)(top + 16) << 3) - at) % 192);
        ZXN_NEXTREGA(0x17, r);
    }
}

void view_back(uint8_t on)
{
    view_clear();
    frame();
    if (on) {
        ZXN_NEXTREG(0x12, 32);             /* PAGE_BACK as a 16K bank */
        ZXN_NEXTREG(0x17, 0);
        L2_CLIP(0, 255, 0, 191);
        ZXN_NEXTREG(0x69, 0x80);
    } else {
        ZXN_NEXTREG(0x69, 0x00);
    }
}

/* --- text ----------------------------------------------------------------- */

static uint8_t *cell(uint8_t row, uint8_t col)
{
    return TMAP + ((uint16_t)(uint8_t)(row + 4) * 80) + ((uint8_t)(col + 4) << 1);
}

void put_glyph(uint8_t row, uint8_t col, uint8_t glyph, uint8_t ink)
{
    uint8_t *p = cell(row, col);

    *p++ = glyph + 1;
    *p = ink;
}

void text_clear(void)
{
    uint16_t n;
    uint8_t *p = TMAP;

    for (n = 1280; n; --n) {
        *p++ = 0;
        *p++ = 0;
    }
}

void box_draw(uint8_t row, uint8_t col, uint8_t rows, uint8_t cols)
{
    uint8_t c;
    uint8_t *p;

    for (; rows; --rows, ++row)
        for (c = cols, p = cell(row, col); c; --c) {
            *p++ = 63;                          /* a full tile */
            *p++ = 0;
        }
}

static void row_of(uint8_t col, uint8_t glyph, uint8_t n, uint8_t ink)
{
    uint8_t i;

    for (i = 0; i != 6; ++i)
        put_glyph(0, col + i, i < n ? glyph : 0xFF, ink);
}

void status_draw(void)
{
    uint8_t i;

    for (i = 0; i != 6; ++i)
        put_glyph(0, 1 + i, score[i], INK_SCORE);
    row_of(9, GL_BOMB, bombs, INK_BOMBS);
    row_of(17, GL_AMMO, ammo, INK_AMMO);
    row_of(25, GL_LIFE, lives, INK_LIFE);
}
