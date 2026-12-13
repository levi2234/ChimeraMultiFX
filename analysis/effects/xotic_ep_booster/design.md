# Xotic EP Booster Design Record

## Intent

- Effect slug: `xotic_ep_booster`
- User goal: Add the Echoplex-inspired, warm JFET boost with its useful internal voicing choices.
- Fidelity label: Circuit-inspired
- User-facing control: Volume
- Internal options represented in software: +3 dB Boost and Bright
- Non-goals: Exact pickup loading, JFET bias/noise, and a component-by-component device model.

## Circuit Evidence

| Source | Supports | Confidence and limits |
| --- | --- | --- |
| [Aion FX EP Booster V2 tracing journal](https://aionfx.com/news/tracing-journal-xotic-ep-booster-v2/) and its [traced schematic](https://aionfx.com/app/files/schematics/xotic-ep-booster-trace-schematic.pdf) | Compact discrete JFET preamp inspired by the Echoplex front end; V2 options and circuit trace | High for the traced V2 board; reverse-engineered trace, not a Xotic factory schematic |
| [Xotic EP Booster manual](https://xotic.us/manuals/pdf/EP_Booster_manual.pdf) | Intended boost use and up to roughly 20 dB gain | High for product controls and claims; it does not publish the circuit |

The V2 tracing source describes a +3 dB internal boost option and a Bright option. That distinction is reflected in the control surface rather than exposing a fictitious bass knob.

## DSP Model

The model uses three one-pole frequency regions, a modest fixed low-frequency fullness, switchable treble lift, and a low-noise asymmetric soft knee to approximate the JFET preamp. Volume maps to 0–20 dB, with the internal Boost switch adding 3 dB. Controls are smoothed; zero input produces zero output. The design avoids a noise source so the modeled pedal does not add idle hiss.

| Parameter | Range | Default | Circuit mapping |
| --- | ---: | ---: | --- |
| `volume` | 0–20 dB | 6 dB | Main output/gain control |
| `boost` | Off/On | Off | V2 internal +3 dB option |
| `bright` | Off/On | Off | V2 internal Bright voicing |

## Acceptance and Verification

- Maximum/minimum small-signal volume ratio: 10×; internal Boost ratio: over 1.35×.
- Bright mode increases 5 kHz output by at least 10% in the host test.
- Silence, parameter metadata, bypass, registry, finite output, and reset determinism pass.
- Full host DSP suite and clean Daisy ARM build passed; QSPI image: 225,012 bytes.
- Daisy Seed QSPI flash succeeded. USB serial `ping` and `info`, plus `effect xotic_ep_booster`, returned successfully.
- ESP32 LittleFS upload succeeded with flash hash verification. At `192.168.2.32`, HTTP health, bridge self-test, `info`, and effect metadata queries passed with zero reported bridge timeouts.
- No matched physical EP Booster capture was available; V2 voicing and clipping remain unverified against a hardware unit.

## Limits

The controls approximate the documented V2 choices and the broad JFET/Echoplex response. Exact internal DIP voicings, source-impedance interaction, harmonics, and noise are not matched to a specific physical V2 unit.
