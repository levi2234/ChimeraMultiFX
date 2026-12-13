# TC Electronic Stereo Chorus Flanger

## Scope and circuit target

This circuit-inspired mono model provides the SCF's Chorus, Flanger, and Pitch Mod modes with Speed, Depth, and Level controls. It captures the family of a clocked BBD delay with analog bandwidth shaping, rather than simulating each BBD stage. Stereo separation is outside the current mono effect interface.

## Circuit evidence

| Source | Evidence used | Confidence and limitation |
| --- | --- | --- |
| [TC SCF service schematic](https://audioschematics.dk/wp-content/uploads/media/schematics/effects/TC-chorus-flanger.pdf) | Published SCF circuit sheets, including oscillator and bypass sections | Medium-high; scanned service document, component revisions may vary |
| [TC SCF manual](https://www.fullcompass.com/common/files/764-TCElectronicSCFManual.pdf) | Three operating modes and Speed/Depth/Level behavior | High for operation; no measured response curves |

## DSP mapping

The SDRAM-backed 2048-sample float line runs a sine-modulated delay. Mode interpolates among a 14 ms chorus delay, a short 3.6 ms flanger with bounded regeneration, and a near-wet pitch-mod delay. The delayed signal passes through a 7.8 kHz one-pole filter. Flanger feedback is bounded below 0.38 and uses the filtered delayed signal.

| Parameter | Range/default | Mapping |
| --- | --- | --- |
| Speed | 0.05–10 Hz / 0.75 Hz | LFO frequency |
| Depth | 0–1 / 0.48 | Modulation excursion |
| Level | 0–1.5 / 1.0 | Output gain |
| Mode | Chorus, Flanger, Pitch Mod / Chorus | Delay span, feedback, and wet/dry balance |

The design uses one fractional read/write, one LFO, one one-pole wet filter, and bounded feedback per sample.

## Validation

The local suite checks registry metadata, bypass, silence, finite output, reset stability, and audible difference when selecting Flanger. Exact SCF companding, pitch-mod spectrum, and stereo behavior are not modeled or measured.
