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
| 2 | Gain and clipping | High-gain op-amp stage with opposing silicon diode clips | Smooth-to-hard transition as Distortion rises; predominantly odd harmonics | Smoothed sixth-power drive taper into a fixed symmetric `tanh` diode approximation |
| 3 | Filter | Post-clipping variable low-pass | Clockwise Filter darkens the clipped sound | Smoothed low-pass sweep from about 14 kHz to 570 Hz; coefficient refreshed every 16 samples |
| 4 | Output | Audio-taper Volume pot | Controls final level after clipping | Smoothed squared pot position with output trim suitable for an effects chain |

### Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| `distortion` | Distortion | 0–1 / 0.55 / 0.01 | Sixth-power taper spreads clean gain through hard diode clipping across the knob travel | 20 ms one-pole |
| `filter` | Filter | 0–1 / 0.35 / 0.01 | Bright-to-dark cutoff sweep from about 14 kHz to 570 Hz | 20 ms control smoothing; coefficient update at 3 kHz |
| `volume` | Volume | 0–2 / 0.9 / 0.01 | Squared control position with a chain-level output trim | 20 ms one-pole |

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
- Stability bounds: finite input guard, smoothed drive/level, fixed clip level, bounded output, and coefficient clamps.
- Aliasing policy: no oversampling; report residual aliasing as model uncertainty.
- Parameter-jump policy: 20 ms smoothing and 16-sample filter-coefficient refresh.

## Iterations

| Iteration | Largest mismatch | Hypothesis | Change | Narrow result | Regressions |
| --- | --- | --- | --- | --- | --- |
| Initial | No reference unit or audio is available | Normalized smooth diode clipping plus a post-clip low-pass captures the pedal's broad response | Initial embedded model and discriminating host checks | At 375 Hz/20 mV, THD moved from 0.0% to 37.4%; bright/dark HF-to-440 ratio measured 0.913/0.226; all narrow checks passed | None observed |
| Control range adjustment | User reported that the controls had little audible effect; the old clipper divided its output by the input drive, so high Distortion mostly reduced level | A fixed diode clip level with gradual drive taper better exposes the gain control; an audio-style Volume taper gives a wider level sweep | Removed drive normalization, changed the drive taper to sixth-power, widened the Filter sweep, and changed Volume to a squared taper with output trim | Daisy firmware rebuilt and flashed; audio measurements and listening were not repeated in this adjustment | New transfer curve still needs listening against a physical RAT 2 |

## Final Verification

- Initial-model host measurements and protocol checks are recorded above as historical results; they predate the control-range adjustment.
- Updated Daisy firmware build: passed; QSPI image 261,020 bytes.
- Updated firmware flash: passed over Daisy QSPI DFU.
- DSP tests and audio listening were not run after the control-range adjustment.
- Acceptance criteria after the adjustment remain unmeasured, including exact level and distortion curves.

## Conclusion

- Final fidelity label: circuit-inspired interpretation
- Known uncertainties: harmonic profile and Filter sweep are not matched to a measured RAT 2; smooth `tanh` clipping differs from diode and op-amp behavior. The revised level and distortion curves have not been measured after adjustment.
- Next best experiment: compare level-matched 375 Hz/440 Hz sweeps and guitar phrases against a reference RAT 2 at several control settings.
