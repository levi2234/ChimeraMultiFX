# Physical Pedal Review

Post-change physical review from run `20261213-191338` at 48000 Hz.
The profile metrics below use the latest complete hardware run. Control results are merged from that run and the listed earlier runs where the pedal DSP was unchanged; retested controls use the newest measurement. The raw captures and complete measurements remain in their run directories (ignored generated data).

## Test method and limits

- Hardware signal path: Chimera FX 2, IN 2 → OUT 2; full pedal profiles used interface OUT 1 → IN 2.
- Knob sweeps used interface OUT 1 → IN 1 in the latest run. Control-history channels: `20261213-165502` interface OUT 1 → IN 1; `20261213-182541` interface OUT 1 → IN 2; `20261213-191338` interface OUT 1 → IN 1. Each knob comparison is measured within its run; idle-noise comparisons use that run's dry baseline.
- Analog loop detected: True; measured round-trip delay 278.81 ms, maximum reported jitter 2.00 ms.
- 65 effects and 240 unique parameter controls were physically swept; calibration SNR 28.3 dB.
- Control coverage merges: `20261213-165502`, `20261213-182541`, `20261213-191338`. Newer measurements replace earlier results for the same pedal and parameter.
- These tests show the current models' electrical response through this loop. There is no physical reference unit or level-matched commercial recording, so they cannot establish an exact clone or subjective similarity score.
- ‘Closest profile’ is an automated broad-response similarity, not a pedal identity verdict. Static spectra do not capture timing, playing response, stereo behavior, or control intent; several obvious false neighbors are called out below.

## Per-pedal assessment

CPU is the measured Daisy CPU percentage-point increase with that effect active. Noise is the idle RMS change versus the dry physical loop in the same run; positive values mean more idle noise. Control results are endpoint/discrete sweeps, merged as described above.

| Category | Pedal | CPU Δ | Signal level Δ | Idle noise Δ | Control audit | Closest profile | Recommendation |
|---|---|---:|---:|---:|---|---|---|
| distortion | `boost` | 1.3 | 9.5 dB | 7.0 dB | 3 controls; weak: none | proco_rat2 (0.76) | Keep as the plain reference boost. Its overlap with the EP Booster is expected at this test level; no measured defect. |
| distortion | `mxr_micro_amp` | 0.2 | 11.7 dB | -0.2 dB | 1 controls; weak: none | FulltoneOCD (0.70) | Keep. The low-cost, level-only boost has low CPU use and a clear, useful gain control. |
| distortion | `xotic_ep_booster` | 0.9 | 13.1 dB | 7.8 dB | 3 controls; weak: none | proco_rat2 (0.82) | Keep. The fixed preamp voicing and switch controls distinguish it from the plain boost; no weak controls were found. |
| distortion | `keeley_katana` | 1.3 | 17.5 dB | 9.7 dB | 2 controls; weak: none | FulltoneOCD (0.53) | Keep. Its clean boost role is distinct from the BD-2 despite a moderately similar output profile. |
| distortion | `dallas_rangemaster` | 1.2 | 18.6 dB | 2.4 dB | 1 controls; weak: none | proco_rat2 (0.53) | Keep the treble-booster voicing. It is intentionally bright and adds gain, so verify output level when stacking it with a drive stage. |
| distortion | `tc_spark_booster` | 3.3 | 8.6 dB | 6.5 dB | 5 controls; weak: none | boost (0.74) | Keep as the flexible clean boost. Gain, level, EQ, and mode respond; compare its boost at matched loudness when judging it against the simpler boost models. |
| distortion | `TubeScreamer` | 8.7 | 12.6 dB | 9.9 dB | 4 controls; weak: none | KlonCentaur (0.69) | Keep. The mid-focused overdrive and its Drive/Tone/Level/Mix controls remain a useful contrast to the clean boosts and hard-clipping models. |
| distortion | `KlonCentaur` | 8.0 | 12.1 dB | 9.9 dB | 4 controls; weak: none | TubeScreamer (0.69) | Keep. Gain, treble, and blend make it a useful low-to-medium gain option; its profile overlaps other overdrives, so compare at matched output level and with guitar dynamics. |
| distortion | `BigMuffPi` | 13.2 | 16.9 dB | 15.8 dB | 4 controls; weak: none | boost (0.39) | Keep. Its fuzz profile remains distinct from the overdrives; Sustain, Tone, Level, and Mix all respond. |
| distortion | `FulltoneOCD` | 24.3 | 11.7 dB | 11.0 dB | 4 controls; weak: none | mxr_micro_amp (0.70) | Keep its broad overdrive voice. Its CPU cost is among the higher drive models; optimize only if chain-size measurements show it limits practical use. |
| distortion | `boss_bd2` | 3.3 | 19.4 dB | 16.4 dB | 3 controls; weak: none | boost (0.73) | Keep the wide gain range. Its output level rises substantially through the profile, so check gain staging when stacking it with other drives. |
| distortion | `proco_rat2` | 4.6 | 6.8 dB | 5.0 dB | 3 controls; weak: none | xotic_ep_booster (0.82) | Keep Distortion: the physical sweep changes clipping strongly. The revised high-frequency control profile now gives the Filter control a relevant treble stimulus. |
| distortion | `sola_sound_tone_bender_mk2` | 8.6 | 41.5 dB | -2.0 dB | 2 controls; weak: none | boss_mt2 (0.51) | Keep. Its input gate reduces idle hash while retaining strong fuzz and guitar-volume cleanup. Its output can be hot, so trim Volume when stacking. |
| distortion | `dallas_arbiter_fuzz_face` | 6.2 | 30.0 dB | 5.4 dB | 2 controls; weak: none | sola_sound_tone_bender_mk2 (0.39) | The soft input gate is applied. Fuzz and Volume remain responsive; in the latest profile idle noise is modestly above the dry floor. Listen for note decay at very low guitar volumes. |
| distortion | `boss_ds1` | 13.6 | 38.3 dB | 5.2 dB | 3 controls; weak: none | boss_mt2 (0.64) | The soft input gate is applied. Distortion, Tone, and Level remain responsive; latest idle noise is modestly above the dry floor. Check the low-level guitar tail and manage its output when stacking. |
| distortion | `boss_mt2` | 15.3 | 31.8 dB | 6.2 dB | 7 controls; weak: none | boss_ds1 (0.64) | Keep. Idle noise stays near the dry floor, distortion and gate controls are strong, and its parametric mid sweep gives it a distinct high-gain role. |
| modulation | `chorus` | 9.8 | 5.1 dB | 7.4 dB | 3 controls; weak: none | ehx_small_clone (0.90) | Keep as the low-cost general chorus. Its rate, depth, and mix controls responded; use richer time-domain comparisons before judging overlap with named chorus models. |
| modulation | `mxr_phase45` | 8.3 | 4.9 dB | 6.1 dB | 1 controls; weak: none | ehx_electric_mistress (0.87) | Keep. The one-control phaser is a distinct simple option; sweep it with sustained notes when checking audible depth. |
| modulation | `ehx_small_stone` | 8.5 | 5.1 dB | 5.0 dB | 2 controls; weak: none | chorus (0.89) | Keep. The Color control and rate response work; its high profile similarity to a chorus is a limitation of the current static similarity features, not proof of duplicate behavior. |
| modulation | `boss_ph2` | 10.2 | 5.2 dB | 9.2 dB | 4 controls; weak: none | ehx_small_clone (0.92) | Keep, but review its default sweep strength by listening with sustained notes. Rate, Depth, Resonance, and Mode alter the measured response. |
| modulation | `ehx_electric_mistress` | 6.5 | 5.8 dB | 8.9 dB | 4 controls; weak: none | mxr_m117_flanger (0.94) | Keep. Its fixed blend keeps overall level near unity; compare its modulation sidebands and color sweep with the other flangers rather than relying on level change alone. |
| modulation | `mxr_m117_flanger` | 5.2 | 5.6 dB | 6.8 dB | 4 controls; weak: none | boss_bf2 (0.94) | Keep. Width, Manual, and Regeneration give it a distinct flanger voice; no control-response issue was found. |
| modulation | `boss_vb2w` | 6.9 | 4.0 dB | 5.0 dB | 4 controls; weak: none | boss_ph2 (0.75) | Keep. The vibrato/chorus mode and rise-time controls are responsive; its pitch-modulation role differs from chorus despite similar broad spectra. |
| modulation | `boss_tr2` | 11.8 | 5.7 dB | 6.0 dB | 3 controls; weak: none | demeter_tremulator (0.97) | Keep the optical tremolo behavior and Wave control. Similarity to the other tremolos is expected; compare waveform shape and rate response to distinguish voicing. |
| modulation | `demeter_tremulator` | 12.5 | 6.3 dB | 6.8 dB | 2 controls; weak: none | boss_tr2 (0.97) | Keep as the efficient named tremolo. Speed and depth respond; compare its pulse shape against TR-2 before any redesign. |
| modulation | `moog_mf102` | 21.9 | 4.9 dB | 7.0 dB | 5 controls; weak: none | killswitch (0.97) | Keep. Frequency, Drive, and LFO controls provide a ring-modulator voice distinct in function; profile similarity with Phase 90 is not a useful identity measure. |
| modulation | `strymon_lex` | 37.4 | 3.4 dB | 10.2 dB | 5 controls; weak: none | tc_scf (0.94) | Keep the rotary voice, but prioritize CPU optimization: it remains one of the costliest effects. Compare horn and drum level, speed, and modulation sidebands after optimizing against the saved response. |
| modulation | `boss_ce2w` | 13.7 | 3.9 dB | 11.0 dB | 4 controls; weak: none | demeter_tremulator (0.88) | Keep. Rate, Depth, mode, and Level respond; its 0.91 similarity to Small Stone comes from the narrow baseline feature set and needs modulation-sideband comparison. |
| modulation | `ehx_small_clone` | 10.9 | 4.7 dB | 6.4 dB | 2 controls; weak: none | boss_ph2 (0.92) | Keep the characteristic compact chorus. Its CPU cost is relatively high for a single delay line; benchmark a lower-cost interpolation/LFO path before adding more chorus variants. |
| modulation | `mxr_analog_chorus` | 8.3 | 4.3 dB | 3.0 dB | 5 controls; weak: none | tc_scf (0.93) | Keep. A focused physical upper-band sweep confirmed the High control: moving from minimum to maximum reduced the 11 kHz and 13 kHz return tones by 6.8 dB and 6.2 dB with Depth engaged. |
| modulation | `tc_scf` | 8.3 | 4.2 dB | 3.2 dB | 4 controls; weak: none | strymon_lex (0.94) | Keep its selectable chorus/flanger family. The current profile makes it look tremolo-like; compare mode-specific sidebands before changing the model. |
| modulation | `boss_dc2w` | 12.1 | 5.5 dB | 1.7 dB | 2 controls; weak: none | killswitch (0.90) | Keep. Its four Dimension settings and Mode respond; the current closest-neighbor score compares features that do not capture its spatial preset behavior. |
| modulation | `tremolo` | 11.1 | 5.7 dB | 5.2 dB | 2 controls; weak: none | boss_tr2 (0.96) | Keep as the simple tremolo. Similarity to other tremolos is expected; use LFO-shape and rate measurements to establish differences. |
| modulation | `killswitch` | 0.4 | 1.1 dB | 5.0 dB | 7 controls; weak: none | moog_mf102 (0.97) | Keep. The physical profile confirms deep muting (41.7 dB below dry) and its timing/mode controls are responsive. |
| modulation | `mxr_phase90` | 11.8 | 6.3 dB | 9.8 dB | 4 controls; weak: none | killswitch (0.87) | Keep. Depth and Feedback produce strong changes; its measured CPU cost is 11.8 percentage points. |
| modulation | `univibe` | 17.2 | 3.9 dB | 8.1 dB | 4 controls; weak: none | demeter_tremulator (0.89) | Keep. It changes both amplitude and spectral modulation; its measured CPU cost is 17.2 percentage points. |
| modulation | `boss_bf2` | 8.1 | 4.7 dB | 5.8 dB | 5 controls; weak: none | mxr_m117_flanger (0.94) | Keep. Rate, Width, Manual, Regeneration, and Mix respond; the measured behavior is distinguishable from the Electric Mistress. |
| modulation | `sub_n_up` | 6.9 | 4.9 dB | 6.5 dB | 4 controls; weak: none | moog_mf102 (0.86) | Keep pending an octave-specific spectral audit. Its knob endpoints respond, but the current nearest-profile metric does not verify octave tracking or artifact behavior. |
| delay | `boss_dd3` | 2.3 | 3.7 dB | 4.5 dB | 3 controls; weak: none | carbon_copy (0.83) | Keep. Delay time, feedback, and level work; high similarity to the Deluxe Memory Man is expected from the mono delay-loop features tested. |
| delay | `carbon_copy` | 5.2 | 3.7 dB | 3.8 dB | 5 controls; weak: none | ehx_deluxe_memory_man (0.84) | Keep. Modulation controls and dark repeats distinguish it from a clean digital delay; compare repeat spectra and modulation sidebands rather than the single nearest-profile score. |
| reverb | `hall_reverb` | 9.1 | 4.0 dB | 7.1 dB | 4 controls; weak: none | ehx_holy_grail_nano (0.81) | Keep. It has a smooth hall tail and moderate CPU use; no control-response issue was found. |
| reverb | `room_reverb` | 11.7 | 4.3 dB | -3.5 dB | 4 controls; weak: none | digitech_polara (0.85) | Keep. Its shorter, room-like tail gives a useful contrast to the larger hall models. |
| reverb | `catalinbread_topanga` | 12.8 | 7.0 dB | 11.8 dB | 3 controls; weak: none | rainger_fx_reverb_x (0.78) | Keep. Spring-style dwell/tone/volume controls respond and its early reflections are strong; keep the output trim in mind when stacking. |
| delay | `ehx_deluxe_memory_man` | 8.1 | 3.1 dB | 5.7 dB | 5 controls; weak: none | carbon_copy (0.84) | Keep. Delay/feedback/blend/level/mode controls respond; its high similarity to Carbon Copy needs repeat-color and modulation comparison, not a topology change. |
| reverb | `rainger_fx_reverb_x` | 13.5 | 5.9 dB | 7.2 dB | 7 controls; weak: none | catalinbread_topanga (0.78) | Keep. The gated, driven reverb has a distinct tail and its seven controls respond; check CPU headroom when using it in a dense chain. |
| reverb | `ehx_holy_grail_nano` | 15.8 | 4.3 dB | 6.2 dB | 2 controls; weak: none | boss_rv6 (0.84) | Keep. The mode and Reverb controls respond; its short smooth tail makes it a useful compact hall/plate-style option. |
| reverb | `boss_rv6` | 15.8 | 3.7 dB | 5.3 dB | 4 controls; weak: none | ehx_holy_grail_nano (0.84) | Keep. Modes, Time, Tone, and Effect Level respond; verify each mode's tail/noise separately before adjusting its shared defaults. |
| reverb | `digitech_polara` | 15.2 | 2.9 dB | 8.1 dB | 4 controls; weak: none | room_reverb (0.85) | Keep. Mode, Decay, Liveliness, and Level respond; its late tail reaches the noise floor cleanly and its voice differs from standard hall models. |
| reverb | `tc_hall_of_fame_2` | 15.2 | 3.8 dB | -4.5 dB | 4 controls; weak: none | room_reverb (0.84) | Keep. Type, Decay, Tone, and Level respond; the room/hall family remains distinct in the physical response profile. |
| reverb | `eqd_afterneath` | 9.0 | 3.2 dB | 2.1 dB | 7 controls; weak: none | hall_reverb (0.62) | Keep. Its diffuse trail remains distinct from the room and hall models, with modest CPU use. |
| dynamics | `compressor` | 0.4 | 8.6 dB | 8.4 dB | 5 controls; weak: none | empress_compressor_mkii (0.82) | The threshold default is recalibrated for the measured interface/guitar level. Threshold, ratio, attack, and release now respond in the physical test; keep and check gain reduction with a real guitar. |
| dynamics | `mxr_dyna_comp` | 1.4 | 8.9 dB | 1.7 dB | 2 controls; weak: none | boss_cs3 (0.88) | The Sensitivity-to-threshold curve is recalibrated; Sensitivity now changes compression spread as well as output level. Keep its fixed fast-attack, high-ratio squash distinct from the generic compressor. |
| dynamics | `keeley_compressor_plus` | 6.2 | 7.4 dB | 7.4 dB | 5 controls; weak: none | ehx_hum_debugger (0.87) | The Sustain-to-threshold range is recalibrated. Sustain, blend, tone, pickup mode, and level respond in the physical control check; retain its blendable compression role. |
| dynamics | `boss_cs3` | 8.2 | 7.1 dB | 6.5 dB | 4 controls; weak: none | mxr_dyna_comp (0.88) | The detector threshold and Attack range are recalibrated. Attack was confirmed with Sustain set high in the control test, where compression is active; keep and listen for pick response at your normal Sustain setting. |
| dynamics | `empress_compressor_mkii` | 6.2 | 5.4 dB | 5.8 dB | 8 controls; weak: none | boss_cs3 (0.83) | The detector threshold is lowered for the measured input level. Attack, Release, Ratio, detector filter, and other controls respond with the test input raised to exercise the detector; keep, then verify its sidechain HPF on bass-heavy material. |
| dynamics | `ehx_hum_debugger` | 3.5 | 7.4 dB | 6.1 dB | 1 controls; weak: none | keeley_compressor_plus (0.87) | Keep the mains-hum rejection model. The dedicated 50/60 Hz and harmonic probes separate it from compressors; nearest-profile similarity is not a useful identity score for this effect. |
| dynamics | `noisegate` | 0.7 | 7.9 dB | -4.5 dB | 3 controls; weak: none | ehx_hum_debugger (0.85) | Keep. It reduces idle noise by about 20 dB while responding to threshold, attack, and release. |
| dynamics | `tuner` | 10.2 | 1.2 dB | 2.8 dB | 2 controls; weak: none | ehx_hum_debugger (0.61) | Keep as a utility mute/tuner. Do not interpret its muted profile or similarity score as an audio-quality result; add a pitch/reference accuracy check if tuner analysis is in scope. |
| filter | `lowpass` | 0.0 | 2.2 dB | 7.6 dB | 3 controls; weak: none | autowah (0.80) | Keep. Its low CPU cost and expected cutoff/resonance behavior make it useful for broad tone shaping. |
| filter | `highpass` | 0.5 | 3.1 dB | 6.5 dB | 3 controls; weak: none | autowah (0.75) | Keep. Cutoff/resonance/mix controls respond at low CPU cost. |
| filter | `bandpass` | 0.4 | -0.4 dB | 6.6 dB | 3 controls; weak: none | autowah (0.74) | Keep. It is a distinct narrow voice with responsive center frequency and resonance; no quality issue appeared. |
| filter | `notch` | 0.4 | 3.6 dB | 9.2 dB | 3 controls; weak: none | ehx_qtron (0.73) | Keep. Frequency was swept at guitar-band centers so the response is judged where a moving notch is useful. |
| filter | `eq` | 0.7 | 3.8 dB | 6.8 dB | 3 controls; weak: none | bandpass (0.73) | Keep. Low/Mid/High controls work; its 0.97 similarity to Notch is a test-feature artifact, since a broad EQ is not a narrow movable cancellation notch. |
| filter | `autowah` | 3.5 | 1.3 dB | 4.9 dB | 5 controls; weak: none | lowpass (0.80) | Keep. Sensitivity and envelope controls respond; add an envelope-following transient profile before judging how vocal the default sweep is. |
| filter | `ehx_qtron` | 2.6 | 2.0 dB | 7.0 dB | 7 controls; weak: none | notch (0.73) | Retest with plucked/transient envelopes at several input levels. The steady broad profile is nearly dry at defaults and cannot determine whether the Q-Tron filter opens convincingly on a note. |

## Delay and reverb tails

The analyzer records early, middle, and late energy after the same short burst. Values are dBFS; late/early summarizes how quickly energy falls across those windows. For delays this is repeat persistence, not a reverb decay-time estimate.

| Effect | CPU Δ | Early | Middle | Late | Late / early |
|---|---:|---:|---:|---:|---:|
| `boss_dd3 (delay)` | 2.3 | -54.3 dBFS | -70.3 dBFS | -74.3 dBFS | -20.0 dB |
| `carbon_copy (delay)` | 5.2 | -54.3 dBFS | -64.5 dBFS | -74.1 dBFS | -19.9 dB |
| `hall_reverb (reverb)` | 9.1 | -57.5 dBFS | -66.3 dBFS | -68.7 dBFS | -11.2 dB |
| `room_reverb (reverb)` | 11.7 | -56.8 dBFS | -71.0 dBFS | -74.8 dBFS | -18.0 dB |
| `catalinbread_topanga (reverb)` | 12.8 | -41.1 dBFS | -58.6 dBFS | -65.3 dBFS | -24.2 dB |
| `ehx_deluxe_memory_man (delay)` | 8.1 | -54.4 dBFS | -66.9 dBFS | -69.7 dBFS | -15.3 dB |
| `rainger_fx_reverb_x (reverb)` | 13.5 | -47.1 dBFS | -62.3 dBFS | -70.6 dBFS | -23.4 dB |
| `ehx_holy_grail_nano (reverb)` | 15.8 | -52.8 dBFS | -60.5 dBFS | -68.0 dBFS | -15.1 dB |
| `boss_rv6 (reverb)` | 15.8 | -51.7 dBFS | -58.9 dBFS | -71.8 dBFS | -20.2 dB |
| `digitech_polara (reverb)` | 15.2 | -52.7 dBFS | -68.1 dBFS | -68.5 dBFS | -15.8 dB |
| `tc_hall_of_fame_2 (reverb)` | 15.2 | -59.0 dBFS | -70.5 dBFS | -74.2 dBFS | -15.3 dB |
| `eqd_afterneath (reverb)` | 9.0 | -69.2 dBFS | -78.4 dBFS | -71.7 dBFS | -2.5 dB |

## What the profiles say

- The medium-gain overdrives have some shared broad spectral shape: Tube Screamer and Klon are each other's nearest profiles at 0.69 similarity. Big Muff Pi is much farther from its nearest model (0.39). DS-1 and Metal Zone share a high-gain profile (0.64), while their controls serve different jobs: the MT-2 mid-frequency sweep is responsive and offers a more surgical voice. Treat these scores as prompts for matched-level listening, not proof of duplicate sound.
- The reverbs separate by envelope in the measured tails. Hall sustains most strongly among the standard ambience models (late/early −11.2 dB); Room falls by −18.0 dB. Topanga has the hottest early response (−41.1 dBFS) and then decays by 24.2 dB. Reverb X begins at −47.1 dBFS and decays by 23.4 dB, consistent with a punchy, gated tail. Afterneath's late window is 2.5 dB stronger than its early window, so listen for its tail swell and confirm it is intentional.
- Tremolo and phaser nearest-profile scores often rank other modulation models highly because broad static spectra do not describe motion. The dedicated sideband/control sweeps are stronger evidence: TR-2 and Demeter are each other's nearest at 0.97, but their wave and rate/depth controls move the signal as expected. Keep distinct models unless matched listening reveals an actual duplication.

## Findings and follow-up

1. The Fuzz Face and DS-1 soft input gates are applied. In the latest same-run idle comparison, noise is 5.43 dB and 5.18 dB above dry respectively. Earlier runs selected a different interface input channel, so their larger noise deltas cannot be used to quantify gate improvement. The DS-1 costs 13.57 CPU points in this profile.
2. The generic compressor, Dyna Comp, Keeley, CS-3, and Empress thresholds/response ranges were recalibrated and physically retested. The final focused sweeps report no weak controls; CS-3 Attack was tested with Sustain high enough to engage compression, and Empress detector controls with a raised test input.
3. 0 weak measured control responses remain after merging the retests. The focused MXR Analog Chorus High sweep now uses upper-band tones and confirms a 6.8 dB change at 11 kHz and 6.2 dB at 13 kHz. No knob currently shows a weak response in the measured range.
4. Strymon Lex remains the highest-cost model at 37.41 CPU points in this run. Optimize its rotor path only against the saved modulation and level responses so its distinctive motion is preserved.

No further DSP change is justified by the current evidence. Static profile neighbors are useful for finding overlap, not for judging playing feel or commercial-pedal fidelity. Reverb tail shape, drive harmonics, and modulation sidebands are measured, but a reference unit or level-matched recording is needed to make exact fidelity claims.

## Detailed source data

- [Physical measurement report](runs/20261213-191338/report.md)
- [Machine-readable measurements](runs/20261213-191338/report.json)
- [Control history run `20261213-165502`](runs/20261213-165502/report.md)
- [Control history run `20261213-182541`](runs/20261213-182541/report.md)
- [Audio and control-sweep pipeline README](README.md)
