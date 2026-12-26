/* Copyright 2026 (c) Ilya Maslennikov aka xrip (https://xrip.ru) */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "general-midi.h"
#include "midi_waves.h"

#define MAX_MIDI_VOICES 32
#define MIDI_CHANNELS 16
#define MIDI_BLOCK_SAMPLES 16
#define DRUM_BODY_GAIN 96u
#define DRUM_PUNCH_GAIN 64u
#define DRUM_INC_SNARE SINE_STEP24(32212255u)
#define DRUM_INC_RIDE SINE_STEP24(89478485u)
#define DRUM_INC_COWBELL SINE_STEP24(143165577u)

enum { SINE_RELEASED, SINE_KEY_DOWN, SINE_PEDAL_HELD };

typedef struct {
    uint8_t  channel;
    uint8_t  note;
    uint8_t  velocity;
    uint8_t  velocity_base;
    uint8_t  decay_shift;
    uint8_t  sustain_level;
    uint8_t  attack_target;
    uint8_t  timbre;     /* wave_id (0..5) for melodic, drum_type for channel 9 */
    uint16_t pan_l_q8;
    uint16_t pan_r_q8;
    uint16_t sample_pos;
    uint8_t  held;
    uint8_t  program;   /* Preserve the envelope across program changes. */
    uint32_t phase;
    uint32_t phase_inc;
    union {
        struct {
            int32_t gain_q8;
            int32_t gain_inc;
        } mel;
        struct {
            uint32_t env;
            uint32_t punch;
        } drum;
    } u;
} midi_voice_t;

typedef struct {
    uint16_t bend;
    uint16_t pitch_q14;
    uint8_t  program;
    uint8_t  volume;
    uint8_t  expression;
    uint8_t  pan;
    uint8_t  bend_range; /* semitones (GM default 2, set via RPN 0,0) */
    uint8_t  rpn_flags;  /* bit 0: RPN MSB==0, bit 1: RPN LSB==0 */
} midi_channel_t;

typedef struct __attribute__((packed)) {
    uint8_t command;
    uint8_t note;
    uint8_t velocity;
    uint8_t other;
} midi_command_t;
#include "../midi_input.h"

static midi_voice_t midi_voices[MAX_MIDI_VOICES];
#define SINE_CHANNEL_INIT {8192, 16384, 0, 100, 127, 64, 2, 0}
static midi_channel_t midi_channels[MIDI_CHANNELS] = {
    SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT,
    SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT,
    SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT,
    SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT, SINE_CHANNEL_INIT
};
static uint32_t active_voice_bitmask;
static uint16_t channels_sustain_bitmask;
static uint32_t noise_seed = 0x7EC80000u;
static int16_t metal_d1, metal_d2;

#define IS_ACTIVE_VOICE(i) (active_voice_bitmask & (1u << (i)))

static inline void midi_reset(void) {
    midi_input_reset();
    active_voice_bitmask = channels_sustain_bitmask = 0;
    noise_seed = 0x7EC80000u;
    metal_d1 = metal_d2 = 0;
    for (unsigned ch = 0; ch < MIDI_CHANNELS; ++ch) {
        midi_channels[ch] = (midi_channel_t)SINE_CHANNEL_INIT;
    }
}
#undef SINE_CHANNEL_INIT

#ifndef __fast_mul
#define __fast_mul(a, b) ((a) * (b))
#endif

#if !defined(MIDI_SYNTH_HAVE_SMULWB)
  #if defined(__ARM_FEATURE_DSP)            /* Cortex-M4 / M7 / M33 (+DSP) */
    #define MIDI_SYNTH_HAVE_SMULWB 1
  #else
    #define MIDI_SYNTH_HAVE_SMULWB 0
  #endif
#endif
#if MIDI_SYNTH_HAVE_SMULWB

  static INLINE int32_t midi_smulwb(int32_t a, int32_t b) {
      int32_t r;
      __asm__("smulwb %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
      return r;
  }
  #define MIDI_MULH_Q16(a, b)  midi_smulwb((int32_t)(a), (int32_t)(b))
  #define MIDI_SAT_S16(x)      __builtin_arm_ssat((x), 16)
#else
  #define MIDI_MULH_Q16(a, b)  ((int32_t) __fast_mul((a), (b)) >> 16)
  #define MIDI_SAT_S16(x)      (__builtin_expect((x) > 32767, 0) ? 32767 : \
                                __builtin_expect((x) < -32768, 0) ? -32768 : (x))
#endif

#if defined(__ARM_ARCH_6M__)
static const uint8_t midi_debruijn_ctz[32] = {
     0,  1, 28,  2, 29, 14, 24,  3, 30, 22, 20, 15, 25, 17,  4,  8,
    31, 27, 13, 23, 21, 19, 16,  7, 26, 12, 18,  6, 11,  5, 10,  9
};
static INLINE uint32_t midi_ctz32(uint32_t x) {
    return midi_debruijn_ctz[((uint32_t)(x & (0u - x)) * 0x077CB531U) >> 27];
}
#else
  #define midi_ctz32(x) ((uint32_t) __builtin_ctz(x))
#endif

static INLINE int32_t sine_mul_q8_i32(int32_t a, uint16_t b) {
    return __fast_mul(a, (int32_t) b) >> 8;
}

static inline uint16_t pan_left_q8(uint8_t pan) {
    if (pan <= 64u) { return 256u; }
    uint32_t x = 127u - (uint32_t)pan;
    return (uint16_t)((x << 2) + ((x + 8u) >> 4));
}

static inline uint16_t pan_right_q8(uint8_t pan) {
    return (pan >= 64u) ? 256u : (uint16_t)((uint32_t)pan << 2);
}

static inline void sine_pan(midi_voice_t *v, uint8_t pan) {
    v->pan_l_q8 = pan_left_q8(pan);
    v->pan_r_q8 = pan_right_q8(pan);
}

static uint16_t calc_pitch_bend_q14(uint32_t bend, uint8_t bend_range) {
    if (bend == 8192u || bend_range == 0u) {
        return 16384u;
    }
    int32_t diff = (int32_t)bend - 8192;
    int32_t delta = diff * bend_range;
    int32_t pos = 3072 + ((delta + 16) >> 5);
    if (pos <= 0) {
        return k_pitch_bend_q14[0];
    }
    if (pos >= 6144) {
        return k_pitch_bend_q14[24];
    }
    uint32_t idx = (uint32_t)pos >> 8;
    uint32_t frac = (uint32_t)pos & 255u;
    uint32_t a = k_pitch_bend_q14[idx];
    uint32_t b = k_pitch_bend_q14[idx + 1u];
    return (uint16_t)(a + (((b - a) * frac) >> 8));
}

static inline uint32_t calc_note_inc(uint8_t note, uint16_t pitch_q14) {
    uint32_t base = k_note_phase_inc[note];
    if (pitch_q14 == 16384u) return base;
    return ((base >> 15) * pitch_q14 << 1) + ((base & 0x7FFFu) * pitch_q14 >> 14);
}

static inline uint32_t chan_level(const midi_channel_t *ch) {
    return (ch->volume * ch->expression) >> 7;
}

static inline void set_gain_ramp(midi_voice_t *v) {
    v->u.mel.gain_inc = (((int32_t)v->velocity << 8) - v->u.mel.gain_q8) >> 8;
}

static inline uint8_t scale_sustain(uint8_t vel, uint8_t sustain_level) {
    return (uint8_t)(((uint32_t)vel * sustain_level * 328u) >> 16);
}

static uint8_t melodic_velocity(const midi_voice_t *v) {
    const gm_envelope_t *env = &gm_envelopes[v->program];
    uint32_t vel = (chan_level(&midi_channels[v->channel]) * v->velocity_base) >> 7;
    vel = (vel * env->gain) >> 7;
    if (v->note < 60) {
        uint32_t floor = v->timbre == 0 ? 102u : 154u;
        uint32_t trim = v->note <= 24 ? floor : floor + ((v->note - 24u) * (256u - floor) * 114u >> 12);
        vel = (vel * trim) >> 8;
    }
    return vel > 255 ? 255 : (uint8_t)vel;
}

static int find_voice(uint8_t ch, uint8_t note) {
    for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
        unsigned i = midi_ctz32(mask);
        if (midi_voices[i].channel == ch && midi_voices[i].note == note) return (int)i;
    }
    return -1;
}

static unsigned alloc_voice_slot(uint8_t ch, uint8_t note) {
    int old = find_voice(ch, note);
    if (old >= 0) return (unsigned)old;
    if (~active_voice_bitmask) return midi_ctz32(~active_voice_bitmask);

    /* Reuse quiet release tails before held notes. Protect percussion attacks. */
    unsigned best = 0, score = UINT32_MAX;
    for (unsigned i = 0; i < MAX_MIDI_VOICES; ++i) {
        const midi_voice_t *v = &midi_voices[i];
        unsigned rank = v->velocity + (v->channel == 9 ? 512u : v->held ? 256u : 0u);
        if (rank < score) {
            score = rank;
            best = i;
        }
    }
    return best;
}

static void release_voice(unsigned slot) {
    midi_voice_t *v = &midi_voices[slot];
    v->held = SINE_RELEASED;
    if (v->channel == 9) {
        active_voice_bitmask &= ~(1u << slot);
        return;
    }
    v->attack_target = v->sustain_level = 0;
    v->decay_shift = 2;
    if (v->velocity) v->velocity -= (v->velocity >> 2) | 1u;
    set_gain_ramp(v);
}

static void note_off(unsigned slot) {
    if (midi_voices[slot].held != SINE_KEY_DOWN) return;
    if (channels_sustain_bitmask & (1u << midi_voices[slot].channel)) {
        midi_voices[slot].held = SINE_PEDAL_HELD;
    } else {
        release_voice(slot);
    }
}

static void set_sustain(uint8_t ch, int down) {
    if (down) {
        channels_sustain_bitmask |= 1u << ch;
        return;
    }
    channels_sustain_bitmask &= ~(1u << ch);
    for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
        unsigned i = midi_ctz32(mask);
        if (midi_voices[i].channel == ch && midi_voices[i].held == SINE_PEDAL_HELD) release_voice(i);
    }
}

static void update_channel_gain(uint8_t ch) {
    for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
        midi_voice_t *v = &midi_voices[midi_ctz32(mask)];
        if (v->channel != ch || !v->held || ch == 9) continue;
        uint8_t vel = melodic_velocity(v);
        v->sustain_level = scale_sustain(vel, gm_envelopes[v->program].sustain_level);
        if (v->attack_target && vel > v->velocity) {
            v->attack_target = vel;
        } else if (v->sustain_level || vel < v->velocity) {
            v->attack_target = 0;
            v->velocity = vel;
            set_gain_ramp(v);
        }
    }
}

static void update_pitch(uint8_t ch) {
    midi_channel_t *c = &midi_channels[ch];
    c->pitch_q14 = calc_pitch_bend_q14(c->bend, c->bend_range);
    if (ch == 9) return;
    for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
        midi_voice_t *v = &midi_voices[midi_ctz32(mask)];
        if (v->channel == ch) v->phase_inc = calc_note_inc(v->note, c->pitch_q14);
    }
}

#ifdef MIDI_SYNTH_MT32
static void midi_engine_bend_range(uint8_t semitones) {
    for (unsigned ch = 0; ch < MIDI_CHANNELS; ++ch) {
        midi_channels[ch].bend_range = semitones;
        update_pitch(ch);
    }
}
#endif

static void note_on(uint8_t ch, uint8_t note, uint8_t velocity) {
    midi_channel_t *c = &midi_channels[ch];
    uint8_t drum = DRUM_T_GENERIC;
    if (ch == 9 && note >= 35 && note <= 81) {
        drum = drum_type_map[note - 35];
        if (drum == DRUM_T_HIHAT_C) {
            for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
                unsigned i = midi_ctz32(mask);
                if (midi_voices[i].channel == 9 && midi_voices[i].timbre == DRUM_T_HIHAT_O)
                    active_voice_bitmask &= ~(1u << i);
            }
        }
    }
    unsigned slot = alloc_voice_slot(ch, note);
    active_voice_bitmask &= ~(1u << slot);
    midi_voice_t *v = &midi_voices[slot];
    v->channel = ch;
    v->note = note;
    v->program = c->program;
    v->held = SINE_KEY_DOWN;
    v->velocity_base = velocity;
    v->phase = v->sample_pos = 0;
    v->phase_inc = calc_note_inc(note, c->pitch_q14);
    sine_pan(v, c->pan);
    if (ch == 9) {
        v->timbre = drum;
        if (drum == DRUM_T_SNARE) v->phase_inc = DRUM_INC_SNARE;
        if (drum == DRUM_T_RIDE) v->phase_inc = DRUM_INC_RIDE;
        if (drum == DRUM_T_COWBELL) v->phase_inc = DRUM_INC_COWBELL;
        v->velocity = (chan_level(c) * velocity) >> 7;
        v->u.drum.env = ((v->velocity * DRUM_BODY_GAIN) >> 7) << 16;
        v->u.drum.punch = ((v->velocity * DRUM_PUNCH_GAIN) >> 7) << 16;
        v->decay_shift = drum_decay[drum];
    } else {
        /* Limit upper harmonics on high notes. */
        v->timbre = note > 84 ? 0 : k_gm_wave[v->program];
        const gm_envelope_t *env = &gm_envelopes[v->program];
        uint8_t vel = melodic_velocity(v);
        v->sustain_level = scale_sustain(vel, env->sustain_level);
        v->attack_target = env->attack_shift ? vel : 0;
        v->velocity = env->attack_shift ? 0 : vel;
        v->decay_shift = env->attack_shift ? env->attack_shift : env->decay_shift;
        v->u.mel.gain_q8 = 0;
        v->u.mel.gain_inc = v->velocity;
    }
    active_voice_bitmask |= 1u << slot;
}

static void control_change(uint8_t ch, uint8_t cc, uint8_t value) {
    midi_channel_t *c = &midi_channels[ch];
    switch (cc) {
    case 7: c->volume = value; update_channel_gain(ch); break;
    case 11: c->expression = value; update_channel_gain(ch); break;
    case 10:
        c->pan = value;
        for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
            midi_voice_t *v = &midi_voices[midi_ctz32(mask)];
            if (v->channel == ch) sine_pan(v, value);
        }
        break;
    case 64: set_sustain(ch, value >= 64); break;
    case 98:
    case 99: c->rpn_flags = 0; break;
    case 100: c->rpn_flags = (c->rpn_flags & 1u) | (value == 0 ? 2u : 0u); break;
    case 101: c->rpn_flags = (c->rpn_flags & 2u) | (value == 0 ? 1u : 0u); break;
    case 6:
        if (c->rpn_flags == 3) {
            c->bend_range = value > 12 ? 12 : value;
            update_pitch(ch);
        }
        break;
    case 120:
    case 123:
        for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
            unsigned i = midi_ctz32(mask);
            if (midi_voices[i].channel != ch) continue;
            if (cc == 120) active_voice_bitmask &= ~(1u << i);
            else note_off(i);
        }
        break;
    case 121:
        set_sustain(ch, 0);
        c->expression = 127;
        c->rpn_flags = 0;
        c->bend = 8192;
        c->bend_range = midi_default_bend();
        update_pitch(ch);
        update_channel_gain(ch);
        break;
    }
}

static void midi_engine_event(const midi_command_t *event) {
    uint8_t ch = event->command & 15u;
    uint8_t d1 = event->note & 127u, d2 = event->velocity & 127u;
    switch (event->command >> 4) {
    case 9:
        if (d2) { note_on(ch, d1, d2); break; }
        /* fall through */
    case 8: {
        int slot = find_voice(ch, d1);
        if (slot >= 0) note_off((unsigned)slot);
        break;
    }
    case 11: control_change(ch, d1, d2); break;
    case 12: midi_channels[ch].program = d1; break;
    case 14:
        midi_channels[ch].bend = (d2 << 7) | d1;
        update_pitch(ch);
        break;
    }
}

static inline int32_t drum_noise(void) {
    uint32_t s = noise_seed;
    s = (s >> 1) ^ ((0u - (s & 1u)) & 0xD0000001u);
    noise_seed = s;
    return (int32_t)((s >> 8) & 0xFFu) - 128;
}

static inline int32_t drum_metal(void) {
    int32_t n = drum_noise();
    int32_t d1 = n - (int32_t)metal_d1;
    int32_t hp = d1 - (int32_t)metal_d2;
    metal_d1 = (int16_t)n;
    metal_d2 = (int16_t)d1;
    return hp >> 1;
}

static inline int32_t drum_sample(midi_voice_t *v) {
    int32_t amp = (int32_t)((v->u.drum.env + v->u.drum.punch) >> 16);
    v->u.drum.env -= v->u.drum.env >> v->decay_shift;
    v->u.drum.punch -= v->u.drum.punch >> 6;
    uint16_t pos = v->sample_pos++;
    uint32_t inc = v->phase_inc;
    if (v->timbre == DRUM_T_KICK && pos < 512) inc += (inc >> 7) * (512u - pos);
    v->phase += inc;
    int32_t tone = k_midi_waves[0][v->phase >> 23] >> 8;
    switch (v->timbre) {
    case DRUM_T_KICK: return amp * (tone + (pos < 64 ? drum_noise() : 0));
    case DRUM_T_SNARE: return amp * (((drum_noise() * 7 + tone * 3) * 26) >> 8);
    case DRUM_T_TOM: return amp * (tone + (drum_noise() >> 2));
    case DRUM_T_HIHAT_C:
    case DRUM_T_HIHAT_O: return amp * drum_metal();
    case DRUM_T_CRASH: return amp * (drum_metal() + drum_metal());
    case DRUM_T_RIDE: return amp * ((tone + drum_metal()) >> 1);
    case DRUM_T_COWBELL: return amp * tone;
    default: return amp * drum_noise();
    }
}

static inline int advance_envelope(midi_voice_t *v) {
    if (v->attack_target) {
        v->velocity += ((v->attack_target - v->velocity) >> v->decay_shift) | 1;
        if (v->velocity >= v->attack_target) {
            v->velocity = v->attack_target;
            v->attack_target = 0;
            v->decay_shift = gm_envelopes[v->program].decay_shift;
        }
    } else if (v->velocity > v->sustain_level) {
        v->velocity -= ((v->velocity - v->sustain_level) >> v->decay_shift) | 1;
    }
    set_gain_ramp(v);
    return v->velocity || v->u.mel.gain_q8 >= 256 || (v->held && gm_envelopes[v->program].sustain_level);
}

#ifdef MIDI_SYNTH_M0
_Static_assert(offsetof(midi_voice_t, pan_l_q8) == 8 && offsetof(midi_voice_t, pan_r_q8) == 10 &&
               offsetof(midi_voice_t, phase) == 16 && offsetof(midi_voice_t, phase_inc) == 20 &&
               offsetof(midi_voice_t, u.mel.gain_q8) == 24 && offsetof(midi_voice_t, u.mel.gain_inc) == 28,
               "MIDI assembly voice layout");
extern void midi_melodic16_m0(midi_voice_t *, const int16_t *, int32_t *, int32_t *);
#endif

static inline void mix_melodic(midi_voice_t *v, int32_t *left, int32_t *right, unsigned count) {
    const int16_t *wave = k_midi_waves[v->timbre];
#ifdef MIDI_SYNTH_M0
    if (count == MIDI_BLOCK_SAMPLES) {
        midi_melodic16_m0(v, wave, left, right);
        return;
    }
#endif
    for (unsigned i = 0; i < count; ++i) {
        int16_t sample = wave[v->phase >> 23];
        v->phase += v->phase_inc;
        v->u.mel.gain_q8 += v->u.mel.gain_inc;
        int32_t value = MIDI_MULH_Q16(v->u.mel.gain_q8, sample);
        if (right) {
            left[i] += sine_mul_q8_i32(value, v->pan_l_q8);
            right[i] += sine_mul_q8_i32(value, v->pan_r_q8);
        } else {
            left[i] += value;
        }
    }
}

static inline void sine_render(int16_t *out_l, int16_t *out_r, unsigned count) {
    int32_t mono[MIDI_BLOCK_SAMPLES] = {0};
    int32_t left[MIDI_BLOCK_SAMPLES] = {0};
    int32_t right[MIDI_BLOCK_SAMPLES] = {0};
    for (uint32_t mask = active_voice_bitmask; mask; mask &= mask - 1) {
        unsigned slot = midi_ctz32(mask);
        midi_voice_t *v = &midi_voices[slot];
        if (v->channel == 9) {
            for (unsigned i = 0; i < count; ++i) {
                int32_t value = drum_sample(v);
                left[i] += sine_mul_q8_i32(value, v->pan_l_q8);
                right[i] += sine_mul_q8_i32(value, v->pan_r_q8);
            }
            if (v->u.drum.env < (1u << 16)) active_voice_bitmask &= ~(1u << slot);
            continue;
        }
        int centered = v->pan_l_q8 == 256 && v->pan_r_q8 == 256;
        /* A caller can mix single frames and blocks across an envelope boundary. */
        for (unsigned i = 0; i < count;) {
            if (v->sample_pos == 256) {
                v->sample_pos = 0;
                if (!advance_envelope(v)) {
                    active_voice_bitmask &= ~(1u << slot);
                    break;
                }
            }
            unsigned n = 256u - v->sample_pos;
            if (n > count - i) n = count - i;
            mix_melodic(v, centered ? mono + i : left + i, centered ? NULL : right + i, n);
            v->sample_pos += n;
            i += n;
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        out_l[i] = MIDI_SAT_S16((mono[i] + left[i]) >> 2);
        out_r[i] = MIDI_SAT_S16((mono[i] + right[i]) >> 2);
    }
}

static INLINE void midi_sample_stereo(int16_t *left, int16_t *right) {
    sine_render(left, right, 1);
}

static INLINE void midi_render16(int16_t left[16], int16_t right[16]) {
    sine_render(left, right, MIDI_BLOCK_SAMPLES);
}
