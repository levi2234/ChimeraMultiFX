# BOSS PH-2 Super Phaser Design Record

## Intent

- Effect slug: `boss_ph2`
- Fidelity: documented-control-inspired phaser.
- Controls: Rate, Depth, Resonance, Mode I/II.
- Mode stage counts are an economical DSP interpretation, not a confirmed BOSS schematic count.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [BOSS PH-2 support archive](https://www.boss.info/global/support/by_product/ph-2/owners_manuals/) | Mode I/II and the original control names | Does not expose the proprietary mode transfer curves |
| PH-2 mode-profile assumption | Two denser phase networks and resonance control | Eight/twelve stages are DSP choices, not confirmed schematic stage counts |

## DSP and acceptance

One shared all-pass network switches between eight- and twelve-stage profiles. Depth sweeps stage frequencies; Resonance adds bounded feedback. Mode switching clears internal phase state to avoid stale filter history. The host check measures a mode change, verifies metadata, silence, finite output, and endpoint stress, and confirms fixed mid-sweep notches with gains of `0.229` (8 stages at 260 Hz) and `0.239` (12 stages at 300 Hz).

- Cost: at most twelve simple all-pass sections; coefficients update at 3 kHz; no delay line or oversampling.
- Verification: focused phaser tests, full host DSP suite, Daisy build, and post-flash Daisy serial metadata checks passed; the notched tones measure `0.229` and `0.239` gain.
- Hardware audio audition: not performed.

## Conclusion

The two sweep modes are distinct and stable. Exact PH-2 pole locations and resonance behavior remain unverified against a physical unit.
