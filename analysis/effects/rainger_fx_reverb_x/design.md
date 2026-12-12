# Rainger FX Reverb-X Design Record

## Intent

- Effect slug: `rainger_fx_reverb_x`
- User goal: Add the Reverb-X's gated long reverb and light wet-path distortion.
- Fidelity label: behaviorally modeled from official documentation; the original FV-1 program is not public.
- User description: “It is a gated reverb with a little distortion likely.”
- Explicit non-goals: Circuit simulation, exact FV-1 algorithm, overload LED emulation, or the optional Igor pressure pad without an expression input.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| Rainger FX, Reverb-X product page | [Official product description](https://www.raingerfx.com/shop/p/reverb-x) | Up to 6s decay; Size, Level, Distn, Input, Out; bright/dark voicings; gate; clean dry path and post-reverb distortion | High for advertised behavior | Does not publish the digital reverb program or schematics |
| Rainger FX, Reverb-X manual | [Official manual](https://www.raingerfx.com/s/Reverb-X-Manual.pdf), FAQ and control descriptions | Gate is always on; switch selects pre-effects quiet gate or post-effects hard cut; Input influences gate threshold and reverb drive; Distn blends wet-only overdrive; original dry stays clean | High for controls and signal order | No threshold, attack, release, clipping curve, or filter values are specified |
| User direction | This conversation | Gated reverb with a little distortion; process this pedal after the DS-1; no SPICE | High | “A little” is represented as a subtle default that can be raised |

No SPICE files or simulations are used for this pedal, per request. The public
documentation defines what it should do but does not expose the original FV-1
algorithm, so the implementation uses the project's existing low-cost comb and
all-pass reverb engine.

## Reference Fixture

- Sample rate: 48 kHz host tests; buffers scale to the runtime sample rate
- Input levels: 0.15 peak 440Hz for gate tests, 0.35 peak 440Hz for the steady-state Distn harmonic measurement (Input=2, Size=0, Level=1), and a 0.25 peak 250ms burst for long-tail tests
- Output: Mono effect path, dry signal retained at every Reverb Level setting
- Voicing positions: Bright and Dark; Gate positions: Pre and Post
- Measurement windows: 250ms driven gate stimulus followed by a 625ms tail window; harmonic measurement settles for 3s and measures the next 1s; six-second decay check measures the final second after a 250ms note

## Architecture

| Order | Block | Documented behavior | DSP mapping |
| --- | --- | --- | --- |
| 1 | Input | Input knob controls level into the digital reverb and changes gate sensitivity; dry signal remains present | Smoothed 0.25–2.0 wet-send/input gain; threshold moves with this gain |
| 2 | Reverb | Size adjusts decay up to about six seconds; two distinctive voicings | Four damped combs and two all-pass diffusers; decay maps from 0.35s to 6s. Bright is immediate and open; Dark adds 35ms pre-delay, lower damping cutoff, and denser diffusion |
| 3 | Wet overdrive | Distn adds overdrive after the reverb; direct guitar stays clean | A fixed-gain, low-cost rational soft clipper processes wet only; Distn blends the clipped wet return with the clean wet return |
| 4 | Gate | Gate is always active; Pre position uses a low threshold before the effect send; Post position closes after reverb/overdrive and cuts the tail abruptly | Linked envelope detector with fast attack/release and smoothed gate gain; Pre gates only the reverb send while Post gates the combined output |
| 5 | Level/Out | Level sets the amount of reverb while the original signal remains; Out is master level | Reverb Level blends wet return under the dry path; Out applies final gain |

The optional Igor pressure pad changes how much signal is sent to reverb in
real time. This build omits it because the device has no expression input; the
Reverb Level parameter still provides static wet-level control.

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `size` | Size | 0–1 / 0.55 / 0.01 | Room scale and feedback decay from 0.35s to 6s | Reverb feedback and line size are smoothed |
| `level` | Reverb Level | 0–1 / 0.45 / 0.01 | Wet return under an always-present clean dry path | 18Hz one-pole |
| `distn` | Distn | 0–1 / 0.15 / 0.01 | Blend fixed overdrive into the wet reverb | 18Hz one-pole |
| `input` | Input | 0.25–2 / 1 / 0.01 | Wet send gain, overdrive sensitivity, and gate detector sensitivity | 18Hz one-pole |
| `output` | Out | 0–2 / 1 / 0.01 | Master gain after the wet/dry sum | 18Hz one-pole |
| `dark` | Voicing | Bright/Dark / Bright | Bright immediate or Dark 35ms pre-delayed, damped response | Reverb engine smooths delay and damping changes |
| `gate` | Gate | Pre/Post / Pre | Low-threshold send gate or hard post-effect gate | Gate gain opens/closes over a few milliseconds |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Wet-only overdrive | 440Hz, 0.35 peak; Input 2, Size 0, Level 1; Distn 0 vs 1 | THD rises by at least 2 percentage points while the dry path remains clean | Same input, Level, and settled measurement window | Host harmonic projection plus exact dry-only invariant test |
| Gate position | 440Hz, 0.15 peak for 250ms, then silence; compare Pre and Post | Pre retains its natural reverb tail; Post cuts the tail | Post tail RMS is below 10% of Pre over the following 625ms | Host signal measurement |
| Dark voicing | 0.5 peak impulse after settled controls | Dark delays the first wet response compared with Bright | At least 1000 samples at 48kHz | Host impulse-response onset test |
| Maximum decay | 440Hz, 0.25 peak for 250ms, Size 0 vs 1; measure from 5–6s after note | Maximum setting has a clearly measurable tail at 5s | At least 10× the short-size tail and RMS above 0.00001 | Host tail-energy test |
| Safety/silence | Silence, abrupt parameter changes, ±8 and extreme finite inputs | No self-noise; outputs finite and bounded to ±8 | Every stressed sample | Host smoke and registry stress suite |

## Resource and Safety Budget

- Expected CPU cost: Four interpolated feedback comb reads, two all-pass stages, one envelope detector, and one rational soft clipper per sample; no audio-rate transcendental functions
- State/RAM: About 45KB per effect for delay buffers, plus small scalar state
- Added latency: No fixed latency; Dark adds 35ms to the wet path, dry path is immediate
- Reverb maximum: Six-second feedback decay with compact delay lines; no six-second sample buffer
- Bounds: Finite-input guard, bounded wet send, bounded rational clipper, finite output guard, ±8 final clamp
- Aliasing policy: No oversampling; harmonic content is limited by smooth saturation and the existing reverb damping filters
- Parameter-jump policy: Smooth continuous controls and reverb coefficients; Gate and Voicing are discrete options

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Behavioral model | A one-sample impulse sent while the Pre gate is closed barely excites the long tail; a short harmonic window also includes reverb startup | The gate correctly softens the initial transient, while the original harmonic measurement was contaminated by transient startup | Measure the six-second decay after a sustained 250ms guitar note; measure Distn harmonics only after 3s of steady 440Hz input | Settled Distn 0/1 THD 0.06/4.93%; Pre/Post tail RMS 0.01332/0.00000; Dark delays first wet response by 1679 samples; five-second tail at Size 1 is 0.000381 RMS | Exact FV-1 decay density and gate threshold remain unverified without original firmware or a reference pedal |

## Final Verification

- Focused Reverb-X behavior checks: Passed
- Full host DSP, registry, and stability checks: Passed
- Daisy firmware build: Passed in the full local pedal validation run
- Frontend production build: Passed after adding the drawer entry
- Hardware protocol: Daisy USB and ESP32 HTTP metadata queries passed after install
- Audio listening and measured tail comparison to an original unit: Pending
- Acceptance criteria passed: Wet-only distortion, clean dry path, Pre/Post gate behavior, Dark pre-delay, six-second tail, and extreme-input safety
- Acceptance criteria missed: None in the current host model

## Conclusion

- Final fidelity label: Behaviorally modeled from official documentation
- Known uncertainties: Exact FV-1 algorithm, switch timing, gate thresholds, distortion curve, and Dark-mode pre-delay are inferred or selected because Rainger FX does not publish those measurements
- Next best experiment: Compare level-matched gate cutoffs, distorted wet return, and Bright/Dark tails against an original Reverb-X
