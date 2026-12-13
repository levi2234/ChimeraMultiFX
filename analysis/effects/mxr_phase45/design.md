# MXR Phase 45 Design Record

## Intent

- Effect slug: `mxr_phase45`
- Fidelity: documented-control-inspired analog phaser; not a component-accurate clone.
- Controls: Rate, matching the Phase 45's one-knob layout.
- Role: subtle two-stage phasing beside the existing four-stage Phase 90.

## Evidence and limits

| Source | Supports | Limit |
| --- | --- | --- |
| [MXR Phase 95](https://www.jimdunlop.com/mxr-phase-95/) | Phase 45/90 voicings and compact phaser control concept | Does not publish Phase 45 component values |
| Topology assumption from the Phase 45 circuit family | Two swept all-pass stages | Not fitted to a revision-specific schematic or component values |

## DSP and acceptance

Two cascaded first-order all-pass sections sweep with a sine LFO and blend with the direct signal. Coefficients update at 3 kHz; there is no delay buffer or added latency. Host acceptance requires a measurable Rate change, finite output at registry extremes, and quiet output with silence. A fixed mid-sweep 450 Hz tone measures `0.076` output/input RMS, confirming a strong two-stage notch. The effect-specific test also verifies this behavior independently of LFO rate.

- Cost: two all-pass stages, one LFO, coefficient update every 16 samples; no oversampling.
- Verification: focused phaser tests, full host DSP suite, Daisy build, and post-flash Daisy serial metadata checks passed; the notched tone measures `0.076` gain.
- Hardware audio audition: not performed.

## Conclusion

This gives the catalog a lighter, two-stage phaser. Sweep depth is fixed because the original pedal exposes only Rate.
