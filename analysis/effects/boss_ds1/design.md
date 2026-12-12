# Boss DS-1 Distortion Design Record

## Intent

- Effect slug: `boss_ds1`
- User goal: Add the DS-1's high-gain hard clipping, scoopable passive tone, and distinct Distortion/Tone/Level controls.
- Fidelity label: circuit-inspired
- Desired controls: Distortion, Tone, and Level.
- Explicit non-goals: Exact production-revision op-amp, buffer noise, power-supply sag, switching circuit, or measured-unit clone.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| ElectroSmash, “Boss DS-1 Distortion Analysis” | [Archived article](https://electrosmash.mas-effects.com/boss-ds1-analysis), DS1-A schematic | Modern DS-1 blocks, part values, gain and filter corners, diode clipping, tone curve | Medium-high for the published post-1994 circuit | Community analysis preserved by a non-commercial mirror; early TA7136 revisions differ |
| ElectroSmash DS1-A schematic | Article schematic; modern NJM2904L revision | High-Z input buffer, 2SC2240 booster, non-inverting op-amp, D4/D5 anti-parallel clipping diodes, passive tone section, output buffer | Medium-high for topology | Simplified DSP omits physical op-amp rails and emitter-follower loading |
| Published DS-1 component list and circuit analysis | Article sections 2.2–7.1 | 56× booster gain, 1–22.3× op-amp gain, 0.7V diode threshold, tone corners 234/1063Hz and ~500Hz scoop | Medium | Values are nominal and the feedback network couples gain and frequency response |

## Reference Fixture

- Sample rate: 48 kHz host test; DSP uses the runtime sample rate
- Input source impedance: 1 kΩ after the circuit's high-impedance buffer abstraction; the actual input buffer is about 470 kΩ
- Input levels and units: 3mVpk for the DSP distortion sweep; 0.5mVpk for the linear tone-response sweeps; SPICE also checks 25mVpk and 50mVpk
- Output load: 1 MΩ
- Supply/bias: +9V with +4.5V virtual ground; DSP audio is centered at zero
- Control positions: Distortion 0.05/0.5/0.95; Tone 0/0.5/1; Level 1.0 for tone tests
- Warmup/measurement windows: 4096 samples warmup and 16384 measured samples at 375Hz; tone response uses 48k warmup and 96k measured samples

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Input/buffer | 2SC2240 emitter follower, C1 47nF and R2 470kΩ | Near-unity gain, high input impedance, about 7.2Hz input corner | Input 7.2Hz high-pass; external pickup loading is not represented |
| 2 | Transistor booster | 2SC2240 common-emitter, R8 10kΩ/R9 22Ω with feedback, C2/R4 and C3/R5 high-pass corners near 3.3/33Hz | About 56× gain and soft asymmetric clipping before the diode stage | Two low-cost coupling high-passes, fixed gain into asymmetric soft saturation |
| 3 | Op-amp hard clipper | Non-inverting gain 1–22.3 from VR1/R13, C8/R13 lower corner 72Hz down to about 3Hz, D4/D5 anti-parallel 1N4148, R14 2.2kΩ and C10 10nF | Distortion control drives a diode clip near ±0.7V; C10/R14 rolls off around 7.2kHz | Variable gain, bounded diode-like soft clipper, fixed 7.2kHz voicing pole |
| 4 | Tone/Level | Passive low branch 6.8kΩ/100nF (234Hz), high branch 22nF/6.8kΩ (1063Hz), 20kΩ Tone pot, 100kΩ Level pot | Blend moves from bass-heavy to treble-heavy; middle settings create a broad scoop around 500Hz | Low/high one-pole branches, variable 500Hz peaking cut, audio-taper level |
| 5 | Output buffer | Emitter follower, final coupling corners below audio band | Low output impedance and DC removal | Unity buffer omitted; final DC blocker removes residual asymmetry |

The SPICE benches are intentionally reduced: they use a behavioral 56×
asymmetric booster, variable op-amp gain, the diode pair, and the schematic's
two RC tone branches. The AC bench confirms the low/high endpoint responses;
its reduced branch blend does not model the production tone pot's full loading
interaction, so the broad center scoop is represented by the DSP's low-Q
peaking cut. The transient bench measures gain and clipping without claiming
transistor/op-amp device fidelity. The audio-rate DSP stays allocation-free and
uses no solver.

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `distortion` | Distortion | 0–1 / 0.55 / 0.01 | Non-inverting gain 1–22.3; its high-pass corner follows 72Hz down to 3.2Hz | 18Hz one-pole |
| `tone` | Tone | 0–1 / 0.50 / 0.01 | Low/high passive branches and variable midpoint scoop | 18Hz one-pole |
| `level` | Level | 0–2 / 1.0 / 0.01 | Audio-taper output trim | 18Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| DS-1 diode clip | AC128 not used; diode bench driven beyond clipping | Output approaches ±0.7V at high Distortion | 0.55–0.80V at the limiter | LTspice transient sweep; DSP bounded clipper |
| Distortion control | 375Hz, 3mVpk, Distortion 0.05 vs 0.95 | THD+residual rises by ≥10 percentage points | Same window and output level | DSP harmonic projection test |
| Tone sweep direction | 100Hz and 4kHz sines, Tone 0 vs 1 | Tone 0 favors 100Hz; Tone 1 favors 4kHz | Each endpoint's opposite-band rejection ≥8dB | DSP sine RMS measurements; LTspice AC sweep |
| Mid scoop | 500Hz, Tone 0.5 vs Tone endpoints | Mid setting is at least 2dB below the endpoint average | Reproducible same Level and stimulus | DSP sine RMS measurements; reduced RC blend AC bench |
| Safety and silence | Silence, abrupt changes, ±8 and extreme finite inputs | Silence settles without self-noise; finite output bounded to ±4 | Every stressed sample | Host smoke test |

## Resource and Safety Budget

- Expected CPU cost: Two `tanhf` calls, six one-pole filters, one biquad, and control-rate coefficient updates
- State/RAM: Under 128 bytes per instance
- Added latency: No block latency; filters add frequency-dependent phase shift
- Oversampling: None initially; alias behavior is measured against the diode-stage target before any added CPU cost
- Stability bounds: Finite-input guard, input clamp, bounded nonlinear stages, smoothed controls, finite output clamp
- Aliasing policy: 7.2kHz post-clip pole; no oversampling unless a host alias comparison justifies it
- Parameter-jump policy: Smooth all exposed controls; update Distortion-dependent coefficient every 16 samples

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Circuit baseline | First AC bench left the high-pass branch load resistor floating; correction confirmed the expected low/high direction | Independent RC branches capture the published endpoint corners | Fix high-pass load wiring, run the tone sweep, and map the response into real-time filters | AC: Tone 0/0.5/1 gives 52.52/46.27/32.67dB at 100Hz and 26.57/44.83/50.95dB at 4kHz; transient at 3mVpk gives 0.26/22.59/29.83% THD at Distortion 0.05/0.5/0.95 | Mid-pot loading and transistor bias are behavioral approximations |
| DSP baseline | Host effect test passed; the endpoint responses are strongly separated and the midpoint cut exceeds its target | One-pole tone branches plus a low-Q peaking cut reproduce the recognizable scoop at low cost | Keep the fixed topology, smooth controls, and test harmonics, response, stability, and registry behavior | 3mVpk Distortion 0.05/0.95 THD 3.77/71.64%; 100Hz bass/treble ratio 10.53×; 4kHz treble/bass ratio 15.25×; 500Hz mid scoop 12.11dB | Run complete host suite and target firmware build before install |

## Final Verification

- Narrow effect tests: Passed in the host DSP suite
- Full host DSP tests: Passed, including registry and extreme-input checks
- Daisy firmware build: Passed in the full local pedal validation run
- Registry/protocol: Host registry test and Daisy USB/ESP32 HTTP metadata queries passed
- Frontend production build: Passed after adding the drawer entry
- On-device measurements/listening: Effect metadata is installed and verified; audio measurements/listening remain pending
- Acceptance criteria passed: Distortion sweep, Tone direction, 500Hz scoop, silence, and finite-output bounds
- Acceptance criteria missed: Pending

## Conclusion

- Final fidelity label: Circuit-inspired
- Known uncertainties: DS-1 op-amp and transistor revisions vary; passive tone interaction, Q2 bias movement, and noise are simplified
- Next best experiment: Compare level-matched post-1994 DS-1 recordings at low/high Distortion and three Tone positions
