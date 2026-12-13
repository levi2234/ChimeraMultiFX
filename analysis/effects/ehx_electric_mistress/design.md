# EHX Deluxe Electric Mistress Design Record

## Intent

- Effect slug: `ehx_electric_mistress`
- Fidelity: documented-control-inspired mono flanger.
- Controls: Rate, Range, Color, Filter Matrix.
- Explicit limits: no BBD companding, stereo image, or component-level clone.

## Evidence

| Source | Supports | Limit |
| --- | --- | --- |
| EHX Electric Mistress / Deluxe Electric Mistress owner documentation | Rate, Range, Color and Filter Matrix behavior | Analog revisions vary; exact BBD clock/filter response is not matched |
| BBD flanger topology assumption | Short swept delay and fixed-delay Filter Matrix sound | Not fitted to a revision-specific schematic; BBD stages are approximated |

## DSP and acceptance

One SDRAM-backed fractional delay produces the flanging sweep. Color adjusts bounded regeneration and wet brightness; Filter Matrix holds the sweep at a fixed delay. The host fixture verifies that Matrix changes the output (`4.690e-4` difference energy), checks metadata/ranges, silence and finite operation.

- Cost: one fractional read/write and one wet-path low-pass per sample; no oversampling.
- Verification: host DSP suite, Daisy build, serial and ESP32 metadata checks passed.
- Hardware audio audition: not performed.

## Conclusion

The defining short-delay sweep and stationary Filter Matrix voice are present. Exact BBD saturation and frequency response remain uncertain.
