# Strymon Lex Rotary Design Record

## Intent

- Effect slug: `strymon_lex`
- Fidelity: documented-control-inspired mono rotary speaker model.
- Controls: Slow/Fast, Drive, Horn Level, Mic Distance, Dry Level.
- Explicit limits: no stereo microphone separation, cabinet convolution or proprietary Lex DSP.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| [Strymon Lex product page](https://www.strymon.net/product/lex/) | Horn/rotor, microphone distance, dry level, drive and speed behavior | Proprietary DSP is not disclosed |
| Rotary speaker architecture | Separate low rotor and high horn, Doppler motion and amplitude modulation | Cabinet/microphone acoustics are reduced to a mono crossover and two short delays |

## DSP and acceptance

One low-pass crossover feeds two short interpolated delay lines with independent LFOs and amplitude motion. Horn Level and Mic Distance shape their relative contribution; Slow/Fast changes rotor rates; Dry Level blends the direct path. The host test verifies the speed switch (`2.609e-3` difference energy), silence, registry metadata and endpoint stress.

- Cost: two short delay reads/writes, two LFOs, one crossover; no convolution or oversampling.
- Delay state uses the shared SDRAM-backed modulation buffers.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

This provides a compact mono rotary voice. Stereo motion, rotor ramp timing and cabinet/mic coloration need level-matched comparison with a Lex reference unit.
