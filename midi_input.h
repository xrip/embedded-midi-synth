/* Copyright 2026 (c) Ilya Maslennikov aka xrip (https://xrip.ru) */
#pragma once
#include <stdint.h>
#include <string.h>

static void midi_engine_event(const midi_command_t *message);

static struct {
    uint8_t status, first, pending;
#ifdef MIDI_SYNTH_MT32
    uint8_t mt32, assigned, channels[9];
    uint8_t sysex_len, in_sysex;
    uint8_t sysex[31]; /* Four prefix bytes, address, system area and checksum. */
#endif
} midi_input;

static inline void midi_input_reset(void) {
    memset(&midi_input, 0, sizeof midi_input);
}

#ifdef MIDI_SYNTH_MT32
/* Roland MT-32 ROM preset (0..127) -> closest General MIDI program (0..127). */
static const uint8_t k_mt32_to_gm[128] = {
      0,   1,   2,   4,   5,   5,   4,   3,  /*   0..7   Piano              */
     16,  17,  18,  16,  19,  19,  20,  21,  /*   8..15  Organ / Accordion  */
      6,   6,   6,   7,   7,   7,   8,   8,  /*  16..23  Harpsi / Clav / Cel*/
     62,  63,  62,  63,  38,  39,  38,  39,  /*  24..31  Syn Brass / Bass   */
     88,  89,  52,  92,  97,  99,  98,  54,  /*  32..39  Synth Pads / FX    */
     98,  96,  68, 102,  81, 101,  88,  80,  /*  40..47  Synth / Lead       */
     48,  48,  49,  45,  40,  40,  42,  42,  /*  48..55  Strings            */
     43,  46,  46,  24,  25,  26,  27, 104,  /*  56..63  Bass / Harp / Gtr  */
     32,  32,  33,  34,  36,  37,  35,  35,  /*  64..71  Bass               */
     73,  73,  72,  72,  74,  75,  64,  65,  /*  72..79  Pipe / Sax         */
     66,  67,  71,  71,  68,  69,  70,  22,  /*  80..87  Reed / Harmonica   */
     56,  56,  57,  57,  60,  60,  58,  61,  /*  88..95  Brass              */
     61,  11,  11,  12, 112,   9,  14,  13,  /*  96..103 Brass / Mallet     */
     12, 107, 109,  77,  78,  78,  76,  75,  /* 104..111 Ethnic / Pipe      */
     47, 117, 118, 115, 118, 116, 116, 119,  /* 112..119 Tuned Percussion   */
    115, 112,  55, 124, 123,  55,  98, 115   /* 120..127 Sound Effects      */
};

static void midi_engine_bend_range(uint8_t semitones);

static void midi_detach(uint8_t channel) {
    /* The old receive channel can no longer send pedal-up or note-off. */
    midi_engine_event(&(midi_command_t){0xB0u | channel, 64, 0, 0});
    midi_engine_event(&(midi_command_t){0xB0u | channel, 120, 0, 0});
}

static void midi_set_mt32(uint8_t enabled) {
    if (enabled == midi_input.mt32) return;
    if (midi_input.assigned) {
        for (unsigned part = 1; part <= 9; ++part) midi_detach(part);
        midi_input.assigned = 0;
    }
    midi_input.mt32 = enabled;
    midi_engine_bend_range(enabled ? 12 : 2);
}

static void midi_mt32_assign(void) {
    const uint8_t *data = midi_input.sysex;
    unsigned len = midi_input.sysex_len;
    if (len < 9 || data[0] != 0x41 ||
        data[2] != 0x16 || data[3] != 0x12 || data[4] != 0x10 || data[5] != 0) return;
    unsigned sum = 0;
    for (unsigned i = 4; i < len; ++i) sum += data[i];
    if (sum & 127) return;

    for (unsigned i = 7; i + 1 < len; ++i) {
        unsigned offset = data[6] + i - 7;
        if (offset < 0x0D || offset > 0x15 || data[i] > 16) continue;
        if (!midi_input.assigned) {
            midi_detach(0);
            for (unsigned ch = 10; ch < 16; ++ch) midi_detach(ch);
            for (unsigned j = 0; j < 9; ++j) midi_input.channels[j] = j + 1;
            midi_input.assigned = 1;
        }
        unsigned part = offset - 0x0D;
        if (midi_input.channels[part] != data[i]) {
            midi_detach(part + 1);
            midi_input.channels[part] = data[i];
        }
    }
}

static void midi_sysex_data(uint8_t byte) {
    uint8_t *s = midi_input.sysex;
    if (midi_input.sysex_len >= sizeof midi_input.sysex) {
        midi_input.in_sysex = 0;
        return;
    }
    s[midi_input.sysex_len++] = byte;
    if (midi_input.sysex_len != 4) return;
    if (s[0] == 0x41 && s[3] == 0x12) {
        if (s[2] == 0x16) midi_set_mt32(1);
        if (s[2] == 0x42) midi_set_mt32(0);
    } else if (s[0] == 0x7E && s[2] == 9 && (s[3] == 1 || s[3] == 3)) {
        midi_set_mt32(0);
    }
}
#endif

static inline unsigned midi_default_bend(void) {
#ifdef MIDI_SYNTH_MT32
    if (midi_input.mt32) return 12;
#endif
    return 2;
}

static inline void parse_midi(const midi_command_t *message) {
#ifdef MIDI_SYNTH_MT32
    if (midi_input.mt32) {
        midi_command_t event = *message;
        if ((event.command & 0xF0) == 0xC0) event.note = k_mt32_to_gm[event.note & 127];
        if (!midi_input.assigned) {
            midi_engine_event(&event);
            return;
        }
        for (unsigned part = 0; part < 9; ++part) {
            if (midi_input.channels[part] == (message->command & 15)) {
                event.command = (message->command & 0xF0) | (part + 1);
                midi_engine_event(&event);
            }
        }
        return;
    }
#endif
    midi_engine_event(message);
}

/* Real-time bytes can occur inside a message, including SysEx. */
static inline void midi_write_byte(uint8_t byte) {
    if (byte >= 0xF8) return;
    if (byte & 0x80) {
        midi_input.status = byte < 0xF0 ? byte : 0;
        midi_input.pending = 0;
#ifdef MIDI_SYNTH_MT32
        if (byte == 0xF7 && midi_input.in_sysex) midi_mt32_assign();
        midi_input.in_sysex = byte == 0xF0;
        midi_input.sysex_len = 0;
#endif
        return;
    }
    uint8_t status = midi_input.status;
    if (!status) {
#ifdef MIDI_SYNTH_MT32
        if (midi_input.in_sysex) midi_sysex_data(byte);
#endif
        return;
    }
    if ((status & 0xE0) == 0xC0) {
        parse_midi(&(midi_command_t){status, byte, 0, 0});
    } else if (!midi_input.pending) {
        midi_input.first = byte;
        midi_input.pending = 1;
    } else {
        midi_input.pending = 0;
        parse_midi(&(midi_command_t){status, midi_input.first, byte, 0});
    }
}
