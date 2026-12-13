# Boss CE-2W Chorus

## Scope and circuit target

This is a circuit-inspired, mono CE-2W model. It uses a short modulated delay to represent the MN3007/MN3101 bucket-brigade path and offers the CE-2, CE-1 chorus, and CE-1 vibrato voicings. It does not simulate individual BBD stages or reproduce the CE-1 stereo outputs.

## Circuit evidence

| Source | Evidence used | Confidence and limitation |
| --- | --- | --- |
| [ElectroSmash CE-2 circuit analysis](https://electrosmash.mas-effects.com/boss-ce-2-analysis.html) | CE-2 schematic, MN3007/MN3101 delay path, triangle LFO, analog filtering and short delay behavior | Medium-high for CE-2; secondary circuit analysis, not the CE-2W service schematic |
| [BOSS CE-2W product page](https://www.boss.info/global/products/ce-2w/) | Waza Craft CE-2 and CE-1 chorus/vibrato modes | High for product controls and voicings; no component-level CE-2W model |

## DSP mapping

The shared 2048-sample float ring buffer is allocated from SDRAM. Linear interpolation yields smooth fractional delay with no block latency. A triangle LFO sweeps a 14–16 ms center delay; mode changes the dry/wet balance and range. A one-pole 8.2 kHz wet-path low-pass approximates BBD bandwidth and avoids a dense high-frequency digital edge.

| Parameter | Range/default | Mapping |
| --- | --- | --- |
| Rate | 0.1–8 Hz / 1.25 Hz | LFO rate |
| Depth | 0–1 / 0.55 | Delay excursion |
| Mode | CE-2, CE-1 Chorus, CE-1 Vibrato / CE-2 | Voicing and dry/wet balance |
| Level | 0–1.5 / 1.0 | Output gain |

Control values are smoothed at about 18 Hz. Processing cost is one fractional read, one write, a triangle oscillator, and one one-pole filter per sample.

## Validation

The local DSP suite checks metadata, bypass, silence, finite output, repeatability through registry checks, and an audible configuration change between CE-2 and vibrato. This is circuit-inspired, not a component-level reconstruction; no hardware capture was supplied for level-matched comparison.
