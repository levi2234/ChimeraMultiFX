# Pedal Coverage Roadmap

## Current coverage

The registry contains 37 effects across the five current groups. Drive voices
are especially well represented: boost, Tube Screamer, Klon, Big Muff, OCD,
BD-2, RAT, Tone Bender MkII, Fuzz Face, DS-1, and Metal Zone. Modulation includes
chorus, tremolo, phaser, vibe, flanger, stutter, and octave. Time includes
digital and analog-style delays plus hall, plate, room, spring, and Reverb-X
voices. Dynamics
has a general compressor, MXR Dyna Comp, noise gate, and tuner. Filters include
wah/envelope and common EQ/filter types.

The biggest gaps are manual expression wah, amp/cab voicing, graphic EQ, rotary
speaker motion, dedicated vibrato, auto swell, tape-head echo, and polyphonic
harmonies. More gain pedals should be added only when they contribute a
distinct clipping or response behavior.

## Recommended next 15

The order balances coverage gain, recognizability, and implementation risk.
“Core” is the first set I would build; “Next” is broader color; “Later” has
greater DSP or tracking cost.

| # | Priority | Reference pedal | Coverage added | Test that should define “correct” | Status |
| ---: | --- | --- | --- | --- | --- |
| 1 | Core | Dallas-Arbiter Fuzz Face | Two-transistor fuzz with strong guitar-volume cleanup | Low-to-high input sweep, cleanup curve, clipping asymmetry, silence/noise floor | Implemented, validated, and installed |
| 2 | Core | Boss DS-1 Distortion | Hard-clipping distortion with its distinctive passive tone network | Clipping onset and harmonic balance; frequency response across Tone settings | Installed; local validation passed; listening pending |
| 3 | Core | Tech 21 SansAmp GT2 | Amp-style voice and cabinet coloration, a new modeling family | Measured response for clean/crunch/lead and mic/voicing switch combinations | Planned |
| 4 | Deferred | Dunlop Cry Baby GCB95 | Manual treadle wah; waiting for an expression/treadle input | Sweep peak and bandwidth versus treadle position; settled step response | Deferred until expression input is available |
| 5 | Core | Boss CE-2 Chorus | Recognizable band-limited BBD chorus character | Delay excursion/rate, dry-path level, bandwidth, and modulation sidebands | Planned |
| 6 | Next | DOD Overdrive Preamp 250 | Simple op-amp overdrive/distortion with a clean-to-clipped range | Level sweep for clipping onset and harmonic trend; output-level curve | Planned |
| 7 | Next | Roland RE-201 Space Echo (or pedal reference Boss RE-2) | Multi-head tape echo, repeats with age, wow/flutter, and tape saturation | Head tap times, repeat decay ordering, modulation depth, and high-frequency loss | Planned |
| 8 | Next | Electro-Harmonix Small Stone | Four-stage phase shifting with a different notch pattern from Phase 90 | Notch count/location over rate, resonance/feedback behavior, bypass level | Planned |
| 9 | Next | Boss SG-1 Slow Gear | Per-note volume swell, adding an envelope effect unlike compression | Attack-time curve by input level and clear re-triggering on repeated notes | Planned |
| 10 | Next | Boss GE-7 Equalizer | Seven-band graphic EQ beyond the current three-band EQ | Each band’s center frequency, gain range, and interaction with neighboring bands | Planned |
| 11 | Later | Boss VB-2 Vibrato | Pitch-only, BBD-style modulation and rise behavior | Pitch excursion, rate, onset/rise curve, latency, and noise floor | Planned |
| 12 | Later | Boss TR-2 Tremolo | Recognizable optical-style tremolo with useful waveform character | Modulation depth/rate, waveform shape, and residual level at maximum depth | Planned |
| 13 | Later | Rotary speaker (Neo Instruments Ventilator II reference) | Coupled fast/slow rotor motion, Doppler shift, and amplitude modulation | Rotor speed transition, pitch excursion, amplitude envelope, and CPU budget | Planned |
| 14 | Later | Keeley Compressor Plus | Blend and tone controls with a modern compressor voicing | Attack/release, parallel blend law, gain reduction, and makeup range | Planned |
| 15 | Later | Boss PS-6 Harmonist | Interval harmony and detune beyond octave-only pitch effects | Chord/interval tracking, latency, voice separation, and glitch/noise behavior | Planned |

SansAmp GT2 is the next core build after the DS-1 device install. Cry Baby remains on the
15-pedal coverage map but is deferred
until a treadle/expression input is available. Space Echo, rotary, and PS-6 have
higher state, CPU, or tracking risk, so they should receive longer measurement
and listening passes.

## Custom pedal queued after the current build

Rainger FX Reverb-X was implemented after the DS-1 as a gated reverb with
wet-only distortion. Its DSP follows the official product description/manual;
no SPICE was used. Daisy firmware and the ESP32 drawer were installed and the
bridge returned the correct metadata. The Igor pressure pad remains unavailable
without an expression input; visual drawer inspection was blocked by browser
permissions, and audio listening remains pending.

Boss OC-2 and Whammy V are intentionally left off this roadmap, consistent
with the earlier decision to defer those models.

## Quality gate for every addition

Use [the pedal validation pipeline](pedal-validation-pipeline.md) before calling
an effect complete. In short: define and cite acceptance targets first, add a
test for the pedal's distinguishing behavior, pass the full host DSP suite and
Daisy firmware build, then verify registry metadata and level-matched sound on
hardware when available. Automated stability and build passes alone do not
establish perceptual fidelity.
