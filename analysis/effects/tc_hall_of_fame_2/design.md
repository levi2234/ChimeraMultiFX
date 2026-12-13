# TC Electronic Hall of Fame 2 Reverb Design Record

## Intent

- Effect slug: `tc_hall_of_fame_2`
- User goal: Add an accessible multi-algorithm reverb with TC's familiar type, decay, tone, and level controls.
- Fidelity label: documented-control-inspired digital model; not an exact clone.
- Desired controls: Type, Decay, Tone, Effect Level.
- Explicit non-goals: TonePrint loading, MASH footswitch control, stereo processing, or proprietary code.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| TC Electronic Hall of Fame 2 product page | https://www.tcelectronic.com/en/products/0709-AFS | Room, Hall, Spring, Plate, Church, Mod, Lo-Fi, Shimmer types and controls | High | Internal algorithms are proprietary |
| TC Electronic HOF2 owner manual | linked from the product support page | parameter behavior and MASH/TonePrint context | High | No algorithm diagrams or impulse responses |

## Architecture

One four-comb/two-allpass tank runs for all voices. The type selector chooses decay, damping, diffusion, size, and predelay profiles. Mod varies diffusion at control rate; Lo-Fi uses a soft harmonic reduction with a darker profile; Shimmer adds restrained rectified upper harmonics instead of a pitch shifter. MASH and TonePrint are excluded because neither maps to the current effect parameter interface.

## Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| mode | Type | 0–7 / Room / 1 | documented voice list | tank ramps |
| decay | Decay | 0–1 / 0.5 / 0.01 | exponential decay scaling | feedback target ramp |
| tone | Tone | 0–1 / 0.5 / 0.01 | damping cutoff | damping ramp |
| level | Effect Level | 0–1 / 0.35 / 0.01 | wet contribution | 18 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Voice distinction | 0.5 impulse, all modes | measurable tail-energy range | max > min by 2% | host DSP suite |
| Safe operation | 3 s impulse tail, full wet | finite output, peak < 2 | strict finite and peak bounds | host DSP suite |
| Integration | registry and metadata | 8 modes, 4 controls | exact | host DSP suite |

## Resource and Safety Budget

- Expected CPU cost: one four-comb/two-allpass tank; no parallel algorithm engines.
- State/RAM: about 49 KiB per active instance.
- Added latency: none.
- Oversampling: none.
- Stability bounds: bounded feedback, input/output clamp, and a stable soft-knee Lo-Fi texture.
- Aliasing policy: shimmer-like approximation avoids a pitch-shifter delay network.
- Parameter-jump policy: feedback, damping, diffusion, and wet amount are smoothed.

## Final Verification

- Reverb DSP smoke checks: passed; all eight voices produced finite output and distinguishable tail energy (0.0032215–0.0702519).
- Full host DSP suite: passed with `python firmware/daisy/Utils/run_pedal_validation.py`.
- Daisy firmware build: passed; SRAM 63,412 B / 512 KiB, DMA 22,584 / 32 KiB, QSPI app 241,876 B.
- Registry/protocol: passed over Daisy serial and ESP32 HTTP; metadata for this effect returned successfully.
- ESP32 frontend: rebuilt and uploaded; served bundle contains this effect.
- On-device measurements/listening: not performed; hardware audio quality remains unauditioned.
- Acceptance criteria passed: host smoke checks, safety bounds, registry metadata.
- Acceptance criteria missed: none in automated checks; listening is unassessed.

## Conclusion

- Final fidelity label: documented-control-inspired model.
- Known uncertainties: exact TC algorithms, TonePrint patches, and MASH response are not represented; Shimmer is intentionally lightweight.
- Next best experiment: compare mode envelopes and tone sweeps against the Hall of Fame 2.
