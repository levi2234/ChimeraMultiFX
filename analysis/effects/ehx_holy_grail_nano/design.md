# EHX Holy Grail Nano Reverb Design Record

## Intent

- Effect slug: `ehx_holy_grail_nano`
- User goal: Add a recognizable compact reverb with Spring, Hall, and Flerb voices.
- Fidelity label: documented-control-inspired digital model; not a circuit clone.
- Desired controls: Mode and Reverb amount.
- Explicit non-goals: Exact replication of EHX's unpublished DSP or analog bypass path.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| EHX Holy Grail product page | https://www.ehx.com/products/holy-grail/ | Three mode names and single Reverb control | High | Does not disclose the DSP algorithm |
| EHX Holy Grail Nano manual | https://www.ehx.com/wp-content/uploads/2021/07/holy-grail-nano-manual.pdf | Spring/Hall/Flerb selector and Reverb wet/dry behavior | High | No measured impulse responses or code |

## Architecture

One four-comb/two-allpass tank runs at a time. Spring, Hall, and Flerb set different size, damping, diffusion, and decay targets. Flerb gently modulates diffuser feedback. Wet amount is blended with the dry input. The tank uses the existing `LightweightReverb` implementation.

## Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| mode | Mode | 0–2 / Hall / 1 | Spring, Hall, Flerb voice table | tank coefficient ramps |
| reverb | Reverb | 0–1 / 0.34 / 0.01 | dry/wet amount | 18 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Voice distinction | 0.5 impulse, each mode | measurable tail-energy variation | max > min by 2% | host DSP suite |
| Safe operation | 3 s impulse tail | finite output, peak < 2 | strict finite and peak bounds | host DSP suite |
| Integration | registry and metadata | 3 modes, 2 controls | exact | host DSP suite |

## Resource and Safety Budget

- Expected CPU cost: one four-comb/two-allpass network; no concurrent mode engines.
- State/RAM: about 49 KiB per active instance, including the tank and two small reverse-frame buffers shared by the model base.
- Added latency: none in Spring/Hall; Flerb does not add block latency.
- Oversampling: none.
- Stability bounds: bounded comb feedback and input/output clamps inherited from the tank.
- Aliasing policy: no nonlinear pitch shifter; no oversampling required.
- Parameter-jump policy: reverb controls are smoothed by the tank; wet level has a separate one-pole ramp.

## Final Verification

- Reverb DSP smoke checks: passed; all three voices produced finite output and distinguishable tail energy (0.0025714–0.0145960).
- Full host DSP suite: passed with `python firmware/daisy/Utils/run_pedal_validation.py`.
- Daisy firmware build: passed; SRAM 63,412 B / 512 KiB, DMA 22,584 / 32 KiB, QSPI app 241,876 B.
- Registry/protocol: passed over Daisy serial and ESP32 HTTP; metadata for this effect returned successfully.
- ESP32 frontend: rebuilt and uploaded; served bundle contains this effect.
- On-device measurements/listening: not performed; hardware audio quality remains unauditioned.
- Acceptance criteria passed: host smoke checks, safety bounds, registry metadata.
- Acceptance criteria missed: none in automated checks; listening is unassessed.

## Conclusion

- Final fidelity label: documented-control-inspired model.
- Known uncertainties: proprietary EHX algorithms are not public; Flerb modulation is a compact approximation.
- Next best experiment: compare level-matched wet impulse responses and Flerb sweeps against a reference unit.
