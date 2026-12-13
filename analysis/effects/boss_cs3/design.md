# BOSS CS-3 Design Record

## Intent

- Effect ID: `boss_cs3`
- Goal: Capture the CS-3's recognizable sustain, attack shaping, tone, and level controls.
- Fidelity: Documented-control VCA-inspired model, not a component-level clone.

## Evidence

- [BOSS CS-3 product page](https://www.boss.info/global/products/cs-3/) documents Level, Tone, Attack, and Sustain, describes a high-performance VCA, and notes that turning Attack clockwise preserves more of the initial attack.
- No complete schematic or measured transfer curve was available in the official product source; circuit tolerances, noise, and exact detector timing are not claimed.

## DSP Mapping

- A rectified envelope drives a fixed 4:1 compression curve with 180 ms release.
- Sustain lowers the threshold and adds modest makeup.
- Attack ranges from 1–46 ms; a longer time preserves more pick transient, matching the documented control direction.
- Tone shapes upper harmonics with a low/high split near 1.2 kHz.
- Shared coefficient and gain code avoids per-sample `powf`/`logf` calls.

## Controls

| Control | Mapping |
|---|---|
| Level | 0–2 output gain |
| Tone | 0–1 high-frequency lift |
| Attack | 1–46 ms detector attack |
| Sustain | 0–1 compression threshold and makeup |

## Limits

The model does not reproduce the CS-3's analog noise, exact VCA behavior, or component tolerances. It follows the official control behavior and aims for a light compute footprint.
