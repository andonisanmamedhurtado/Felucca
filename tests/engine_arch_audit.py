#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Static architecture guard for the selectable synth registry and heavy engines.

This checks resource ceilings and engine wiring in source. It is not a timing
measurement: host and pi32v2 budgets are checked by the normal DSP suites.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def macro(source, name):
    match = re.search(rf"^#define\s+{name}\s+([^/\n]+)", source, re.M)
    if not match:
        raise ValueError(f"{name}: definition missing")
    return match.group(1).strip()


def require(errors, source, pattern, message):
    if not re.search(pattern, source, re.M | re.S):
        errors.append(message)


def main():
    errors = []
    grain = read("firmware/src/eng_grain.c")
    phys = read("firmware/src/eng_phys.c")
    phys_dsp = read("firmware/src/phys_dsp.c")
    phys_symp = read("firmware/src/phys_symp.c")
    fm6 = read("firmware/src/eng_fm6.c")
    fm6_core = read("firmware/src/fm6_core.c")
    sample_engine = read("firmware/src/eng_sample.c")
    formant = read("firmware/src/eng_formant.c")
    drum = read("firmware/src/eng_drum.c")
    slice_engine = read("firmware/src/eng_slice.c")
    adpcm = read("firmware/src/eng_adpcm.c")
    drum_engine = read("firmware/src/eng_drum.c")
    engines = read("firmware/src/engines.c")

    # SAMPLE: validate the offset before subtracting it from data_len; avoid
    # overflow in off + packed_length on malformed flash headers.
    require(errors, sample_engine,
            r"z->off\s*>\s*h->data_len[\s\S]*?\(z->n\s*\+\s*1u\)\s*/\s*2u\s*>\s*h->data_len\s*-\s*z->off",
            "SAMPLE: packed-zone bounds must use subtraction after validating the offset")

    require(errors, sample_engine, r"voice_amp\(s,\s*m,\s*i\)\s*\*\s*2",
            "SAMPLE: sine fallback must not left-shift a possibly negative voice sample")
    require(errors, sample_engine, r"voice_amp\(v->s\[7\],\s*m,\s*i\)\s*\*\s*2",
            "SAMPLE: decoded output must not left-shift a possibly negative voice sample")
    require(errors, sample_engine, r"s\s*>=\s*0\s*\?\s*\(int32_t\)\(\(uint32_t\)s\s*&\s*~mask\)\s*:\s*-\(int32_t\)\(\(\(uint32_t\)\(-s\)\s*\+\s*mask\)\s*&\s*~mask\)",
            "SAMPLE: signed bit-depth quantization must avoid left-shifting negative samples")
    require(errors, sample_engine, r"int32_t\s+bits\s*=\s*p\[P_E2\][\s\S]*?sh\s*=\s*bits\s*/\s*10",
            "SAMPLE: BITS control must map to a bounded 0..12-bit quantizer shift")

    require(errors, grain, r"voice_amp\(y,\s*m,\s*i\)\s*\*\s*2",
            "GRAIN: output scaling must not left-shift a possibly negative voice sample")

    require(errors, formant, r"\(x\s*\*\s*64\)",
            "FORMANT: signed resonator input must not use a negative left shift")
    require(errors, formant, r"voice_amp\(s,\s*m,\s*i\)\s*\*\s*2",
            "FORMANT: output scaling must not left-shift a possibly negative sample")
    require(errors, drum, r"voice_amp\(soft_knee\(s\s*\+\s*\(s\s*>>\s*2\),\s*24000\),\s*m,\s*i\)\s*\*\s*2",
            "DRUM: output scaling must not left-shift a possibly negative sample")
    require(errors, slice_engine, r"voice_amp\(v->s\[7\],\s*m,\s*i\)\s*\*\s*2",
            "SLICE: output scaling must not left-shift a possibly negative sample")
    require(errors, adpcm, r"voice_amp\(s,\s*m,\s*i\)\s*\*\s*\(1\s*<<\s*ADP_VOL_SH\)",
            "ADPCM: output scaling must not left-shift a possibly negative sample")

    # GRAIN: bounded polyphony, bounded grain count, bounded ADPCM work and
    # a bounded seek-index / reverse-window allocation per part.
    expected = {"GR_POLY": "3", "GR_NG": "12", "GR_SEG_LOG2": "8",
                "GR_NIDX": "1024", "GR_MAXZ": "32", "GR_RB": "128"}
    for name, value in expected.items():
        try:
            actual = macro(grain, name).rstrip("uU")
            if actual != value:
                errors.append(f"GRAIN: {name} is {actual}, expected {value}")
        except ValueError as exc:
            errors.append(str(exc))
    require(errors, grain, r"#define\s+GR_STEP_MAX\s+\(2u\s*<<\s*16\)",
            "GRAIN: source playback-rate ceiling changed without an audit")
    require(errors, grain, r"#define\s+GR_LOAD_MAX\s+\(8u\s*<<\s*16\)",
            "GRAIN: aggregate ADPCM decode ceiling changed without an audit")
    require(errors, grain, r"if\s*\(c\s*>\s*GR_LOAD_MAX\)",
            "GRAIN: aggregate decode-load guard missing")
    require(errors, grain, r"if\s*\(n\s*>\s*CTL\)\s*n\s*=\s*CTL",
            "GRAIN: render block is not clamped to its stack accumulator")
    require(errors, grain, r"if\s*\(span\s*\+\s*3u\s*>\s*n\)",
            "GRAIN: short source zones are not fitted before grain playback")
    require(errors, grain, r"i\s*<\s*GR_SEG\s*&&\s*pos\s*\+\s*i\s*<\s*z->n",
            "GRAIN: final partial seek-index segment can decode beyond its sample zone")
    require(errors, grain, r"ENG_MEM_FITS\(\"GRAIN\",\s*sizeof\(gr_part_t\)\)",
            "GRAIN: part-state memory assertion missing")
    require(errors, engines, r"\.poly\s*=\s*GR_POLY[\s\S]*?\.block\s*=\s*grain_block[\s\S]*?\.mem\s*=\s*sizeof\(gr_part_t\)",
            "GRAIN: engine descriptor lost its polyphony / block hook / memory wiring")

    # PHYS: four models, three voices, 12 modal resonances, bounded string lines.
    require(errors, phys, r"enum\s*\{\s*PM_MODAL,\s*PM_STRING,\s*PM_MEMB,\s*PM_SYMP,\s*PM_COUNT\s*\}",
            "PHYS: the four-model enum changed")
    require(errors, phys, r"#define\s+PHYS_POLY\s+3\b",
            "PHYS: expected three state slots per part")
    require(errors, phys, r"ENG_MEM_FITS\(\"PHYS\",\s*sizeof\(phys_slot_t\)\s*\*\s*PHYS_POLY\)",
            "PHYS: part-state memory assertion missing")
    require(errors, phys, r"phys_note_on[\s\S]*?phys_reset\(S,\s*md,\s*PHYS_RSEED\(t\)\)",
            "PHYS: fresh voices must use the per-part random seed on dual-core builds")
    require(errors, phys_dsp, r"#define\s+PX_NMODE\s+12\b",
            "PHYS: modal count changed; recalculate CPU and state budgets")
    require(errors, phys_dsp, r"#define\s+PX_LINE\s+512\b",
            "PHYS: string delay-line size changed; recalculate memory and pitch floor")
    require(errors, phys_symp, r"#define\s+PX_NSYMP\s+3\b",
            "PHYS: sympathetic-string count changed; recalculate state and CPU budgets")
    for model, fn in (("MODAL", "px_modal_block"), ("MEMB", "px_memb_block"),
                      ("STRING", "px_string_block"), ("SYMP", "px_symp_block")):
        if fn not in phys:
            errors.append(f"PHYS: {model} model dispatch no longer calls {fn}")
    require(errors, engines, r"\.poly\s*=\s*PHYS_POLY[\s\S]*?\.mem\s*=\s*sizeof\(phys_slot_t\)\s*\*\s*PHYS_POLY",
            "PHYS: engine descriptor lost polyphony / state-memory wiring")

    # FM6: six voices and a fixed 32-sample render quantum; state and lifetime
    # hooks must remain attached to the engine descriptor.
    require(errors, fm6, r"#define\s+FM6_POLY\s+6\b",
            "FM6: expected six voices per part")
    require(errors, fm6, r"ENG_MEM_FITS\(\"FM6\",\s*sizeof\(fm6_note_t\)\s*\*\s*FM6_POLY\)",
            "FM6: part-state memory assertion missing")
    require(errors, fm6, r"if\s*\(!n\s*\|\|\s*!n->live\s*\|\|\s*len\s*!=\s*FM6_N\)",
            "FM6: fixed render-quantum / inactive-note guard missing")
    require(errors, fm6, r"static\s+int\s+fm6_done\s*\(",
            "FM6: carrier-envelope voice completion hook missing")
    require(errors, engines, r"\.poly\s*=\s*FM6_POLY[\s\S]*?\.block\s*=\s*fm6_block[\s\S]*?\.done\s*=\s*fm6_done[\s\S]*?\.mem\s*=\s*sizeof\(fm6_note_t\)\s*\*\s*FM6_POLY",
            "FM6: engine descriptor lost polyphony / block / done / memory wiring")
    require(errors, fm6_core, r"FM6_N",
            "FM6: core render quantum definition missing")
    require(errors, fm6, r"lvl\s*\*\s*65536",
            "FM6: signed level macro must use multiplication, not left-shift a negative value")
    if re.search(r"lvl\s*<<\s*16", fm6):
        errors.append("FM6: negative MLVL can reach an undefined signed left shift")

    # All eleven selectable synths remain reachable at their stable indices.
    # DRUM is the twelfth visible sound engine, not a pitched synth.
    expected_order = [0, 12, 2, 3, 4, 5, 6, 7, 8, 9, 11, 10]
    order = re.search(r"static const uint8_t ENGINE_ORDER\[NENG_SHOWN\]\s*=\s*\{([\s\S]*?)\n\};", engines)
    if order is None:
        errors.append("engine registry: ENGINE_ORDER missing")
    else:
        body = re.sub(r"(?ms)^\s*#if\b.*?^\s*#endif\s*$", "", order.group(1))
        body = re.sub(r"/\*[\s\S]*?\*/", "", body)
        values = [int(x) for x in re.findall(r"\b\d+\b", body)]
        if values != expected_order:
            errors.append(f"engine order: expected {expected_order}, found {values}")

    descriptors = {
        "ANALOG": ("ASH_ANALOG", engines), "PHASE": ("ASH_PHASE", engines),
        "LOFI": ("ASH_LOFI", engines), "SAMPLE": ("ENG_SAMPLE", sample_engine),
        "VOICE": ("ASH_VOICE", engines), "TRIO": ("ASH_TRIO", engines),
        "WHEEL": ("ASH_WHEEL", engines), "GRAIN": ("ASH_GRAIN", engines),
        "PHYS": ("ASH_PHYS", engines), "NOISE": ("ASH_NOISE", engines),
        "FM6": ("ASH_FM6", engines),
    }
    for label, (symbol, source) in descriptors.items():
        match = re.search(rf"static const engine_t\s+{symbol}\s*=\s*\{{([\s\S]*?)\n\}};", source)
        if match is None:
            errors.append(f"{label}: selectable synth descriptor missing")
            continue
        desc = match.group(1)
        for field in ("name", "edit", "note_on", "render"):
            if not re.search(rf"\.{field}\s*=", desc):
                errors.append(f"{label}: descriptor lacks {field} callback/schema")
        if label != "SAMPLE":
            if not re.search(r"\.presets\s*=", desc) or not re.search(r"\.npresets\s*=", desc):
                errors.append(f"{label}: factory preset bank is not wired")
        edit = re.search(r"\.edit\s*=\s*\{([\s\S]*?)\n\s*\}", desc)
        if edit is None or len(re.findall(r"^\s*\{", edit.group(1), re.M)) != 8:
            errors.append(f"{label}: expected exactly eight editable engine controls")

    drum = re.search(r"static const engine_t\s+ENG_DRUM\s*=\s*\{([\s\S]*?)\n\};", drum_engine)
    if drum is None or not all(re.search(rf"\.{field}\s*=", drum.group(1)) for field in ("name", "edit", "note_on", "render")):
        errors.append("DRUM: descriptor must retain its complete sound and control path")

    if errors:
        print("ASH ENGINE ARCHITECTURE AUDIT FAILED:", file=sys.stderr)
        for error in errors:
            print(" - " + error, file=sys.stderr)
        return 1
    print("ASH engine architecture audit passed: 11 synth descriptors/order, DRUM wiring, GRAIN bounds, PHYS models/state, FM6 voices/lifetime.")
    print("DSP timing still requires host regression and pi32v2 target-budget results.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
