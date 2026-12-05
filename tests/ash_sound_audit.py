#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Static guard for ASH's fixed preset banks; this is not an audio audition."""
from pathlib import Path
import ast
import re
import sys

EXPECTED = {
    "ASH_ANALOG_PRESETS": 24, "ASH_TRIO_PRESETS": 24,
    "ASH_PHASE_PRESETS": 24, "ASH_LOFI_PRESETS": 24,
    "ASH_WHEEL_PRESETS": 24, "ASH_NOISE_PRESETS": 24,
    "ASH_VOICE_PRESETS": 24, "ASH_PHYS_PRESETS": 24,
    "ASH_FM6_PRESETS": 24, "ASH_GRAIN_PRESETS": 24,
}
ARRAY = re.compile(r"static const preset_t\s+(\w+)\[\]\s*=\s*\{([\s\S]*?)\n\};")
ENTRY = re.compile(
    r'^\s*\{"([^"]+)",\s*\{([^}]*)\},\s*\{([^}]*)\},\s*(-?\d+),'
    r'\s*(\d+),\s*FX\(([^)]*)\),\s*PAT\((\d+)\)\},?\s*$'
)


def split(value):
    return tuple(part.strip() for part in value.split(","))


def numbers(value):
    return tuple(int(part) for part in split(value))



def audit_sample_generator(source, errors):
    """Validate the data-driven SAMPLE bank independently of the fixed C preset arrays."""
    sets_match = re.search(r"^CC0_SETS\s*=\s*(\[[^\n]*\])", source, re.M)
    profiles_match = re.search(r"^\s*ash\s*=\s*(\[[\s\S]*?^\s*\])", source, re.M)
    if sets_match is None or profiles_match is None:
        errors.append("SAMPLE: generator set list or ASH profile table missing")
        return
    try:
        sample_sets = ast.literal_eval(sets_match.group(1))
        profiles = ast.literal_eval(profiles_match.group(1))
    except (SyntaxError, ValueError) as exc:
        errors.append(f"SAMPLE: generator profile table is not literal data: {exc}")
        return

    if len(profiles) != 19:
        errors.append(f"SAMPLE: expected 19 ASH profiles, found {len(profiles)}")
    names = [entry[0] for entry in profiles if isinstance(entry, tuple) and len(entry) == 7]
    if len(names) != len(profiles):
        errors.append("SAMPLE: every ASH profile must contain exactly seven fields")
        return
    if len(set(names)) != len(names):
        errors.append("SAMPLE: duplicate ASH profile name")

    signatures = set()
    for entry in profiles:
        name, set_index, tune, bits, loop, cut, drive = entry
        if not isinstance(name, str) or not name.strip():
            errors.append("SAMPLE: empty or invalid profile name")
            continue
        if not isinstance(set_index, int) or not 0 <= set_index < len(sample_sets):
            errors.append(f"SAMPLE/{name}: source SET index {set_index!r} is unavailable")
        elif set_index not in (0, 2, 3):
            errors.append(f"SAMPLE/{name}: ASH profiles must use PIANO / FLUTE / SAX source sets, not SET {set_index}")
        if not isinstance(tune, int) or not -24 <= tune <= 24:
            errors.append(f"SAMPLE/{name}: TUNE outside -24..24 semitones")
        for field, value in (("BITS", bits), ("CUT", cut), ("DRV", drive)):
            if not isinstance(value, int) or not 0 <= value <= 127:
                errors.append(f"SAMPLE/{name}: {field} outside 0..127")
        if loop not in (0, 1):
            errors.append(f"SAMPLE/{name}: LOOP must be OFF or ON")
        signature = (set_index, tune, bits, loop, cut, drive)
        if signature in signatures:
            errors.append(f"SAMPLE/{name}: duplicate synthesis parameter profile")
        signatures.add(signature)

    if not re.search(r"SMP_NPRESETS \{browsable_base \+ 19\}", source):
        errors.append("SAMPLE: generated preset count is not tied to the nineteen ASH profiles")
    if len(sample_sets) <= 3 or sample_sets[0][0] != "PIANO" or sample_sets[2][0] != "FLUTE" or sample_sets[3][0] != "SAX":
        errors.append("SAMPLE: ASH profile source indices no longer map to PIANO / FLUTE / SAX")
    print(f"SAMPLE generator: {len(profiles)} ASH profiles, "
          f"{len(signatures)} unique parameter profiles, {len(sample_sets)} source-set slots")


def main():
    source = Path("firmware/src/engines.c").read_text(encoding="utf-8")
    sample_source = Path("tools/gen_samples.py").read_text(encoding="utf-8")
    found, errors = {}, []
    audit_sample_generator(sample_source, errors)
    for match in ARRAY.finditer(source):
        bank, body = match.groups()
        if bank not in EXPECTED:
            continue
        entries = []
        for line in body.splitlines():
            if not re.match(r'^\s*\{"', line):
                continue
            item = ENTRY.match(line)
            if not item:
                errors.append(f"{bank}: unparsed preset initializer: {line.strip()}")
                continue
            label, params, env, transpose, mono, fx, pattern = item.groups()
            entries.append((label, split(params), numbers(env), int(transpose),
                            int(mono), numbers(fx), int(pattern)))
        found[bank] = entries

    for bank, count in EXPECTED.items():
        entries = found.get(bank)
        if entries is None:
            errors.append(f"{bank}: bank missing")
            continue
        if len(entries) != count:
            errors.append(f"{bank}: expected {count} presets, found {len(entries)}")
        names = [e[0] for e in entries]
        params = [e[1] for e in entries]
        if len(set(names)) != len(names):
            errors.append(f"{bank}: duplicate preset name")
        if len(set(params)) != len(params):
            errors.append(f"{bank}: duplicate engine parameter vector")
        for name, _, env, _, mono, fx, pattern in entries:
            if len(env) != 4 or any(v < 0 or v > 127 for v in env):
                errors.append(f"{bank}/{name}: ADSR must be four values in 0..127")
            if len(fx) != 4 or any(v < 0 or v > 127 for v in fx):
                errors.append(f"{bank}/{name}: FX sends must be four values in 0..127")
            if mono not in (0, 1):
                errors.append(f"{bank}/{name}: voice mode flag must be 0 or 1")
            if not 0 <= pattern <= 15:
                errors.append(f"{bank}/{name}: phrase index outside 0..15")
        print(f"{bank}: {len(entries)} presets, {len(set(params))} unique engine vectors, "
              f"{len(set(e[5] for e in entries))} FX profiles, "
              f"{len(set(e[6] for e in entries))} phrase suggestions")

    # Preset parameter vectors must match the engine's editable control schema.
    # Otherwise a bank can load shifted/truncated values even while all values are in range.
    for bank, entries in found.items():
        engine = bank.replace("_PRESETS", "")
        descriptor = re.search(
            rf"static const engine_t {engine}\s*=\s*\{{([\s\S]*?)\n\}};",
            source,
        )
        if descriptor is None:
            continue
        edit = re.search(
            r"\.edit\s*=\s*\{([\s\S]*?)\n\s*\},\s*\.presets",
            descriptor.group(1),
        )
        if edit is None:
            errors.append(f"{engine}: editable control schema missing before preset table")
            continue
        field_bounds = re.findall(
            r'^\s*\{"[^"]+",\s*(\w+),\s*(-?\d+),\s*(-?\d+|[A-Z_]\w*(?:\s*[+-]\s*[A-Z_0-9]+)*)',
            edit.group(1),
            re.M,
        )
        control_count = len(field_bounds)
        if control_count != len(re.findall(r"^\s*\{", edit.group(1), re.M)):
            errors.append(f"{engine}: could not read every editable control's numeric bounds")
        for name, params, *_ in entries:
            if len(params) != control_count:
                errors.append(
                    f"{bank}/{name}: {len(params)} preset values for {control_count} engine controls"
                )
            for index, value in enumerate(params[:control_count]):
                try:
                    number = int(value)
                    field_type, lower_text, upper_text = field_bounds[index]
                    lower = int(lower_text)
                    upper = int(upper_text) if re.fullmatch(r"-?\d+", upper_text) else None
                    if number < lower or (upper is not None and number > upper):
                        errors.append(
                            f"{bank}/{name}: control {index} value {number} outside "
                            f"{lower}..{upper if upper is not None else 'dynamic'}"
                        )
                except ValueError:
                    # Some enum presets intentionally store symbolic constants (e.g. NZ_DUST,
                    # PM_MODAL) rather than numeric enum ordinals.
                    if index >= control_count or field_bounds[index][0] != "F_ENUM" or not re.fullmatch(r"[A-Z][A-Z0-9_]*", value):
                        errors.append(f"{bank}/{name}: invalid value for control {index}")
                except IndexError:
                    errors.append(f"{bank}/{name}: missing control bounds for {index}")
            if not name.strip():
                errors.append(f"{bank}: empty preset name")

    # A bank can be perfectly formed yet remain unreachable if its engine descriptor
    # is accidentally omitted from the persisted engine-index table. Guard both links.
    for bank in EXPECTED:
        engine = bank.replace("_PRESETS", "")
        descriptor = re.search(
            rf"static const engine_t {engine}\s*=\s*\{{([\s\S]*?)\n\}};",
            source,
        )
        if descriptor is None:
            errors.append(f"{engine}: engine descriptor missing")
            continue
        body = descriptor.group(1)
        if not re.search(rf"\.presets\s*=\s*{bank}\b", body):
            errors.append(f"{engine}: descriptor does not reference {bank}")
        if not re.search(rf"\.npresets\s*=\s*NELEM\({bank}\)", body):
            errors.append(f"{engine}: preset count is not tied to NELEM({bank})")

    registry = re.search(
        r"static const engine_t \*const ENGINES\[NENGINES\]\s*=\s*\{([\s\S]*?)\n\};",
        source,
    )
    if registry is None:
        errors.append("engine registry ENGINES[NENGINES] missing")
    else:
        registry_body = registry.group(1)
        for bank in EXPECTED:
            engine = bank.replace("_PRESETS", "")
            refs = re.findall(rf"&{engine}\b", registry_body)
            if len(refs) != 1:
                errors.append(f"{engine}: expected exactly one engine registry entry, found {len(refs)}")
        sample_refs = re.findall(r"&ENG_SAMPLE\b", registry_body)
        if len(sample_refs) != 1:
            errors.append(f"ENG_SAMPLE: expected exactly one registry entry, found {len(sample_refs)}")

    if errors:
        print("ASH SOUND AUDIT FAILED:", file=sys.stderr)
        for error in errors:
            print(" - " + error, file=sys.stderr)
        return 1
    print("ASH fixed-bank static audit passed. SAMPLE is data-driven and covered by sample/runtime tests.")
    print("Distinct parameters do not prove sound quality; hardware audition remains required.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
