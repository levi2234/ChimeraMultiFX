# MXR Micro Amp Design Record

## Intent

- Effect slug: `mxr_micro_amp`
- User goal: Add a transparent, single-knob, circuit-informed boost.
- Fidelity label: Circuit-inspired
- Physical control: Gain
- Non-goals: TL061 transistor-level behavior, measured noise, slew limiting, and component-tolerance matching.

## Circuit Evidence

| Source | Supports | Confidence and limits |
| --- | --- | --- |
| [ElectroSmash MXR Micro Amp circuit analysis](https://electrosmash.mas-effects.com/mxr-microamp.html) | Single non-inverting TL061 stage, reverse-log gain pot, flat frequency response, roughly 0–26 dB gain, input/output coupling | High for the published circuit analysis; article is secondary rather than an MXR factory service document |

Published values include a 0.1 µF input coupling cap, 15 µF output coupling cap, 47 pF feedback compensation, 56 kΩ and 2.7 kΩ gain-network resistors, and a 500 kΩ gain pot. The stated small-signal upper gain is about 26.2 dB. The coupling corners are below the guitar band with the stated high impedances.

## DSP Model

The non-inverting stage maps directly to a gain multiplier from 1× to 19.95× (0–26 dB). A smoothed, symmetrical soft knee stands in for output-stage headroom and keeps high gain finite. No EQ filter is inserted, preserving the Micro Amp's broadly flat response. Controls are smoothed at 28 Hz; there are no audio-rate allocations or oversampling.

| Parameter | Range | Default | Circuit mapping |
| --- | ---: | ---: | --- |
| `gain` | 0–26 dB | 6 dB | Non-inverting amplifier closed-loop gain |

## Acceptance and Verification

- Unity at minimum gain and monotonic gain increase; host measured maximum/minimum RMS gain: 20.0×.
- 110 Hz and 4 kHz at minimum gain remain within 2% of each other.
- Silence stays at digital zero; parameter bounds, bypass, registry, finite output, and reset determinism pass.
- Full host DSP suite and clean Daisy ARM build passed; QSPI image: 225,012 bytes.
- Daisy Seed QSPI flash succeeded. USB serial `ping` and `info`, plus `effect mxr_micro_amp`, returned successfully.
- ESP32 LittleFS upload succeeded with flash hash verification. At `192.168.2.32`, HTTP health, bridge self-test, `info`, and effect metadata queries passed with zero reported bridge timeouts.
- No matched physical Micro Amp capture was available; listening-level circuit comparison remains unverified.

## Limits

The shape of the high-gain recovery curve is a bounded approximation, not a measured TL061 transfer curve. The model intentionally does not inject circuit noise.
