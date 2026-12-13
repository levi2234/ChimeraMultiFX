# BOSS TR-2 Tremolo Design Record

## Intent

- Effect slug: `boss_tr2`
- Fidelity: documented-control-inspired optical tremolo.
- Controls: Rate, Wave, Depth.
- No buffers or latency.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [BOSS TR-2 product page](https://www.boss.info/global/products/tr-2/) | Rate, Wave and Depth controls | Does not provide a measured photocoupler response |
| Optical tremolo topology assumption | LFO-driven amplitude control | Not fitted to a TR-2 schematic or measured photocoupler response |

## DSP and acceptance

A sine LFO morphs toward a rounded square as Wave increases, then scales the input gain by Depth. Host acceptance checks that Wave alters the waveform (`6.720e-5` difference energy), plus metadata, silence, finite output and endpoint stress.

- Cost: one LFO and a few multiplications per sample; no delay memory, filters, or oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

This adds a recognizable adjustable-wave tremolo alongside the existing basic sine tremolo.
