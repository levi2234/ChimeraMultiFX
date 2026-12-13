# MXR Analog Chorus M234

## Scope and circuit target

This is a circuit-inspired mono version of the M234's Rate, Depth, Low, High, and Level controls. It models an analog/BBD-style modulated path and its wet-path tone shaping. The M234's stereo output behavior is not produced by the current mono effect API.

## Circuit evidence

| Source | Evidence used | Confidence and limitation |
| --- | --- | --- |
| [Jim Dunlop M234 manual](https://www.jimdunlop.com/content/manuals/M234.pdf) | Five control functions and pedal operation | High for interface; no circuit transfer curves |
| [M234 schematic copy](https://www.scribd.com/document/928951400/M234-Analog-Chorus-Rev-C-1) | Published Rev C.1 schematic topology | Medium-low; hosted scan, and exact revision/component values are not calibrated |

## DSP mapping

One SDRAM-backed 2048-sample float line gives a 14 ms nominal delay with up to 3.8 ms modulation. The delayed path is high-passed by the Low control and low-passed by the High control. Both filter coefficients and user controls are smoothed; the chorus is summed at a fixed half dry/half wet ratio and Level acts as output gain.

| Parameter | Range/default | Mapping |
| --- | --- | --- |
| Rate | 0.05–10 Hz / 0.8 Hz | Sine LFO frequency |
| Depth | 0–1 / 0.5 | Delay excursion |
| Low | 0–1 / 0.18 | Increases wet-path low-frequency cut |
| High | 0–1 / 0.18 | Increases wet-path high-frequency cut |
| Level | 0–1.5 / 1.0 | Output gain |

The per-sample cost is one fractional delay read/write and two one-pole tone filters. No oversampling or per-sample coefficient transcendental calls are used.

## Validation

The local suite checks metadata, bypass, silence, finite output, registry stability, and that the Low control measurably changes a test signal. Stereo widening, exact tone curves, and hardware level matching remain unverified.
