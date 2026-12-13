# Electro-Harmonix Small Clone

## Scope and circuit target

This circuit-inspired mono model follows the Small Clone's one Rate control, two-position Depth switch, and BBD chorus character. The documented analog path uses an MN3007 BBD and CD4047 clock oscillator. Individual BBD clock stages and analog component tolerances are not simulated.

## Circuit evidence

| Source | Evidence used | Confidence and limitation |
| --- | --- | --- |
| [Small Clone schematic scan](https://civade.com/AudioPro/Electro-Harmonix/Electro-Harmonix-Small-Clone-Delay-Schematic.pdf) | CD4047 clock oscillator, MN3007 BBD, Depth control and analog signal path | Medium; scan is a schematic copy and revisions differ |
| [Aion FX Lithium project and documentation](https://aionfx.com/project/lithium-analog-chorus/) | Independent build analysis of the MN3007 Small Clone circuit and its depth switch behavior | Medium-high for circuit family; modified adaptation adds controls absent from stock pedal |
| [Electro-Harmonix Small Clone product page](https://www.ehx.com/products/small-clone/) | Rate control and Depth switch user interface | High for product operation |

## DSP mapping

A shared 2048-sample float delay line is swept by a sine with a small second harmonic. The shallow/deep switch selects separate center delay and excursion values. A 7.6 kHz one-pole wet filter gives the delayed path a softer BBD-like top end; a fixed dry/wet blend keeps the effect level predictable.

| Parameter | Range/default | Mapping |
| --- | --- | --- |
| Rate | 0.05–9 Hz / 0.85 Hz | LFO frequency |
| Depth | Shallow/Deep / Deep | Center delay and excursion preset |

Rate and depth transitions are smoothed. Processing cost is one fractional read/write, two LFO sine evaluations, and one wet-path low-pass per sample.

## Validation

The local suite checks registry metadata, bypass, silence, finite output, stable reset behavior, and that changing the Depth switch changes the output. The modeled clock waveform and wet-path filtering are approximations; no Small Clone capture was available for direct comparison.
