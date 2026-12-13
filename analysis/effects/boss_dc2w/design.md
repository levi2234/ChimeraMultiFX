# Boss DC-2W Dimension C

## Scope and circuit target

This is a circuit-inspired mono adaptation of the DC-2W's four Dimension presets and its DC-2 / SDD-320 voicing switch. The original uses multiple phase-modulated paths to create stereo width. The Chimera `Effect::Process(float)` interface is mono, so this implementation combines two quadrature short-delay taps into one output and cannot create the pedal's true stereo image.

## Circuit evidence

| Source | Evidence used | Confidence and limitation |
| --- | --- | --- |
| [BOSS DC-2W owner's manuals](https://www.boss.info/global/support/by_product/dc-2w/owners_manuals/) | Four preset buttons and DC-2W voicing modes | High for controls and operation; no DSP internals published |
| [BOSS DC-2 schematic](https://stompboxelectronics.com/wp-content/uploads/2023/01/BOSS-DC2_Schematic.pdf) | Original analog Dimension C topology and multiple output paths | Medium; applies to DC-2, not the Waza Craft implementation |
| [Original DC-2 owner manual](https://cdn.roland.com/assets/media/pdf/DC-2_OM.pdf) | Four distinct Dimension modes and intended spatial effect | High for product behavior |

## DSP mapping

One shared 2048-sample float line is read twice per sample at short, different delays. The taps use quadrature LFO phases, separate 8.2 kHz wet filters, and mode-dependent depth. Four preset positions scale delay spacing and motion; SDD-320 increases the subtle modulation width. The two wet taps are summed with dry signal because no stereo output hook exists in this engine.

| Parameter | Range/default | Mapping |
| --- | --- | --- |
| Dimension Preset | I–IV / II | Four delay spacing/modulation combinations |
| Mode | DC-2 / SDD-320 | Voicing and motion width |

Per-sample processing is two interpolated reads, one write, one LFO, and two one-pole filters. No reverb tail or high-cost pitch-shifter is used.

## Validation

The local suite checks parameter metadata, bypass, silence, finite output, deterministic reset, and that presets change the output. The stereo image, button-combination interaction, and exact DC-2W/S-DD-320 response remain limited by the mono API and absence of reference captures.
