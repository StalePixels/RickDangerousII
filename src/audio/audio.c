/* The player for the AY. A voice makes one note: its volume goes up, down to
 * a level, and away, and its pitch can swing. A channel reads patterns and
 * gives notes to its voice. An effect is a voice by itself. */
#include "audio/audio.h"

#ifdef SOUND_HOST
extern uint8_t sound_mem[0x2000];
#define DATA(a) (sound_mem + (uint16_t)((a) - 0xC000))
#define SEND(r, v) (ay[r] = (v))
#else
#include <arch/zxn.h>
#define DATA(a) ((uint8_t *)((uint16_t)(a) + 0x2000))
#define SEND(r, v) (ay[r] = (v), IO_FFFD = (r), IO_BFFD = (v))
#endif

/* Addresses of the original. */
#define T_TUNES     0xC2C0      /* 3 orders each */
#define T_PATTERN_L 0xC444
#define T_PATTERN_H 0xC47A
#define T_ORNAMENTS 0xC4A8      /* 8 bytes each */
#define T_VOICES    0xC4C0      /* 10 bytes each */
#define T_EFFECTS   0xC506      /* 13 bytes each: a voice, a pitch, a length */
#define T_NOTES     0xC672

/* A voice in the data. */
enum { V_ATTACK, V_DECAY, V_SUSTAIN, V_RELEASE, V_PEAK, V_WAIT, V_SWING, V_STEP, V_STEP_HIGH, V_FLAGS };
#define VF_TONE   1
#define VF_NOISE  2
#define VF_FIXED  4             /* one volume, by its length */
#define VF_BUSY   0x80

typedef struct {
    uint8_t tone, noise, both;  /* bits of the mixer */
    uint8_t *def;
    uint16_t pitch, bend, step;
    uint8_t volume, length, wait, swing, flags, stage;
} voice_t;

typedef struct {
    uint16_t order, first, at;
    uint8_t *def;
    uint8_t repeat, transpose, next, time, on, note, ornament;
    uint16_t orn_at;
    uint8_t orn_time, orn_count, orn_state;
    uint8_t voices[8];
} channel_t;

uint8_t ay[14];
uint8_t tune_on;

static voice_t voices[3];
static channel_t channels[3];
static uint8_t mixer, noise, turn;

static uint16_t word(uint16_t a)
{
    uint8_t *p = DATA(a);

    return p[0] | (uint16_t)p[1] << 8;
}

static void play(voice_t *v, uint8_t *def, uint16_t pitch, uint8_t length)
{
    v->def = def;
    v->pitch = pitch;
    v->length = length;
    v->wait = def[V_WAIT];
    v->swing = (def[V_SWING] & 0x7F) >> 1;
    if (!v->swing)
        v->swing = 1;
    v->step = def[V_STEP] | (uint16_t)def[V_STEP_HIGH] << 8;
    v->bend = 0;
    v->flags = def[V_FLAGS];
    mixer |= v->both;
    if (v->flags & VF_TONE)
        mixer &= v->tone;
    if (v->flags & VF_NOISE)
        mixer &= v->noise;
    if (v->flags & VF_FIXED) {
        SEND(13, def[V_ATTACK]);
        SEND(11, def[V_PEAK]);
        SEND(12, 0);
        v->volume = 0xFF;
    } else {
        v->stage = V_ATTACK;
    }
}

static void end(voice_t *v)
{
    v->volume = 0;
    mixer |= v->both;
    v->flags &= ~VF_BUSY;
}

static void swing(voice_t *v)
{
    if (v->wait) {
        if (v->wait == 0xFF || --v->wait)
            return;
    }
    v->bend += v->step;
    if (--v->swing || !v->def[V_SWING])
        return;
    if (v->def[V_SWING] & 0x80) {
        v->wait = 0xFF;
        return;
    }
    v->swing = v->def[V_SWING];
    v->step = -v->step;
}

static void voice_tick(voice_t *v)
{
    uint8_t n;

    if ((mixer & v->both) == v->both)
        return;
    if (v->length && v->length != 0xFF)
        --v->length;
    swing(v);
    if (v->flags & VF_FIXED) {
        if (!v->length)
            end(v);
        return;
    }
    switch (v->stage) {
    case V_ATTACK:
        n = v->volume + v->def[V_ATTACK];
        if (n >= v->def[V_PEAK]) {
            n = v->def[V_PEAK];
            v->stage = V_DECAY;
        }
        v->volume = n;
        break;
    case V_DECAY:
        n = v->volume + v->def[V_DECAY];
        if ((n & 0x80) || n < v->def[V_SUSTAIN]) {
            n = v->def[V_SUSTAIN];
            v->stage = V_SUSTAIN;
        }
        v->volume = n;
        break;
    case V_SUSTAIN:
        if (!v->length)
            v->stage = V_RELEASE;
        break;
    default:
        n = v->volume + v->def[V_RELEASE];
        if (n & 0x80)
            end(v);
        else
            v->volume = n;
    }
}

static void ornament_tick(channel_t *c, voice_t *v)
{
    uint8_t b, *p, n;

    if ((v->flags & VF_BUSY) || !(c->orn_state & 0x80))
        return;
    n = c->orn_state & 0x3F;
    if (!n) {
        c->orn_state = 0;
        return;
    }
    if (!(c->orn_state & 0x40)) {
        if (--c->orn_time)
            return;
        if (--c->orn_count) {
            ++c->orn_at;
            b = *DATA(c->orn_at);
            c->orn_time = b & 7;
            n = c->note + (b >> 3);
            goto pitch;
        }
    }
    p = DATA(T_ORNAMENTS + (uint8_t)(n << 3));
    if (!(*p & 0x80) && !(c->orn_state & 0x40)) {
        c->orn_count = 1;
        return;
    }
    c->orn_state &= ~0x40;
    c->orn_time = (*p >> 3) & 7;
    c->orn_count = (*p & 7) + 1;
    c->orn_at = T_ORNAMENTS + (uint8_t)(n << 3);
    n = c->note;
pitch:
    v->pitch = word(T_NOTES + (uint8_t)(n << 1));
}

/* A command inside a pattern: a voice, an ornament, or its end. */
static void command(channel_t *c)
{
    uint8_t b = *DATA(c->at);

    if (b < 0x88)
        c->def = DATA(T_VOICES + c->voices[b & 7]);
    else if (b == 0xFF) {
        c->next = 0xFF;
        return;
    } else if (b < 0xC0)
        c->ornament = b & 15;
    else if (b == 0xC2)
        ++c->at;
    else
        c->at += 3;
    ++c->at;
}

static void order_read(channel_t *c)
{
    uint8_t b;

    c->repeat = 1;
    for (;;) {
        b = *DATA(c->order);
        if (b < 0x80)
            break;
        ++c->order;
        if (b == 0xFF) {
            --c->order;
            c->on = 0;
            return;
        }
        if (b == 0xFE)
            c->transpose = *DATA(c->order++);
        else if (b < 0xC0)
            c->repeat = b & 0x1F;
        else
            c->voices[b & 7] = *DATA(c->order++);
    }
    c->next = 0;
    ++c->order;
    c->first = c->at = *DATA(T_PATTERN_L + b) | (uint16_t)*DATA(T_PATTERN_H + b) << 8;
}

static void channel_tick(channel_t *c, voice_t *v)
{
    uint8_t b, *p, counted = 0;
    uint16_t pitch;

    ornament_tick(c, v);
    if (c->next) {
again:
        if (--c->repeat) {
            c->at = c->first;
            c->next = 0;
        } else {
            order_read(c);
            if (!c->on)
                return;
        }
    }
    if (!counted) {
        if (--c->time) {
            if (*DATA(c->at) >= 0x80)
                command(c);
            return;
        }
        counted = 1;
    } else if (--c->time) {
        if (*DATA(c->at) >= 0x80)
            command(c);
        return;
    }
    while ((b = *DATA(c->at)) >= 0x80) {
        command(c);
        if (c->next)
            goto again;
    }
    p = DATA(c->at);
    if (b == 0x7F) {
        c->time = p[1];
        c->at += 2;
        return;
    }
    if (b == 0x7E) {
        pitch = p[1] | (uint16_t)p[2] << 8;
        c->at += 2;
    } else {
        b += c->transpose + 12;
        c->note = b;
        pitch = word(T_NOTES + (uint8_t)(b << 1));
    }
    c->orn_state = c->ornament | 0xC0;
    ++c->at;
    c->time = *DATA(c->at);
    ++c->at;
    if (!(v->flags & VF_BUSY))
        play(v, c->def, pitch, c->time);
}

void *sound_quiet(void)
{
    uint8_t i;

    mixer |= 0x3F;
    SEND(7, mixer);
    for (i = 0; i != 3; ++i) {
        SEND(8 + i, 0);
        voices[i].volume = 0;
        voices[i].flags &= ~VF_BUSY;
        voices[i].both = 9 << i;
        voices[i].tone = ~(1 << i);
        voices[i].noise = ~(8 << i);
    }
    SEND(11, 1);
    SEND(12, 0);
    SEND(13, 0);
    tune_on = 0;
    return 0;
}

void *sound_tune(void *n)
{
    uint8_t i, k;
    channel_t *c = channels;
    uint16_t t = T_TUNES + 6 * (uint8_t)(uint16_t)n;

    sound_quiet();
    for (i = 0; i != 3; ++i, ++c, t += 2) {
        c->order = word(t);
        c->transpose = 0;
        c->ornament = 0;
        c->next = 0xFF;
        c->repeat = 1;
        c->time = 1;
        c->on = 0xFF;
        c->def = DATA(T_VOICES);
        for (k = 0; k != 8; ++k)
            c->voices[k] = k * 10;
    }
    tune_on = 0xFF;
    return 0;
}

void *sound_effect(void *n)
{
    uint8_t i, k = (uint8_t)(uint16_t)n;
    uint8_t *d = DATA(T_EFFECTS + 13 * k);

    if (tune_on)
        return 0;
    for (i = 0; i != 3; ++i)
        if ((mixer & voices[i].both) == voices[i].both)
            break;
    if (i == 3) {               /* no voice is free */
        if (k == 0 || k == 2)
            return 0;
        if (++turn == 3)
            turn = 0;
        i = turn;
    }
    play(&voices[i], d, d[10] | (uint16_t)d[11] << 8, d[12]);
    return 0;
}

void *sound_tick(void)
{
    uint8_t i, r;
    uint16_t w;
    voice_t *v;

    if ((mixer & 0x3F) != 0x3F) {
        for (i = 0; i != 3; ++i)
            voice_tick(&voices[i]);
        SEND(7, mixer);
        r = 0;
        for (i = 0, v = voices; i != 3; ++i, ++v) {
            w = v->pitch + v->bend;
            if (v->flags & VF_NOISE)
                noise = (uint8_t)w;
            SEND(r, (uint8_t)w);
            ++r;
            SEND(r, w >> 8);
            ++r;
        }
        SEND(6, noise >> 3);
        for (i = 0, v = voices; i != 3; ++i, ++v)
            SEND(8 + i, v->volume >> 3);
    }
    if (!tune_on)
        return 0;
    if (!(channels[0].on | channels[1].on | channels[2].on)) {
        tune_on = (mixer & 0x3F) != 0x3F;
        return 0;
    }
    for (i = 0; i != 3; ++i)

            channel_tick(&channels[i], &voices[i]);
    return 0;
}
