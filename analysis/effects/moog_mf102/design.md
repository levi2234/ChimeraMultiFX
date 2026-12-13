# Moog MF-102 Ring Modulator Design Record

## Intent

- Effect slug: `moog_mf102`
- Fidelity: documented-control-inspired balanced ring modulation.
- Controls: Frequency, Mix, Drive, LFO Rate, LFO Amount.
- Carrier limit: 1–4 kHz to keep the useful guitar range below severe digital aliasing.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| MF-102 owner documentation | Carrier Frequency, Mix, Drive, LFO Rate and Amount controls | Exact analog multiplier and oscillator response are proprietary/revision-specific |
| Balanced-modulator topology assumption | Carrier multiplication creates sum/difference sidebands | Not fitted to an MF-102 schematic; one sine replaces analog modulator circuitry |

## DSP and acceptance

The input is gently compressed by a rational drive law, multiplied by a sine carrier, then blended with dry signal. A second sine LFO moves the carrier frequency. The host test checks a carrier change (`3.841e-3` difference energy), silence, parameter ranges and finite output.

- Cost: two oscillator evaluations, one multiplier and a low-pass per sample; no delay memory or oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

Carrier control and sidebands are represented without a high-cost analog network. Input-drive aliasing and exact Moog carrier range remain unmeasured.
