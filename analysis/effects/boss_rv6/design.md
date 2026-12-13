# Boss RV-6 Reverb Design Record

## Intent

- Effect slug: `boss_rv6`
- User goal: Add a versatile eight-mode reverb with recognizable Boss control layout.
- Fidelity label: documented-control-inspired digital model; not an exact clone.
- Desired controls: Mode, Time, Tone, Effect Level.
- Explicit non-goals: Exact proprietary algorithms, stereo processing, or a dedicated pitch-shifter.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| BOSS RV-6 product page | https://www.boss.info/global/products/rv-6/ | Hall, Plate, Room, Spring, Modulate, +Delay, Shimmer, Dynamic modes | High | Does not publish internal DSP architecture |
| BOSS RV-6 owner manual | https://www.boss.info/global/support/by_product/rv-6/owners_manuals/ | Mode descriptions and Time/Tone/Effect Level controls | High | No test signals or source code |

## Architecture

One four-comb/two-allpass tank runs per sample. The eight voices select parameter sets; Modulate updates diffusion at control rate, Dynamic ducks the wet tail under input, and Shimmer adds restrained rectified upper harmonics instead of a costly pitch-shift feedback network. +Delay uses an extended early reflection/pre-delay. No modes run in parallel.

## Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| mode | Mode | 0–7 / Hall / 1 | documented eight-mode list | tank ramps; texture state remains bounded |
| time | Time | 0–1 / 0.5 / 0.01 | exponential decay scaling around midpoint | feedback target ramp |
| tone | Tone | 0–1 / 0.5 / 0.01 | damping cutoff | damping ramp |
| level | Effect Level | 0–1 / 0.36 / 0.01 | wet contribution | 18 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Voice distinction | 0.5 impulse, all modes | measurable tail-energy range | max > min by 2% | host DSP suite |
| Safe operation | 3 s impulse tail, full wet | finite output, peak < 2 | strict finite and peak bounds | host DSP suite |
| Integration | registry and metadata | 8 modes, 4 controls | exact | host DSP suite |

## Resource and Safety Budget

- Expected CPU cost: one four-comb/two-allpass tank; mode-specific processing is limited to a small detector, triangle LFO, or waveshaper.
- State/RAM: about 49 KiB per active instance.
- Added latency: none.
- Oversampling: none.
- Stability bounds: tank feedback is capped by `LightweightReverb`; input and output are clamped.
- Aliasing policy: the shimmer-like voicing is a restrained harmonic approximation, not a pitch shifter.
- Parameter-jump policy: feedback, damping, diffusion, and output amount are smoothed.

## Final Verification

- Reverb DSP smoke checks: passed; all eight voices produced finite output and distinguishable tail energy (0.0003140–0.0355824).
- Full host DSP suite: passed with `python firmware/daisy/Utils/run_pedal_validation.py`.
- Daisy firmware build: passed; SRAM 63,412 B / 512 KiB, DMA 22,584 / 32 KiB, QSPI app 241,876 B.
- Registry/protocol: passed over Daisy serial and ESP32 HTTP; metadata for this effect returned successfully.
- ESP32 frontend: rebuilt and uploaded; served bundle contains this effect.
- On-device measurements/listening: not performed; hardware audio quality remains unauditioned.
- Acceptance criteria passed: host smoke checks, safety bounds, registry metadata.
- Acceptance criteria missed: none in automated checks; listening is unassessed.

## Conclusion

- Final fidelity label: documented-control-inspired model.
- Known uncertainties: the RV-6's exact mode algorithms are proprietary; Shimmer is intentionally simplified to preserve CPU headroom.
- Next best experiment: A/B impulse and decay envelopes against an RV-6 across the documented modes.
