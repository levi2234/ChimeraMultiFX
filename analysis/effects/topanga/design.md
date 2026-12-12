# Catalinbread Topanga Design Record

## Intent

- Effect slug: `catalinbread_topanga`
- User goal: add the spring-reverb sound of the Catalinbread Topanga, inspired by Fender 6G15 outboard spring units.
- Fidelity label: spring-tank-inspired algorithmic model; no physical Topanga unit or reference recording was supplied.
- Desired controls: Dwell, Tone, Volume, matching the pedal's three-knob interface.
- Explicit non-goals: a mechanical model of spring vibration, an exact clone of the Topanga firmware, or measured unit-level identity.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| User request | Conversation, 2026-12-12 | Add the Catalinbread Topanga as a named real-pedal model | High | No reference unit, schematic, or audio supplied |
| Product control set and stated inspiration | Catalinbread Topanga: Dwell, Tone, Volume; Fender 6G15-style spring reverb | User-facing controls and spring reverb target | Medium | Does not provide internal algorithm or measured impulse response |
| Project reverb primitives | `firmware/daisy/include/effects/time/LightweightReverb.h` | Bounded delay-line tank, damping, diffusion, and decay controls | High | Existing engine is a generalized comb/all-pass network, not a physical spring simulation |

## Reference Fixture

- Sample rate: 48 kHz
- Input source impedance: not modeled
- Input levels and units: normalized float; impulse checks use 0.5 peak, and tone checks use 0.04 peak broadband bursts
- Output load: not modeled
- Supply/bias: not modeled digitally
- Control positions: Dwell 0.1/0.9 and Tone minimum/maximum for discriminating checks
- Warmup/measurement windows: silence before impulse, then 0.25–4 s early/late tail windows

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Tank drive | Dwell control drives the spring input stage | Stronger excitation and longer, denser tails at higher Dwell | Smoothed input saturation and decay-time mapping |
| 2 | Spring tank | Multiple incommensurate spring travel times and reflections | Metallic, resonant, non-room-like decay | Four short, relatively sparse comb paths plus low-diffusion all-pass scattering |
| 3 | Tone | Damped high-frequency spring response | Tone changes the brightness of the tail | Feedback low-pass damping from 900 Hz to 10 kHz |
| 4 | Volume | Reverb return level with a continuous dry path | Reverb amount/output | Smoothed wet return gain |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `dwell` | Dwell | 0–1 / 0.45 / 0.01 | Input drive and tank decay from 0.45 to 4.5 s | 20 ms input-drive smoothing; tank feedback target smoothed internally |
| `tone` | Tone | 0–1 / 0.55 / 0.01 | Dark-to-bright tank damping | Tank damping target smoothed internally |
| `volume` | Volume | 0–2 / 0.7 / 0.01 | Wet return level; dry signal remains present | 20 ms one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Metadata/defaults and bypass | Fresh effect and disabled `Tick` | Three finite controls, transparent bypass | Exact bypass; metadata bounds consistent | Host assertions |
| Spring tail | 0.5 peak impulse, Dwell 0.1 vs 0.9 | Higher Dwell increases late/early tail energy | High/low ratio > 1.15 | Host energy windows |
| Tone direction | Broadband burst, Tone minimum vs maximum | Maximum Tone preserves more high-frequency tail energy | Bright/dark difference-energy ratio > 1.5 | Host difference-energy measure |
| Volume endpoint | Settled Volume 0 with impulse followed by silence | Dry impulse passes; no wet return remains audible | Dry error < 1e-5 | Host exact-path check |
| Stability | Silence, parameter extrema, NaN update, finite extreme inputs | All output remains finite and invalid control values are ignored | No NaNs/Infs | Host stress loop |
| Integration | Registry creation and Daisy target build | `catalinbread_topanga` creates with three controls | Host test and target build pass | Host assertion and Daisy build |

## Resource and Safety Budget

- Expected CPU cost: four damped comb reads, two all-pass stages, one `tanhf`, and scalar smoothing per sample; bounded and allocation-free.
- State/RAM: one existing 2048-sample four-comb/two-all-pass reverb object, about 40 KiB of float delay state.
- Added latency: no fixed dry-path latency; reverberant energy follows the spring-inspired travel times.
- Oversampling: none; input saturation is smooth and bounded.
- Stability bounds: tank feedback derives from a bounded 0.45–4.5 s decay and the existing engine caps feedback below unity; input saturation limits tank drive.
- Aliasing policy: no oversampling; saturated transient aliasing remains a known tradeoff.
- Parameter-jump policy: external controls are smoothed; tank feedback/damping targets are smoothed by the shared reverb engine.

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No reference tank or audio is available | Sparse short delay paths and restrained diffusion produce a more spring-like response than a long dense room tail | Initial tank settings and objective tail/tone checks | High-Dwell late/early energy was 0.000032 (low Dwell rounded below six decimals); bright/dark tail difference energy was 0.00001162/0.00000001; all criteria passed | None observed |

## Final Verification

- Narrow effect tests: passed metadata, bypass, Dwell-tail ordering, Tone brightness direction, dry-only Volume endpoint, parameter validation, and extreme-input stability.
- Full host DSP tests: passed; final suite printed `DSP model smoke tests passed`.
- Daisy firmware build: passed with `catalinbread_topanga` included.
- Registry/protocol: passed on the flashed Daisy; `info`, `effect catalinbread_topanga`, instantiation, default parameter metadata, and removal succeeded.
- On-device measurements/listening: protocol passed; one CPU snapshot was 8.80% with all three new models active in series. No physical spring-tank capture or reference-pedal listening was available.
- Acceptance criteria passed: all objective host checks and Daisy registry checks.
- Acceptance criteria missed: mechanical spring response and Topanga unit identity remain unverified.

## Conclusion

- Final fidelity label: spring-tank-inspired algorithmic model
- Known uncertainties: the shared comb/all-pass engine does not simulate a mechanical spring or reproduce the Topanga's unpublished internal algorithm.
- Next best experiment: compare impulse and guitar-phrase recordings against a physical Topanga across Dwell and Tone positions.
