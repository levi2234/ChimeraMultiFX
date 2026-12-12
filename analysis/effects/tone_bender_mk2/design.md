# Sola Sound Tone Bender MkII Design Record

## Intent

- Effect slug: `sola_sound_tone_bender_mk2`
- User goal: Add a three-transistor style germanium fuzz with touch-sensitive cleanup that responds differently from the Big Muff and RAT.
- Fidelity label: circuit-inspired
- Desired controls: Attack and Volume, following the two controls on the MkII.
- Explicit non-goals: Exact transistor, bias, polarity, enclosure, or component-tolerance reproduction.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| Sola Sound Tone Bender MkII product/control descriptions | MkII user-facing Attack and Volume controls | Control names and broad fuzz character | Medium | No measured transfer curves or production unit supplied |
| Published Tone Bender MkII circuit variants | Three cascaded germanium transistor gain stages and interstage coupling | Staged gain, asymmetric clipping, coupling filters | Medium | Published circuits vary by revision, transistor selection, and bias |
| User's requested comparison | Existing Chimera Big Muff Pi and RAT models | Different cleanup and response are required | High | Does not provide a recorded reference unit |

## Reference Fixture

- Sample rate: 48 kHz host tests; runtime sample rate is supplied by Daisy
- Input source impedance: Not supplied; fixed digital high-pass approximates coupling and guitar-volume cleanup remains signal-dependent
- Input levels and units: Normalized float; objective tests use 0.003 and 0.050 peak sine inputs
- Output load: Digital mono float
- Supply/bias: No analog reference fixture; fixed asymmetric transistor knees
- Control positions: Attack 0.30 for cleanup comparison; Attack 0.05/0.95 for range check
- Warmup/measurement windows: 4096/16384 samples for harmonic analysis

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Input coupling | Low-frequency RC coupling | Reduces subsonic energy and allows level-dependent cleanup | 82 Hz one-pole high-pass |
| 2 | First transistor stage | Common-emitter gain with asymmetric germanium-like clipping | Attack control changes drive; positive and negative transfer differ | Smoothed gain into asymmetric `tanh` clip |
| 3 | Interstage coupling and gain | AC coupling into second high-gain stage | Cascaded saturation, low-frequency roll-off, fuzz density | 38 Hz one-pole high-pass and second asymmetric clip |
| 4 | Output stage | Final transistor-like limiting and output coupling | Dense sustain with volume control and bounded DC | Third asymmetric clip, 7.6 kHz low-pass and DC blocker |

An internal input expander sits before the first clipping stage. Its envelope detector uses a 1 ms attack and 50 ms release; inputs below 0.00065 peak close the gate and inputs above 0.0018 open it. The added input-hiss control is not exposed as a third knob, preserving the MkII's Attack and Volume layout.

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `attack` | Attack | 0–1 / 0.68 / 0.01 | Cascaded stage gain | 24 Hz one-pole |
| `volume` | Volume | 0–2 / 0.78 / 0.01 | Output trim | 24 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Guitar-volume cleanup | 375 Hz sine, Attack 0.30, peak 0.003 vs 0.050 | Loud-input THD rises by at least 1.5 percentage points | Host floating-point measurement | Harmonic projection smoke test |
| Attack range | 375 Hz sine, peak 0.025, Attack 0.05 vs 0.95 | High Attack THD rises by at least 5 percentage points | Host floating-point measurement | Harmonic projection smoke test |
| Asymmetry under drive | Same tests | Second harmonic increases with input level | At least 20% | Harmonic projection smoke test |
| Safety | Extreme finite inputs and live parameter changes | Output remains finite | Every processed sample | Host stress loop |
| Input-hiss suppression | White noise at 0.0005 peak vs 0.020 peak 440 Hz note | Noise RMS is at least 30 dB below the quiet note | Host floating-point measurement | `MeasureSmallSignalNoiseRms` and `MeasureQuietToneRms` |

## Resource and Safety Budget

- Expected CPU cost: Three `tanhf` evaluations per sample plus four one-pole states
- State/RAM: Under 64 bytes per instance
- Added latency: No block latency; coupling and output filters add under 1 ms of frequency-dependent phase delay
- Oversampling: None; aliasing is a known tradeoff for low CPU cost
- Stability bounds: Bounded clipper outputs, finite input clamp, bounded output, smoothed controls
- Aliasing policy: Not oversampled; high-gain fuzz will alias at extreme settings
- Parameter-jump policy: Attack and Volume use control-rate smoothing

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No unit recording or schematic was provided | A staged asymmetric clip model is the best supportable behavioral approximation | Added three bounded nonlinear stages, interstage coupling, and level controls | Host harmonic checks passed: THD 1.89% at 0.003 input vs 36.32% at 0.050; Attack 0.05/0.95 yielded 5.53%/44.00% THD | No measured-audio comparison is possible |
| Noise review | User reported audible hiss with no guitar signal; the high-gain stages multiplied a -66 dBFS test noise source | The simulated front end should close below a quiet-signal threshold while preserving normal playing levels | Added a smoothed input expander before the clipping stages | The 0.0005-peak test noise was fully suppressed; quiet-note RMS remained 0.345484 and cleanup/attack checks passed | Very quiet notes below the threshold fade in; no physical pickup or ADC noise recording was available |

## Final Verification

- Narrow effect tests: Passed cleanup, attack range, asymmetry, hiss suppression, clamping, finite-input, metadata, bypass, and registry assertions
- Full host DSP tests: Passed (`dsp_model_smoke_test`)
- Daisy firmware build: Passed forced ARM rebuild; QSPI image 209,988 bytes, flashed to the Daisy Seed from persistent QSPI DFU
- Registry/protocol: Live ESP32 HTTP `info` response lists the Tone Bender; OC-2 is absent
- On-device measurements/listening: Idle Daisy reports 1.53% CPU; no instrument/reference recording was used for audio comparison
- Acceptance criteria passed: Cleanup and Attack THD thresholds; higher input also raised second-harmonic energy
- Acceptance criteria missed: None of the objective host criteria; perceptual identity remains unverified

## Conclusion

- Final fidelity label: Circuit-inspired
- Known uncertainties: Germanium leakage, temperature drift, actual PNP topology, unit-specific bias, and pickup loading are not measured
- Next best experiment: Capture level-matched direct recordings from a known MkII unit at several guitar-volume and Attack settings
