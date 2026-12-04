# ASH SYNTH LAB

**ASH AUDIO LAB — custom firmware and sound-design project for the M-VAVE FM-1**

- Project: **ASH SYNTH LAB**
- Brand: **ASH AUDIO LAB**
- Artist / sound-design identity: **ASH** (`@ash_techno`)
- Firmware base: Felucca by Leo Kuroshita / Hügelton Instruments
- Musical direction: dark hypnotic techno, hardgroove, tribal rhythm, deep bass, metallic stabs and evolving textures.

## Goal

Deliver one complete, stable ASH firmware build before the user's FM-1 arrives. Development should be grouped into coherent blocks, integrated, then compiled and regression-tested together. A physical FM-1 is still required for final hardware validation.

Serum, Diva and contemporary underground techno are sonic references only. ASH presets must be original designs; do not copy proprietary code, samples or protected presets.

## Verified implementation snapshot

Known repository state at commit `264c058e700c225e890cfa777832aa2343beb120`:

- ASH preset wrappers exist for **ANALOG, PHASE, LOFI and TRIO**.
- These banks contain **22 ASH-labelled preset entries**: ANALOG 8, PHASE 4, LOFI 5 and TRIO 5. This is a source-code count, not a claim that every sound has been auditioned on an FM-1.
- The web editor mock was updated to reflect these banks.
- The firmware compilation step passed, but the full regression job **failed**: the golden-render baseline reports 25 new renders and 3 old LOFI renders no longer present. Voice, routing and health checks reported no failures. No installable artifact was published because the regression gate failed. The expected audio baselines must be reviewed and updated only after confirming the preset changes are intentional.
- The firmware has not been installed or physically tested on the user's FM-1.

## Target sound families

The intended 11 main sound families reuse existing Felucca engines:

1. ANALOG — basses and leads
2. FM6 — metallic and digital tones
3. PHASE — hypnotic phase-distortion sounds
4. TRIO — three-oscillator basses, stabs and sync textures
5. LOFI — degraded digital tones and textures
6. GRAIN — granular atmospheres and evolving textures
7. PHYS — plucks, resonances and physical-model sounds
8. VOICE — synthetic formants and vocal-like tones
9. WHEEL — harmonic and organ-like layers
10. NOISE — noise, drones and transitions
11. SAMPLE — sample-based sounds, limited to samples actually present in the firmware

DRUM, SLICE and ADPCM remain utility engines/features where enabled; do not delete them merely to make the main list contain eleven entries.

## Work remaining

- Create and curate ASH sound banks for FM6, SAMPLE, VOICE, WHEEL, GRAIN, PHYS and NOISE.
- Validate preset values against each engine's parameter ranges and category table.
- Make preset browsing stay within the selected engine's bank while preserving factory presets, user presets, project compatibility and editor protocol.
- Finalise control gestures. Preserve existing EDIT-held engine selection unless a tested replacement is ready. ENV + black-key entry/exit is a proposal and must be checked against existing layers and quick actions.
- Implement a genuine user-facing EQ only after defining its signal path, bands, ranges and CPU cost. OCT+OCT− long press (~1.5 s) is a proposed gesture, not an existing EQ feature.
- Add automated tests for bank boundaries, engine switching, gesture timing, simultaneous key presses, preset recall and backwards compatibility.
- Update the editor/mock and documentation consistently to ASH SYNTH LAB / ASH AUDIO LAB.

## Hardware constraints

- Target: M-VAVE FM-1 only.
- Four musical parts/tracks; each part runs one selected engine at a time.
- The engine interface exposes up to eight voices per part, subject to allocator and engine polyphony limits.
- Seven physical encoders: four parameter knobs plus SELECT, ALGORITHM and PRESETS. Pages/macros can remap them but cannot create extra controls.
- Preserve sequencer, project storage, user presets, USB MIDI, TRS MIDI and editor SysEx protocol.
- GRAIN and some effects have high CPU cost; measure combined worst-case use.
- SAMPLE depends on the actual sample set; do not claim a sound is available unless its sample exists.
- Do not change flash layout, JEDEC handling, bootloader or update behaviour without physical regression tests and a verified recovery route.

## Tempo targets

Common working tempos are **134, 138, 140 and 144 BPM**. Keep the firmware's supported tempo range; do not restrict it to only these four values.

## Release criteria

ASH SYNTH LAB is complete only when:

1. All 11 banks contain varied, valid presets and matching categories.
2. Preset navigation and save/recall work without damaging existing projects or user data.
3. Gestures do not interfere with notes, sequencer, EDIT layers, DRUM quick actions or MIDI.
4. EQ and sound processing pass CPU, memory and audio regression tests.
5. The full automated build and regression suite pass on the release commit.
6. The installable firmware artifact is published and verified.
7. Once the user's FM-1 is available, installation, controls, sound, MIDI sync and recovery are physically tested.

An automated build is not proof of device-level operation. Until the last item is complete, hardware validation remains pending.

## Licensing and attribution

Felucca is GPL-3.0-only. Preserve upstream copyright and licence notices, identify modifications, and retain third-party notices. ASH branding identifies this fork and original contributions; it does not erase upstream authorship or restrict rights granted by the GPL.
