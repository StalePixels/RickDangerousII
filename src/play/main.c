/* The start, the frame interrupt, the levels, and the loop of the game. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "file/file.h"
#include "dma/dma.h"
#include "spooge.h"
#include "rules/rules.h"
#include "rules/far.h"
#include "audio/audio.h"
#include "play/play.h"

#define RULES(f)     sp_far16(f, SP_BANK16(BANK_RULES))
#define FRONT(f)     sp_far16(f, SP_BANK16(BANK_FRONT))
#define RULES_SCORE(n) sp_far16_ptr(far_score, tables.scores[n], SP_BANK16(BANK_RULES))

volatile uint8_t frames, ticks;
uint8_t sixty, control, loaded;
uint8_t sprite_group[SPRITES_MAX];
uint8_t passes;                         /* counts, for the tests */
uint16_t late;                          /* frames that showed the picture before again */

static volatile uint32_t clock;         /* ticks since the start */
static uint8_t beat;                    /* sixths of a tick, at 60 Hz */
static uint8_t im2_space[64];

/* --- sound and time ------------------------------------------------------- */

/* The page with the tunes goes to MMU7 for the player. */
static uint8_t seven;

static void data_in(void)
{
    seven = sp_mmu_slot_get(7);
    sp_mmu_slot_map(7, PAGE_MAIN);
}

static void on_frame(void)
{
    ++frames;
    if (sixty && ++beat == 6) {
        beat = 0;
        return;
    }
    ++ticks;
    ++clock;
    data_in();
    sp_far8(sound_tick, PAGE_AUDIO);
    sp_mmu_slot_map(7, seven);
}

/* Interrupts are on after these two. */
void play_tune(uint8_t n)
{
    intrinsic_di();
    data_in();
    sp_far8_ptr(sound_tune, (void *)(uint16_t)n, PAGE_AUDIO);
    sp_mmu_slot_map(7, seven);
    intrinsic_ei();
}

void play_effect(uint8_t n)
{
    intrinsic_di();
    data_in();
    sp_far8_ptr(sound_effect, (void *)(uint16_t)n, PAGE_AUDIO);
    sp_mmu_slot_map(7, seven);
    intrinsic_ei();
}

/* --- keys ----------------------------------------------------------------- */

static uint8_t half_row(uint8_t high) __naked __z88dk_fastcall __preserves_regs(b, c, d, e, h, iyl, iyh)
{
    (void)high;
__asm
    ld a,l
    in a,(0xFE)
    ld l,a
    ret
__endasm;
}

uint8_t key(uint8_t high, uint8_t bit)
{
    return !(half_row(high) & bit);
}

/* A direction wins over its opposite in the original's order. */
void keys_read(void)
{
    uint8_t k = 0xFF, a, b;

    switch (control) {
    case 1:
        k = ~(IO_1F & 0x1F);
        break;
    case 2:
        a = half_row(0xEF);
        b = half_row(0xF7);
        if (!(a & 0x01)) k &= ~K_FIRE;
        if (!(a & 0x04)) k &= ~K_RIGHT;
        else if (!(b & 0x10)) k &= ~K_LEFT;
        if (!(a & 0x08)) k &= ~K_UP;
        else if (!(a & 0x10)) k &= ~K_DOWN;
        break;
    case 3:
        a = half_row(0xEF);
        if (!(a & 0x01)) k &= ~K_FIRE;
        if (!(a & 0x10)) k &= ~K_LEFT;
        else if (!(a & 0x08)) k &= ~K_RIGHT;
        if (!(a & 0x02)) k &= ~K_UP;
        else if (!(a & 0x04)) k &= ~K_DOWN;
        break;
    default:
        a = half_row(0xBF);
        b = half_row(0xFE);
        if (key(0xDF, 0x02)) k &= ~K_UP;
        else if (!(a & 0x04)) k &= ~K_DOWN;
        if (!(b & 0x02)) k &= ~K_LEFT;
        else if (!(b & 0x04)) k &= ~K_RIGHT;
        if (!(a & 0x01) || key(0x7F, 0x01)) k &= ~K_FIRE;
    }
    keys = k;
}

/* --- the level's pages ---------------------------------------------------- */

void level_map(void)
{
    ZXN_NEXTREGA(0x50, PAGE_LEVEL);
    ZXN_NEXTREGA(0x51, PAGE_LEVEL + 1);
    ZXN_NEXTREGA(0x52, PAGE_LEVEL + 2);
}

void level_unmap(void)
{
    ZXN_NEXTREG(0x50, 0xFF);
    ZXN_NEXTREG(0x51, 0xFF);
    ZXN_NEXTREG(0x52, 10);
}

/* The NEX's own data has a block for each level: a palette, then for each
 * sprite its group of 16 colours and 21 rows of 24 pixels, 4 bits each. */
#define BLOCK      17920UL
#define BLOCK_PAL  512
#define BLOCK_STEP 253
#define OWN_DATA   (5 * BLOCK + 512 + 49152UL)

static uint8_t own_read(uint32_t at, uint8_t page, uint16_t len)
{
    uint16_t n;
    uint8_t r = SPO_OK;

    if (sp_nex_data_seek(at - OWN_DATA))
        return SPO_PROGRAM;
    while (len && r == SPO_OK) {
        n = len > 8192 ? 8192 : len;
        sp_mmu_slot_map(3, page++);
        if (sp_nex_data_read((void *)0x6000, n) != n)
            r = SPO_PROGRAM;
        len -= n;
    }
    sp_mmu_slot_map(3, 11);
    return r;
}

/* 512 bytes to a palette, an RPC_SELECT_* value. */
static void palette_put(uint8_t select, const uint8_t *p)
{
    uint8_t n = 0;

    ZXN_NEXTREGA(0x43, select);
    ZXN_NEXTREG(0x40, 0);
    do {
        ZXN_NEXTREGA(0x44, *p++);
        ZXN_NEXTREGA(0x44, *p++);
    } while (++n);
    ZXN_NEXTREG(0x43, 0);
}

/* Colours 128 to 255 of Layer 2 are 0 to 127 again, in front of the sprites. */
static void palette_front(uint8_t front)
{
    uint8_t n, a, b;

    for (n = 0; n != 128; ++n) {
        ZXN_NEXTREG(0x43, RPC_SELECT_LAYER_2_PALETTE_0);
        ZXN_NEXTREGA(0x40, n);
        a = ZXN_READ_REG(0x41);
        b = ZXN_READ_REG(0x44) & 1;
        ZXN_NEXTREGA(0x40, n | 0x80);
        ZXN_NEXTREGA(0x44, a);
        ZXN_NEXTREGA(0x44, b | front);
    }
    ZXN_NEXTREG(0x43, 0);
}

/* The characters that hide the sprites take the colours 128 to 255. The level
 * is in place at 0x0000. */
static void front_mark(void)
{
    uint8_t c = 0, n;
    uint8_t *p;

    do {
        if (*OA(L_FLAGS + c) & CH_FRONT) {
            sp_mmu_slot_map(3, PAGE_CHARS + (c >> 7));
            p = (uint8_t *)0x6000 + ((uint16_t)(c & 0x7F) << 6);
            for (n = 64; n; --n)
                *p++ |= 0x80;
        }
    } while (++c);
    sp_mmu_slot_map(3, 11);
}

/* A byte of the mask has 2 pixels. Bits 7 and 6 of ink and hole are those of
 * the original: 1 in ink is ink, 1 in hole with no ink is behind. */
static const uint8_t ink_of[4] = { 0x00, 0x0F, 0xF0, 0xFF };

static uint8_t pixels[256];

/* The original's sprite: the first row, the number of rows, then for each row
 * its 3 bytes of pixels from the right, with the 3 bytes of the mask between. */
static void sprite_make(uint8_t n)
{
    uint8_t *o = OA(L_SPRITES) + ((uint16_t)n << 7), *m, *to, *base;
    uint8_t y, x, i, b, h, rows, v;
    uint16_t at = BLOCK_PAL + (uint16_t)n * BLOCK_STEP, part;

    /* its part of the masks, which can go on into the next page */
    part = 8192 - (at & 0x1FFF);
    if (part > BLOCK_STEP)
        part = BLOCK_STEP;
    sp_mmu_slot_map(3, PAGE_MASKS + (uint8_t)(at >> 13));
    sp_dma_copy((uint8_t *)0x6000 + (at & 0x1FFF), pixels, part);
    if (part != BLOCK_STEP) {
        sp_mmu_slot_map(3, PAGE_MASKS + 1 + (uint8_t)(at >> 13));
        sp_dma_copy((uint8_t *)0x6000, pixels + part, BLOCK_STEP - part);
    }
    sprite_group[n] = pixels[0] << 4;

    sp_mmu_slot_map(3, PAGE_SPRITES + (n >> 4));
    base = (uint8_t *)0x6000 + ((uint16_t)(n & 15) << 9);
    sp_dma_fill(base, 512, 0);
    y = o[0];
    rows = o[1];
    o += 2;
    for (; rows && y < 21; --rows, ++y, o += 6) {
        m = pixels + 1 + (uint16_t)y * 12;
        /* patterns 0 and 1 have rows 0 to 15, 2 and 3 the rest */
        to = base + ((uint16_t)(y & 15) << 3);
        if (y & 16)
            to += 256;
        for (i = 0; i != 3; ++i) {
            if (i == 0) {
                b = o[2];
                h = ~o[3];
            } else if (i == 1) {
                b = o[1];
                h = ~o[5];
            } else {
                b = o[0];
                h = ~o[4];
                to += 120;
            }
            h |= b;
            for (x = 4; x; --x) {
                v = (*m++ ^ ink_of[b >> 6]) & ink_of[h >> 6];
                *to++ = v;
                b <<= 2;
                h <<= 2;
            }
        }
    }
    sp_mmu_slot_map(3, 11);
}

void sprites_palette(void)
{
    sp_mmu_slot_map(3, PAGE_MASKS);
    palette_put(RPC_SELECT_SPRITES_PALETTE_0, (uint8_t *)0x6000);
    sp_mmu_slot_map(3, 11);
}

/* The level's own colours on Layer 2. The menus change them. */
static void level_colours(void)
{
    intrinsic_di();
    load_palette(SET_LEVEL1 + loaded - 1, RPC_SELECT_LAYER_2_PALETTE_0);
    intrinsic_ei();
    palette_front(0x80);
}

void colours_flat(void)
{
    palette_front(0);
}

void back_colours(void)
{
    sp_mmu_slot_map(3, PAGE_COLOURS);
    palette_put(RPC_SELECT_LAYER_2_PALETTE_0, (uint8_t *)0x6000);
    sp_mmu_slot_map(3, 11);
}

static void has_nothing(void)
{
    uint8_t n;

    for (n = 0; n != THINGS; ++n)
        things[n].has[0] = things[n].has[1] = 0xFF;
}

/* The card is read with the interrupts off: the ROM's code for the card and the
 * player for the AY both change MMU7. */
uint8_t level_load(uint8_t n)
{
    uint8_t r, i;

    if (loaded != n) {
        intrinsic_di();
        r = load_group(GROUP_LEVEL1 + n - 1);
        if (r == SPO_OK)
            r = own_read((n - 1) * BLOCK, PAGE_MASKS, (uint16_t)BLOCK);
        if (r != SPO_OK)
            return r;
        loaded = n;
        level_map();
        front_mark();
        for (i = 0; i != SPRITES_MAX; ++i)
            sprite_make(i);
        RULES(far_ready);
        level_unmap();
        has_nothing();
        intrinsic_ei();
    }
    return SPO_OK;
}

/* --- play ----------------------------------------------------------------- */

static void sounds_play(void)
{
    uint8_t i, n;

    for (i = 0; i != sound_count; ++i) {
        n = sounds[i];
        if (n & 0x80)
            play_tune(n & 0x7F);
        else
            play_effect(n);
    }
    sound_count = 0;
}

static uint8_t shown[9];

static void status_check(void)
{
    uint8_t i, *p = shown, change = 0, v;

    for (i = 0; i != 9; ++i, ++p) {
        v = i < 6 ? score[i] : i == 6 ? lives : i == 7 ? ammo : bombs;
        if (*p != v) {
            *p = v;
            change = 1;
        }
    }
    if (change)
        status_draw();
}

/* A pass of the rules, in 48ths of a frame at 50 Hz: 2 frames, always. The
 * original has the same speed when it is not busy. */
#define PASS_LENGTH 96

static uint8_t carry, last_frame;

static void pass_show(void)
{
    uint8_t step = sixty ? 40 : 48, d;
    uint16_t t = carry;

    do {
        d = frames - last_frame;
        last_frame += d;
        if (d > 4)
            d = 4;                      /* after a load */
        if (d > 1)
            late += d - 1;
        if (!d)
            d = 1, ++last_frame;
        t += (uint16_t)d * step;
        view_things(t >= PASS_LENGTH ? 255 : (uint8_t)((t << 8) / PASS_LENGTH), 0);
    } while (t < PASS_LENGTH);
    t -= PASS_LENGTH;
    carry = t > 47 ? 0 : (uint8_t)t;
}

static void room_show(void)
{
    things_take(1);
    view_room();
    status_check();
    last_frame = frames;
    carry = 0;
}

static void pause(void)
{
    while (key(0xDF, 1)) ;
    while (!key(0xDF, 1)) ;
    while (key(0xDF, 1)) ;
    last_frame = frames;
}

/* The original's two secret chords. */
static void cheats(void)
{
    if ((half_row(0xFE) & 0x1F) == 0x17 && (half_row(0xFD) & 0x1F) == 0x1D
        && (half_row(0xF7) & 0x1F) == 0x1B) {
        play_tune(1);
        cheat_infinite ^= 0xFF;
    }
    if (all_levels && (half_row(0x7F) & 0x1F) == 0x16 && (half_row(0xBF) & 0x1F) == 0x16
        && (half_row(0xDF) & 0x1F) == 0x0F) {
        play_tune(1);
        cheat_through = 0xFF;
    }
}

/* Plays the level. 1: it is done. 0: the game is over. */
static uint8_t level_play(void)
{
    uint8_t r;

    for (;;) {
        if (key(0xFB, 4))
            return 0;
        cheats();
        if (key(0xDF, 1))
            pause();
        keys_read();
        intrinsic_di();
        rnd_ticks = clock;
        intrinsic_ei();
        RULES(far_pass);
        ++passes;
        things_take(0);
        sounds_play();
        status_check();
        pass_show();
        r = (uint8_t)(uint16_t)RULES(far_after);
        sounds_play();
        switch (r) {
        case AFTER_LEVEL:
            return 1;
        case AFTER_GAME_OVER:
            return 0;
        case AFTER_DEATH:
            RULES(far_respawn);
            sounds_play();
            room_show();
            break;
        case AFTER_ROOM:
            room_show();
            break;
        case AFTER_UP:
        case AFTER_DOWN:
            things_take(1);
            view_scroll(r == AFTER_DOWN);
            last_frame = frames;
        }
    }
}

static void wait(uint8_t n)
{
    uint8_t t = ticks;

    while ((uint8_t)(ticks - t) < n)
        ;
}

/* After all levels: a bonus for what is left. */
static void bonus(void)
{
    RULES_SCORE(SC_LIFE);
    while (ammo) {
        --ammo;
        RULES_SCORE(SC_AMMO);
        play_effect(4);
        status_check();
        wait(10);
    }
    while (bombs) {
        --bombs;
        RULES_SCORE(SC_BOMB);
        play_effect(5);
        status_check();
        wait(15);
    }
    while (lives) {
        --lives;
        RULES_SCORE(SC_LIFE);
        play_effect(10);
        status_check();
        wait(20);
    }
}

static void game(void)
{
    if (loaded == level) {
        level_map();
        RULES(far_latches);
        level_unmap();
    }
    RULES(far_new);
    for (;;) {
        view_back(0);
        text_clear();
        if (loaded != level) {
            play_tune(4);
            if (level_load(level) != SPO_OK)
                return;
        }
        level_colours();
        sprites_palette();
        level_map();
        play_tune(TUNE_LEVEL + level);
        RULES(far_begin);
        sounds_play();
        shown[0] = 0xFF;
        room_show();
        if (!level_play()) {
            play_tune(TUNE_OVER);
            FRONT(front_over);
            level_unmap();
            return;
        }
        level_unmap();
        if (levels_done == 3)
            all_levels = 0xFF;
        if (++levels_done == 5) {
            bonus();
            play_tune(TUNE_DONE);
            sp_far16_ptr(front_end, (void *)1, SP_BANK16(BANK_FRONT));
            return;
        }
        if (level == 5 || (level == 4 && !all_levels)) {
            play_tune(TUNE_END);
            sp_far16_ptr(front_end, 0, SP_BANK16(BANK_FRONT));
            return;
        }
        ++level;
    }
}

/* --- the start ------------------------------------------------------------ */

static uint8_t sprite_number(uint16_t at)
{
    uint8_t *p = (uint8_t *)0x6000 + (at & 0x1FFF);

    return (uint8_t)(((p[0] | (uint16_t)p[1] << 8) - L_SPRITES) >> 7);
}

/* The tables of the original that the rules read. */
static void tables_copy(void)
{
    uint8_t i, *to = (uint8_t *)&tables;

    sp_mmu_slot_map(3, PAGE_MAIN);
    for (i = 0; i != 30; ++i)
        *to++ = *((uint8_t *)0x7C7E + i);
    for (i = 0; i != 42; ++i)
        *to++ = *((uint8_t *)0x7EDB + i);
    sp_mmu_slot_map(3, PAGE_MAIN + 1);
    for (i = 0; i != 5; ++i)
        tables.bang[i] = sprite_number(0x92ED + (i << 1));
    for (i = 0; i != 7; ++i)
        tables.walk[i] = sprite_number(0x99D6 + (i << 1));
    for (i = 0; i != 3; ++i)
        tables.enemy_walk[i] = sprite_number(0x9E7D + (i << 1));
    sp_mmu_slot_map(3, 11);
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);

    sixty = sp_video_is_60hz();
    load_group(GROUP_MAIN);
    tables_copy();
    data_in();
    sp_far8(sound_quiet, PAGE_AUDIO);
    sp_mmu_slot_map(7, seven);
    own_read(5 * BLOCK, PAGE_COLOURS, 512);
    own_read(5 * BLOCK + 512, PAGE_BACK, 49152U);
    FRONT(front_open);
    view_open();
    sp_irq_im2_on((void *)(((uint16_t)im2_space + 31) & 0xFFE0), on_frame);
    level_load(1);
    for (;;) {
        FRONT(front_title);
        level = (uint8_t)(uint16_t)FRONT(front_level);
        game();
    }
}
