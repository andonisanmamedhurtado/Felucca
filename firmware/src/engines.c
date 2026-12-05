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
    {"BASALT", {0, 4, 88, 0, 42, 92, 48, 56}, {0, 44, 32, 18}, 36, 1, FX(18, 0, 24, 8), PAT(2)},
    {"OBSIDIAN", {0, 7, 76, 0, 34, 88, 42, 52}, {0, 38, 24, 16}, 42, 1, FX(20, 0, 20, 10), PAT(2)},
    {"LOW TIDE", {3, 2, 18, 0, 28, 12, 4, 36}, {8, 72, 92, 48}, 0, 1, FX(0, 8, 18, 24), PAT(8)},
    {"IRON VEIL", {1, 5, 64, 0, 22, 76, 36, 44}, {0, 42, 28, 18}, 28, 1, FX(14, 2, 22, 12), PAT(3)},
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
    {"PULSE TRIBE", {9, 5, -12, 7, 0, 82, 52, 60}, {0, 52, 42, 18}, 24, 1, FX(18, 4, 22, 8), PAT(2)},
    {"KICK DUST", {9, 0, -12, 4, 0, 58, 46, 60}, {0, 44, 38, 20}, 18, 1, FX(16, 0, 14, 8), PAT(2)},
    {"NIGHT PULSE", {5, 7, 7, 3, 1, 68, 34, 72}, {2, 62, 54, 38}, 22, 1, FX(10, 12, 28, 22), PAT(4)},
    {"TRIBAL ENGINE", {11, 0, -12, 6, 0, 74, 42, 56}, {0, 58, 34, 24}, 16, 1, FX(18, 0, 18, 10), PAT(3)},
    {"GRAVEL SUB", {0, 0, -18, 14, 0, 34, 58, 42}, {0, 44, 72, 18}, 30, 1, FX(24, 0, 8, 4), PAT(8)},
    {"PHASE CLANG", {13, 7, 18, 2, 1, 108, 72, 38}, {0, 72, 18, 42}, 12, 0, FX(18, 8, 46, 28), PAT(7)},
    {"WARPED TOM", {11, -5, 7, 18, 2, 66, 94, 24}, {0, 58, 38, 22}, 18, 1, FX(28, 0, 12, 14), PAT(6)},
    {"HOLLOW DRIVE", {5, 18, -7, 3, 3, 92, 18, 88}, {0, 48, 62, 26}, 42, 1, FX(22, 4, 18, 10), PAT(4)},
    {"BLADE SUB", {0, 0, -22, 8, 0, 26, 82, 36}, {0, 38, 64, 14}, 34, 1, FX(28, 0, 6, 4), PAT(8)},
    {"VOLT STAB", {13, 14, 4, 22, 1, 112, 26, 76}, {0, 34, 0, 18}, 24, 0, FX(12, 12, 48, 24), PAT(6)},
    {"PHASE KICK", {9, -9, -16, 16, 2, 48, 106, 20}, {0, 52, 48, 20}, 18, 1, FX(20, 0, 10, 8), PAT(2)},
    {"STEPPED METAL", {11, 20, -4, 11, 3, 104, 88, 42}, {0, 66, 22, 24}, 38, 1, FX(26, 4, 32, 18), PAT(4)},
    {"RUBBER TONE", {5, -16, 12, 28, 1, 72, 12, 112}, {0, 48, 76, 30}, 12, 0, FX(8, 16, 34, 28), PAT(3)},
    {"TRIBAL SAW", {2, 7, -19, 17, 0, 86, 62, 54}, {0, 56, 42, 22}, 28, 1, FX(18, 4, 24, 12), PAT(4)},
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
    {"DARK VECTOR", {5, 5, 84, 28, 6, 1, 18, 38}, {0, 46, 24, 32}, 0, 1, FX(14, 8, 32, 18), PAT(4)},
    {"COLD ARC", {5, 2, 92, 18, 8, 1, 14, 26}, {0, 48, 18, 30}, 0, 1, FX(10, 8, 30, 18), PAT(4)},
    {"SHARD", {6, 8, 108, 42, 4, 0, 24, 46}, {0, 84, 0, 52}, 0, 0, FX(18, 12, 42, 48), PAT(7)},
    {"BLACK PRISM", {4, 3, 96, 32, 12, 1, 20, 34}, {0, 62, 22, 38}, 0, 1, FX(12, 10, 34, 24), PAT(5)},
    {"GLASS NEEDLE", {6, 2, 112, 14, 2, 1, 8, 72}, {0, 92, 0, 34}, 0, 0, FX(4, 10, 52, 42), PAT(7)},
    {"SUB ORACLE", {3, 1, 42, 18, 0, 0, 46, 8}, {0, 42, 22, 18}, 0, 1, FX(18, 0, 14, 8), PAT(8)},
    {"FRACTURE", {7, 8, 118, 74, 20, 1, 52, 92}, {0, 64, 0, 28}, 0, 1, FX(26, 8, 38, 20), PAT(4)},
    {"COLD MACHINE", {2, 6, 76, 8, 14, 0, 4, 112}, {0, 56, 12, 22}, 0, 1, FX(12, 2, 22, 14), PAT(3)},
    {"NARROW PULSE", {1, 7, 38, 12, 18, 1, 2, 18}, {0, 44, 16, 20}, 0, 1, FX(14, 0, 20, 10), PAT(2)},
    {"MIRROR TONE", {2, 8, 124, 92, 0, 0, 34, 118}, {0, 78, 0, 54}, 0, 0, FX(4, 22, 54, 72), PAT(7)},
    {"RUSTED EDGE", {7, 3, 104, 46, 22, 1, 60, 64}, {0, 42, 18, 28}, 0, 1, FX(30, 2, 28, 18), PAT(4)},
    {"SUB PHASER", {0, 5, 22, 6, 4, 0, 58, 12}, {0, 38, 32, 16}, 0, 1, FX(18, 0, 12, 8), PAT(8)},
    {"ORBITAL GLASS", {6, 1, 116, 22, 10, 1, 18, 104}, {0, 88, 0, 82}, 0, 0, FX(0, 42, 50, 94), PAT(7)},
    {"DENSE CIRCUIT", {4, 8, 68, 84, 26, 1, 42, 36}, {0, 52, 28, 22}, 0, 1, FX(24, 8, 26, 16), PAT(3)},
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
    {"RUST LOOP", {4, 2, 72, 48, 30, 52, 1, 92}, {0, 54, 46, 22}, 0, 1, FX(18, 4, 26, 12), PAT(4)},
    {"DARK BYTE", {4, 2, 84, 38, 22, 44, 1, 82}, {0, 46, 32, 24}, 0, 1, FX(14, 4, 26, 16), PAT(2)},
    {"TAPE GHOST", {1, 3, 54, 62, 34, 26, 2, 72}, {12, 78, 64, 58}, 0, 0, FX(6, 22, 38, 52), PAT(5)},
    {"ASH MEMORY", {2, 4, 68, 52, 28, 38, 1, 76}, {4, 58, 42, 30}, 0, 1, FX(12, 8, 30, 22), PAT(3)},
    {"BIT ROTOR", {3, 2, 18, 74, 12, 82, 0, 64}, {0, 42, 28, 18}, 0, 1, FX(22, 0, 16, 8), PAT(2)},
    {"PIXEL GONG", {2, 4, 112, 18, 8, 6, 0, 120}, {0, 88, 0, 58}, 0, 0, FX(8, 18, 44, 52), PAT(7)},
    {"TAPE MOTOR", {1, 3, 42, 36, 54, 72, 1, 78}, {12, 64, 54, 32}, 0, 1, FX(18, 8, 24, 18), PAT(4)},
    {"GLITCH CHOIR", {0, 4, 96, 58, 22, 44, 3, 108}, {38, 82, 106, 72}, 0, 0, FX(4, 32, 46, 68), PAT(5)},
    {"TINY ENGINE", {0, 1, 16, 12, 8, 6, 2, 52}, {0, 48, 42, 20}, 0, 1, FX(10, 0, 10, 8), PAT(2)},
    {"CRACKLE PAD", {4, 3, 108, 92, 42, 18, 0, 84}, {54, 88, 104, 76}, 0, 0, FX(12, 34, 42, 82), PAT(5)},
    {"SQUARE TICK", {1, 0, 34, 18, 6, 12, 0, 126}, {0, 38, 0, 18}, 0, 1, FX(4, 0, 16, 8), PAT(4)},
    {"BROKEN TAPE", {3, 2, 76, 66, 68, 92, 3, 62}, {18, 72, 62, 42}, 0, 0, FX(16, 16, 34, 48), PAT(7)},
    {"CHIP DRONE", {2, 4, 58, 24, 18, 8, 0, 38}, {72, 92, 116, 98}, 0, 0, FX(0, 44, 30, 90), PAT(5)},
    {"NOISY STEP", {4, 1, 124, 48, 32, 58, 1, 116}, {0, 58, 88, 38}, 0, 1, FX(20, 4, 26, 18), PAT(3)},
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
    {"IRON PULSE", {9, -2, 4, 3, 2, 72, 54, 2}, {0, 66, 116, 42}, 0, 0, FX(24, 4, 22, 24), PAT(4)},
    {"LOW ROTOR", {4, -5, 1, 0, 0, 18, 12, 1}, {0, 78, 118, 58}, 0, 0, FX(4, 18, 20, 58), PAT(5)},
    {"IRON CHOIR", {9, -2, 2, 3, 2, 54, 38, 2}, {18, 82, 124, 66}, 0, 0, FX(16, 22, 34, 68), PAT(7)},
    {"ROTARY SUB", {6, -4, 3, 1, 0, 34, 20, 1}, {0, 82, 120, 62}, 0, 0, FX(8, 18, 28, 56), PAT(3)},
    {"BONE ORGAN", {12, -6, 5, -2, 4, 84, 72, 0}, {0, 74, 116, 48}, 0, 0, FX(16, 8, 26, 58), PAT(5)},
    {"LOW REGISTER", {2, -8, -4, 1, 0, 28, 14, 2}, {0, 80, 120, 62}, 0, 0, FX(6, 14, 12, 44), PAT(8)},
    {"METAL ROTARY", {14, 3, 7, 6, 6, 96, 112, 1}, {0, 56, 102, 34}, 0, 0, FX(32, 2, 18, 28), PAT(4)},
    {"DUST CHORALE", {7, -1, 6, -5, 3, 44, 38, 2}, {18, 92, 124, 76}, 0, 0, FX(8, 38, 34, 82), PAT(7)},
    {"CATHEDRAL", {15, 5, 7, -4, 5, 62, 44, 1}, {18, 96, 124, 86}, 0, 0, FX(4, 42, 38, 92), PAT(5)},
    {"BASS ROTOR", {3, -7, -8, 2, 1, 38, 18, 0}, {0, 74, 112, 54}, 0, 0, FX(18, 0, 12, 22), PAT(8)},
    {"FIFTH STACK", {11, 2, 8, 7, 2, 78, 64, 2}, {0, 66, 118, 48}, 0, 0, FX(10, 20, 28, 44), PAT(6)},
    {"WORN REED", {1, -3, 4, -7, 6, 52, 88, 1}, {8, 84, 104, 66}, 0, 0, FX(22, 18, 36, 62), PAT(4)},
    {"SUB HARMONIC", {5, -8, -6, -2, 0, 22, 10, 0}, {0, 88, 120, 74}, 0, 0, FX(6, 26, 14, 52), PAT(8)},
    {"RITUAL ROTOR", {13, 4, 2, 6, 4, 108, 92, 2}, {24, 90, 122, 82}, 0, 0, FX(18, 32, 42, 86), PAT(7)},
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
    {"SUB STATIC", {NZ_DUST, 8, 48, 22, 40, 18, 6, 12}, {0, 52, 38, 18}, 0, 0, FX(20, 0, 12, 8), PAT(2)},
    {"SUB HISS", {NZ_DUST, 4, 38, 18, 32, 12, 4, 8}, {0, 44, 28, 18}, 0, 0, FX(18, 0, 10, 8), PAT(2)},
    {"CONCRETE", {NZ_META, 18, 88, 46, 94, 36, 22, 12}, {6, 70, 42, 54}, 0, 0, FX(20, 12, 34, 46), PAT(4)},
    {"RITUAL STATIC", {NZ_META, 12, 72, 38, 82, 24, 16, 10}, {0, 68, 44, 38}, 0, 0, FX(16, 10, 30, 42), PAT(6)},
    {"GRANITE", {NZ_META, 34, 104, 22, 118, 64, 38, 18}, {0, 62, 38, 32}, 0, 0, FX(28, 6, 24, 38), PAT(4)},
    {"SUB PRESSURE", {NZ_ANLG, 6, 18, 14, 28, 4, 12, 2}, {0, 48, 42, 18}, 0, 0, FX(24, 0, 8, 6), PAT(2)},
    {"GLASS STATIC", {NZ_LFSR, 0, 92, 64, 120, 76, 0, 104}, {0, 84, 8, 42}, 0, 0, FX(6, 18, 46, 34), PAT(7)},
    {"WIND TUNNEL", {NZ_DUST, 108, 62, 116, 54, 88, 112, 22}, {24, 96, 72, 92}, 0, 0, FX(2, 34, 48, 88), PAT(5)},
    {"AIR SHAFT", {NZ_ANLG, 116, 22, 72, 84, 18, 118, 8}, {28, 90, 84, 86}, 0, 0, FX(0, 28, 40, 92), PAT(5)},
    {"DUST IMPACT", {NZ_DUST, 2, 126, 112, 124, 124, 2, 126}, {0, 18, 0, 16}, 0, 0, FX(30, 0, 18, 8), PAT(7)},
    {"DIGITAL FOG", {NZ_LFSR, 0, 68, 92, 112, 52, 0, 46}, {32, 86, 92, 78}, 0, 0, FX(4, 32, 50, 84), PAT(5)},
    {"METAL BREATH", {NZ_META, 54, 118, 14, 102, 82, 44, 26}, {12, 72, 38, 54}, 0, 0, FX(26, 10, 36, 56), PAT(4)},
    {"SUB ENGINE", {NZ_ANLG, 0, 8, 6, 18, 2, 4, 0}, {0, 36, 58, 14}, 0, 0, FX(28, 0, 6, 4), PAT(2)},
    {"WHITE RITUAL", {NZ_DUST, 72, 124, 88, 118, 106, 96, 34}, {4, 94, 72, 92}, 0, 0, FX(0, 38, 52, 98), PAT(7)},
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
    {"DARK UTTER", {24, 88, 42, -7, 92, 72, 88, 12}, {12, 74, 84, 42}, 0, 1, FX(16, 8, 36, 32), PAT(4)},
    {"THROAT", {18, 84, 36, -4, 104, 42, 82, 18}, {4, 62, 78, 36}, 0, 1, FX(12, 6, 30, 28), PAT(4)},
    {"DROWNED", {6, 104, 72, -8, 52, 88, 96, 42}, {46, 90, 112, 84}, 0, 0, FX(0, 42, 46, 88), PAT(7)},
    {"LOW CHANT", {12, 96, 52, -6, 74, 64, 76, 28}, {18, 82, 94, 58}, 0, 0, FX(8, 22, 40, 62), PAT(5)},
    {"FORMANT KNIFE", {108, 8, 14, 8, 118, 4, 28, 2}, {0, 42, 24, 18}, 0, 1, FX(24, 0, 34, 18), PAT(4)},
    {"BREATH TEMPLE", {4, 124, 92, -10, 28, 126, 116, 64}, {58, 96, 112, 94}, 0, 0, FX(0, 54, 42, 98), PAT(7)},
    {"VOCAL SUB", {42, 24, 6, -12, 72, 12, 18, 0}, {0, 52, 58, 24}, 0, 1, FX(12, 0, 12, 12), PAT(8)},
    {"BROKEN SPEECH", {84, 42, 116, 11, 104, 88, 122, 34}, {8, 68, 72, 34}, 0, 1, FX(18, 8, 40, 30), PAT(3)},
    {"VOWEL DRONE", {12, 118, 8, -12, 12, 124, 18, 4}, {76, 96, 120, 104}, 0, 0, FX(0, 62, 28, 100), PAT(5)},
    {"GUTTER TALK", {126, 4, 120, 12, 124, 18, 124, 2}, {0, 54, 46, 24}, 0, 1, FX(28, 0, 26, 18), PAT(4)},
    {"HOLLOW CHANT", {22, 82, 36, -9, 44, 104, 64, 22}, {34, 88, 112, 82}, 0, 0, FX(4, 36, 42, 88), PAT(7)},
    {"FORMANT PULSE", {64, 12, 2, 7, 116, 12, 24, 8}, {0, 42, 20, 18}, 0, 1, FX(16, 2, 38, 22), PAT(2)},
    {"AIR MONK", {2, 126, 112, -12, 8, 127, 124, 92}, {84, 100, 118, 110}, 0, 0, FX(0, 68, 48, 112), PAT(5)},
    {"LOW FORMANT", {38, 52, 16, -12, 68, 22, 8, 0}, {0, 58, 66, 30}, 0, 1, FX(18, 0, 16, 10), PAT(8)},
    {"SHATTER VOX", {116, 28, 124, 12, 126, 96, 112, 48}, {4, 62, 58, 26}, 0, 1, FX(22, 4, 46, 28), PAT(3)},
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
    {"BASALT BELL", {PM_MODAL, 104, 112, 116, 8, 120, 0, 14}, {0, 82, 92, 58}, 0, 0, FX(20, 8, 34, 46), PAT(7)},
    {"STEEL TICK", {PM_MODAL, 112, 102, 116, 4, 120, 0, 10}, {0, 74, 54, 34}, 0, 0, FX(24, 4, 28, 36), PAT(7)},
    {"SKIN TOM", {PM_MEMB, 88, 52, 38, 44, 116, 18, 26}, {0, 84, 110, 48}, 0, 0, FX(18, 0, 16, 32), PAT(2)},
    {"HOLLOW SKIN", {PM_MEMB, 76, 68, 54, 32, 104, 24, 18}, {0, 76, 104, 44}, 0, 0, FX(12, 4, 24, 38), PAT(4)},
    {"MUTED ANVIL", {PM_MODAL, 118, 42, 118, 6, 82, 0, 4}, {0, 72, 44, 28}, 0, 0, FX(26, 0, 18, 20), PAT(7)},
    {"GLASS CAVITY", {PM_MODAL, 18, 112, 92, 82, 74, 0, 54}, {0, 96, 0, 72}, 0, 0, FX(0, 28, 42, 72), PAT(6)},
    {"RINGING PLATE", {PM_MODAL, 124, 124, 104, 2, 124, 0, 2}, {0, 84, 24, 38}, 0, 0, FX(30, 2, 32, 42), PAT(7)},
    {"DAMPED WOOD", {PM_MODAL, 28, 22, 38, 104, 68, 0, 84}, {0, 88, 12, 48}, 0, 0, FX(4, 12, 20, 34), PAT(3)},
    {"TUNED SLAB", {PM_MODAL, 64, 124, 74, 48, 88, 0, 96}, {0, 90, 18, 52}, 0, 0, FX(8, 18, 34, 56), PAT(7)},
    {"DARK RESONATOR", {PM_MODAL, 42, 88, 122, 16, 112, 0, 28}, {0, 64, 54, 34}, 0, 0, FX(22, 4, 28, 38), PAT(4)},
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
    {"SUB ORBIT", {0, 6, -20, -3, -18, 2, 8, 2}, {0, 0, 127, 0}, 0, 1, FX(10, 0, 10, 18), PAT(2)},
    {"GLASS SUB", {0, 4, -24, -2, -18, 1, 4, 2}, {0, 0, 127, 0}, 0, 1, FX(8, 0, 10, 18), PAT(2)},
    {"RITUAL METAL", {0, 6, 12, 3, 16, -2, 18, 1}, {0, 0, 127, 0}, 0, 0, FX(16, 18, 36, 68), PAT(7)},
    {"SUB CEREMONY", {0, 5, -18, -1, -22, 2, 12, 1}, {0, 0, 127, 0}, 0, 1, FX(12, 0, 14, 22), PAT(3)},
    {"FM PRESSURE", {0, 7, 28, 5, -18, 4, 22, 3}, {0, 0, 127, 0}, 0, 1, FX(26, 0, 16, 22), PAT(2)},
    {"HOLLOW FM", {0, -5, -8, 7, 28, -4, 54, 6}, {0, 0, 127, 0}, 0, 0, FX(4, 42, 38, 72), PAT(5)},
    {"METAL SEQUENCE", {0, 6, 18, -6, 36, 5, 12, 5}, {0, 0, 127, 0}, 0, 1, FX(18, 8, 42, 28), PAT(4)},
    {"DARK OPERATOR", {0, -7, -32, 9, -42, -6, 68, 0}, {0, 0, 127, 0}, 0, 1, FX(10, 0, 22, 18), PAT(3)},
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
    {"RITUAL DUST", {0, 18, 58, 46, -5, 38, 26, 84}, {24, 78, 108, 72}, 0, 0, FX(8, 18, 34, 64), PAT(7)},
    {"CINDER", {2, 14, 48, 38, -9, 24, 34, 72}, {0, 66, 94, 58}, 0, 0, FX(14, 6, 28, 42), PAT(4)},
    {"VOID RAIN", {3, 82, 28, 56, -14, 76, 88, 64}, {18, 80, 104, 72}, 0, 0, FX(8, 20, 42, 76), PAT(7)},
    {"EMBER FIELD", {1, 26, 42, 44, -8, 46, 38, 66}, {8, 72, 98, 64}, 0, 0, FX(10, 12, 32, 52), PAT(5)},
    {"ASHEN ORBIT", {1, 92, 18, 28, -18, 104, 112, 46}, {12, 74, 86, 62}, 0, 0, FX(14, 18, 46, 70), PAT(7)},
    {"MICRO RITUAL", {0, 8, 116, 118, 12, 18, 4, 112}, {0, 88, 104, 82}, 0, 0, FX(0, 26, 52, 86), PAT(5)},
    {"LOW SHARDS", {2, 48, 34, 16, -24, 72, 92, 28}, {0, 54, 74, 32}, 0, 0, FX(20, 0, 24, 24), PAT(2)},
    {"PHANTOM BED", {3, 116, 54, 42, 19, 122, 64, 96}, {42, 90, 112, 96}, 0, 0, FX(0, 48, 42, 98), PAT(5)},
    {"SILT MOTION", {0, 64, 24, 52, -22, 112, 18, 34}, {0, 62, 88, 48}, 0, 0, FX(16, 4, 30, 38), PAT(4)},
    {"GLASS SWARM", {1, 12, 124, 92, 18, 26, 118, 118}, {18, 94, 110, 96}, 0, 0, FX(0, 44, 52, 94), PAT(7)},
    {"BASS PARTICLE", {2, 104, 16, 20, -24, 88, 104, 18}, {0, 46, 66, 28}, 0, 0, FX(24, 0, 16, 12), PAT(8)},
    {"SHARD FIELD", {3, 34, 108, 124, 8, 64, 28, 82}, {22, 84, 102, 72}, 0, 0, FX(10, 22, 42, 76), PAT(7)},
    {"FROZEN RUST", {1, 118, 42, 34, -16, 116, 72, 52}, {12, 76, 96, 58}, 0, 0, FX(18, 8, 34, 48), PAT(5)},
    {"SUB ATMOS", {0, 86, 8, 12, -20, 48, 126, 12}, {0, 42, 72, 34}, 0, 0, FX(22, 0, 10, 8), PAT(8)},
    {"RITUAL DUST2", {2, 6, 88, 108, 22, 8, 52, 124}, {36, 92, 116, 104}, 0, 0, FX(0, 38, 48, 98), PAT(7)},
    {"METAL GRAINS", {3, 72, 116, 18, -12, 124, 12, 62}, {0, 68, 82, 44}, 0, 0, FX(26, 6, 26, 34), PAT(4)},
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
    if (e != &ENG_SAMPLE && e != &ENG_GRAIN && e != &ASH_GRAIN)
        return 0;
    *code = (e == &ENG_GRAIN || e == &ASH_GRAIN ? 32u : 1u) + si % 32u;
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
