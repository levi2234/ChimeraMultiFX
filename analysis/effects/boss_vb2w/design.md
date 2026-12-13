# BOSS VB-2W Vibrato Design Record

## Intent

- Effect slug: `boss_vb2w`
- Fidelity: documented-control-inspired pitch vibrato.
- Controls: Rate, Depth, Rise Time, Standard/Custom/Unison mode.
- Explicit limit: mono delay-line pitch modulation, not BBD stage simulation.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [BOSS VB-2W product page](https://www.boss.info/global/products/vb-2w/) | Standard/Custom/Unison modes and Rate/Depth/Rise Time controls | Does not disclose delay clock or internal circuit transfer |
| VB-2 BBD topology assumption | Short modulated delay produces vibrato | Not fitted to a revision-specific schematic; BBD noise/bandwidth are omitted |

## DSP and acceptance

One short interpolated delay is fully wet in Standard and Custom modes. Custom uses a triangle sweep; Unison blends in a small direct component. Rise Time smooths depth changes to avoid abrupt pitch excursions. Host checks verify the mode distinction (`3.211e-2` difference energy), parameter metadata, silence and stress stability.

- Cost: one fractional read/write and one LFO per sample; no oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

The mode and control layout follow the current VB-2W documentation. Rise Time is modeled as modulation-depth slew; physical-unit matching remains unmeasured.
