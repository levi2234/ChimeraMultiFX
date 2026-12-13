# TC Electronic Spark Booster Design Record

## Intent

- Effect slug: `tc_spark_booster`
- User goal: Add a flexible clean-to-gritty boost with the Spark's three voicings and active EQ.
- Fidelity label: Circuit-inspired
- Controls: Gain, Level, Bass, Treble, and Clean/Fat/Mid mode
- Non-goals: Exact 3-band control interaction, switch-position transfer curves, and measured diode thresholds.

## Circuit Evidence

| Source | Supports | Confidence and limits |
| --- | --- | --- |
| [Madbean Arsonist schematic](https://www.madbeanpedals.com/EP/schematics/Arsonist.gif), linked from the [Dirtbox Layouts Spark Booster entry](https://dirtboxlayouts.blogspot.com/2022/12/tc-electronics-spark-booster.html) | OPA2134 gain stages, six 1N914 clipping diodes, and active Bass/Treble sections | Medium. This is a clone/reverse-engineered schematic labelled “based on” the Spark Booster, and the Dirtbox post marks its layout unverified; it is not a TC factory service schematic. |
| TC Electronic Spark Booster product documentation | Full-size Gain, Level, Bass, Treble controls and Clean/Fat/Mid voicing choices | High for marketed controls and voicings; no full factory schematic is supplied |

## DSP Model

One gain stage feeds a bounded, symmetric diode-like transfer; three efficient one-pole bands provide active low/high shaping and a broad mid band for the Mid setting. Fat adds low-frequency weight, Mid boosts the guitar presence band, and Clean raises clipping headroom. Gain and Level are independent and smoothed. Runtime cost is several one-pole updates, a rational clipper, and a few multiplies per sample.

| Parameter | Range | Default | Circuit mapping |
| --- | ---: | ---: | --- |
| `gain` | 0–1 | 0.20 | Op-amp stage gain and clipping drive |
| `level` | 0–1 | 0.57 | Output level |
| `bass` | 0–1 | 0.50 | Active low-frequency shelf |
| `treble` | 0–1 | 0.50 | Active high-frequency shelf |
| `mode` | Clean/Fat/Mid | Clean | Headroom and broad voicing selection |

## Acceptance and Verification

- Bass and Treble sweeps each produce over 2× output range at the measured low/high test frequencies; Bass measured 8.3×.
- Mid mode produces a measurable lift at 900 Hz relative to Clean.
- Silence, parameter metadata, bypass, registry, finite output, and reset determinism pass.
- Full host DSP suite and clean Daisy ARM build passed; QSPI image: 225,012 bytes.
- Daisy Seed QSPI flash succeeded. USB serial `ping` and `info`, plus `effect tc_spark_booster`, returned successfully.
- ESP32 LittleFS upload succeeded with flash hash verification. At `192.168.2.32`, HTTP health, bridge self-test, `info`, and effect metadata queries passed with zero reported bridge timeouts.
- No matched Spark Booster capture was available; the published reference is a third-party clone trace, so switch/EQ calibration remains unverified against a TC unit.

## Limits

The trace is a third-party clone schematic rather than the manufacturer's production schematic. In particular, the exact three-way switch interaction and the active EQ curves need a Spark hardware capture for closer calibration. The current model provides low-cost, low-noise approximations of the documented behavior.
