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

Current validation branch: `ash-sample-quantizer-tests`, PR #5 targeting `ash-synth-lab/next-batch`. The previous validation commit `f9e1399a00afb1a1dbb67b7bcc8df8fa03260794` built the FM-1 package successfully but its host regression job failed; the PR remains open and unmerged.

- **Build:** the installable FM-1 firmware build completed successfully on CI run #251 (PR) and #250 (push).
- **Regression:** the three render configurations each reported 296 renders, with four changed PHYS hashes (PLUCK, BOWED METAL, DRONE STRING and HARP), 198 renders not yet present in the old golden file, zero health failures, zero voice/routing failures, zero CPU entries over budget and zero crashes. The regression gate correctly stopped publication of the golden candidate and installer.
- **Root cause identified:** the old one-core path seeded PHYS from the BSP xorshift32 generator, whose initial state is `0x01234567`. The per-part path used the same xorshift32 algorithm but a different initial seed, `0x6A09E667`. That changed the four noise-excited PHYS presets even when all configurations used the same per-part route.
- **Correction prepared:** the per-part PHYS streams now start from `0x01234567`, preserving the historical first random draw while retaining independent per-part state. This is a targeted compatibility correction; it is not considered validated until the next complete CI regression confirms the hashes.
- **Target CPU audit:** the latest disassembly step completed; zero render-loop entries were reported over budget. This is a static estimate, not a physical FM-1 cycle measurement.
- **Golden:** the 198 new render names still require review. Do not approve or replace `tests/golden.txt` mechanically; the four existing PHYS hashes must first return to the expected baseline and the candidate names must be inspected.
- **Installer:** no final installer artifact was published by the failed runs. The successful build step alone is not a verified final installer.
- **Hardware:** no firmware has been flashed to the user's FM-1. Backup and recovery safety remains a separate release gate.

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


## ASH step-sequencer (implemented; automated host validation passed, hardware validation pending)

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

The CI regression suite passed on commit `d112088f8b592d32a3c3eb0b17e9b34565387bc6`. This is host/automated validation only; do not describe the grid as hardware-validated until an FM-1 is available.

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

- Confirm the PHYS seed correction restores the four existing golden hashes identically in all three render configurations.
- Generate and inspect the complete golden candidate: all 296 render names and hashes, including the 198 newly covered renders. Only update the baseline after review confirms the changes are intentional.
- Re-run the complete host suite, sanitizers, CPU-budget checks and target disassembly audit; investigate any warning or failure rather than suppressing it.
- Re-verify the SAMPLE ADPCM optimization and the complete FM-1 app / OTA loader / .fwsc build. Download the new artifact only after CI publishes it, then verify its size and SHA-256.
- Refresh the golden review and project documentation with the actual results from the successful validation commit.
- Before any physical install, establish and verify a full original-flash backup, identify the unit's flash revision, and test the recovery route. No hardware validation has yet occurred.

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


## Golden candidate review (2026-12-05)

A golden candidate is generated only by an explicitly marked `[golden-candidate]` push or a manual workflow dispatch with `update_golden=true`. The generated file is an artifact for review; it is not automatically committed or accepted as the new sound baseline.
