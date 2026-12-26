#pragma once
// Drum synthesis types for GM Percussion Map (notes 35-81)
enum drum_type {
    DRUM_T_KICK, // sine + pitch sweep + click
    DRUM_T_SNARE, // noise + tone 200Hz
    DRUM_T_STICK, // very short noise click
    DRUM_T_CLAP, // noise, medium decay, no tone
    DRUM_T_TOM, // sine (pitch from note) + fast decay
    DRUM_T_HIHAT_C, // filtered noise, fast decay
    DRUM_T_HIHAT_O, // filtered noise, slow decay
    DRUM_T_CRASH, // noise + ring mod, slow decay
    DRUM_T_RIDE, // tone + noise, medium decay
    DRUM_T_COWBELL, // pure high tone, fast decay
    DRUM_T_GENERIC, // noise burst (default)
};

// GM Percussion Map: note (35-81) -> synthesis type
static const uint8_t drum_type_map[47] = {
    // 35              36              37              38              39
    DRUM_T_KICK, DRUM_T_KICK, DRUM_T_STICK, DRUM_T_SNARE, DRUM_T_CLAP,
    // 40              41              42              43              44
    DRUM_T_SNARE, DRUM_T_TOM, DRUM_T_HIHAT_C, DRUM_T_TOM, DRUM_T_HIHAT_C,
    // 45              46              47              48              49
    DRUM_T_TOM, DRUM_T_HIHAT_O, DRUM_T_TOM, DRUM_T_TOM, DRUM_T_CRASH,
    // 50              51              52              53              54
    DRUM_T_TOM, DRUM_T_RIDE, DRUM_T_CRASH, DRUM_T_RIDE, DRUM_T_GENERIC,
    // 55              56              57              58              59
    DRUM_T_CRASH, DRUM_T_COWBELL, DRUM_T_CRASH, DRUM_T_GENERIC, DRUM_T_RIDE,
    // 60              61              62              63              64
    DRUM_T_TOM, DRUM_T_TOM, DRUM_T_GENERIC, DRUM_T_GENERIC, DRUM_T_TOM,
    // 65              66              67              68              69
    DRUM_T_GENERIC, DRUM_T_GENERIC, DRUM_T_COWBELL, DRUM_T_COWBELL, DRUM_T_GENERIC,
    // 70              71              72              73              74
    DRUM_T_GENERIC, DRUM_T_GENERIC, DRUM_T_GENERIC, DRUM_T_GENERIC, DRUM_T_GENERIC,
    // 75              76              77              78              79
    DRUM_T_STICK, DRUM_T_STICK, DRUM_T_STICK, DRUM_T_GENERIC, DRUM_T_GENERIC,
    // 80              81
    DRUM_T_GENERIC, DRUM_T_GENERIC,
};

// Per-drum exponential-envelope decay shift: each sample env -= env >> shift, so
// a larger shift = a longer ring. (time constant ~= 2^shift samples). Indexed by
// enum drum_type; the voice is freed once the envelope falls below ~1 LSB.
// Order matches enum drum_type.
static const uint8_t drum_decay[11] = {
    11, // DRUM_T_KICK    (~punchy thump)
    10, // DRUM_T_SNARE   (~150 ms)
    7,  // DRUM_T_STICK   (very short click)
    9,  // DRUM_T_CLAP
    10, // DRUM_T_TOM
    8,  // DRUM_T_HIHAT_C (tight)
    11, // DRUM_T_HIHAT_O (open ring)
    13, // DRUM_T_CRASH   (long wash)
    12, // DRUM_T_RIDE
    9,  // DRUM_T_COWBELL
    9,  // DRUM_T_GENERIC
};

// GM instrument envelope parameters: {attack_shift, decay_shift, sustain_level, gain}
// decay_shift: higher = slower decay (velocity -= (velocity - sustain) >> shift)
// sustain_level: target level during sustain phase (0-255)
// gain: per-program note-on velocity scale (128 = roughly unchanged)
// Updated every 256 samples (~172 Hz at 44100)
typedef struct {
    uint8_t attack_shift;
    uint8_t decay_shift;
    uint8_t sustain_level;
    uint8_t gain;
} gm_envelope_t;

static const gm_envelope_t __not_in_flash("midi2") gm_envelopes[128] = {
    // {attack_shift, decay_shift, sustain_level}
    // Quantized from GM.DLS EG1 attack/decay/sustain only. Note-off still uses
    // the synth's fixed fast release path in parse_midi().
    {0, 7, 0, 74}, {0, 7, 0, 79}, {0, 7, 0, 108}, {0, 7, 0, 106}, {0, 7, 0, 114}, {0, 7, 121, 68}, {0, 7, 0, 80}, {0, 7, 111, 103},
    {0, 7, 0, 119}, {0, 7, 0, 132}, {0, 7, 0, 135}, {0, 7, 0, 117}, {0, 7, 0, 101}, {0, 7, 0, 154}, {0, 7, 0, 67}, {0, 7, 0, 139},
    {0, 5, 196, 77}, {0, 2, 200, 161}, {0, 3, 196, 152}, {2, 4, 199, 63}, {2, 6, 197, 84}, {0, 7, 196, 138}, {1, 7, 194, 95}, {1, 7, 196, 123},
    {0, 7, 0, 110}, {0, 7, 0, 121}, {0, 7, 0, 146}, {0, 7, 0, 113}, {0, 7, 0, 115}, {0, 7, 194, 113}, {0, 7, 193, 114}, {0, 7, 0, 131},
    {0, 7, 150, 156}, {0, 7, 165, 130}, {0, 7, 167, 116}, {0, 7, 0, 103}, {0, 7, 145, 158}, {0, 7, 145, 143}, {0, 7, 121, 148}, {0, 7, 157, 130},
    {1, 7, 196, 98}, {1, 7, 196, 116}, {1, 7, 196, 109}, {1, 7, 196, 111}, {1, 7, 196, 82}, {0, 7, 0, 172}, {0, 7, 0, 183}, {0, 7, 0, 93},
    {2, 7, 196, 109}, {3, 7, 194, 110}, {2, 7, 198, 100}, {1, 7, 196, 89}, {1, 7, 196, 158}, {0, 7, 183, 122}, {1, 7, 192, 117}, {0, 7, 0, 205},
    {0, 7, 196, 151}, {0, 7, 197, 121}, {0, 7, 194, 166}, {0, 7, 194, 94}, {0, 7, 194, 108}, {0, 7, 194, 169}, {0, 7, 189, 109}, {0, 7, 186, 128},
    {1, 6, 196, 122}, {0, 7, 193, 157}, {0, 7, 196, 100}, {0, 7, 191, 116}, {0, 7, 196, 148}, {0, 7, 196, 121}, {0, 7, 196, 133}, {1, 7, 194, 124},
    {0, 7, 196, 122}, {0, 7, 197, 147}, {0, 7, 194, 100}, {0, 7, 195, 133}, {0, 7, 196, 130}, {0, 7, 196, 107}, {2, 7, 196, 159}, {0, 7, 194, 171},
    {0, 7, 194, 126}, {0, 7, 194, 174}, {0, 7, 197, 168}, {0, 7, 191, 164}, {0, 7, 192, 132}, {0, 7, 196, 160}, {0, 7, 189, 171}, {0, 7, 192, 131},
    {0, 7, 174, 106}, {3, 2, 200, 82}, {0, 7, 188, 98}, {2, 7, 196, 164}, {1, 7, 182, 108}, {3, 7, 125, 107}, {1, 7, 183, 149}, {3, 7, 189, 113},
    {0, 7, 0, 160}, {1, 7, 186, 77}, {0, 7, 0, 155}, {0, 7, 176, 199}, {0, 7, 0, 162}, {3, 2, 200, 62}, {0, 7, 181, 189}, {0, 7, 196, 120},
    {0, 7, 0, 97}, {0, 7, 0, 157}, {0, 7, 0, 170}, {0, 7, 0, 137}, {0, 7, 0, 165}, {0, 7, 196, 139}, {1, 7, 196, 112}, {1, 7, 194, 152},
    {0, 7, 0, 89}, {0, 7, 0, 205}, {0, 7, 0, 93}, {0, 7, 0, 183}, {0, 7, 0, 154}, {0, 7, 0, 163}, {0, 7, 0, 163}, {3, 2, 0, 126},
    {0, 7, 0, 81}, {0, 7, 0, 43}, {3, 7, 0, 154}, {0, 7, 0, 115}, {0, 2, 200, 91}, {3, 7, 200, 173}, {3, 2, 200, 205}, {0, 7, 0, 205},
};

/* GM program (0..127) -> waveform index: 0=Sine, 1=Piano, 2=Strings, 3=Brass, 4=Guitar, 5=Organ. */
static const uint8_t k_gm_wave[128] = {
    1, 1, 1, 1, 1, 1, 4, 4,   /* 0..7   Piano / Harpsichord / Clav */
    0, 1, 0, 0, 1, 1, 1, 1,   /* 8..15  Chromatic Percussion       */
    5, 5, 5, 5, 5, 5, 3, 5,   /* 16..23 Organ / Accordion          */
    1, 1, 1, 4, 4, 4, 4, 4,   /* 24..31 Guitar                     */
    1, 1, 4, 1, 4, 4, 4, 4,   /* 32..39 Bass                       */
    2, 2, 2, 2, 2, 1, 1, 0,   /* 40..47 Strings / Harp / Timpani   */
    2, 2, 2, 2, 2, 0, 2, 3,   /* 48..55 Ensemble / Choir           */
    3, 3, 3, 3, 3, 3, 3, 3,   /* 56..63 Brass                      */
    3, 3, 3, 3, 3, 3, 3, 3,   /* 64..71 Reed                       */
    0, 0, 0, 0, 0, 0, 0, 0,   /* 72..79 Pipe / Flute / Ocarina     */
    4, 3, 0, 2, 4, 0, 5, 4,   /* 80..87 Synth Lead                 */
    0, 2, 2, 2, 2, 2, 2, 2,   /* 88..95 Synth Pad                  */
    1, 2, 1, 2, 1, 0, 2, 3,   /* 96..103 Synth Effects             */
    4, 1, 1, 1, 1, 3, 2, 3,   /* 104..111 Ethnic                   */
    1, 1, 1, 1, 0, 0, 0, 0,   /* 112..119 Percussive               */
    4, 0, 0, 0, 1, 0, 0, 0    /* 120..127 Sound Effects            */
};

#ifdef SOUND_FREQUENCY
/* Pitch bend +/-12 semitones in Q14 (16384 = unity). */
static const uint16_t k_pitch_bend_q14[25] = {
     8192u,  8679u,  9195u,  9742u, 10321u, 10935u, 11585u, 12274u, 13004u, 13777u,
    14596u, 15464u, 16384u, 17358u, 18390u, 19484u, 20643u, 21870u, 23170u, 24548u,
    26008u, 27554u, 29193u, 30929u, 32768u
};

/* Scale at compile time so note-on needs no division. */
#define SINE_STEP24(x) ((uint32_t)(((uint64_t)(x) * 24000u + SOUND_FREQUENCY / 2u) / SOUND_FREQUENCY))
static const uint32_t k_note_phase_inc[128] = {
       SINE_STEP24(1463116u), SINE_STEP24(1550118u), SINE_STEP24(1642292u), SINE_STEP24(1739948u),
    SINE_STEP24(1843411u), SINE_STEP24(1953026u), SINE_STEP24(2069159u), SINE_STEP24(2192197u),
    SINE_STEP24(2322552u), SINE_STEP24(2460658u), SINE_STEP24(2606977u), SINE_STEP24(2761996u),
    SINE_STEP24(2926232u), SINE_STEP24(3100235u), SINE_STEP24(3284585u), SINE_STEP24(3479896u),
    SINE_STEP24(3686822u), SINE_STEP24(3906052u), SINE_STEP24(4138318u), SINE_STEP24(4384395u),
    SINE_STEP24(4645104u), SINE_STEP24(4921317u), SINE_STEP24(5213953u), SINE_STEP24(5523991u),
    SINE_STEP24(5852465u), SINE_STEP24(6200470u), SINE_STEP24(6569170u), SINE_STEP24(6959793u),
    SINE_STEP24(7373644u), SINE_STEP24(7812103u), SINE_STEP24(8276635u), SINE_STEP24(8768789u),
    SINE_STEP24(9290209u), SINE_STEP24(9842633u), SINE_STEP24(10427907u), SINE_STEP24(11047982u),
    SINE_STEP24(11704930u), SINE_STEP24(12400941u), SINE_STEP24(13138339u), SINE_STEP24(13919586u),
    SINE_STEP24(14747287u), SINE_STEP24(15624207u), SINE_STEP24(16553270u), SINE_STEP24(17537579u),
    SINE_STEP24(18580418u), SINE_STEP24(19685267u), SINE_STEP24(20855814u), SINE_STEP24(22095965u),
    SINE_STEP24(23409859u), SINE_STEP24(24801882u), SINE_STEP24(26276679u), SINE_STEP24(27839171u),
    SINE_STEP24(29494575u), SINE_STEP24(31248413u), SINE_STEP24(33106541u), SINE_STEP24(35075158u),
    SINE_STEP24(37160835u), SINE_STEP24(39370534u), SINE_STEP24(41711627u), SINE_STEP24(44191930u),
    SINE_STEP24(46819719u), SINE_STEP24(49603764u), SINE_STEP24(52553357u), SINE_STEP24(55678342u),
    SINE_STEP24(58989149u), SINE_STEP24(62496826u), SINE_STEP24(66213081u), SINE_STEP24(70150316u),
    SINE_STEP24(74321671u), SINE_STEP24(78741067u), SINE_STEP24(83423255u), SINE_STEP24(88383859u),
    SINE_STEP24(93639437u), SINE_STEP24(99207528u), SINE_STEP24(105106715u), SINE_STEP24(111356685u),
    SINE_STEP24(117978298u), SINE_STEP24(124993653u), SINE_STEP24(132426162u), SINE_STEP24(140300631u),
    SINE_STEP24(148643341u), SINE_STEP24(157482134u), SINE_STEP24(166846509u), SINE_STEP24(176767719u),
    SINE_STEP24(187278874u), SINE_STEP24(198415056u), SINE_STEP24(210213429u), SINE_STEP24(222713370u),
    SINE_STEP24(235956596u), SINE_STEP24(249987305u), SINE_STEP24(264852324u), SINE_STEP24(280601263u),
    SINE_STEP24(297286682u), SINE_STEP24(314964268u), SINE_STEP24(333693018u), SINE_STEP24(353535438u),
    SINE_STEP24(374557749u), SINE_STEP24(396830112u), SINE_STEP24(420426858u), SINE_STEP24(445426740u),
    SINE_STEP24(471913192u), SINE_STEP24(499974611u), SINE_STEP24(529704648u), SINE_STEP24(561202526u),
    SINE_STEP24(594573365u), SINE_STEP24(629928537u), SINE_STEP24(667386037u), SINE_STEP24(707070876u),
    SINE_STEP24(749115498u), SINE_STEP24(793660223u), SINE_STEP24(840853716u), SINE_STEP24(890853480u),
    SINE_STEP24(943826385u), SINE_STEP24(999949222u), SINE_STEP24(1059409297u), SINE_STEP24(1122405052u),
    SINE_STEP24(1189146729u), SINE_STEP24(1259857073u), SINE_STEP24(1334772074u), SINE_STEP24(1414141751u),
    SINE_STEP24(1498230996u), SINE_STEP24(1587320447u), SINE_STEP24(1681707432u), SINE_STEP24(1781706960u),
    SINE_STEP24(1887652769u), SINE_STEP24(1999898444u), SINE_STEP24(2118818594u), SINE_STEP24(2244810104u)
};
#endif
