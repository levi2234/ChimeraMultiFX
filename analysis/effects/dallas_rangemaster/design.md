# Dallas Rangemaster Treble Booster Design Record

## Intent

- Effect slug: `dallas_rangemaster`
- User goal: Add the bright, germanium treble boost, distinct from full-band clean boosts.
- Fidelity label: Circuit-inspired
- Physical control: Boost
- Non-goals: OC44 unit variation, temperature drift, source-pickup loading, and circuit hiss.

## Circuit Evidence

| Source | Supports | Confidence and limits |
| --- | --- | --- |
| [ElectroSmash Dallas Rangemaster circuit analysis](https://electrosmash.mas-effects.com/dallas-rangemaster.html) | PNP germanium common-emitter stage, OC44 reference, 5 nF input coupling, low input impedance, emitter bypass, asymmetric response, and up to about 38 dB gain | High for the published historical circuit analysis; component values vary among surviving versions and clones |

The article discusses a 470 kΩ / 68 kΩ bias divider, 3.9 kΩ emitter resistor bypassed by 47 µF, a 10 kΩ log Boost control, and a 10 nF output capacitor. Its estimated treble corner is about 2.6 kHz for the analyzed input loading. The classic pedal has one Boost control; this implementation retains one.

## DSP Model

A first-order 2.6 kHz high-pass represents the input capacitor plus low input impedance. Boost maps from 8 to 38 dB. An asymmetric low-cost soft clip represents the PNP germanium stage, and a DC blocker represents the output coupling capacitor. The model is deterministic and adds no idle noise.

| Parameter | Range | Default | Circuit mapping |
| --- | ---: | ---: | --- |
| `boost` | 0–1 | 0.62 | 8–38 dB stage gain, with soft germanium-like limiting |

## Acceptance and Verification

- At minimum Boost, 3.5 kHz output is over 5× the 220 Hz response; measured ratio was 9.6×.
- Maximum/minimum boost at 3.5 kHz exceeds 20×.
- Silence, parameter metadata, bypass, registry, finite output, and reset determinism pass.
- Full host DSP suite and clean Daisy ARM build passed; QSPI image: 225,012 bytes.
- Daisy Seed QSPI flash succeeded. USB serial `ping` and `info`, plus `effect dallas_rangemaster`, returned successfully.
- ESP32 LittleFS upload succeeded with flash hash verification. At `192.168.2.32`, HTTP health, bridge self-test, `info`, and effect metadata queries passed with zero reported bridge timeouts.
- No matched Rangemaster recording or hardware capture was available; transistor and pickup interaction remain unverified.

## Limits

This intentionally captures the signature treble emphasis and asymmetric saturation without simulating the transistor bias network sample by sample. Different input loading and cap-modified Rangemasters will have a different spectral corner.
