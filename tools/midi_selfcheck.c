// Run build/midi_selfcheck after each build. No external sound bank is required.
//
//   wavetable (16-bit):   powershell -File build.ps1 -Target midi_selfcheck
//   wavetable (µ-law):    powershell -File build.ps1 -Target midi_selfcheck -Define MIDI_SYNTH_MULAW
//   sine backend:         powershell -File build.ps1 -Target midi_selfcheck -Define MIDI_SYNTH_SINE
#include <stdint.h>
#undef NDEBUG
#include <assert.h>

#define INLINE inline           // emulator convention: code writes `static INLINE`
#define SOUND_FREQUENCY 22050
#define __not_in_flash(x)       // sine-backend table attribute; no-op on host
#ifndef MIDI_SYNTH_SINE
#define WT_BANK_EXTERN          // skip the .incbin embed; supply a stub bank below
#endif
#include "../examples/rp2040/general-midi.c.inl"

#ifndef MIDI_SYNTH_SINE
_Alignas(4) const uint8_t gm_bank_blob[64] = {0};

static void test_bank(void) {
    static const gm_bank_header_t header = {.instrument_count = 1, .wave_count = 1};
    static const gm_instrument_t instrument = {.region_count = 1};
    static const gm_region_t region = {
        .key_high = 127, .vel_high = 127, .root_key = 60, .pan = 12,
        .gain_q16 = GM_ONE_Q16, .attack_step_q16 = GM_ONE_Q16
    };
    static const gm_wave_t wave = {.frame_count = 8, .base_step_q16 = GM_ONE_Q16};
    static const gm_pcm_t pcm[8] = {0};
    g_bank = (gm_bank_view_t){&header, &instrument, &region, &wave, pcm};
}
#endif

static void send(uint8_t status, uint8_t data1, uint8_t data2) {
    parse_midi(&(midi_command_t){status, data1, data2, 0});
}

static void bytes(const uint8_t *data, unsigned size) {
    for (unsigned i = 0; i < size; ++i) midi_write_byte(data[i]);
}

static void check_input(void) {
    midi_reset();
    send(0xB1, 64, 127);
    const uint8_t stream[] = {
        0xF0, 0x41, 0x10, 0x16, 0x12, 0x10, 0, 0x0D, 0, 0xF8, 0x63, 0xF7,
        0xC0, 8, 0xFE, 59, 0x90, 60, 100, 61, 110
    };
    bytes(stream, sizeof stream);
#ifdef MIDI_SYNTH_MT32
    const unsigned ch = 1, program = 24, bend = 12;
    const uint8_t invalid[] = {0xF0, 0x41, 16, 0x16, 0x12, 16, 0, 13, 1, 0, 0xF7};
    bytes(invalid, sizeof invalid);
    assert(midi_input.assigned && midi_input.channels[0] == 0);
#else
    const unsigned ch = 0, program = 59, bend = 2;
#endif
#ifdef MIDI_SYNTH_SINE
    assert(midi_channels[ch].program == program && midi_channels[ch].bend_range == bend);
    assert(active_voice_bitmask == 3 && midi_voices[1].channel == ch);
#else
    assert(g_channels[ch].program == program && g_channels[ch].bend_range_cents == (int)bend * 100);
    assert(g_active_mask == 3 && g_voices[1].channel == ch);
#endif
    send(0x80, 60, 0);
#ifdef MIDI_SYNTH_SINE
    assert(!midi_voices[0].held);
#else
    assert(g_voices[0].amp_stage == WT_RELEASE);
#endif
#ifdef MIDI_SYNTH_MT32
    const uint8_t layered[] = {0xF0, 0x41, 16, 0x16, 0x12, 16, 0, 14, 0, 16, 82, 0xF7};
    bytes(layered, sizeof layered);
    send(0xC0, 8, 0);
#ifdef MIDI_SYNTH_SINE
    assert(midi_channels[1].program == 16 && midi_channels[2].program == 16);
#else
    assert(g_channels[1].program == 16 && g_channels[2].program == 16);
#endif
    assert(midi_input.channels[2] == 16);
#endif
    const uint8_t gm[] = {0xF0, 0x7E, 0x7F, 9, 1, 0xF7};
    bytes(gm, sizeof gm);
    assert(midi_default_bend() == 2);
    midi_reset();
}

#ifdef MIDI_SYNTH_SINE
static void check_sine(void) {
    int16_t l[16], r[16], a, b;
    send(0xC0, 16, 0);
    send(0x90, 60, 110);
    assert(midi_voices[0].timbre == 5);
    send(0xB0, 101, 0);
    send(0xB0, 100, 0);
    send(0xB0, 6, 12);
    send(0xE0, 127, 127);
    assert(midi_voices[0].phase_inc == 2 * k_note_phase_inc[60]);
    send(0xB0, 64, 127);
    send(0x80, 60, 0);
    send(0x90, 62, 110);
    send(0xB0, 64, 0);
    assert(!midi_voices[0].held && midi_voices[1].held);
    send(0x99, 46, 110);
    send(0x99, 42, 110);
    assert(find_voice(9, 46) < 0 && find_voice(9, 42) >= 0);
    midi_reset();
    for (unsigned i = 0; i < 33; ++i) send(0x90, 40 + i, 100);
    assert(active_voice_bitmask == UINT32_MAX && find_voice(0, 72) >= 0);

    midi_reset();
    send(0x90, 60, 110);
    midi_render16(l, r);
    midi_reset();
    send(0x90, 60, 110);
    for (unsigned i = 0; i < 16; ++i) {
        midi_sample_stereo(&a, &b);
        assert(a == l[i] && b == r[i]);
    }
    midi_reset();
}
#endif

int main(void) {
#ifndef MIDI_SYNTH_SINE
    test_bank();
#else
    check_sine();
#endif
    check_input();
    send(0x90, 60, 100);
    send(0x91, 60, 100);
    send(0xB0, 10, 127);
#ifdef MIDI_SYNTH_SINE
    assert(midi_voices[0].pan_l_q8 == 0 && midi_voices[1].pan_l_q8 == 256);
#else
    assert(g_voices[0].pan_l_q15 == g_pan_l_q15[127]);
    assert(g_voices[1].pan_l_q15 == g_pan_l_q15[76]);
#endif
    send(0xB0, 10, 0);
    send(0xB0, 64, 127);
    send(0x80, 60, 0);
    send(0x90, 61, 100);
    send(0xB0, 121, 0);
#ifdef MIDI_SYNTH_SINE
    assert(midi_voices[0].pan_r_q8 == 0);
    assert(!(channels_sustain_bitmask & 1u) && midi_voices[0].decay_shift == 2);
    assert(midi_voices[2].decay_shift == 7);
#else
    assert(g_voices[0].pan_r_q15 == g_pan_r_q15[12]);
    assert(!g_channels[0].sustain && g_voices[0].amp_stage == WT_RELEASE);
    assert(g_voices[2].amp_stage != WT_RELEASE);
#endif
    send(0xB0, 120, 0);
#ifdef MIDI_SYNTH_SINE
    assert(active_voice_bitmask == 2u);
#else
    assert(g_active_mask == 2u);
#endif
    int16_t s[2];
    midi_sample(s);
    midi_cache_release();
    return 0;
}
