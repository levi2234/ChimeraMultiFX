# EHX Hum Debugger Design Record

## Intent

- Effect ID: `ehx_hum_debugger`
- Goal: Reduce mains hum with the product's Normal/Strong operating choice.
- Fidelity: Hum-extractor approximation; the original DSP/circuit is proprietary and no schematic-level identity is claimed.

## Evidence

- [EHX Hum Debugger product page](https://www.ehx.com/products/hum-debugger/) describes Normal and Strong modes and explicitly distinguishes the product from a noise gate or broadband noise suppressor.
- The official page does not publish an internal schematic or detailed frequency response.
- The model is tuned for 50 Hz mains power, matching the project's European operating environment.

## DSP Mapping

- Eight fixed narrow biquad notches target 50 Hz and harmonics through 400 Hz.
- Normal blends 72% of the filtered signal with dry audio; Strong uses the full filtered output. A short wet ramp softens mode changes.
- The filter bank processes a fixed number of sections per sample and allocates no audio memory dynamically.

## Control

| Control | Mapping |
|---|---|
| Mode | Normal / Strong suppression depth |

## Limits

This approximation cannot distinguish hum from musical energy at the same frequencies and may subtly color notes whose partials coincide with the notches. It does not remove broadband hiss and does not reproduce the proprietary EHX processing. An exact match would require measured hardware or a published schematic.
