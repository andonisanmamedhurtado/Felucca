# ASH SYNTH LAB — FM-1 architecture draft

Status: design specification, not a claim that these instruments are already implemented.
Target: M-VAVE FM-1, on the Felucca firmware base.

## Product goals

Build an instrument for dark hypnotic techno, hardgroove and tribal/industrial textures. Sound references are broad tonal targets (Serum-style digital movement, Diva-style analogue weight, BCCO / Setaoc Mass / Rene Wise aesthetics); all patches and DSP code must be original. Do not copy commercial preset banks, samples or proprietary code.

The FM-1 has four musical tracks and eight shared voices. The eleven ASH instruments are selectable sound profiles, not eleven tracks and not eleven independent voice pools. The selected profile belongs to the active track.

## Eleven proposed sound profiles

Names and macro layouts below are a working proposal; they must be auditioned and refined on the physical FM-1 before being called final.

| ID | Working name | Sound identity | Four performance controls |
|---|---|---|---|
| 0 | ASH ANALOG | Weighty mono/poly analogue-style basses and stabs | CUTOFF / RESO / ENV / DRIVE |
| 1 | ASH FM | Metallic FM basses, clangs and sharp digital percussion | OPERATOR / RATIO / MOD / DECAY |
| 2 | ASH DIVA | Warm oscillator stack, rounded filter movement and saturation | OSC MIX / CUTOFF / RESO / DRIVE |
| 3 | ASH WAVETABLE | Evolving digital tones and moving harmonic basses | TABLE / POSITION / MORPH / FILTER |
| 4 | ASH ACID | Resonant squelch, slides and biting sequences | CUTOFF / RESO / ACCENT / ENV |
| 5 | ASH INDUSTRIAL | Noisy, distorted, metallic hits and dark drones | NOISE / TONE / DECAY / CRUSH |
| 6 | ASH TRIBAL | Toms, tuned percussion, organic pulses and low rhythmic hits | PITCH / DECAY / TONE / DRIVE |
| 7 | ASH GRANULAR | Chopped, unstable and spectral textures | GRAIN / SIZE / POSITION / DENSITY |
| 8 | ASH PLUCK | Short, tuned percussive notes and glassy attacks | PITCH / DECAY / BRIGHT / BODY |
| 9 | ASH HYPNOTIC | Repeating motion, subtle modulation and rolling sequences | RATE / DEPTH / TONE / WIDTH |
| 10 | ASH DARK | Deep atmospheres, dissonant layers and tense stabs | FILTER / SHAPE / MOD / SPACE |

A profile may use an existing DSP engine as its first implementation, but it must have its own meaningful preset bank and parameter mapping. Sharing an engine is an implementation detail; merely renaming an engine is not a new instrument. A true wavetable engine or advanced analogue modelling may need new DSP work and must not be falsely represented as an exact Serum or Diva recreation.

## Firmware architecture rules

1. Keep profile IDs separate from Felucca engine IDs. Never reorder `ENGINES`, `ENGINE_ORDER`, or existing engine identifiers: projects, presets and editor protocol depend on them.
2. Keep the existing four-track / eight-shared-voice model. Profiles select the sound on a track; they do not allocate additional voices.
3. Each profile owns a descriptor: stable profile ID, display name, base engine, preset bank, four macro mappings, parameter ranges and optional secondary-page controls.
4. Macro changes must be mapped through validated engine parameters. Clamp values and preserve parameters that a profile does not own.
5. The ENV + black-key shortcut selects a profile. Repeating the same shortcut returns to HOME/Master as agreed. The combo must be consumed before piano, grid, lane, step and layer handling, and must never create a note or edit a pattern.
6. Profile selection must remain local to the active track. Changing track must restore that track's profile and macro mapping.

## Project and preset compatibility

The existing FUN10 project format is established and stores engine, preset, parameters and sequence data. Do not repurpose alignment padding, reserved bytes or undocumented fields to store a profile ID.

Before implementing persistent profile selection, design a versioned extension with explicit length/version and a legacy fallback. Existing projects must load exactly as before; projects without the extension should infer a safe default profile from their existing engine/preset. Older firmware must not be given files that it cannot safely parse. User presets need the same compatibility review.

Keep the profile ID independent from the engine ID so several profiles can share a DSP engine without losing their identity.

## Timing and external clock

All tempo-synchronised features must follow the actual tempo source, including external MIDI Clock from the Roland TR-8. Do not hard-code the four common working tempos (134, 138, 140 and 144 BPM). Test clock, Start, Stop, arpeggiator, sequencer, LFO sync and delay sync separately over USB and TRS paths supported by the hardware.

## Controls and EQ gestures

- Four physical knobs expose the active profile's four main macros.
- Additional parameters live on the existing edit pages; avoid overloading the main performance controls.
- OCT- + OCT+ held together for about 1.5 seconds is the agreed EQ shortcut: track EQ while inside a track instrument, Master EQ from HOME.
- Preserve the existing longer bootloader/update gesture and startup calibration. Do not change the update gesture until a safe replacement has been implemented and tested.

## Validation gates

A profile is not complete until:
- it has original presets with a coherent sound identity;
- its four knobs control the documented parameters;
- switching profiles does not alter steps, notes, other tracks or legacy project data;
- save/load and track switching restore the correct profile;
- all regression configurations pass;
- the physical FM-1 has been tested for sound, controls, MIDI sync and stability.

The current preset values in the ASH ANALOG bank are initial programming candidates only; they are not yet verified by listening on the physical device.
