# Electro-Harmonix Deluxe Memory Man Design Record

## Intent

- Effect slug: `ehx_deluxe_memory_man`
- User goal: add an Electro-Harmonix Deluxe Memory Man inspired analog delay voice.
- Fidelity label: BBD-inspired circuit model; no measured pedal or reference recording was supplied.
- Desired controls: Delay, Feedback, Blend, Level, and Chorus/Vibrato mode. The mode switch changes the modulation depth while keeping the Blend control independent.
- Explicit non-goals: modeling a specific BBD chip's clock noise, exact compander circuitry, or claiming an exact clone.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| User request | Conversation, 2026-12-12 | Add the named Deluxe Memory Man model | High | No specific revision or unit supplied |
| Deluxe Memory Man controls and behavior | Delay, Feedback, Blend, Level; Chorus/Vibrato switch; bandwidth-limited analog repeats | Controls and recognizable effect targets | Medium | Exact filtering, companding, and modulation differ between revisions |
| Project delay primitive | `firmware/daisy/include/effects/time/LightweightDelay.h` | Fractional delay, bounded feedback, modulation, 16-bit storage, feedback saturation | High | Not a literal BBD/compander model |

## Reference Fixture

- Sample rate: 48 kHz
- Input source impedance: not modeled
- Input levels and units: normalized float; impulse checks use 0.5 peak and modulation checks use 0.1 peak
- Output load: not modeled
- Supply/bias: not modeled digitally
- Control positions: 100 ms delay for repeat timing; Chorus and Vibrato at the same rate for sideband comparison
- Warmup/measurement windows: at least 0.25 s before delay timing and modulation checks

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Delay clock/line | BBD charge-transfer delay | Finite delay time with bandwidth loss and quantization/noise character | Existing interpolated delay buffer backed by 16-bit SDRAM storage |
| 2 | Feedback path | Feedback gain, companding/saturation, filtering | Repeats decay and darken; feedback approaches oscillation near maximum | Bounded feedback, one-pole feedback filtering, soft limiting, and 16-bit quantization |
| 3 | Modulation | Chorus/Vibrato switch | Periodic delay-time variation creates pitch modulation | Fixed slow triangle LFO with shallow Chorus or deeper Vibrato excursion |
| 4 | Blend/output | Blend and Level controls | Dry/effect balance and output level | Smoothed delay wet blend followed by smoothed output gain |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `delay` | Delay | 40–550 ms / 320 ms / 1 ms | Delay-line read position | Shared delay primitive smooths time changes |
| `feedback` | Feedback | 0–0.92 / 0.42 / 0.01 | Repeat gain | Shared delay primitive smooths target |
| `blend` | Blend | 0–1 / 0.35 / 0.01 | Dry/effect balance | Shared delay primitive smooths target |
| `level` | Level | 0–2 / 0.9 / 0.01 | Output gain | 20 ms one-pole |
| `mode` | Mode | 0–1 / 0 / 1; Chorus, Vibrato | 1.2 ms or 5 ms triangle modulation depth | Mode switch is discrete; underlying delay time and blend remain smoothed |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Metadata/defaults and bypass | Fresh instance and disabled `Tick` | Five finite controls and transparent bypass | Exact bypass; metadata consistent | Host assertions |
| Delay timing | 0.5 peak impulse, 100 ms Delay, Chorus mode | First repeat is near 4,800 samples | ±80 samples from mode modulation | Host threshold crossing |
| Feedback decay | 50 ms impulse loop, Feedback 0.72 | Second repeat is finite and lower than first | Second peak >0.01 and < first peak | Host peak windows |
| Chorus/Vibrato distinction | 440 Hz sine, same rate and delay, Blend fully wet | Vibrato has stronger modulation sidebands | Residual energy ratio >1.5 | Host sinusoid projection |
| BBD-style bandwidth loss | 4 kHz burst through first and second repeats | Second repeat has less high-frequency energy | Second/first difference-energy <0.8 | Host repeat-window measure |
| Stability | Silence, parameter extrema, NaN control, finite extreme samples | Output remains finite and bounds hold | No NaNs/Infs | Host stress loop |
| Integration | Registry creation and target build | `ehx_deluxe_memory_man` is registered with five controls | Host and firmware checks pass | Host assertion and Daisy build |

## Resource and Safety Budget

- Expected CPU cost: shared 30,000-sample delay processing, interpolation, one-pole feedback filter, soft limiter, and one triangle LFO.
- State/RAM: one 30,000-sample 16-bit buffer allocated from the existing shared SDRAM delay pool (60 KiB).
- Added latency: user-selected delay only; no added dry-path latency.
- Oversampling: none; BBD bandwidth loss and limiting reduce but do not eliminate aliasing.
- Stability bounds: feedback clamped below unity, shared soft limiter, finite input guard, and validated controls.
- Aliasing policy: no oversampling; report remaining sample-rate and BBD-model differences.
- Parameter-jump policy: shared delay smoothing; output Level is smoothed separately.

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No measured DMM to compare | A filtered, quantized repeat path with distinct modulation depths captures the main analog-delay signature | Initial control mapping and discriminating host checks | 100 ms first repeat at 4,794 samples; second-repeat HF difference energy was 0.0150 vs 0.4614 first repeat; Vibrato modulation residual was 31.1279 vs 5.5393 in Chorus; all criteria passed | None observed |

## Final Verification

- Narrow effect tests: passed metadata, bypass, bounds, NaN rejection, repeat timing/decay, second-repeat darkening, Chorus/Vibrato modulation separation, blend endpoint, and extreme-input stability.
- Full host DSP tests: passed; final suite printed `DSP model smoke tests passed`.
- Daisy firmware build: passed with `ehx_deluxe_memory_man` included.
- Registry/protocol: passed on the flashed Daisy; `info`, `effect ehx_deluxe_memory_man`, instantiation, default parameter metadata, Vibrato mode set/get, and removal succeeded.
- On-device measurements/listening: protocol passed; one CPU snapshot was 8.80% with all three new models active in series. No physical audio capture or reference-pedal listening was available.
- User interface: the Preact/Vite production build passed, the ESP32 firmware upload completed with image hash verification, and the LittleFS UI upload completed with filesystem hash verification. The ESP32 source did not need a change because it forwards effect metadata dynamically.
- Acceptance criteria passed: all objective host checks and Daisy registry checks.
- Acceptance criteria missed: Memory Man revision-specific BBD companding, noise, and modulation response remain unverified.

## Conclusion

- Final fidelity label: BBD-inspired circuit model
- Known uncertainties: the project delay line does not reproduce bucket-brigade companding, clock feedthrough, or an individual Memory Man revision.
- Next best experiment: compare level-matched repeat spectra and modulated guitar phrases against a reference Deluxe Memory Man.
