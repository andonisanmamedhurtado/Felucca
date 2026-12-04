/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol), the
 * factory patterns (SAVE > PHRASES) and the parts' sounds at power-on. */
#include "../engines/src/dsp.c"   /* Felucca-Engines (MIT): the shared DSP blocks */

/* The parts' engine memory (1.5): a part plays one engine at a time, so the engines with large per-part state
 * (engine_t.mem: PHYS's slots, GRAIN's grains and index, DRUM's lanes, FM6's notes, SLICE's reverse windows)
 * keep it in one region per part instead of an array each. The region holds the state of the engine that
 * last claimed it (eng_mem_owner); a switch to another such engine zeroes its engine_t.mem bytes, which is
 * the state each had at power-on, so a switch sounds as it did with the arrays (tests/union_test.c). State
 * that runs on across notes and switches stays outside (WHEEL's wheels, GRAIN's random numbers).
 * Sized by the largest, ADPCM when it is built (else PHYS, 3 x SYMP's slot); an engine that needs more than ENG_MEM_PART grows it for
 * every part (x NPART of the pool). Zero-initialised pool section: main.c fm1_cstart clears it. */
#if FELUCCA_ADPCM
#define ENG_MEM_PART 13344u    /* ADPCM: its 192 ms echo line, 8 voices and the DSP (13288 B; the host's pointers 13320) */
#else
#define ENG_MEM_PART 12888u
#endif
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} eng_mem[NPART] __attribute__((section(".pool")));
static uint8_t eng_mem_owner[NPART];       /* engine index + 1 whose state is in the region, 0 = none (zeros) */
#define ENG_MEM(p) ((void *)eng_mem[p].b)  /* part p's region (p < NPART) */
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "../engines/src/eng_analog.c"   /* Felucca-Engines (MIT): ANALOG LOFI TRIO WHEEL NOISE */
#include "../engines/src/eng_phase.c"   /* Felucca-Engines (MIT): PHASE */
#include "../engines/src/eng_lofi.c"
#include "eng_sample.c"
#include "eng_formant.c"
#include "../engines/src/eng_trio.c"
#include "../engines/src/eng_wheel.c"
#include "eng_grain.c"
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#include "eng_drum.c"           /* DRUM: the 8-lane kit (drum_voice.c) */
#include "../engines/src/eng_noise.c"
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (fm6_core.c, Apache-2.0) */
#include "fm4_convert.c"        /* DIGITAL's tables, and its sounds -> FM6 */
#if FELUCCA_FM4
#include "eng_digital.c"        /* DIGITAL: four-operator FM (retired; FELUCCA_FM4=1 builds it) */
#endif
#if FELUCCA_SLICE
#include "eng_slice.c"
#endif
#if FELUCCA_ADPCM
#include "eng_adpcm.c"           /* ADPCM: BRR waves and an FIR echo, its DSP ported from snes_spc (adpcm_dsp.c, LGPL-2.1+) */
#endif


/* ASH SYNTH LAB (ASH AUDIO LAB): retain Felucca's original ANALOG presets and add
 * original dark / hypnotic / acid sound profiles. This is a preset-only wrapper
 * around the existing ANALOG DSP; no oscillator code, memory layout or flash format changes. */
static const preset_t ASH_ANALOG_PRESETS[] = {
    /* Original Felucca factory presets (kept in their original order). */
    {"SAW LEAD", {0, 12, 64, 0, 90, 30, 10, 64}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
    {"SOFT PAD", {0, 20, 64, 4, 60, 10, 0, 32}, {80, 90, 110, 95}, 10, 0, FX(0, 60, 20, 70), PAT(5)},
    {"SQR BASS", {1, 0, 0, 0, 50, 70, 40, 64}, {0, 60, 40, 30}, 30, 1, FX(5, 0, 10, 10), PAT(2)},
    {"PWM STR", {4, 8, 40, 0, 75, 20, 0, 48}, {60, 80, 110, 85}, 8, 0, FX(0, 50, 20, 60), PAT(5)},
    {"ACID", {0, 0, 0, 0, 50, 100, 25, 64}, {0, 55, 20, 30}, 48, 1, FX(20, 0, 45, 15), PAT(1)},
    {"SINE KEY", {3, 6, 50, 0, 127, 0, 0, 0}, {2, 80, 30, 70}, 0, 0, FX(0, 30, 25, 40), PAT(6)},
    {"RAVE", {4, 30, 64, 0, 85, 20, 30, 64}, {20, 80, 110, 60}, 10, 1, FX(30, 40, 30, 30), PAT(13)},
    {"SUB BASS", {3, 0, 0, 0, 40, 0, 20, 0}, {0, 60, 100, 20}, 0, 1, FX(0, 0, 0, 10), PAT(8)},
    {"PLUCK", {0, 8, 50, 0, 30, 40, 0, 64}, {0, 88, 0, 60}, 55, 0, FX(0, 20, 50, 30), PAT(3)},
    {"BRASS", {0, 10, 64, 0, 45, 20, 10, 64}, {35, 70, 90, 45}, 40, 0, FX(0, 20, 20, 40), PAT(6)},
    {"WIND", {0, 0, 0, 90, 30, 90, 0, 0}, {60, 90, 60, 80}, 50, 0, FX(0, 30, 30, 70), PAT(5)},
    {"STRINGS", {0, 25, 64, 0, 70, 10, 0, 32}, {70, 90, 115, 90}, 5, 0, FX(0, 60, 20, 70), PAT(5)},
    /* ASH profiles: oscillator / filter / envelope / sends / suggested phrase. */
    {"ASH 303", {0, 0, 0, 0, 50, 105, 35, 64}, {0, 48, 20, 24}, 58, 1, FX(28, 0, 42, 12), PAT(1)},
    {"TRIBE SUB", {3, 0, 0, 0, 36, 20, 12, 32}, {0, 60, 90, 25}, 0, 1, FX(0, 0, 8, 8), PAT(8)},
    {"HYPNO PLS", {1, 3, 12, 0, 70, 60, 22, 64}, {4, 60, 45, 45}, 30, 1, FX(8, 12, 24, 14), PAT(2)},
    {"DARK STAB", {0, 14, 60, 0, 62, 48, 18, 64}, {0, 35, 0, 25}, 50, 0, FX(5, 28, 55, 35), PAT(6)},
    {"RITUAL SY", {5, 32, 80, 0, 84, 38, 25, 64}, {8, 55, 60, 45}, 32, 1, FX(15, 20, 48, 18), PAT(4)},
    {"SHAMAN PAD", {2, 20, 64, 0, 55, 24, 0, 48}, {70, 90, 105, 85}, 15, 0, FX(0, 58, 26, 70), PAT(5)},
    {"GRIT SUB", {6, 5, 90, 0, 45, 85, 55, 48}, {0, 42, 28, 20}, 52, 1, FX(30, 0, 18, 8), PAT(2)},
    {"GLASS PLK", {3, 10, 48, 0, 80, 20, 8, 64}, {0, 80, 0, 45}, 0, 0, FX(0, 22, 38, 28), PAT(3)},
};

/* Same ANALOG synthesis engine and controls, with the combined Felucca + ASH preset list. */
static const engine_t ASH_ANALOG = {
    .name = "ANALOG",
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 6, 0, N_ANALOG_WAVE, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 90, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"KTR", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = ASH_ANALOG_PRESETS,
    .npresets = NELEM(ASH_ANALOG_PRESETS),
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .keep = 0x03,
    .note_on = analog_note_on,
    .render = analog_render,
    .desc = analog_desc,
};


/* ASH banks for TRIO, PHASE and LOFI. Preset-only wrappers: the original DSP,
 * parameter pages and voice state remain unchanged. */
static const preset_t ASH_TRIO_PRESETS[] = {
    {"FAT BASS", {0, 0, -12, 9, 0, 62, 45, 64}, {0, 62, 60, 25}, 40, 1, FX(10, 0, 10, 10), PAT(2)},
    {"ARP LEAD", {2, 12, 0, 4, 0, 88, 25, 32}, {0, 60, 90, 30}, 8, 0, FX(0, 0, 35, 20), PAT(13)},
    {"SYNC LEAD", {9, 9, 0, 0, 0, 82, 30, 64}, {2, 70, 100, 40}, 18, 1, FX(0, 10, 40, 25), PAT(4)},
    {"RING BELL", {13, 0, 18, 6, 1, 96, 30, 64}, {0, 92, 0, 80}, 0, 0, FX(0, 20, 35, 55), PAT(7)},
    {"CHIP CHOIR", {1, 0, 12, 7, 1, 62, 95, 40}, {70, 90, 110, 85}, 30, 0, FX(0, 50, 20, 65), PAT(5)},
    {"ASH SUB", {0, 0, -12, 0, 0, 48, 30, 64}, {0, 48, 80, 18}, 24, 1, FX(18, 0, 8, 5), PAT(8)},
    {"TRIBE", {9, 7, -12, 5, 0, 76, 38, 64}, {0, 54, 35, 22}, 28, 1, FX(22, 8, 20, 8), PAT(2)},
    {"DARK STB", {13, 0, 12, 4, 1, 88, 44, 64}, {0, 32, 0, 28}, 18, 0, FX(8, 18, 42, 24), PAT(6)},
    {"IRON", {9, 12, 0, 8, 0, 70, 66, 64}, {0, 58, 25, 18}, 35, 1, FX(30, 0, 12, 5), PAT(4)},
    {"RITUAL", {13, 0, -12, 10, 1, 92, 34, 64}, {2, 78, 20, 60}, 12, 0, FX(12, 28, 34, 50), PAT(7)},
};
static const engine_t ASH_TRIO = {
    .name = "TRIO", .page_title = {"OSC", "TONE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 15, 0, N_TRIO_WAVE, 0},
        {"INT2", F_SEMI, -24, 24, 0, 0, 0},
        {"INT3", F_SEMI, -24, 24, -12, 0, 0},
        {"DTN", F_INT, 0, 50, 6, 0, "ct"},
        {"MODE", F_ENUM, 0, 3, 0, N_TRIO_MODE, 0},
        {"CUT", F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES", F_PCT, 0, 127, 40, 0, 0},
        {"PW", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = ASH_TRIO_PRESETS, .npresets = NELEM(ASH_TRIO_PRESETS),
    .keep = 0x03, .note_on = trio_note_on, .render = trio_render,
    .knob = {P_E5, P_E6, P_E7, P_E1},
};

static const preset_t ASH_PHASE_PRESETS[] = {
    {"BRASS", {0, 0, 30, 90, 0, 0, 0, 0}, {8, 70, 90, 40}, 0, 0, FX(0, 20, 20, 40), PAT(6)},
    {"ORGAN", {3, 0, 40, 0, 0, 0, 0, 0}, {0, 127, 127, 30}, 0, 0, FX(0, 40, 0, 30), PAT(6)},
    {"STRING", {0, 4, 50, 40, 12, 0, 0, 0}, {40, 90, 100, 70}, 0, 0, FX(0, 50, 20, 60), PAT(5)},
    {"RESO", {5, 0, 60, 60, 0, 0, 0, 0}, {0, 70, 30, 60}, 0, 0, FX(0, 0, 40, 40), PAT(1)},
    {"BELL", {6, 0, 80, 50, 0, 0, 0, 0}, {0, 95, 0, 90}, 0, 0, FX(0, 0, 30, 70), PAT(7)},
    {"WIRE", {4, 7, 70, 40, 7, 0, 0, 0}, {10, 80, 80, 60}, 0, 0, FX(15, 30, 30, 40), PAT(4)},
    {"ASH STB", {5, 0, 72, 18, 0, 0, 12, 20}, {0, 38, 0, 28}, 0, 1, FX(8, 12, 28, 20), PAT(6)},
    {"METAL", {6, 4, 96, 32, 8, 1, 18, 44}, {0, 52, 0, 35}, 0, 1, FX(22, 8, 20, 12), PAT(4)},
    {"HYPNO", {5, 7, 62, 24, 4, 0, 24, 18}, {4, 66, 30, 42}, 0, 1, FX(12, 18, 38, 24), PAT(1)},
    {"RITUAL", {7, 4, 88, 56, 16, 1, 36, 54}, {12, 72, 45, 65}, 0, 0, FX(18, 32, 42, 60), PAT(7)},
};
static const engine_t ASH_PHASE = {
    .name = "PHASE", .page_title = {"PHS", "LINE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 1, 0, N_PD_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = ASH_PHASE_PRESETS, .npresets = NELEM(ASH_PHASE_PRESETS),
    .note_on = phase_note_on, .render = phase_render, .keep = 0x30,
    .knob = {P_E2, P_E3, P_E4, P_REL},
};

static const preset_t ASH_LOFI_PRESETS[] = {
    {"PULSE LD", {0, 0, 32, 0, 0, 20, 0, 127}, {0, 60, 90, 30}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
    {"WAVE BASS", {1, 1, 0, 0, 0, 0, 0, 90}, {0, 50, 70, 20}, 0, 1, FX(0, 0, 10, 0), PAT(2)},
    {"ARP 8BIT", {2, 0, 96, 0, 0, 0, 2, 110}, {0, 60, 80, 40}, 0, 0, FX(0, 0, 30, 20), PAT(13)},
    {"WAVE LEAD", {0, 4, 92, 0, 0, 18, 0, 110}, {0, 70, 90, 30}, 0, 1, FX(0, 0, 40, 25), PAT(3)},
    {"STEP LEAD", {4, 0, 40, 34, 0, 16, 0, 127}, {0, 64, 127, 55}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
    {"ASH CHIP", {2, 3, 78, 18, 12, 22, 1, 112}, {0, 52, 72, 24}, 0, 1, FX(12, 0, 22, 8), PAT(2)},
    {"DUST", {4, 1, 48, 42, 26, 34, 0, 96}, {0, 70, 35, 48}, 0, 1, FX(18, 12, 28, 18), PAT(4)},
    {"BROKEN", {3, 4, 112, 0, 30, 46, 3, 100}, {0, 38, 0, 22}, 0, 0, FX(8, 24, 44, 30), PAT(13)},
    {"TUNNEL", {1, 2, 64, 56, 18, 58, 2, 88}, {8, 62, 42, 54}, 0, 0, FX(10, 18, 36, 48), PAT(5)},
    {"GRIT", {4, 0, 28, 26, 42, 60, 1, 104}, {0, 46, 18, 18}, 0, 1, FX(26, 0, 14, 8), PAT(1)},
};
static const engine_t ASH_LOFI = {
    .name = "LOFI", .page_title = {"CHIP", "MOTN"},
    .edit = {
        {"CHIP", F_ENUM, 0, 4, 0, N_CHIP, 0},
        {"WAVE", F_ENUM, 0, 4, 0, N_RWAVE, 0},
        {"DUTY", F_INT, 0, 127, 64, 0, 0},
        {"CRSH", F_PCT, 0, 127, 0, 0, 0},
        {"SWP", F_PCT, 0, 127, 0, 0, 0},
        {"VIB", F_PCT, 0, 127, 0, 0, 0},
        {"ARP", F_ENUM, 0, 3, 0, N_RARP, 0},
        {"TONE", F_PCT, 0, 127, 127, 0, 0},
    },
    .presets = ASH_LOFI_PRESETS, .npresets = NELEM(ASH_LOFI_PRESETS),
    .note_on = lofi_note_on, .render = lofi_render,
    .knob = {P_E1, P_E2, P_E3, P_REL}, .keep = 0x11,
    .amp = lofi_amp, .desc = lofi_desc,
};


/* ASH WHEEL: dark harmonic layers, original presets retained first. */
static const preset_t ASH_WHEEL_PRESETS[] = {
    {"FULL ORGAN", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"JAZZ PERC", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"GOSPEL", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"SOFT FLUTE", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"ROCK DRIVE", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
    {"ASH RITUAL", {8, -2, 1, 2, 0, 18, 12, 1}, {0, 72, 118, 58}, 0, 0, FX(4, 24, 28, 72), PAT(5)},
    {"DARK ROTR", {6, 1, 2, 1, 1, 34, 26, 2}, {0, 68, 120, 48}, 0, 0, FX(12, 12, 34, 42), PAT(6)},
    {"SUB CHOIR", {4, -3, 0, 1, 0, 12, 8, 0}, {0, 82, 124, 62}, 0, 0, FX(0, 34, 12, 55), PAT(5)},
    {"IRON BARS", {9, 0, 3, 2, 2, 62, 48, 1}, {0, 60, 112, 38}, 0, 0, FX(28, 4, 18, 26), PAT(4)},
    {"HYPNO KEYS", {5, 1, 0, 2, 0, 26, 18, 2}, {0, 76, 116, 52}, 0, 0, FX(5, 28, 40, 48), PAT(3)},
};
static const engine_t ASH_WHEEL = {
    .name = "WHEEL", .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, 15, 4, N_DRW_REG, 0},
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = ASH_WHEEL_PRESETS, .npresets = NELEM(ASH_WHEEL_PRESETS),
    .note_on = wheel_note_on, .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7}, .block = wheel_block,
};

/* ASH NOISE: original source textures plus tuned industrial / hypnotic variants. */
static const preset_t ASH_NOISE_PRESETS[] = {
    {"WIND", {NZ_ANLG, 64, 70, 100, 127, 0, 70, 0}, {90, 90, 110, 90}, 0, 0, FX(0, 30, 20, 80), PAT(5)},
    {"RAIN", {NZ_DUST, 30, 88, 80, 64, 105, 40, 0}, {10, 90, 127, 70}, 0, 0, FX(0, 0, 20, 70), PAT(5)},
    {"ARCADE", {NZ_LFSR, 0, 127, 0, 127, 112, 0, 84}, {0, 80, 0, 50}, 0, 0, FX(0, 0, 10, 20), PAT(3)},
    {"METAL", {NZ_META, 0, 100, 40, 100, 32, 0, 0}, {0, 75, 40, 60}, 10, 0, FX(0, 20, 30, 45), PAT(7)},
    {"ASH DUST", {NZ_DUST, 18, 92, 72, 90, 118, 64, 8}, {4, 72, 24, 54}, 0, 0, FX(18, 8, 26, 48), PAT(7)},
    {"DARK AIR", {NZ_ANLG, 92, 42, 84, 112, 12, 88, 4}, {36, 82, 74, 82}, 0, 0, FX(0, 18, 32, 76), PAT(5)},
    {"IRON RAIN", {NZ_DUST, 12, 112, 96, 72, 120, 18, 14}, {0, 68, 34, 42}, 0, 0, FX(24, 6, 18, 38), PAT(7)},
    {"RITUAL", {NZ_META, 22, 76, 58, 88, 44, 12, 0}, {18, 74, 56, 68}, 8, 0, FX(10, 26, 44, 68), PAT(5)},
    {"STATIC", {NZ_LFSR, 0, 116, 18, 127, 96, 0, 72}, {0, 58, 18, 30}, 0, 0, FX(20, 0, 20, 28), PAT(3)},
    {"TUNNEL", {NZ_ANLG, 76, 58, 110, 100, 8, 96, 0}, {12, 88, 48, 74}, 0, 0, FX(4, 20, 52, 72), PAT(5)},
};
static const engine_t ASH_NOISE = {
    .name = "NOISE", .page_title = {"SRC", "MOVE"},
    .edit = {
        {"MODE", F_ENUM, 0, 3, 0, N_NOISE_MODE, 0},
        {"COLR", F_PCT, 0, 127, 64, 0, 0},
        {"FREQ", F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"TRK", F_PCT, 0, 127, 64, 0, 0},
        {"DENS", F_PCT, 0, 127, 0, 0, 0},
        {"DRFT", F_PCT, 0, 127, 0, 0, 0},
        {"CRSH", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = ASH_NOISE_PRESETS, .npresets = NELEM(ASH_NOISE_PRESETS),
    .note_on = noise_note_on, .render = noise_render,
    .knob = {P_E2, P_E3, P_E1, P_REL}, .keep = 0xF3, .desc = noise_desc,
};


/* ASH VOICE: synthetic vowel / formant tones. The original factory patches remain first. */
static const preset_t ASH_VOICE_PRESETS[] = {
    {"CHOIR AAH", {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 70, 15, 90), PAT(5)},
    {"VOX LEAD", {32, 0, 0, 2, 90, 8, 72, 0}, {6, 70, 105, 55}, 0, 1, FX(0, 20, 45, 40), PAT(4)},
    {"WOW BASS", {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(10, 0, 10, 10), PAT(8)},
    {"WHISPER", {0, 95, 88, 3, 50, 120, 50, 0}, {50, 90, 110, 90}, 0, 0, FX(0, 40, 30, 70), PAT(5)},
    {"ASH HYPNO", {18, 54, 18, -3, 84, 18, 76, 8}, {8, 72, 96, 48}, 0, 1, FX(8, 24, 42, 36), PAT(4)},
    {"DARK CHOIR", {12, 72, 42, 0, 66, 54, 92, 12}, {64, 88, 112, 82}, 0, 0, FX(0, 48, 30, 82), PAT(5)},
    {"TRIBE FORM", {48, 18, 24, 5, 96, 34, 68, 4}, {0, 76, 88, 38}, 0, 1, FX(12, 8, 28, 42), PAT(2)},
    {"METAL VOX", {72, 12, 0, 7, 112, 0, 108, 24}, {0, 54, 48, 30}, 0, 1, FX(24, 0, 32, 24), PAT(4)},
    {"SHAMAN", {8, 112, 64, -5, 58, 96, 84, 36}, {42, 92, 106, 90}, 0, 0, FX(0, 38, 48, 94), PAT(7)},
};
static const engine_t ASH_VOICE = {
    .name = "VOICE", .page_title = {"VOWL", "TONE"},
    .edit = {
        {"VOWL", F_INT, 0, 127, 0, 0, 0},
        {"VOWL2", F_INT, 0, 127, 64, 0, 0},
        {"TALK", F_TIME, 0, 127, 0, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"Q", F_PCT, 0, 127, 64, 0, 0},
        {"RAND", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = ASH_VOICE_PRESETS, .npresets = NELEM(ASH_VOICE_PRESETS),
    .note_on = formant_note_on, .render = formant_render,
    .knob = {P_E0, P_E4, P_E5, P_E2}, .poly = 4,
};

/* ASH PHYS: resonant metal, plucked strings and ritual percussion. */
static const preset_t ASH_PHYS_PRESETS[] = {
    {"BELL TREE", {PM_MODAL, 70, 100, 106, 12, 100, 0, 6}, {0, 100, 127, 96}, 0, 0, FX(0, 20, 30, 60), PAT(7)},
    {"MARIMBA", {PM_MODAL, 116, 38, 40, 24, 90, 0, 30}, {0, 90, 127, 52}, 0, 0, FX(0, 0, 15, 30), PAT(6)},
    {"PLUCK", {PM_STRING, 56, 72, 84, 40, 96, 0, 0}, {0, 100, 127, 58}, 0, 0, FX(0, 10, 30, 30), PAT(3)},
    {"BOWED METAL", {PM_MODAL, 98, 70, 112, 10, 80, 90, 0}, {60, 90, 127, 90}, 0, 0, FX(0, 40, 20, 70), PAT(5)},
    {"KALIMBA", {PM_MODAL, 34, 16, 56, 100, 90, 0, 48}, {0, 100, 127, 60}, 0, 0, FX(0, 10, 20, 40), PAT(7)},
    {"HAND DRUM", {PM_MEMB, 112, 76, 56, 44, 100, 14, 24}, {0, 100, 127, 64}, 0, 0, FX(0, 0, 10, 30), PAT(6)},
    {"TOMS", {PM_MEMB, 0, 52, 40, 30, 100, 40, 30}, {0, 100, 127, 70}, 0, 0, FX(0, 0, 0, 40), PAT(2)},
    {"DRONE STRING", {PM_SYMP, 127, 80, 88, 64, 100, 92, 0}, {0, 100, 127, 90}, 0, 0, FX(0, 10, 20, 50), PAT(3)},
    {"HARP", {PM_SYMP, 8, 62, 74, 60, 90, 0, 0}, {0, 100, 127, 80}, 0, 0, FX(0, 20, 20, 60), PAT(3)},
    {"ASH IRON", {PM_MODAL, 88, 116, 94, 8, 116, 32, 18}, {0, 72, 48, 64}, 0, 0, FX(28, 4, 36, 44), PAT(7)},
    {"RITUAL BELL", {PM_MODAL, 72, 94, 112, 18, 112, 0, 42}, {0, 88, 104, 78}, 0, 0, FX(6, 22, 42, 82), PAT(7)},
    {"DARK PLUCK", {PM_STRING, 42, 44, 106, 26, 108, 0, 14}, {0, 92, 72, 46}, 0, 0, FX(14, 12, 38, 48), PAT(3)},
    {"TRIBE SKIN", {PM_MEMB, 96, 64, 42, 52, 118, 22, 38}, {0, 86, 116, 54}, 0, 0, FX(22, 0, 18, 38), PAT(6)},
    {"SHAMAN DRN", {PM_SYMP, 92, 72, 102, 72, 92, 64, 12}, {28, 88, 116, 88}, 0, 0, FX(0, 32, 46, 86), PAT(5)},
};
static const engine_t ASH_PHYS = {
    .name = "PHYS", .page_title = {"BODY", "EXCT"},
    .edit = {
        {"MODEL", F_ENUM, 0, PM_COUNT - 1, 0, N_PHYS_MODEL, 0},
        {"STRC", F_PCT, 0, 127, 64, 0, 0},
        {"BRIT", F_PCT, 0, 127, 80, 0, 0},
        {"DAMP", F_PCT, 0, 127, 80, 0, 0},
        {"POS", F_PCT, 0, 127, 20, 0, 0},
        {"ACC", F_PCT, 0, 127, 90, 0, 0},
        {"BOW", F_PCT, 0, 127, 0, 0, 0},
        {"EXC", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = ASH_PHYS_PRESETS, .npresets = NELEM(ASH_PHYS_PRESETS),
    .note_on = phys_note_on, .render = phys_render,
    .knob = {P_E1, P_E2, P_E3, P_E4}, .poly = PHYS_POLY,
    .desc = phys_desc, .mem = sizeof(phys_slot_t) * PHYS_POLY,
};


/* ASH FM6 bank: original DX-style patches remain untouched; new profiles are macro variations over factory slots. */
static const preset_t ASH_FM6_PRESETS[] = {
    /* Original factory FM6 presets, preserved in their original order. */
    {"TINE EP", {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0}, 0, 0, FX(0, 45, 25, 35), PAT(6)},
    {"BELL", {0, 0, 0, 0, 0, 0, 0, 1}, {0, 0, 127, 0}, 0, 0, FX(0, 10, 30, 70), PAT(7)},
    {"FM BASS", {0, 0, 0, 0, 0, 0, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(0, 0, 10, 10), PAT(2)},
    {"BRASS", {0, 0, 0, 0, 0, 0, 0, 3}, {0, 0, 127, 0}, 0, 0, FX(0, 25, 20, 40), PAT(4)},
    {"PAD", {0, 0, 0, 0, 0, 0, 30, 4}, {0, 0, 127, 0}, 0, 0, FX(0, 60, 30, 70), PAT(5)},
    {"MARIMBA", {0, 0, 0, 0, 0, 0, 0, 5}, {0, 0, 127, 0}, 0, 0, FX(0, 0, 25, 40), PAT(3)},
    {"ORGAN", {0, 0, 0, 0, 0, 0, 0, 6}, {0, 0, 127, 0}, 0, 0, FX(10, 40, 0, 30), PAT(6)},
    {"PLUCK", {0, 0, 0, 0, 0, 0, 0, 7}, {0, 0, 127, 0}, 0, 0, FX(0, 20, 35, 30), PAT(13)},
    /* ASH sound profiles built over the original FM6 patch slots. */
    {"GLASS FM", {0, 1, 4, 0, 12, 0, 18, 7}, {0, 0, 127, 0}, 0, 0, FX(0, 35, 38, 72), PAT(7)},
    {"DARK FM", {0, 3, -12, 2, -8, 1, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(8, 0, 14, 24), PAT(2)},
    {"IRON BELL", {0, 5, 8, 3, 10, 2, 8, 1}, {0, 0, 127, 0}, 0, 0, FX(18, 10, 28, 56), PAT(7)},
    {"HYPNO EP", {0, -2, 6, -2, 18, -1, 42, 0}, {0, 0, 127, 0}, 0, 0, FX(0, 54, 42, 66), PAT(6)},
    {"TRIBE FM", {0, 4, -4, 1, -12, 3, 12, 2}, {0, 0, 127, 0}, 0, 1, FX(14, 4, 18, 34), PAT(3)},
    {"METAL PLK", {0, 6, 12, 4, 4, 2, 6, 7}, {0, 0, 127, 0}, 0, 0, FX(22, 0, 24, 42), PAT(13)},
    {"SHAMAN FM", {0, 2, 10, -3, 22, -2, 36, 4}, {0, 0, 127, 0}, 0, 0, FX(0, 48, 52, 88), PAT(5)},
    {"SUB MOD", {0, 7, -16, -2, -20, 1, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(4, 0, 8, 16), PAT(2)},
};
static const engine_t ASH_FM6 = {
    .name = "FM6", .page_title = {"OPS", "PATCH"},
    .edit = {
        {"ALG", F_INT, 0, 32, 0, N_FM6_ALG, 0},
        {"FB", F_INT, -7, 7, 0, 0, 0},
        {"MLVL", F_BIPCT, -64, 63, 0, 0, 0},
        {"MRAT", F_INT, -16, 16, 0, 0, 0},
        {"MEG", F_BIPCT, -64, 63, 0, 0, 0},
        {"VMOD", F_INT, -7, 7, 0, 0, 0},
        {"DTUN", F_PCT, 0, 127, 0, 0, 0},
        {"SLOT", F_INT, 0, FM6_OWN + FM6_NBANK, 0, N_FM6_PATCH, 0},
    },
    .presets = ASH_FM6_PRESETS, .npresets = NELEM(ASH_FM6_PRESETS),
    .note_on = fm6_note_on, .render = fm6_render,
    .knob = {P_E2, P_E3, P_E4, P_E7}, .poly = FM6_POLY,
    .block = fm6_block, .ownenv = 1, .done = fm6_done,
    .mem = sizeof(fm6_note_t) * FM6_POLY,
};


/* ASH GRAIN: original granular engine and memory layout; profiles deliberately use moderate density. */
static const preset_t ASH_GRAIN_PRESETS[] = {
    {"CLOUD PAD", {2, 50, 92, 88, 0, 40, 14, 100}, {70, 90, 120, 90}, 0, 0, FX(0, 40, 25, 85), PAT(5)},
    {"GLITCH", {3, 64, 24, 112, 0, 100, 90, 127}, {0, 70, 100, 30}, 0, 0, FX(10, 0, 50, 25), PAT(4)},
    {"FROZEN", {0, 40, 108, 72, 0, 0, 10, 92}, {50, 100, 127, 100}, 0, 0, FX(0, 30, 20, 95), PAT(5)},
    {"SHIMMER", {0, 30, 70, 100, 12, 30, 24, 110}, {30, 90, 110, 90}, 0, 0, FX(0, 50, 40, 90), PAT(7)},
    {"ASH MIST", {2, 28, 76, 52, -7, 18, 32, 88}, {64, 88, 118, 92}, 0, 0, FX(0, 46, 34, 88), PAT(5)},
    {"DARK DUST", {3, 74, 34, 72, -12, 84, 76, 72}, {4, 76, 92, 38}, 0, 0, FX(12, 4, 30, 46), PAT(4)},
    {"TRIBE AIR", {0, 22, 68, 64, 7, 52, 48, 96}, {42, 84, 112, 84}, 0, 0, FX(0, 32, 44, 78), PAT(7)},
    {"IRON CLOUD", {3, 58, 42, 48, -5, 28, 18, 58}, {0, 72, 108, 52}, 0, 0, FX(22, 8, 24, 42), PAT(6)},
};
static const engine_t ASH_GRAIN = {
    .name = "GRAIN", .page_title = {"GRAN", "SPRY"},
    .edit = {
        {"SRC", F_ENUM, 0, SMP_NALL - 1, 0, SMP_ALL_NAMES, 0},
        {"POS", F_PCT, 0, 127, 32, 0, 0},
        {"SIZE", F_PCT, 0, 127, 80, 0, 0},
        {"DENS", F_PCT, 0, 127, 80, 0, 0},
        {"PTCH", F_SEMI, -24, 24, 0, 0, 0},
        {"SPRD", F_PCT, 0, 127, 30, 0, 0},
        {"RAND", F_PCT, 0, 127, 10, 0, 0},
        {"TONE", F_PCT, 0, 127, 127, 0, 0},
    },
    .presets = ASH_GRAIN_PRESETS, .npresets = NELEM(ASH_GRAIN_PRESETS),
    .note_on = grain_note_on, .render = grain_render,
    .knob = {P_E1, P_E2, P_E3, P_E5}, .poly = GR_POLY,
    .block = grain_block, .mem = sizeof(gr_part_t),
};

/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
    &ASH_ANALOG,                 /* 0: Felucca + ASH preset bank */
#if FELUCCA_FM4
    &ENG_DIGITAL,                /* 1 (ENGI_DIGITAL) */
#else
    &ENG_FM4_GONE,               /* 1: reserved (DIGITAL, retired: its sounds convert to FM6, fm4_convert.c) */
#endif
    &ASH_PHASE,                  /* 2 */
    &ASH_LOFI,                   /* 3 */
    &ENG_SAMPLE,                 /* 4 */
    &ASH_VOICE,                  /* 5 VOICE: Felucca + ASH preset bank */
    &ASH_TRIO,                   /* 6 */
    &ASH_WHEEL,                  /* 7: Felucca + ASH preset bank */
    &ASH_GRAIN,                  /* 8: Felucca + ASH preset bank */
    &ASH_PHYS,                   /* 9: Felucca + ASH preset bank */
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
    &ASH_NOISE,                  /* 11: Felucca + ASH preset bank */
    &ASH_FM6,                    /* 12: Felucca + ASH preset bank */
#if FELUCCA_SLICE
    &ENG_SLICE,                  /* 13 (FELUCCA_SLICE=0 builds without it) */
#endif
#if FELUCCA_ADPCM
    &ENG_ADPCM,                  /* 14 (ENGI_ADPCM; FELUCCA_ADPCM=0 builds without it) */
#endif
};

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

/* part t's engine memory goes to its engine (t->engine; voice.c engine_block, once a block: on a switch, after
 * the old engine's fade, before any note on the new one): zeroed (its engine_t.mem bytes) when another
 * engine's state is in it. An engine without memory leaves it as it is: a switch back finds its state. */
static void eng_mem_claim(const track_t *t)
{
    uint32_t p = (uint32_t)(t - trk), e, k, n;
    uint32_t *w;
    if (p >= NPART)
        return;
    e = eng_idx(t->engine);
    n = ENGINES[e]->mem;
    if (!n || eng_mem_owner[p] == e + 1u)
        return;
    w = (uint32_t *)ENG_MEM(p);
    for (k = 0; k < (n + 3u) / 4u; k++)
        w[k] = 0;
    eng_mem_owner[p] = (uint8_t)(e + 1u);
}

/* the sample source a track's sound plays that has no data (SAMPLE's SET, GRAIN's SRC, SLICE's SRC: an empty or
 * invalid user slot, a set or PIANO this build lacks): its name (it plays a sine: eng_sample.c smp_sine), 0 = none;
 * *code a small number for it (1.., per engine and source) so the UI says it once (ui_input.c sample_notice) */
static uint8_t snd_said[NTRK];   /* per track: the code last said, 0 = none (a project load clears them: said again) */
static const char *snd_missing(const track_t *t, uint32_t *code)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_NALL;
#if FELUCCA_SLICE
    if (e == &ENG_SLICE) {
        si = slc_src_of(t->p);
        *code = 64u + si;
        return slc_get(si) ? 0 : N_SLC_SRC[si];
    }
#endif
    if (e != &ENG_SAMPLE && e != &ENG_GRAIN)
        return 0;
    *code = (e == &ENG_GRAIN ? 32u : 1u) + si % 32u;
    return smp_set_missing(si) ? SMP_ALL_NAMES[si] : 0;
}

/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with FELUCCA_FM4 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
    0,                           /* ANALOG */
    12,                          /* FM6 */
#if FELUCCA_FM4
    1,                           /* DIGITAL */
#endif
    2, 3, 4, 5, 6, 7, 8, 9,      /* PHASE LOFI SAMPLE VOICE TRIO WHEEL GRAIN PHYS */
    11,                          /* NOISE */
#if FELUCCA_SLICE
    13,                          /* SLICE */
#endif
    10,                          /* DRUM */
#if FELUCCA_ADPCM
    14,                          /* ADPCM (1.8): last, so the EDIT layer's white keys keep the 13 above (ui_layer.c LY_ENG_KEYS) */
#endif
};

/* the engines one can pick (engine 1 only with FELUCCA_FM4), in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
static int eng_ok(uint32_t e) { return e < NENGINES && (FELUCCA_FM4 || e != ENGI_DIGITAL); }
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        e = ENGI_FM6;                            /* (DIGITAL without FELUCCA_FM4: its sounds play as FM6) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

/* factory sequence patterns: SAVE > PHRASES loads one into the selected track (ui.c pat_load); a preset
 * only suggests one with PAT(n), loading a sound never touches the steps. Absolute notes, loaded as they
 * are (DRUM plays them as GM drums, SLICE as slices; SCL TRANS and OCT transpose): 0 = rest;
 * flags 1 = accent, 2 = slide, 4 = tie (holds the previous note). Names: at most 8 characters */
#define T_ 4
static const struct {
    const char *name;
    uint8_t note[16], flags[16];
} PATTERNS[] = {
    {"ACID", {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50},          /* 1 */
     {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1}},
    {"OFFBEAT", {0, 36, 0, 36, 0, 36, 0, 48, 0, 36, 0, 36, 0, 39, 0, 43},          /* 2 bass */
     {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    {"MELODY", {60, 0, 67, 0, 72, 67, 0, 64, 62, 0, 69, 0, 74, 69, 0, 67},         /* 3 pluck */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    {"LEAD", {72, 0, 0, 74, 0, 0, 76, 0, 79, 0, 76, 0, 74, 0, 0, 0},               /* 4 */
     {1, T_, 0, 2, T_, 0, 0, 0, 1, 0, 2, 0, 0, T_, T_, 0}},
    {"PAD", {60, 0, 0, 0, 0, 0, 0, 0, 57, 0, 0, 0, 55, 0, 0, 0},                   /* 5 long notes */
     {0, T_, T_, T_, T_, T_, T_, 0, 0, T_, T_, 0, 0, T_, T_, 0}},
    {"KEYS", {0, 0, 60, 0, 0, 63, 0, 0, 0, 0, 60, 0, 0, 65, 0, 63},                /* 6 offbeat stabs */
     {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"BELL", {72, 0, 0, 79, 0, 0, 84, 0, 0, 0, 76, 0, 0, 0, 0, 0},                 /* 7 sparse */
     {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"SUB", {36, 0, 0, 0, 0, 0, 0, 36, 0, 0, 34, 0, 0, 0, 0, 0},                   /* 8 low, held */
     {1, T_, T_, T_, 0, 0, 0, 0, 0, 0, 0, T_, T_, T_, 0, 0}},
    /* SLICE (eng_slice.c): note = C4 + slice */
    {"CHOP", {60, 61, 62, 67, 64, 65, 60, 69, 68, 70, 62, 67, 72, 72, 74, 64},     /* 9 16 slices re-ordered */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"STUTTER", {60, 60, 61, 61, 62, 0, 63, 63, 64, 65, 65, 0, 66, 66, 66, 67},    /* 10 8 slices, repeats */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"SLICES", {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75},   /* 11 in order */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* DRUM (General MIDI: 36 kick, 38 snare, 42 closed / 46 open hi-hat) */
    {"BEAT", {36, 42, 42, 42, 38, 42, 36, 42, 36, 42, 42, 36, 38, 42, 46, 42},     /* 12 */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* 16ths up a C minor arpeggio, twice: the line the ARP presets (RAVE, ARP 8BIT, ARP LEAD) suggest
     * now that the arpeggiator is the track's and a preset no longer switches it on */
    {"ARP", {48, 51, 55, 60, 63, 67, 72, 75, 48, 51, 55, 60, 63, 67, 72, 75},       /* 13 */
     {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
};
#undef T_
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

/* the parts at power-on (engine, preset, PATTERNS[n - 1] in the sequencer, 0 = empty: all are): bass, pad, lead, drums */
static const uint8_t TRK_DEF[NPART][3] = {{0, 4, 0}, {ENGI_FM6, 4, 0}, {3, 0, 0}, {ENGI_DRUM, 0, 0}}; /* ANALOG ACID,
                                                                       * FM6 PAD (was DIGITAL PAD), LOFI PULSE LD, DRUM KIT */
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }
