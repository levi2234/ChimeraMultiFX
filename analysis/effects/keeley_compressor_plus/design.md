# Keeley Compressor Plus Design Record

## Intent

- Effect ID: `keeley_compressor_plus`
- Goal: Blendable, sustain-forward compression with the pickup release switch and tone restoration control.
- Fidelity: Behavior-inspired; no claim of an exact circuit clone.

## Evidence

- [Keeley Compressor Plus product page](https://robertkeeley.com/product/keeley-compressor-plus/) documents Sustain, Level, Blend, Tone, and Single Coil/Humbucker release selection. Keeley describes the Blend control as retaining pick attack and the pickup switch as changing release behavior.
- The exact Compressor Plus schematic and measured detector curves were not publicly documented in the consulted source. Component-level topology, tolerances, and noise are therefore not asserted.

## DSP Mapping

- Shared compressor core uses a rectified envelope, 8 ms attack, and a pickup-dependent release (160 ms Single Coil, 75 ms Humbucker).
- Sustain lowers the compression threshold and increases makeup; compression is blended with the dry signal.
- Tone uses a one-pole low/high split near 900 Hz to restore or reduce upper harmonics.
- Coefficients are computed on initialization or control changes. The audio path uses a square-root gain curve, not per-sample logarithms or general power functions.

## Controls

| Control | Mapping |
|---|---|
| Sustain | 0–1; lowers threshold and adds makeup |
| Level | 0–2 output gain |
| Blend | 0–1 dry/compressed mix |
| Tone | 0–1 high-frequency restoration |
| Pickup | Single Coil / Humbucker release timing |

## Limits

The model approximates the product's documented response, not its proprietary circuit. No hardware sidechain, analog noise floor, or measured reference recording is modeled.
