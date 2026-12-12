# Univibe Design Record

## Intent

- Effect slug: `univibe`
- User goal: add a classic, chewy Uni-Vibe-style modulation effect to ChimeraMultiFX.
- Fidelity label: circuit-inspired interpretation; no measured reference unit or audio reference was supplied.
- Desired controls: Speed, Intensity, Level, and Chorus/Vibrato mode.
- Explicit non-goals: exact optical component modeling, an exact clone of a particular Uni-Vibe revision, stereo processing, or a tap-tempo input.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| User's request | Conversation, 2026-12-12 | A Univibe modulation effect is desired for this pedal | High | No particular hardware revision or sound sample specified |
| Existing project conventions | `firmware/daisy/include/effects/modulation/MXRPhase90.h`, `Effect.h`, `EffectRegistry.h` | Header-only mono effects, parameter metadata, modulation category, registry integration | High | Existing Phase 90 model is not a Uni-Vibe reference |
| Uni-Vibe behavior summary | Four phase-shifting stages swept by a lamp/photocell LFO; dry blend for chorus and phase-only path for vibrato | Circuit-inspired signal-flow target | Medium | No schematic, measured response, or reference unit supplied |

## Reference Fixture

- Sample rate: 48 kHz (Daisy Seed runtime)
- Input source impedance: not modeled
- Input levels and units: normalized float audio; ordinary range is approximately -1 to +1
- Output load: not modeled
- Supply/bias: not modeled; this is a digital effect
- Control positions: defined below
- Warmup/measurement windows: host checks discard filter startup where needed and use steady sine windows

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | LFO and optical response | Periodic control with slower photocell-like fall than rise | Smooth, slightly asymmetric sweep | Sine target passed through separate one-pole rise/fall smoothing |
| 2 | Phase network | Four cascaded first-order all-pass stages | Frequency-dependent phase rotation; moving phase cancellation against dry path | Four stable all-pass sections with staggered centers swept over roughly 1.7 octaves |
| 3 | Mode blend | Chorus mixes direct and shifted paths; vibrato uses shifted path alone | Chorus has moving notches; vibrato has pitch-modulation sidebands without dry cancellation | Smoothed dry/wet balance (50/50 in Chorus, 0/100 in Vibrato) |
| 4 | Output | Level control | Overall output trim | Smoothed linear gain from 0 to 2 |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `speed` | Speed / Hz | 0.1–10 / 1.2 / 0.01 | LFO cycles per second | 20 ms one-pole |
| `intensity` | Intensity | 0–1 / 0.8 / 0.01 | Modulation excursion, up to ±0.85 octave around staggered stage centers | 20 ms one-pole; coefficients refreshed every 16 samples |
| `level` | Level | 0–2 / 1 / 0.01 | Output gain | 20 ms one-pole |
| `mode` | Mode | 0–1 / 0 / 1; Chorus, Vibrato | 0 selects 50/50 dry/phase path; 1 selects phase path only | 20 ms one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Metadata/defaults and bypass | Fresh instance and `Tick` | Four in-range parameter descriptors; disabled `Tick(x)` returns `x` exactly | Exact for bypass; numeric descriptors finite and internally consistent | Host assertion |
| Vibrato all-pass behavior | 440 Hz sine, intensity 0, Vibrato mode, after 0.25 s | Steady RMS equals sine input RMS | Relative error < 0.5% | Host RMS comparison |
| Chorus/vibrato distinction | Same 220 Hz sine, intensity 0 | Chorus steady RMS differs from Vibrato due to dry/phase cancellation | Absolute RMS difference > 0.02 | Host RMS comparison |
| Active sweep | 440 Hz sine, 2 Hz speed, max intensity, Chorus mode | Output envelope changes during sweep | 20 ms-window RMS range > 0.05 | Host windowed RMS comparison |
| Stability and controls | Silence, finite over-range input, abrupt extrema changes | Every output remains finite; parameters clamp to metadata bounds | No non-finite output | Host stress loop |
| Firmware integration | Registry construction and full target build | `univibe` can be created and exposes modulation metadata | Build and registry assertions pass | Host test and Daisy firmware build |

## Resource and Safety Budget

- Expected CPU cost: four multiply/add all-pass stages per sample, one LFO sine, and four tangent evaluations every 16 samples; comfortably bounded for the Daisy Seed, subject to on-device CPU verification.
- State/RAM: eight all-pass state floats and scalar controls; no delay buffers.
- Added latency: none.
- Oversampling: none; the filter is linear and modulation is limited to 10 Hz.
- Stability bounds: all-pass coefficient clamped to `[-0.995, 0.995]`; input and intermediate samples bounded; parameter ranges clamped.
- Aliasing policy: no oversampling; low-rate modulation can create sidebands but should not materially alias at the bounded LFO rate.
- Parameter-jump policy: 20 ms smoothing for audible controls and coefficient refresh at 1/16 sample rate.

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| 1 | The 440 Hz static chorus/vibrato comparison did not provide a large enough dry-cancellation difference to be a robust discriminator | The chosen stage centers place a deeper dry/phase cancellation nearer 220 Hz | Move the static path comparison to 220 Hz and retain 440 Hz for modulation-envelope testing | At 220 Hz, chorus RMS 0.043184 vs vibrato RMS 0.141418; at 440 Hz with sweep, the 20 ms windowed RMS range is 0.078270 | None observed |
| 2 | Non-finite live control values could pass through the shared clamp helper; very small all-pass states could enter the denormal range | Reject non-finite parameter updates and flush negligible filter states | Added finite-value validation in `SetParam`, finite sample-rate fallback, and denormal flushing | Stress test with abrupt control changes and finite extreme samples remained finite; NaN speed update left the prior value intact | None observed |

## Final Verification

- Narrow effect tests: passed metadata/default/range, bypass, clamping, NaN parameter rejection, static chorus/vibrato RMS, swept chorus envelope, and finite-output stress checks.
- Full host DSP tests: passed; output ended with `DSP model smoke tests passed`.
- Daisy firmware build: passed clean build with the project ARM GCC toolchain; QSPI image size 199,388 bytes (2.45% of the configured 7,936 KiB application region).
- Registry/protocol: passed on the flashed Daisy: `ping`, `info`, and `effect univibe` returned the new catalog entry and four parameter descriptors. Instantiation, default values, a Vibrato mode set/get, CPU query, removal, and return to an empty lane all passed.
- On-device measurements/listening: control/protocol checks passed. The Daisy reported 2.03% CPU in one snapshot while Univibe was active. No physical audio capture or level-matched listening comparison was available.
- Board uploads: Daisy QSPI upload completed to `0x90040000`; ESP32 PlatformIO upload completed and its firmware image hash was verified. The ESP32 source was unchanged because its existing bridge serves the registry-provided parameters dynamically.
- Acceptance criteria passed: all objective host criteria and the on-device registry/parameter checks. Vibrato RMS was 0.141418 vs 0.141421 input RMS (0.002% relative error); static chorus/vibrato RMS separation was 0.098234; chorus sweep RMS range was 0.078270.
- Acceptance criteria missed: perceptual identity against a reference Uni-Vibe has not been assessed without a measured unit, source audio, or on-device listening session.

## Conclusion

- Final fidelity label: circuit-inspired interpretation
- Known uncertainties: no audio reference, measured pedal, or schematic was available, so perceptual identity is unverified. The reported 2.03% CPU is one live snapshot rather than a worst-case or long-duration measurement.
- Next best experiment: compare level-matched sine sweeps and guitar phrases from a reference Uni-Vibe at several Speed and Intensity settings, then measure CPU under simultaneous effects and long-run audio load.
