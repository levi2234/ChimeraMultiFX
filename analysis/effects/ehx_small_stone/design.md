# EHX Small Stone Design Record

## Intent

- Effect slug: `ehx_small_stone`
- Fidelity: documented-control-inspired four-stage phaser.
- Controls: Rate and Color switch.
- Explicit limit: no component-accurate OTA or revision modeling.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [EHX Small Stone product page](https://www.ehx.com/products/small-stone/) | Rate control, Color switch, analog phase-shifter identity | Proprietary revisions and exact schematic response are not matched |
| Topology assumption from the Small Stone circuit family | Four swept all-pass stages and Color feedback | Not fitted to a revision-specific schematic; OTA nonlinearities are omitted |

## DSP and acceptance

Four first-order all-pass stages share one swept coefficient set. Color increases bounded regeneration and sweep span. The acceptance fixture verifies Color changes the output, registry metadata and ranges, finite output under extremes, and silence behavior. A fixed mid-sweep 120 Hz tone measures `0.195` output/input RMS through the four-stage stack mixed equally with dry, confirming the notches are clearly audible.

- Cost: four all-pass stages, one sine LFO, coefficient update at 3 kHz; no delay memory.
- Verification: focused phaser tests, full host DSP suite, Daisy build, and post-flash Daisy serial metadata checks passed; the notched tone measures `0.195` gain.
- Hardware audio audition: not performed.

## Conclusion

The control layout and feedback character are represented; the transistor/OTA circuit and exact notch spacing remain approximations.
