# DigiTech Polara Reverb Design Record

## Intent

- Effect slug: `digitech_polara`
- User goal: Add a Lexicon-inspired set of seven distinct reverb voices.
- Fidelity label: documented-control-inspired digital model; not an exact Lexicon or Polara clone.
- Desired controls: Mode, Decay, Liveliness, Reverb Level.
- Explicit non-goals: Proprietary Lexicon algorithms, stereo width, or exact reverse convolution.

## Evidence

| Source | Location/version | Supports | Confidence | Limitations |
| --- | --- | --- | --- | --- |
| DigiTech Polara product/manual index | https://digitech.com/product-manuals/ | Seven modes and control names | High | Proprietary algorithm is undisclosed |
| Polara owner's manual | https://www.manualslib.com/manual/891400/Digitech-Polara.html | Room, Plate, Reverse, Modulated, Halo, Spring, Hall controls and descriptions | Medium-high | Hosted copy; no DSP schematic |

## Architecture

The four-comb/two-allpass tank is shared by all seven voices. Reverse captures and plays back 512-sample frames backward into the tank, adding about 10.7 ms to the wet path at 48 kHz. Modulated varies diffusion at control rate. Halo uses the same low-cost upper-harmonic shimmer texture as a restrained alternative to a dedicated pitch shifter. Room, Plate, Spring, and Hall use distinct tank profiles.

## Parameters

| Name | Label/unit | Range/default/step | Mapping | Smoothing |
| --- | --- | --- | --- | --- |
| mode | Mode | 0–6 / Room / 1 | documented seven-mode list | tank ramps |
| decay | Decay | 0–1 / 0.5 / 0.01 | exponential decay scaling | feedback target ramp |
| liveliness | Liveliness | 0–1 / 0.5 / 0.01 | diffusion amount | diffusion ramp |
| level | Reverb Level | 0–1 / 0.38 / 0.01 | wet contribution | 18 Hz one-pole |

## Acceptance Criteria

| Metric | Stimulus/settings | Target | Tolerance | Evidence method |
| --- | --- | --- | --- | --- |
| Voice distinction | 0.5 impulse, all modes | measurable tail-energy range | max > min by 2% | host DSP suite |
| Reverse onset | wet impulse in Reverse | delayed, finite swell | one reversed frame plus tank | host DSP suite / listening |
| Integration | registry and metadata | 7 modes, 4 controls | exact | host DSP suite |

## Resource and Safety Budget

- Expected CPU cost: one tank and one frame-reversal path; no convolution or pitch-shift engine.
- State/RAM: about 49 KiB per active instance.
- Added latency: 512 samples for Reverse wet input; dry path remains direct.
- Oversampling: none.
- Stability bounds: bounded tank feedback and input/output clamps.
- Aliasing policy: shimmer-like mode adds restrained upper harmonics without claiming true octave shifting.
- Parameter-jump policy: tank and wet amount are smoothed; frame state is fixed-size.

## Final Verification

- Reverb DSP smoke checks: passed; all seven voices produced finite output and distinguishable tail energy (0.0021616–0.1015966).
- Full host DSP suite: passed with `python firmware/daisy/Utils/run_pedal_validation.py`.
- Daisy firmware build: passed; SRAM 63,412 B / 512 KiB, DMA 22,584 / 32 KiB, QSPI app 241,876 B.
- Registry/protocol: passed over Daisy serial and ESP32 HTTP; metadata for this effect returned successfully.
- ESP32 frontend: rebuilt and uploaded; served bundle contains this effect.
- On-device measurements/listening: not performed; hardware audio quality remains unauditioned.
- Acceptance criteria passed: host smoke checks, safety bounds, registry metadata.
- Acceptance criteria missed: none in automated checks; listening is unassessed.

## Conclusion

- Final fidelity label: documented-control-inspired model.
- Known uncertainties: product mode names are documented but the Polara/Lexicon DSP is not public; Reverse and Halo are lightweight interpretations.
- Next best experiment: compare reverse swell envelope and Hall/Plate decay against a Polara reference.
