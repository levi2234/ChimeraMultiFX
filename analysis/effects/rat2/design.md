# ProCo RAT 2 Design Record

## Intent

- Effect slug: `proco_rat2`
- User goal: add a recognizable ProCo RAT 2 inspired distortion to the Chimera catalog.
- Fidelity label: circuit-inspired interpretation; no measured RAT 2 or source audio was supplied.
- Desired controls: Distortion, Filter, Volume, following the pedal's panel controls.
- Explicit non-goals: exact LM308 slew-rate emulation, a component-tolerance clone, or asserting unit-specific identity.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| User request | Conversation, 2026-12-12 | Implement a model based on the ProCo RAT 2 | High | No unit, schematic, or audio sample provided |
| Common RAT 2 circuit descriptions | RAT-family gain stage, antiparallel silicon diode clipping, and post-clipping Filter control | Broad clipping and tone-shaping behavior | Medium | Revisions and component values vary; exact topology was not provided in this workspace |
| Project DSP conventions | `firmware/daisy/include/effects/distortion/BigMuffPi.h`, `Effect.h`, `EffectRegistry.h` | Embedded mono effect, parameter metadata, and registry integration | High | Existing Big Muff behavior is not a RAT reference |

## Reference Fixture

- Sample rate: 48 kHz
- Input source impedance: not modeled
- Input levels and units: normalized float audio; distortion checks use 20 mV peak, and compression checks compare 5 mV with 100 mV peak
- Output load: not modeled
- Supply/bias: not modeled digitally
- Control positions: minimum/maximum Distortion and Filter for directional checks; Volume at unity
- Warmup/measurement windows: 4,096 sample warmup, then 16,384 sample sinusoidal window

## Architecture

### Circuit Blocks

| Order | Block | Components/topology | Observable behavior | DSP mapping |
| --- | --- | --- | --- | --- |
| 1 | Input shaping | Coupling and op-amp compensation | Removes subsonic/DC energy and limits excess top-end drive | First-order high-pass and fixed low-pass |
| 2 | Gain and clipping | High-gain op-amp stage with opposing silicon diode clips | Smooth-to-hard transition as Distortion rises; predominantly odd harmonics | Smoothed drive followed by normalized symmetric `tanh` clipping |
| 3 | Filter | Post-clipping variable low-pass | Clockwise Filter darkens the clipped sound | Smoothed low-pass coefficient, refreshed every 16 samples |
| 4 | Output | Volume pot | Controls final level | Smoothed linear output gain |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `distortion` | Distortion | 0–1 / 0.55 / 0.01 | Drive gain follows a curved taper to the clipper | 20 ms one-pole |
| `filter` | Filter | 0–1 / 0.35 / 0.01 | Bright-to-dark cutoff sweep from 12 kHz to 850 Hz | 20 ms control smoothing; coefficient update at 3 kHz |
| `volume` | Volume | 0–2 / 0.9 / 0.01 | Output level | 20 ms one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Metadata/defaults and bypass | New instance and disabled `Tick` | Three finite, in-range controls; bypass is transparent | Exact bypass; metadata internally consistent | Host assertions |
| Distortion range | 375 Hz sine, 20 mV peak, Distortion 0 vs 1 | THD+N increases with Distortion and reaches a clearly nonlinear range | High setting > low setting + 0.10 | Host harmonic projection |
| Level compression | 375 Hz sine, Distortion 1, input 5 mV vs 100 mV | Output gain falls as the diode-inspired clipper engages | Loud/quiet gain ratio < 0.75 | Host RMS/fundamental measurements |
| Filter direction | 440 Hz and 4 kHz sine, minimum vs maximum Filter | Maximum Filter setting is darker | HF/440 ratio at bright setting > 2x dark setting | Host sine magnitude measurement |
| Stability | Silence, parameter extrema, NaN parameter, and finite extreme input | Output remains finite; invalid parameter is ignored | No NaNs/Infs | Host stress loop |
| Integration | Registry creation and target build | `proco_rat2` creates with all metadata | Tests and firmware build pass | Host registry assertion and Daisy build |

## Resource and Safety Budget

- Expected CPU cost: two one-pole input filters, one `tanhf`, one output filter, and occasional coefficient refresh; bounded and allocation-free.
- State/RAM: fewer than 10 scalar filter/control states; no delay buffers.
- Added latency: none.
- Oversampling: none; smooth clipping limits high-order alias energy, but this is not an anti-aliased circuit solver.
- Stability bounds: finite input guard, smoothed drive/level, clipper normalization, and coefficient clamps.
- Aliasing policy: no oversampling; report residual aliasing as model uncertainty.
- Parameter-jump policy: 20 ms smoothing and 16-sample filter-coefficient refresh.

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No reference unit or audio is available | Normalized smooth diode clipping plus a post-clip low-pass captures the pedal's broad response | Initial embedded model and discriminating host checks | At 375 Hz/20 mV, THD moved from 0.0% to 37.4%; bright/dark HF-to-440 ratio measured 0.913/0.226; all narrow checks passed | None observed |

## Final Verification

- Narrow effect tests: passed metadata, bypass, clamping, NaN rejection, 37.4% maximum-drive THD, increasing compression, clockwise-darkening Filter, and extreme-input stability checks.
- Full host DSP tests: passed; final suite printed `DSP model smoke tests passed`.
- Daisy firmware build: passed with `proco_rat2` included.
- Registry/protocol: passed on the flashed Daisy; `info`, `effect proco_rat2`, instantiation, default parameter metadata, and removal succeeded.
- On-device measurements/listening: protocol passed; one CPU snapshot was 8.80% with all three new models active in series. No physical audio capture or reference-pedal listening was available.
- Acceptance criteria passed: all objective host checks and Daisy registry checks.
- Acceptance criteria missed: perceptual matching to a specific RAT 2 unit remains unverified.

## Conclusion

- Final fidelity label: circuit-inspired interpretation
- Known uncertainties: harmonic profile and Filter sweep are not matched to a measured RAT 2; smooth `tanh` clipping differs from diode and op-amp behavior.
- Next best experiment: compare level-matched 375 Hz/440 Hz sweeps and guitar phrases against a reference RAT 2 at several control settings.
