# Demeter Tremulator Design Record

## Intent

- Effect slug: `demeter_tremulator`
- Fidelity: documented-control-inspired smooth optical tremolo.
- Controls: Rate and Depth.
- Explicit limit: no measured lamp/photoresistor curve is available.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [Demeter Tremulator Plus product page](https://demeteramps.com/product/tremulator-plus/) | Tremulator lineage and smooth tremolo intent | Plus model differs from earlier units; no circuit values are published |
| Optical tremolo topology assumption | Asymmetric light/dark gain response | Not fitted to a revision-specific schematic; photocell time constants are approximated |

## DSP and acceptance

One low-frequency oscillator drives an asymmetric one-pole lamp envelope; a softened curve controls gain. The host check verifies Rate changes output (`1.462e-3` difference energy), quiet silence, metadata and stable extremes.

- Cost: one LFO, one envelope smoother and scalar gain per sample; no delay buffer or oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

The slower optocoupler feel differs from the existing direct sine tremolo. Exact lamp/photoresistor timing remains an assumption.
