# Keeley Katana Design Record

## Intent

- Effect slug: `keeley_katana`
- User goal: Add a high-headroom Class-A-style boost with Clean and Boost voicings.
- Fidelity label: Circuit-inspired
- Controls: Volume and Mode
- Non-goals: Exact JFET operating points, supply-pump ripple, component revision matching, and unit-specific clipping threshold.

## Circuit Evidence

| Source | Supports | Confidence and limits |
| --- | --- | --- |
| [Aion FX Muramasa / Keeley Katana project](https://aionfx.com/project/muramasa-jfet-boost/) and [project documentation](https://aionfx.com/app/files/docs/muramasa_documentation.pdf) | Two cascaded Class-A JFET stages, 18 V charge-pump supply, clean-stage headroom and stronger clipping when Boost is engaged | Medium-high for the traced/recreated topology; Katana revisions and JFET choices vary, and this is not a single factory schematic for every revision |

The cited design discusses 2N5484/2N5458 at the first stage and J201 at the second for its documented version. It also cautions that component values change across revisions.

## DSP Model

Two low-cost asymmetric stage curves represent the cascaded JFET stages. Volume controls the gain from unity to 35 dB. Boost mode lowers the modeled stage knees and raises interstage drive, so it adds audible curvature instead of merely switching on a second gain multiplier. A higher headroom curve in Clean mode preserves the pedal's clean-boost use. No convolution or oversampling is used.

| Parameter | Range | Default | Circuit mapping |
| --- | ---: | ---: | --- |
| `volume` | 0–35 dB | 12 dB | Gain through the two JFET stages |
| `mode` | Clean/Boost | Clean | Push-pull boost voicing and stage drive |

## Acceptance and Verification

- Maximum/minimum small-signal gain ratio: 56.2×.
- At a 0.6-peak 440 Hz stimulus, host measured harmonic residual is 0.10 in Clean and 0.17 in Boost.
- Silence, parameter metadata, bypass, registry, finite output, and reset determinism pass.
- Full host DSP suite and clean Daisy ARM build passed; QSPI image: 225,012 bytes.
- Daisy Seed QSPI flash succeeded. USB serial `ping` and `info`, plus `effect keeley_katana`, returned successfully.
- ESP32 LittleFS upload succeeded with flash hash verification. At `192.168.2.32`, HTTP health, bridge self-test, `info`, and effect metadata queries passed with zero reported bridge timeouts.
- No matched Katana capture was available; revision-specific JFET bias and headroom remain unverified against hardware.

## Limits

The exact feel depends on JFET bias and the version of the Katana. The gain and mode ranges capture the intended use, but they are not a component-level match or comparison against a measured hardware unit.
