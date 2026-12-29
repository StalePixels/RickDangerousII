/* The menus and the end screens. Their texts and the font are in the
 * player's file; this has only their addresses. A letter falls to its place
 * and bounces, as in the original. */
#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "dma/dma.h"
#include "sprite/sprite.h"
#include "irq/irq.h"
#include "rules/rules.h"
#include "play/play.h"

#define TEXT_FIRST 0x7EB0               /* all texts are in 0x7EB0 to 0x87DD */
#define TEXT_BYTES 0x0930
#define TEXT_SPLIT 0x0150               /* the bytes before 0x8000 */
#define FONT       0x7080               /* 39 of 8 bytes: digits, 3 signs, letters */
#define GLYPHS     39

#define T_OVER     0x7EB0
#define T_PRESS    0x7FAF
#define T_START    0x7FBC
#define T_FIRST    0x7FC9
#define T_FOURTH   0x8018
#define T_FIFTH    0x8030
#define T_MENU     0x8141
#define T_NAME     0x8184
#define T_PART     0x86CD               /* the end without all levels */
#define T_PART_NO  0x86FA               /* the number of the level in it */
#define T_ALL      0x876A

#define NO_KEY 0xFF
#define LETTERS 32
#define RICK_PATTERN 104
#define TEXT_GROUP 0xF0                 /* the sprites' colours of the letters */

typedef struct {
    uint8_t glyph, x, wait, still;
    uint16_t y;                         /* 8.8 */
    int16_t v;
} letter_t;

/* WORKAROUND(z88dk #3217): the plain form is  static uint8_t texts[TEXT_BYTES];
 * z80asm warns "integer range" at the high byte of an array's address in a bank. */
static uint8_t text_space[TEXT_BYTES];
static uint8_t *texts = text_space;
static letter_t letters[LETTERS];
static uint8_t held;                    /* a digit is still down */

#define TEXT(a) (texts + ((a) - TEXT_FIRST))

/* Colours of the tiles: pixel 1 to 8 is the row of a letter, 9 its shadow. */
static const uint8_t inks[5][10] = {
    { 0x00, 0xFF, 0xFF, 0xDF, 0xBB, 0x97, 0x73, 0x4F, 0x4B, 0x01 },
    { 0x00, 0xFE, 0xFC, 0xFC, 0xF8, 0xF4, 0xF0, 0xEC, 0xC8, 0x20 },
    { 0x00, 0x7F, 0x5F, 0x3F, 0x1F, 0x1B, 0x17, 0x13, 0x0F, 0x01 },
    { 0x00, 0xFE, 0xFD, 0xF9, 0xF4, 0xEC, 0xE8, 0xE4, 0xC0, 0x20 },
    { 0x00, 0xFF, 0xFA, 0xFA, 0xF6, 0xF2, 0xED, 0xE5, 0xC1, 0x20 },
};

/* 8 rows of 8 pixels, 4 bits each, with a shadow below and to the right. */
static void glyph_make(const uint8_t *from, uint8_t *to, uint8_t step)
{
    uint8_t y, x, bits, above = 0, shade, v, p;

    for (y = 1; y != 9; ++y) {
        bits = *from++;
        shade = above >> 1;
        above = bits;
        for (x = 4; x; --x) {
            v = 0;
            for (p = 0; p != 2; ++p) {
                v <<= 4;
                if (bits & 0x80)
                    v |= y;
                else if (shade & 0x80)
                    v |= 9;
                bits <<= 1;
                shade <<= 1;
            }
            *to++ = v;
        }
        to += step;
    }
}

void *front_open(void)
{
    uint16_t n;
    uint8_t i, k, *font = texts;
    uint8_t *tiles;

    sp_mmu_slot_map(3, PAGE_MAIN);
    for (n = 0; n != GLYPHS * 8; ++n)
        texts[n] = *((uint8_t *)FONT + n);
    sp_mmu_slot_map(3, 11);
    tiles = (uint8_t *)SPO_TMAP_DEFS;
    for (n = 0; n != 64 * 32; ++n)
        tiles[n] = 0;
    for (i = 0; i != GLYPHS; ++i)
        glyph_make(font + ((uint16_t)i << 3), tiles + ((uint16_t)(i + 1) << 5), 0);
    for (n = 0; n != 32; ++n)
        tiles[63 * 32 + n] = 0xAA;

    ZXN_NEXTREG(0x43, RPC_SELECT_TILEMAP_PALETTE_0);
    for (i = 0; i != 5; ++i) {
        ZXN_NEXTREGA(0x40, i << 4);
        for (k = 0; k != 10; ++k)
            ZXN_NEXTREGA(0x41, inks[i][k]);
        ZXN_NEXTREG(0x41, 0x00);
    }
    ZXN_NEXTREG(0x43, 0);

    /* the texts go on into the next page */
    sp_mmu_slot_map(3, PAGE_MAIN);
    sp_dma_copy((uint8_t *)TEXT_FIRST, texts, TEXT_SPLIT);
    sp_mmu_slot_map(3, PAGE_MAIN + 1);
    sp_dma_copy((uint8_t *)0x6000, texts + TEXT_SPLIT, TEXT_BYTES - TEXT_SPLIT);
    sp_mmu_slot_map(3, 11);
    return 0;
}

/* The patterns of the letters, and Rick with his jet pack. */
static void patterns_put(void)
{
    static uint8_t pattern[128];
    uint8_t g, n;

    for (g = 0; g != GLYPHS; ++g) {
        for (n = 0; n != 128; ++n)
            pattern[n] = 0;
        sp_mmu_slot_map(3, PAGE_MAIN);
        glyph_make((uint8_t *)FONT + ((uint16_t)g << 3), pattern, 4);
        sp_mmu_slot_map(3, 11);
        sp_spr_4bpp_pattern_upload(g, 1, pattern);
    }
    sp_mmu_slot_map(3, PAGE_SPRITES + (SP_FLY >> 4));
    sp_spr_4bpp_pattern_upload(RICK_PATTERN, 4, (uint8_t *)0x6000 + ((uint16_t)(SP_FLY & 15) << 9));
    sp_mmu_slot_map(3, 11);
    for (n = 0; n != THINGS; ++n)
        things[n].has[0] = things[n].has[1] = 0xFF;
}

static uint8_t digit_now(void)
{
    static const uint8_t bits[5] = { 1, 2, 4, 8, 16 };
    uint8_t i;

    if (key(0xEF, 1))
        return 0;
    for (i = 0; i != (all_levels ? 5 : 4); ++i)
        if (key(0xF7, bits[i]))
            return i + 1;
    return NO_KEY;
}

/* A digit, once for each time that it goes down. */
static uint8_t digit(void)
{
    uint8_t d = digit_now();

    if (d == NO_KEY) {
        held = 0;
        return d;
    }
    if (held)
        return NO_KEY;
    held = 1;
    return d;
}

static uint8_t *line_put(uint8_t *s, uint8_t y, uint8_t x)
{
    uint8_t row = (y >> 3) - 8;

    for (; *s != 0xFF; ++s, ++x)
        if (*s != ' ')
            put_glyph(row, x, *s - 0x34, INK_TEXT);
    return s;
}

/* One step for each letter. 0: all are still. */
static uint8_t letters_step(uint8_t count, uint8_t floor)
{
    uint8_t i, busy = 0;
    letter_t *l = letters;

    for (i = count; i; --i, ++l) {
        if (l->wait) {
            busy = 1;
            if (--l->wait)
                continue;
        }
        l->v += 0x60;
        l->y += l->v;
        if ((l->y >> 8) > floor) {
            l->y = (uint16_t)floor << 8;
            l->v = -(l->v >> 1);
            if ((l->v >> 8) == 0 || (l->v >> 8) == -1)
                l->v = 0;
        }
        if (l->v >> 8)
            busy = 1;
    }
    return busy;
}

static void letters_show(uint8_t count)
{
    uint8_t i;
    letter_t *l = letters;

    frame();
    for (i = 0; i != count; ++i, ++l)
        sp_spr_attr5_set(i, ((uint16_t)l->x << 3) + 32, (l->y >> 8) - 32, l->glyph,
                         (l->wait || (uint8_t)(l->y >> 8) < 0x41 ? 0 : SP_SPR_VISIBLE) | TEXT_GROUP,
                         SP_SPR_4BPP);
}

/* A line of text falls to row y. A digit ends it, and is the result. */
static uint8_t line_fall(uint8_t **text, uint8_t y, uint8_t x, uint8_t d)
{
    uint8_t *s = *text, count = 0, wait = 1, t;
    letter_t *l = letters;

    if (d == NO_KEY) {
        for (; *s != 0xFF; ++s, ++x, wait += 6) {
            if (*s == ' ')
                continue;
            l->glyph = *s - 0x34;
            l->x = x;
            l->wait = wait;
            l->y = 0x4000;
            l->v = 0x900;
            ++l;
            ++count;
        }
        x -= (uint8_t)(s - *text);
        t = ticks;
        do {
            letters_show(count);
            while (ticks == t)
                ;
            ++t;
            d = digit();
        } while (letters_step(count, y) && d == NO_KEY);
    }
    *text = line_put(*text, y, x) + 1;
    sp_spr_hide_all(0, 0);
    return d;
}

static void screen_start(void)
{
    text_clear();
    view_back(1);
    sprites_palette();
    patterns_put();
    back_colours();
    sp_spr_clip_set(0, 255, 0, 191);
}

static void rick_put(uint8_t x, uint8_t y)
{
    uint8_t i;

    frame();
    for (i = 0; i != 4; ++i)
        sp_spr_attr5_set(i, (uint16_t)x + 32 + ((i & 1) ? 16 : 0), y - 32 + ((i & 2) ? 16 : 0),
                         RICK_PATTERN + i, SP_SPR_VISIBLE | sprite_group[SP_FLY], SP_SPR_4BPP);
}

/* The title: 0 starts, 1 to 4 choose the controls. Rick flies to the choice. */
void *front_title(void)
{
    uint8_t *s, d = NO_KEY, i, y = 0x2A, aim, t;
    uint16_t x = 0;
    int16_t v = 0;

    screen_start();
    play_tune(0);
    held = 1;
    for (i = 0; i != 6; ++i) {
        if (!i)
            s = TEXT(T_NAME);
        else if (i == 1)
            s = TEXT(T_MENU);
        d = line_fall(&s, i > 1 ? 0x78 + (i << 4) : i ? 0x80 : 0x68, i ? 9 : 7, d);
        if (!d)
            return 0;
        if (d != NO_KEY && d < 5)
            control = d - 1;
    }
    t = ticks;
    for (;;) {
        d = digit();
        if (!d)
            return 0;
        if (d < 5)
            control = d - 1;
        aim = 0x94 + (control << 4);
        if (y != aim)
            y += y < aim ? 2 : -2;
        v += (x >> 8) >= 0x18 ? -0x30 : 0x30;
        x += v;
        rick_put(x >> 8, y);
        while (ticks == t)
            ;
        ++t;
    }
}

void *front_level(void)
{
    uint8_t *s, d = NO_KEY;

    screen_start();
    s = TEXT(T_PRESS);
    d = line_fall(&s, 0x70, 10, d);
    d = line_fall(&s, 0x78, 10, d);
    d = line_fall(&s, 0x90, 2, d);
    d = line_fall(&s, 0xA0, 2, d);
    d = line_fall(&s, 0xB0, 2, d);
    d = line_fall(&s, 0xC0, 2, d);
    if (all_levels)
        d = line_fall(&s, 0xD0, 2, d);
    while (d == NO_KEY || !d)
        d = digit();
    sp_spr_clip_set(0, 255, 8, 191);
    return (void *)(uint16_t)d;
}

static uint8_t fire_now(void)
{
    keys_read();
    return key(0xBF, 1) || key(0x7F, 1) || !(keys & K_FIRE);
}

static void hold(uint16_t n)
{
    uint8_t t = ticks;

    for (; n; --n) {
        while (ticks == t)
            ;
        ++t;
        if (fire_now())
            return;
    }
}

void *front_over(void)
{
    uint8_t *s = TEXT(T_OVER);

    colours_flat();
    box_draw(11, 10, 3, 11);
    patterns_put();
    line_fall(&s, 0xA0, 11, NO_KEY);
    hold(512);
    text_clear();
    return 0;
}

void *front_end(void *all)
{
    uint8_t *s = TEXT(all ? T_ALL : T_PART), x, y;

    *TEXT(T_PART_NO) = level + 0x34;
    screen_start();
    status_draw();
    while (*s != 0xFF) {
        x = *s++;
        y = *s++;
        line_fall(&s, y, x, NO_KEY);
    }
    hold(2500);
    text_clear();
    view_back(1);
    sp_spr_clip_set(0, 255, 8, 191);
    play_tune(2);
    return front_over();
}
