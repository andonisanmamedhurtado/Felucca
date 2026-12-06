# Golden candidate review

The current golden baseline remains authoritative and must not be rewritten merely to silence a regression.

## PHYS mismatch investigation

The earlier CI runs (#250 push and #251 PR) reported four changed PHYS hashes. The root cause was the per-part PHYS RNG starting state: the old one-core path used the BSP `rng()`, an xorshift32 generator initialized with `0x01234567`; the per-part `noise32()` used the same xorshift32 steps but had been initialized with `0x6A09E667`.

Commit `6b1595987e40131afff866f987a4c34c3feffe0e` changed each independent PHYS stream to the historical starting state `0x01234567`, without reverting per-part isolation.

## Results after seed compatibility correction (CI run #252)

- FM-1 firmware build: passed.
- Target disassembly audit: passed; no render-loop entries over budget.
- Regression: failed only on the strict golden-hash gate.
- All three configurations (CPU2 ON, CPU2 OFF, C1_HOST) produced the same result: 296 renders, 2 changed, 0 gone, 198 names not yet in the baseline, 0 health failures, 0 voice/routing failures, 0 CPU entries over budget and 0 crashes.
- `preset/PHYS/03_BOWED_METAL` restored to its old hash `0a1ff74a8149af40`.
- `preset/PHYS/07_DRONE_STRING` restored to its old hash `809d919a2e5f66c4`.
- `preset/PHYS/02_PLUCK` remains changed: old `e0f744106512f7c8`, current `a10c85a1dcb29874`.
- `preset/PHYS/08_HARP` remains changed: old `b2833b38746154a4`, current `1bdd934bf1d70b64`.

The old BSP RNG is a shared global xorshift stream, while the new PHYS implementation deliberately uses an independent stream per part so concurrent core scheduling cannot change the audio. The shared stream is also consumed by other subsystems (including LFO sample-and-hold and sequencer random modes), so matching its initial seed alone does not guarantee every later draw is identical. The two remaining hash deltas are reproducible across all three render configurations; they are not a CPU2-only mismatch. They must be reviewed as candidate audio changes, not silently accepted or treated as random instability.

## Candidate policy

- Keep `tests/golden.txt` unchanged until the candidate is inspected.
- Generate a candidate artifact for all 296 renders, including the 198 newly covered names and the two changed PHYS hashes.
- Review the candidate before deciding whether the two deterministic PHYS changes are acceptable.
- Confirm health, voices, routing, sanitizers, CPU budget and target disassembly checks pass.
- Keep the install artifact separate from hardware approval. No FM-1 flashing is authorized by this review; a verified complete backup and recovery path are still required.


## Candidate generation gate

The strict regression gate now treats previously unlisted renders as failures; they are not silently ignored. A candidate-generation CI run may populate a temporary `tests/golden.txt` in the runner and publish it as an artifact, but that artifact is review material only and does not change the checked-in baseline. Do not copy it into the repository until all 296 renders have been inspected and the two PHYS differences have been approved. The paired-decoder equivalence test in `tests/sample_test.c` is currently a standalone simulation and does not execute a paired path in `sample_render`; it must not be used as evidence that such an optimization is active.
