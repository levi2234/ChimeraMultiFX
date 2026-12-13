# MXR M117 Flanger Design Record

## Intent

- Effect slug: `mxr_m117_flanger`
- Fidelity: documented-control-inspired analog flanger.
- Controls: Speed, Width, Manual, Regeneration.
- Mono model; no exact BBD companding or stereo behavior.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| MXR M117/M117R control documentation | Manual, Width, Speed and Regeneration controls | Does not supply calibrated response curves |
| M117 BBD topology assumption | Short modulated delay with regenerative feedback | Not fitted to a revision-specific schematic; BBD stages are not simulated |

## DSP and acceptance

A single 2048-sample shared delay line provides an interpolated 1–11 ms sweep. Manual sets the center delay; Width controls excursion; Regeneration is clamped to `±0.8` and filtered before feedback. The host check confirms a control change (`3.211e-3` difference energy), finite/stable extremes and quiet silence.

- Cost: one fractional read/write, one LFO and one one-pole filter per sample; no oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

The central M117 control interaction is modeled with bounded feedback. Exact clock noise, companding and BBD distortion are omitted.
