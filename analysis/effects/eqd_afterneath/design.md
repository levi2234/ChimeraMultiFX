# EarthQuaker Devices Afterneath V3 Design Record

## Intent

- Effect slug: `eqd_afterneath`
- User goal: Add the signature scattered multi-delay / cavernous reverb, including the V3 Drag modes.
- Fidelity label: documented-control-inspired digital model; not a circuit clone.
- Desired controls: Length, Diffuse, Dampen, Drag, Mode, Reflect, Mix.
- Explicit non-goals: Expression/CV input and exact proprietary delay-network reconstruction.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| EarthQuaker Devices Afterneath page | https://www.earthquakerdevices.com/afterneath | Short-delay cloud behavior, seven knobs, nine Drag modes and descriptions | High | Does not reveal exact tap lengths or DSP source |
| Afterneath operating manual | https://media.rockboard.de/erp_article/Product-Pictures/EarthQuaker/EQD%20AFTERNEATH/Afterneath%20Manual.pdf | Length, Diffuse, Dampen, Drag, Reflect, Mix function | High | Earlier manual revision; V3 adds the Mode control |

## Architecture

Eight fractional taps share one 8192-sample feedback buffer. Drag scales the tap cluster; the V3 mode control selects continuous, slew, volt/octave, or the documented musical quantization sets. Diffuse blends the sharp early taps toward the full cloud. Reflect and Length set a bounded feedback gain, while Dampen controls a one-pole feedback low-pass. This avoids eight independent long delay lines.

## Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| length | Length | 0–1 / 0.50 / 0.01 | tail regeneration | 18 Hz one-pole |
| diffuse | Diffuse | 0–1 / 0.55 / 0.01 | sharp-to-cloud blend | 18 Hz one-pole |
| dampen | Dampen | 0–1 / 0.48 / 0.01 | dark-to-bright cutoff, clockwise darker | 18 Hz coefficient changes |
| drag | Drag | 0–1 / 0.50 / 0.01 | tap spacing, counter-clockwise wider | mode-aware slew |
| mode | Mode | 0–8 / Unquantized / 1 | continuous/slew/V-octave/scale maps | updated at control rate |
| reflect | Reflect | 0–1 / 0.38 / 0.01 | bounded feedback | 18 Hz one-pole |
| mix | Mix | 0–1 / 0.32 / 0.01 | dry/wet appearance blend | 18 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Mode behavior | impulse, all nine modes | finite, non-identical delay-cloud energy | max > min by 2% | host DSP suite |
| Tail controls | short/min Reflect vs long/max Reflect | longer setting has more late energy | >20% increase | host DSP suite |
| Stability | 4 s impulse tail | finite output, peak < 8 | strict finite and peak bounds | host DSP suite |
| Integration | registry and metadata | 7 controls, 9 documented modes | exact | host DSP suite |

## Resource and Safety Budget

- Expected CPU cost: eight fractional reads, one write, one feedback low-pass; no comb bank or convolution.
- State/RAM: 32 KiB shared delay buffer plus small state.
- Added latency: none.
- Oversampling: none.
- Stability bounds: feedback is clamped to 0.98; input, write state, and output are bounded.
- Aliasing policy: no nonlinear pitch shifting.
- Parameter-jump policy: Drag and all mix/feedback controls are smoothed; quantized scale selection updates at control rate.

## Final Verification

- Reverb DSP smoke checks: passed; all nine Drag modes produced finite, non-identical output. Tail energy ranged from 0.0000000 to 0.0000057 and mode energy from 0.00006 to 0.00010 in the host fixture.
- Full host DSP suite: passed with `python firmware/daisy/Utils/run_pedal_validation.py`, including tail control and stability checks.
- Daisy firmware build: passed; SRAM 63,412 B / 512 KiB, DMA 22,584 / 32 KiB, QSPI app 241,876 B.
- Registry/protocol: passed over Daisy serial and ESP32 HTTP; metadata for this effect returned successfully.
- ESP32 frontend: rebuilt and uploaded; served bundle contains this effect.
- On-device measurements/listening: not performed; hardware audio quality remains unauditioned.
- Acceptance criteria passed: host smoke checks, tail control, stability, registry metadata.
- Acceptance criteria missed: none in automated checks; listening is unassessed.

## Conclusion

- Final fidelity label: documented-control-inspired model.
- Known uncertainties: exact short-delay timings and expression/CV behavior are not published; this effect runs mono and omits expression input.
- Next best experiment: compare Drag sweeps, scale-mode transitions, and late-tail response against a V3 reference.
