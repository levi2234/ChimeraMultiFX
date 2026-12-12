# Boss MT-2 Metal Zone Design Record

## Intent

- Effect slug: `boss_mt2`
- User goal: Add a high-gain voice with the Metal Zone's distinctive bass/treble EQ and sweepable mid band.
- Fidelity label: circuit-inspired
- Desired controls: Distortion, Level, Low, High, Middle, and Mid Frequency.
- Explicit non-goals: Exact dual-op-amp/active-filter schematic reproduction or measured clone claim.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| BOSS MT-2 product documentation | Front-panel controls and EQ description | Low, High, Middle, Mid Frequency, Distortion, and Level control map | High | Marketing/product documentation does not provide response curves |
| Published MT-2 schematic analyses | Pre/post clipping gain and active EQ topology | Multiple gain stages, dual EQ, and sweepable mids | Medium | Circuit revisions and component variants are not calibrated |
| User's requested comparison | Existing Chimera drive effects | Distinct high-gain EQ voice is required | High | No recorded MT-2 reference supplied |

## Reference Fixture

- Sample rate: 48 kHz host tests; runtime rate supplied by Daisy
- Input source impedance: Not supplied; digital mono input
- Input levels and units: Normalized float; 0.008 peak sine for EQ response tests
- Output load: Digital mono float
- Supply/bias: Not modeled
- Control positions: Distortion minimum, Level maximum for linearized EQ measurements
- Warmup/measurement windows: 0.5 s warmup and 1 s RMS measurement

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Input voicing | High-pass and controlled gain | Tight low end before high-gain stages | 55 Hz high-pass and smoothed gain |
| 2 | Cascaded clipping | Multiple high-gain amplifier/diode stages | Dense metal distortion with asymmetric clipping | Two bounded asymmetric `tanh` stages and gain compensation |
| 3 | Low/high EQ | Independent bass and treble shelving sections | Broad, independent low and high adjustments | 155 Hz low shelf and 2.2 kHz high shelf, each ±12 dB |
| 4 | Sweepable middle | Peaking mid control and frequency sweep | Large mid boost/cut moves through the guitar band | Q=1 peaking biquad, ±15 dB, 200 Hz–5 kHz |
| 5 | Output | Level and DC control | Stable output level | Smoothed gain and DC blocker |
| 6 | Input noise gate | Envelope-controlled attenuation ahead of the first clipping stage | Closes on input hash while opening for playing | Adjustable soft gate with 1 ms attack and 50 ms release detection |

The noise gate is an added utility control to address the user's report of hiss with no guitar signal; it is not a Boss MT-2 hardware knob.

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `distortion` | Distortion | 0–1 / 0.58 / 0.01 | Cascaded stage gain | 28 Hz one-pole |
| `level` | Level | 0–1 / 0.48 / 0.01 | Output gain | 28 Hz one-pole |
| `low` | Low | 0–1 / 0.55 / 0.01 | ±12 dB low shelf | 28 Hz one-pole |
| `high` | High | 0–1 / 0.52 / 0.01 | ±12 dB high shelf | 28 Hz one-pole |
| `mid` | Middle | 0–1 / 0.50 / 0.01 | ±15 dB mid-band gain | 28 Hz one-pole |
| `mid_freq` | Mid Frequency / Hz | 200–5000 / 700 / 1 | Logarithmic sweep frequency | 28 Hz one-pole; biquad refresh every 16 samples |
| `gate` | Gate | 0–1 / 0.55 / 0.01 | Input envelope threshold and attenuation | 28 Hz control smoothing; fast attack, slower release |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Mid sweep | 700 Hz sine, +15 dB mid, center 700 Hz vs 2500 Hz | Centered boost is at least 2x the swept-away response | Host floating-point measurement | RMS windows after filter settles |
| Low control | 120 Hz sine, Low 0.98 vs 0.02 | Boost response exceeds cut response by 2x | Host floating-point measurement | RMS windows after filter settles |
| High control | 6 kHz sine, High 0.98 vs 0.02 | Boost response exceeds cut response by 2x | Host floating-point measurement | RMS windows after filter settles |
| Distortion range | 375 Hz sine, Distortion 0 vs 1 | High setting THD exceeds low setting by at least 15 percentage points | Host floating-point measurement | Harmonic projection smoke test |
| Safety | Maximum controls and extreme finite input | Output remains finite and bounded | Every sample | Host stress loop |
| Input-hiss suppression | White noise at 0.0005 peak vs 0.020 peak 440 Hz note; Gate 0.55 | Noise RMS is at least 30 dB below the quiet note | Host floating-point measurement; disabled-gate comparison confirms the effect | `MeasureSmallSignalNoiseRms` and `MeasureQuietToneRms` |

## Resource and Safety Budget

- Expected CPU cost: Two `tanhf` stages per sample, two one-pole shelves, and one biquad
- State/RAM: Under 100 bytes per instance
- Added latency: No block latency; IIR filter phase response only
- Oversampling: None; high-gain aliasing is a known limitation
- Stability bounds: Biquad center/Q/frequency clamps, bounded clipper stages, finite input and output clamps
- Aliasing policy: No oversampling to preserve CPU headroom; extreme distortion may alias
- Parameter-jump policy: Controls are smoothed and biquad coefficients refresh at control rate

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No measured MT-2 response or unit supplied | Cascaded clipping plus independent shelves and a swept mid peak capture the signature layout | Added two clipping stages, split-band shelves, and a control-rate biquad | Host response ratios: mid sweep 4.61x, Low shelf 4.74x, High shelf 6.69x; THD rose from 0.11% to 46.73% as Distortion moved from 0 to 1 | Exact dual-EQ interaction and gain range remain unmeasured |
| Noise review | User reported loud hiss/hash with no guitar signal | A default gate should suppress modeled input noise without reducing normal notes | Added adjustable input gate (`gate`, default 0.55) before the high-gain stages | 0.0005-peak white noise is fully suppressed with the default gate and returns with Gate disabled; quiet-note RMS is 0.094193; the default gate remains open for the distortion-range checks | Gate threshold is a digital aid; no physical input-noise capture was available |

## Final Verification

- Narrow effect tests: Passed mid sweep, shelf ranges, distortion range, gate/noise suppression, gate-off comparison, control bounds, finite-input, metadata, bypass, and registry assertions
- Full host DSP tests: Passed (`dsp_model_smoke_test`)
- Daisy firmware build: Passed forced ARM rebuild; QSPI image 209,988 bytes, flashed to the Daisy Seed from persistent QSPI DFU
- Registry/protocol: Live ESP32 HTTP `effect` metadata and `info` responses expose all seven controls and list the MT-2; OC-2 is absent
- On-device measurements/listening: Idle Daisy reports 1.53% CPU; no instrument/reference recording was used for audio comparison
- Acceptance criteria passed: Sweepable mid response, independent low/high shelf response, and distortion range
- Acceptance criteria missed: Measured interaction among the hardware-style EQ/drive controls remains unverified

## Conclusion

- Final fidelity label: Circuit-inspired
- Known uncertainties: The actual active EQ topology, interaction among hardware-style controls, clipping spectrum, and component variation are not matched to a specific pedal
- Next best experiment: Measure an MT-2 frequency sweep at several Mid Frequency/Middle and Low/High settings, then compare level-matched captures
