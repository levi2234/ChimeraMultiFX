# Empress Compressor MkII Design Record

## Intent

- Effect ID: `empress_compressor_mkii`
- Goal: Provide the Empress compressor's flexible ratio, timing, parallel blend, tilt EQ, and internal sidechain filtering.
- Fidelity: Documented-feature FET-inspired model; no exact circuit-clone claim.

## Evidence

- [Empress Compressor MkII product page](https://empresseffects.com/products/compressor-mkii) describes an analog FET compressor with 2:1, 4:1, and 10:1 ratios, independent Attack and Release, Input/Output, Mix, a tilt EQ centered at 500 Hz, and Off/120/240 Hz internal sidechain high-pass settings.
- The external sidechain insert and LED meters are hardware features outside the mono effect interface. No complete proprietary schematic or measured gain curves are represented here.

## DSP Mapping

- A rectified detector feeds the shared compressor core. The ratio selector uses compact square-root gain curves; the 10:1 setting uses a short root-curve interpolation.
- Input and Output provide gain staging; Mix blends dry and compressed signals.
- The sidechain HPF is a one-pole low-frequency subtraction on the detector only, at Off, 120 Hz, or 240 Hz.
- A one-pole 500 Hz split approximates the three-position Dark/Neutral/Bright tilt EQ.
- Timing coefficients update only when controls change. The audio path has fixed memory use and no allocation.

## Controls

Input, Output (0–2); Attack (1–100 ms); Release (10–1000 ms); Ratio (2:1 / 4:1 / 10:1); Mix (0–1); Tilt EQ (Dark / Neutral / Bright); Sidechain HPF (Off / 120 Hz / 240 Hz).

## Limits

The model omits the external sidechain jack, meters, analog headroom/noise, and exact FET transfer curve. Ratio curves approximate the published settings while keeping audio-rate math inexpensive.
