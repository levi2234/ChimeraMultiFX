# Dallas-Arbiter Fuzz Face Design Record

## Intent

- Effect slug: `dallas_arbiter_fuzz_face`
- User goal: Add a recognizable, vintage two-transistor germanium fuzz with a useful guitar-volume cleanup range.
- Fidelity label: circuit-inspired
- Desired controls: Fuzz and Volume, matching the reference pedal.
- Explicit non-goals: Exact match to a particular transistor pair, pickup loading, temperature drift, battery sag, or production revision.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| ElectroSmash, “Fuzz Face Analysis” | [Archived article](https://electrosmash.mas-effects.com/fuzz-face), schematic and AC128 PSpice models | Two-stage PNP topology, global feedback, component values, nominal bias and transfer behavior | Medium-high for the illustrated early germanium circuit | Community analysis preserved in a non-commercial mirror; schematic does not represent every revision or individual unit |
| ElectroSmash Fuzz Face schematic | [Original schematic image](https://electrosmash.mas-effects.com/images/fuzz-face/fuzz-face-original-schematic-parts.png) | 2.2µF input, 33k/470Ω/8.2k/100k resistors, 20µF bypass, 10nF output, 1k Fuzz and 500k audio Volume pots | High for the published drawing | Ideal component values omit tolerance, wiring, pickup and load variability |
| AC128 transistor models | Included in `spice/models/ac128.lib`, transcribed from the article | β≈85 Q1 and β≈120 Q2 large-signal transistor assumptions | Medium | Model fit and leakage/temperature behavior are not independently verified |

## Reference Fixture

- Sample rate: 48 kHz DSP tests; SPICE time-domain circuit is continuous-time
- Input source impedance: 5 kΩ for the circuit comparison; the digital effect cannot reproduce pickup inductance or interact with external source impedance
- Input levels and units: 3 mVpk, 25 mVpk, and 50 mVpk sine sweeps; normalized DSP input uses the same numerical amplitudes
- Output load: 1 MΩ
- Supply/bias: −9 V rail, positive ground, nominal AC128 models
- Control positions: Fuzz 0/0.5/1; Volume full for circuit transfer measurements
- Warmup/measurement windows: SPICE transient settles 60 ms, 440 Hz Fourier analysis; DSP tests discard 4096 samples and measure 16384 samples

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Input and pickup loading | 2.2µF coupling cap into low-impedance PNP base; published analysis estimates about 5kΩ input | Bass roll-off near 14Hz, guitar-volume cleanup, source/pickup interaction | 14Hz input high-pass; pickup interaction is outside the mono effect contract |
| 2 | Q1 gain stage | AC128 PNP common-emitter, 33k collector resistor | Asymmetric soft clipping on smaller notes; first-stage bias/headroom affects cleanup | Low-cost asymmetric transistor-style waveshaper |
| 3 | Shared feedback and Q2 stage | AC128 PNP, 1k emitter pot, 20µF pot-wiper bypass, 100k global feedback from Q2 emitter to Q1 base | Fuzz adjusts local degeneration and shunts global feedback, increasing gain and harder clipping; biased BJT response produces a second harmonic | Smoothed Fuzz control maps nonlinearly to first/second-stage gain and asymmetric knees, with a low-cost collector-curvature term and no per-sample circuit solver |
| 4 | Output and Volume | 470Ω + 8.2k collector network, 10nF coupling cap, 500k audio Volume pot | Unity-or-lower stock output level; volume setting changes the output bass corner from about 31Hz upward | One-pole 31–160Hz output high-pass and audio-tapered output trim |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `fuzz` | Fuzz | 0–1 / 0.72 / 0.01 | More emitter bypass and less global-feedback restraint as the control rises; the gain curve steepens near the upper half of the pot | 18Hz one-pole |
| `volume` | Volume | 0–1 / 0.70 / 0.01 | Audio-taper output trim; maximum provides modest digital compensation | 18Hz one-pole; output filter coefficient updated at control rate |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Circuit bias | AC128 β=85/120, 9V battery, Fuzz midpoint, no input | Q2 collector near −4.5V; Q1 collector between −0.5 and −1.8V | Q2 ±1.2V; Q1 spans the source's two reported nominal values | LTspice `.op`; preserve result log |
| Guitar-volume cleanup | 375Hz sine, Fuzz 0.5, 3mVpk vs 50mVpk | THD+residual rises by ≥5 percentage points | Measured on unnormalized output spectrum | DSP harmonic projection test; trend cross-checked against SPICE `.four` sweep |
| Fuzz control | 375Hz sine, 25mVpk, Fuzz 0.1 vs 0.9 | High Fuzz raises THD+residual by ≥3 percentage points | Same level and measurement window | DSP harmonic projection test; SPICE control sweep |
| Clipping asymmetry | 375Hz sine, Fuzz 0.9, 25mVpk | H2 is ≥5% of the fundamental; H2/H3 is 0.15–0.80 | Harmonic amplitudes projected over the same window | DSP harmonic projection test; LTspice β=120 model at Fuzz max yields H2/H3≈0.45 |
| Quiet output and safety | Silence, quiet sine, abrupt control changes, ±8 and extreme finite inputs | Silence produces no self-noise; all outputs finite and bounded to ±8 | Exact silence below the input-coupling state settling interval; every stressed sample finite | Host smoke test |
| Output bass corner | Volume maximum, 1MΩ load | Approximately 31Hz from 10nF/500kΩ | DSP −3dB corner within 20–45Hz | Circuit calculation and DSP sine sweep |

## Resource and Safety Budget

- Expected CPU cost: Two `tanhf` calls per sample, two one-pole filters, parameter smoothing, and a control-rate output coefficient update
- State/RAM: Under 64 bytes per instance
- Added latency: No block latency; only coupling-filter phase shift
- Oversampling: None; compare alias behavior before spending CPU on oversampling
- Stability bounds: Input clamp, bounded waveshapers, finite-input guard, finite output, and bounded filter state
- Aliasing policy: Not oversampled for the initial low-cost model; alias energy under maximum fuzz remains a measured limitation
- Parameter-jump policy: Smooth both knob values; update derived output-filter coefficient once every 16 samples

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Circuit baseline | Model variation remains uncertain | The published AC128 models and nominal values provide a useful circuit baseline | Simulated `.op`, AC response, and Fuzz/input-level transient sweeps in LTspice 26.0.2 | Q1 collector −0.758V; Q2 collector −4.419V. 440Hz small-signal gain was 37.66/41.67/49.19dB at Fuzz 0/0.5/1. At Fuzz 0.5, THD rose from 0.039% at 3mVpk to 21.65% at 25mVpk and 36.23% at 50mVpk | SPICE transistor model is still only a documented approximation |
| DSP pass 1 | Fuzz 0.5 at 3mVpk clipped at 4.38% THD versus 0.039% in SPICE | The initial linear Fuzz gain map overdrives quiet notes | Changed to a steep, polynomial gain curve for the 1k pot's strong upper-range action and raised the second-stage knee | Quiet-note THD fell below 1%; the cleanup and Fuzz sweeps remained monotonic | Nonlinear clipping still produced too little second harmonic |
| DSP pass 2 | H2/H3 was 1.25/33.18% versus about 13.8/30.7% in the full-Fuzz SPICE transient | Hard clipping erased the biased collector curvature | Added a small post-Q2 quadratic collector term, then measured harmonics and bass response | Host: 0.85/30.75% THD for 3/50mVpk at Fuzz 0.5; 7.37/44.06% at Fuzz 0.1/0.9 and 25mVpk; H2/H3 8.64/32.09% at Fuzz 0.9. 31Hz-to-1kHz RMS ratio 0.658 | Remaining spectral/gain differences are expected for the low-cost model |

## Final Verification

- Narrow effect tests: Passed cleanup, Fuzz sweep, second/third harmonic ratio, 31Hz bass response, exact silence, parameter clamp/NaN handling, and extreme-input bounds
- Full host DSP tests: Passed local host suite; all registered effect contract/stress checks passed
- Daisy firmware build: Passed the full local validation command; QSPI image 211,372 bytes, D2 DMA 22,584 bytes
- Registry/protocol: On-device `ping`, `info`, and `effect dallas_arbiter_fuzz_face` passed; both parameters and ranges were reported
- On-device measurements/listening: Daisy firmware flashed over persistent QSPI DFU; ESP32 LittleFS UI bundle uploaded and HTTP-served bundle confirmed the Fuzz Face label/ID. Audio was not inserted into the active lane for listening or CPU measurement
- Acceptance criteria passed: Bias points, cleanup curve, Fuzz sweep, asymmetry, silence/safety, and output bass corner
- Acceptance criteria missed: No physical unit or pickup/load interaction was measured; DSP harmonics and response are a circuit-inspired approximation rather than a device match

## Conclusion

- Final fidelity label: Circuit-inspired
- Known uncertainties: Published topology and models are not a measured physical unit; pickup loading, germanium leakage/temperature drift, and battery/supply interaction are simplified or omitted. The simplified waveshapers do not replicate all Q1/Q2 bias movement or the full feedback-loop response. No per-instance CPU reading or physical A/B was made
- Next best experiment: Level-matched recording of an early AC128 unit while sweeping guitar volume and Fuzz
