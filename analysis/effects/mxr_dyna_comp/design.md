# MXR Dyna Comp Design Record

## Intent

- Effect slug: `mxr_dyna_comp`
- User goal: Add a recognizable squash-and-sustain compressor to complement the existing generic compressor.
- Fidelity label: circuit-inspired
- Desired controls: Sensitivity and Output, the two controls on the Dyna Comp.
- Explicit non-goals: Exact CA3080 OTA transfer, noise floor, component tolerances, or a claim of measured clone accuracy.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| MXR M102 Dyna Comp user/product documentation | Sensitivity and Output controls | Control map and intended compression character | High | Does not publish complete detector curves |
| Published Dyna Comp circuit descriptions | OTA compression, fast attack and slower release behavior | Envelope and gain-control architecture | Medium | Revisions and component values vary |
| User's requested comparison | Existing generic `compressor` effect | Stronger recognizable squash/sustain is desired | High | No MXR recording supplied |

## Reference Fixture

- Sample rate: 48 kHz host tests; runtime rate supplied by Daisy
- Input source impedance: Not supplied; digital mono input
- Input levels and units: Normalized float; 220 Hz sine at 0.10 and 0.40 peak
- Output load: Digital mono float
- Supply/bias: Not modeled
- Control positions: Sensitivity minimum and maximum, Output default 0.82
- Warmup/measurement windows: 0.5 s warmup and 1 s RMS measurement

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Level detector | Rectifier and OTA control current | Sensitivity sets how readily signals are compressed | Rectified one-pole envelope with fixed 7 ms attack / 145 ms release |
| 2 | Gain computer | OTA gain reduction | High ratio yields a narrow dynamic range | Threshold from Sensitivity, 5.5:1 power-law compression |
| 3 | Makeup/output | Output gain stage and Output control | Restores quieter notes and sets final level | Sensitivity-linked makeup and smoothed Output control |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `sensitivity` | Sensitivity | 0–1 / 0.55 / 0.01 | Threshold and fixed makeup increase | Threshold, makeup, and gain are smoothed |
| `output` | Output | 0–2 / 0.82 / 0.01 | Output level | 42 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Low Sensitivity range | 0.10 vs 0.40 peak sine | Output RMS ratio 3.2–4.8:1 | Host floating-point measurement | RMS windows after settling |
| High Sensitivity squash | Same levels at maximum Sensitivity | Output ratio under 70% of minimum-Sensitivity ratio | Host floating-point measurement | RMS comparison |
| Quiet-note sustain makeup | 0.10 peak sine | High Sensitivity output exceeds minimum by at least 5% | Host floating-point measurement | RMS comparison |
| Recovery | 0.40 peak sine for 300 ms, then 0.025 for 450 ms | RMS after 400 ms is at least 1.4x the first 50 ms RMS | Host floating-point measurement | Output RMS windows |
| Safety | Extreme finite inputs and control changes | Output remains finite and bounded | Every sample | Host stress loop |

## Resource and Safety Budget

- Expected CPU cost: Rectification, two envelope coefficients, one power-law gain curve, and gain smoothing
- State/RAM: Under 48 bytes per instance
- Added latency: No block latency; envelope response is defined by 7 ms attack and 145 ms release
- Oversampling: Not applicable to the compressor gain path
- Stability bounds: Finite input clamp, threshold floor, bounded output, smoothed gain
- Aliasing policy: No intentional waveshaping; input waveform harmonics remain intact
- Parameter-jump policy: Sensitivity threshold/makeup and Output are smoothed

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No Dyna Comp recording or measured transfer curve supplied | A fast OTA-like detector with high ratio captures the recognisable squash | Added envelope follower, threshold mapping, high-ratio curve, and makeup | Host RMS ratio was 3.94:1 at minimum Sensitivity and 1.28:1 at maximum; a quiet signal recovered from 0.00567 to 0.03116 RMS by 400 ms | Exact compression timing/noise remains unverified |

## Final Verification

- Narrow effect tests: Passed squash range, quiet-note makeup, control bounds, finite-input, metadata, bypass, and registry assertions
- Full host DSP tests: Passed (`dsp_model_smoke_test`)
- Daisy firmware build: Passed clean ARM build; QSPI image 211,028 bytes
- Registry/protocol: Passed on COM5 and through ESP32 HTTP; effect was added, queried, bypassed, and removed
- On-device measurements/listening: Registry, parameters, and bypass verified; a four-effect chain reported 24.58% Daisy CPU use; no instrument/reference recording was used for audio comparison
- Acceptance criteria passed: Minimum/maximum dynamic-range relationship, high-Sensitivity makeup, and recovery threshold
- Acceptance criteria missed: Measured OTA attack/release envelope and noise remain unavailable

## Conclusion

- Final fidelity label: Circuit-inspired
- Known uncertainties: The historical OTA, sidechain, distortion, and noise behavior are approximated
- Next best experiment: Capture matched input/output level sweeps from an M102 at several Sensitivity and Output settings
