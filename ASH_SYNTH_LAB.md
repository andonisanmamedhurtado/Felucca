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

Current development branch: `ash-synth-lab/next-batch` (validation PR #3 is draft; do not merge until CI is clean).

- ASH preset wrappers are present for all **11 target families**: ANALOG (24), PHASE (24), LOFI (24), TRIO (24), WHEEL (24), NOISE (24), VOICE (24), PHYS (24), FM6 (24), GRAIN (24) and SAMPLE (24 total: five legacy/factory slots plus 19 ASH profiles, preserving the retired PERC compatibility slot). This block expands every bank with additional differentiated profiles; the current fixed-bank totals and SAMPLE total are tracked by the static audit, with a dark/hypnotic/tribal focus. These are source-code preset counts, not a claim that every sound has been auditioned on an FM-1.
- The sequencer footer identifies LIVE / REC / STEP and displays loop steps plus exact 4/4 bar length using all ten stored divisions. STEP note entry is preserved; ACC toggles the optional 16-step grid.
- ENV + black key engine selection and the OCT- + OCT+ EQ shortcut are now implemented in source, with regression tests added.
- Four fixed EQ bands (60 Hz, 250 Hz, 2.5 kHz and 10 kHz), ±12 dB, are implemented per track and on MASTER. EQ settings are stored in the PER5 device-settings record (per physical part, across projects); older PER4 settings migrate flat.
- PRESETS > LIST now includes an ENGINE scope: factory and user presets are filtered to the selected track's engine without changing preset records or the existing settings format. PER5 preserves the 0xFF sentinel across settings round trips; older firmware normalizes it to ALL.
- A second static architecture guard now checks the heavy engines together: GRAIN's three-voice / twelve-grain limits, 2x source-rate and eight-decode aggregate ceilings, bounded render accumulator, source-zone fitting and part-memory wiring; PHYS's four model paths, three state slots, 12 modal modes, 512-sample string line and three sympathetic strings; and FM6's six-voice cap, fixed render quantum, carrier-envelope completion and state wiring. These are source invariants, not substitutes for the existing PHYS/FM6 host DSP suites or pi32v2 timing measurements.
- The static sound-bank audit now also checks that every fixed ASH bank is attached to its engine descriptor, that each descriptor derives its preset count with `NELEM(...)`, and that every ASH engine plus SAMPLE appears exactly once in the persisted engine-index registry. This catches banks that exist in source but are unreachable in the instrument. It also checks every preset's parameter-vector length against that engine's editable-control schema and validates numeric values against each control's declared limits (while accepting symbolic enum constants). The same audit now parses the data-driven SAMPLE generator table and checks all 19 ASH profile names, source-set indices, TUNE / BITS / LOOP / CUT / DRV bounds, unique parameter profiles and the generated `+19` count. This helps prevent silently shifted, truncated, out-of-range or orphaned preset loads; it remains a static source audit, not an audio audition.
- The web editor mock and its regression fixture now include all 240 fixed-bank ASH presets plus all 19 SAMPLE profiles; preset names, engine parameter vectors, envelopes and phrase indices are kept aligned with the firmware.
- The latest automated run must still confirm the new control and EQ code. No installable artifact is approved yet.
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


## ASH step-sequencer (implemented in the development branch; automated validation pending)

The pitched-track step grid is implemented as an explicit extension of Felucca's existing sequencer. It uses only the FM-1's existing controls and does not add imaginary STEP/LIVE buttons.

- LIVE remains the normal playing state when STEP REC is not active.
- SEQ keeps its existing navigation behaviour. In the piano-roll page, the existing SEQ + REC gesture explicitly activates STEP REC.
- While STEP REC is active on a pitched track, the original cursor/chord note-entry behaviour remains the default. Press the existing ACC black key to switch to the 16-step grid; the 16 white keys then toggle the last note played in LIVE at each step. Press ACC again to return to note entry.
- Existing black page-navigation keys move through the pattern. P_SLEN supports up to 64 steps, shown as up to four pages of 16.
- The footer shows the selected mode and loop length; LEDs show the selected note's hits and the page's playhead.
- The selected track owns its own step data. The FM-1 has four simultaneous parts/tracks; the eleven ASH engines are selectable sound engines, not eleven simultaneous sequencer tracks.
- This first grid pass uses one selected LIVE note at a time. Chords and detailed pitch editing remain available in the original piano roll.
- The original DRUM lane grid, piano-roll workflow, REC tap/hold behaviour, SEQ tools, parameter locks, detail editing, undo and project format must remain intact.

### Regression coverage being added

- Explicit STEP REC entry and return to normal keyboard mode.
- Toggling a note on/off at a step.
- Navigation through pages 2, 3 and 4 for 32-, 48- and 64-step patterns, including page wrap.
- Per-track isolation, including independent LIVE-note memory and footer display.
- Exact loop length for all ten stored divisions.
- Fixed preset-count checks for the ten static ASH banks; SAMPLE is checked as a data-driven bank. Host regression also walks every ASH preset's engine parameter ranges, ADSR, FX sends, filter-envelope and voice-mode values, verifies FM6 factory-patch references, checks GRAIN/SAMPLE sample sources and checks category-table lengths.
- ENGINE preset-browser scope: only the selected engine's factory and user presets appear, the filter follows engine changes, and its 0xFF settings sentinel survives a PER5 round trip while unknown values still normalize safely.
- EQ numeric-boundary checks at INT32 signal limits with all four bands at maximum cut/boost.
- Full regression coverage of the original Felucca recording and DRUM-grid behaviours.

The tests are committed but have not yet been accepted as passing on the release candidate. Do not describe the grid as hardware-validated until an FM-1 is available.

## Physical control mapping audit

The FM-1 has no dedicated SHIFT button. Do not invent one or reassign a control without checking the existing firmware gestures.

- **EDIT held / locked:** existing engine-selection layer. The white keys select engines in the displayed PRESETS order; KNOB 1 changes engine, KNOB 2 changes preset, and KNOB 3 changes favourite. The ASH regression test now checks that all eleven ASH engines are reachable this way and that changing one track does not alter another.
- **EDIT tap:** continues to navigate the EDIT pages; preserve this behaviour.
- **SEQ layer:** existing sequence tools and LEN / DIV / SWING / GATE controls remain in place.
- **REC layer:** existing recording shortcuts and click / count-in controls remain in place.
- **OCT+ + OCT- held for 1.5 s:** opens the four-band EQ for the selected track, or MASTER EQ from HOME. The four knobs set 60 Hz, 250 Hz, 2.5 kHz and 10 kHz from -12 to +12 dB. Repeat the hold to close; other controls also leave the EQ screen.
- **ENV + black key:** selects one of the eleven ASH engines using the black-key positions in the ASH bank order. Repeating the gesture for the currently selected engine returns to MASTER. A regression test covers all eleven selections and verifies other tracks stay unchanged.
- In pitched STEP REC, the ACC black key switches between original note entry and the ASH 16-step grid.
- **LIVE / REC / STEP:** the footer indicators and sequencer gestures are separate from physical button labels; do not add fictional dedicated mode buttons.

This is an audit of existing mappings plus a regression test, not a claim that the final ASH control layout is complete.

## Work remaining

- Static curation audit now runs in the host suite for all ten fixed banks: expected counts, unique names, unique engine-parameter vectors, ADSR / FX bounds, voice-mode flags and phrase indices. SAMPLE remains data-driven and is covered by runtime checks for built-in zone selection, pitch and one-shot length, GRAIN/SLICE reuse, user-slot rendering identity, audible/pitched sine fallback for a missing slot, atomic rejection of unsupported headers, out-of-range sample data, MIDI key ranges above 127 and non-boolean loop flags, plus successful recovery after restoring a valid slot image. Still audition every bank on an FM-1 and revise any sounds that are not musically useful; static uniqueness is not an audio-quality claim.

- Run the new ENV engine-selection, OCT EQ hold-timing, EQ numeric-limit and per-track LIVE-note regression tests; the melodic-grid host test now also asserts that ACC cannot take over the DRUM grid and cannot switch ordinary LIVE keyboard mode outside STEP REC. Fix any failures and check conflicts with existing layers, quick actions and MIDI.
- Record an explicit target CPU budget for the EQ once the target disassembly run completes; host audio tests now check all four bands' boost/cut response, flat bit-transparency, per-track and stereo-channel state isolation, master-channel state isolation, state clearing and full-scale headroom. Verify settings migration and persistence.
- Refresh and review the render golden baseline for the expanded preset banks. A previous host regression run rendered 162 cases with 0 health failures and 0 voice/routing failures, but reported 64 renders absent from `tests/golden.txt`; that run predates the latest bank expansion and is not evidence that the current preset set is golden-baseline protected.
- Extend regression coverage for bank boundaries, simultaneous key presses, preset recall and backwards compatibility. New host cases now verify malformed restored note patterns (rest/tie/ratchet sanitisation), DRUM-grid accent masking, melodic-grid page-2 note toggling and malformed step note-count bounds, plus SAMPLE user-slot invalidation and recovery. These tests are added but still need a fresh CI run.
- Synchronise the web editor/mock and documentation with ASH SYNTH LAB / ASH AUDIO LAB.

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
