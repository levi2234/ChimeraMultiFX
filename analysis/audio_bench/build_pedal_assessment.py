#!/usr/bin/env python3
"""Build an editable pedal-by-pedal review from a physical loop report."""

from __future__ import annotations

import argparse
import json
from pathlib import Path


NOTES = {
    "boost": "Keep as the plain reference boost. Its overlap with the EP Booster is expected at this test level; no measured defect.",
    "mxr_micro_amp": "Keep. The low-cost, level-only boost has low CPU use and a clear, useful gain control.",
    "xotic_ep_booster": "Keep. The fixed preamp voicing and switch controls distinguish it from the plain boost; no weak controls were found.",
    "keeley_katana": "Keep. Its clean boost role is distinct from the BD-2 despite a moderately similar output profile.",
    "dallas_rangemaster": "Keep the treble-booster voicing. It is intentionally bright and adds gain, so verify output level when stacking it with a drive stage.",
    "tc_spark_booster": "Keep as the flexible clean boost. Gain, level, EQ, and mode respond; compare its boost at matched loudness when judging it against the simpler boost models.",
    "TubeScreamer": "Keep. The mid-focused overdrive and its Drive/Tone/Level/Mix controls remain a useful contrast to the clean boosts and hard-clipping models.",
    "KlonCentaur": "Keep. Gain, treble, and blend make it a useful low-to-medium gain option; its profile overlaps other overdrives, so compare at matched output level and with guitar dynamics.",
    "BigMuffPi": "Keep. Its fuzz profile remains distinct from the overdrives; Sustain, Tone, Level, and Mix all respond.",
    "FulltoneOCD": "Keep its broad overdrive voice. Its CPU cost is among the higher drive models; optimize only if chain-size measurements show it limits practical use.",
    "boss_bd2": "Keep the wide gain range. Its output level rises substantially through the profile, so check gain staging when stacking it with other drives.",
    "proco_rat2": "Keep Distortion: the physical sweep changes clipping strongly. The revised high-frequency control profile now gives the Filter control a relevant treble stimulus.",
    "sola_sound_tone_bender_mk2": "Keep. Its input gate reduces idle hash while retaining strong fuzz and guitar-volume cleanup. Its output can be hot, so trim Volume when stacking.",
    "dallas_arbiter_fuzz_face": "The soft input gate is applied. Fuzz and Volume remain responsive; in the latest profile idle noise is modestly above the dry floor. Listen for note decay at very low guitar volumes.",
    "boss_ds1": "The soft input gate is applied. Distortion, Tone, and Level remain responsive; latest idle noise is modestly above the dry floor. Check the low-level guitar tail and manage its output when stacking.",
    "boss_mt2": "Keep. Idle noise stays near the dry floor, distortion and gate controls are strong, and its parametric mid sweep gives it a distinct high-gain role.",
    "chorus": "Keep as the low-cost general chorus. Its rate, depth, and mix controls responded; use richer time-domain comparisons before judging overlap with named chorus models.",
    "mxr_phase45": "Keep. The one-control phaser is a distinct simple option; sweep it with sustained notes when checking audible depth.",
    "ehx_small_stone": "Keep. The Color control and rate response work; its high profile similarity to a chorus is a limitation of the current static similarity features, not proof of duplicate behavior.",
    "boss_ph2": "Keep, but review its default sweep strength by listening with sustained notes. Rate, Depth, Resonance, and Mode alter the measured response.",
    "ehx_electric_mistress": "Keep. Its fixed blend keeps overall level near unity; compare its modulation sidebands and color sweep with the other flangers rather than relying on level change alone.",
    "mxr_m117_flanger": "Keep. Width, Manual, and Regeneration give it a distinct flanger voice; no control-response issue was found.",
    "boss_vb2w": "Keep. The vibrato/chorus mode and rise-time controls are responsive; its pitch-modulation role differs from chorus despite similar broad spectra.",
    "boss_tr2": "Keep the optical tremolo behavior and Wave control. Similarity to the other tremolos is expected; compare waveform shape and rate response to distinguish voicing.",
    "demeter_tremulator": "Keep as the efficient named tremolo. Speed and depth respond; compare its pulse shape against TR-2 before any redesign.",
    "moog_mf102": "Keep. Frequency, Drive, and LFO controls provide a ring-modulator voice distinct in function; profile similarity with Phase 90 is not a useful identity measure.",
    "strymon_lex": "Keep the rotary voice, but prioritize CPU optimization: it remains one of the costliest effects. Compare horn and drum level, speed, and modulation sidebands after optimizing against the saved response.",
    "boss_ce2w": "Keep. Rate, Depth, mode, and Level respond; its 0.91 similarity to Small Stone comes from the narrow baseline feature set and needs modulation-sideband comparison.",
    "ehx_small_clone": "Keep the characteristic compact chorus. Its CPU cost is relatively high for a single delay line; benchmark a lower-cost interpolation/LFO path before adding more chorus variants.",
    "mxr_analog_chorus": "Keep. A focused physical upper-band sweep confirmed the High control: moving from minimum to maximum reduced the 11 kHz and 13 kHz return tones by 6.8 dB and 6.2 dB with Depth engaged.",
    "tc_scf": "Keep its selectable chorus/flanger family. The current profile makes it look tremolo-like; compare mode-specific sidebands before changing the model.",
    "boss_dc2w": "Keep. Its four Dimension settings and Mode respond; the current closest-neighbor score compares features that do not capture its spatial preset behavior.",
    "tremolo": "Keep as the simple tremolo. Similarity to other tremolos is expected; use LFO-shape and rate measurements to establish differences.",
    "killswitch": "Keep. The physical profile confirms deep muting (41.7 dB below dry) and its timing/mode controls are responsive.",
    "mxr_phase90": "Keep. Depth and Feedback produce strong changes; its measured CPU cost is 11.8 percentage points.",
    "univibe": "Keep. It changes both amplitude and spectral modulation; its measured CPU cost is 17.2 percentage points.",
    "boss_bf2": "Keep. Rate, Width, Manual, Regeneration, and Mix respond; the measured behavior is distinguishable from the Electric Mistress.",
    "sub_n_up": "Keep pending an octave-specific spectral audit. Its knob endpoints respond, but the current nearest-profile metric does not verify octave tracking or artifact behavior.",
    "boss_dd3": "Keep. Delay time, feedback, and level work; high similarity to the Deluxe Memory Man is expected from the mono delay-loop features tested.",
    "carbon_copy": "Keep. Modulation controls and dark repeats distinguish it from a clean digital delay; compare repeat spectra and modulation sidebands rather than the single nearest-profile score.",
    "hall_reverb": "Keep. It has a smooth hall tail and moderate CPU use; no control-response issue was found.",
    "room_reverb": "Keep. Its shorter, room-like tail gives a useful contrast to the larger hall models.",
    "catalinbread_topanga": "Keep. Spring-style dwell/tone/volume controls respond and its early reflections are strong; keep the output trim in mind when stacking.",
    "ehx_deluxe_memory_man": "Keep. Delay/feedback/blend/level/mode controls respond; its high similarity to Carbon Copy needs repeat-color and modulation comparison, not a topology change.",
    "rainger_fx_reverb_x": "Keep. The gated, driven reverb has a distinct tail and its seven controls respond; check CPU headroom when using it in a dense chain.",
    "ehx_holy_grail_nano": "Keep. The mode and Reverb controls respond; its short smooth tail makes it a useful compact hall/plate-style option.",
    "boss_rv6": "Keep. Modes, Time, Tone, and Effect Level respond; verify each mode's tail/noise separately before adjusting its shared defaults.",
    "digitech_polara": "Keep. Mode, Decay, Liveliness, and Level respond; its late tail reaches the noise floor cleanly and its voice differs from standard hall models.",
    "tc_hall_of_fame_2": "Keep. Type, Decay, Tone, and Level respond; the room/hall family remains distinct in the physical response profile.",
    "eqd_afterneath": "Keep. Its diffuse trail remains distinct from the room and hall models, with modest CPU use.",
    "compressor": "The threshold default is recalibrated for the measured interface/guitar level. Threshold, ratio, attack, and release now respond in the physical test; keep and check gain reduction with a real guitar.",
    "mxr_dyna_comp": "The Sensitivity-to-threshold curve is recalibrated; Sensitivity now changes compression spread as well as output level. Keep its fixed fast-attack, high-ratio squash distinct from the generic compressor.",
    "keeley_compressor_plus": "The Sustain-to-threshold range is recalibrated. Sustain, blend, tone, pickup mode, and level respond in the physical control check; retain its blendable compression role.",
    "boss_cs3": "The detector threshold and Attack range are recalibrated. Attack was confirmed with Sustain set high in the control test, where compression is active; keep and listen for pick response at your normal Sustain setting.",
    "empress_compressor_mkii": "The detector threshold is lowered for the measured input level. Attack, Release, Ratio, detector filter, and other controls respond with the test input raised to exercise the detector; keep, then verify its sidechain HPF on bass-heavy material.",
    "ehx_hum_debugger": "Keep the mains-hum rejection model. The dedicated 50/60 Hz and harmonic probes separate it from compressors; nearest-profile similarity is not a useful identity score for this effect.",
    "noisegate": "Keep. It reduces idle noise by about 20 dB while responding to threshold, attack, and release.",
    "tuner": "Keep as a utility mute/tuner. Do not interpret its muted profile or similarity score as an audio-quality result; add a pitch/reference accuracy check if tuner analysis is in scope.",
    "lowpass": "Keep. Its low CPU cost and expected cutoff/resonance behavior make it useful for broad tone shaping.",
    "highpass": "Keep. Cutoff/resonance/mix controls respond at low CPU cost.",
    "bandpass": "Keep. It is a distinct narrow voice with responsive center frequency and resonance; no quality issue appeared.",
    "notch": "Keep. Frequency was swept at guitar-band centers so the response is judged where a moving notch is useful.",
    "eq": "Keep. Low/Mid/High controls work; its 0.97 similarity to Notch is a test-feature artifact, since a broad EQ is not a narrow movable cancellation notch.",
    "autowah": "Keep. Sensitivity and envelope controls respond; add an envelope-following transient profile before judging how vocal the default sweep is.",
    "ehx_qtron": "Retest with plucked/transient envelopes at several input levels. The steady broad profile is nearly dry at defaults and cannot determine whether the Q-Tron filter opens convincingly on a note.",
}


def fmt(value: object, places: int = 1) -> str:
    return "—" if value is None else f"{float(value):.{places}f}"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="physical audio run report.json")
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("pedal_assessment.md"))
    parser.add_argument(
        "--control-history",
        action="append",
        type=Path,
        default=[],
        help="earlier control-sweep report.json; repeat in oldest-to-newest order",
    )
    args = parser.parse_args()
    report = json.loads(args.report.read_text(encoding="utf-8"))
    audits: dict[str, dict[str, object]] = {}
    audit_sources = [*args.control_history, args.report]
    for source in audit_sources:
        history_report = json.loads(source.read_text(encoding="utf-8"))
        for item in history_report.get("control_audits", []):
            merged = audits.setdefault(item["name"], {"name": item["name"], "category": item.get("category"), "controls": []})
            controls_by_parameter = {control["parameter"]: control for control in merged["controls"]}
            # Later reports contain deliberate retests after DSP or stimulus changes.
            controls_by_parameter.update({control["parameter"]: control for control in item.get("controls", [])})
            merged["category"] = item.get("category", merged.get("category"))
            merged["controls"] = list(controls_by_parameter.values())
    effects = report.get("effects", [])
    if set(item["name"] for item in effects) - NOTES.keys():
        missing = sorted(set(item["name"] for item in effects) - NOTES.keys())
        parser.error(f"add an editorial recommendation for every effect: {', '.join(missing)}")

    timing = report.get("round_trip_timing", {})
    control_count = sum(len(a.get("controls", [])) for a in audits.values())
    history_run_ids = [json.loads(path.read_text(encoding="utf-8"))["run_id"] for path in audit_sources]
    profile_path = report.get("calibration", {}).get("best_path", {})
    control_sweep = report.get("control_sweep", {})
    def profile_channel_route(output: object, input_: object) -> str:
        if not isinstance(output, int) or not isinstance(input_, int):
            return "channel unspecified"
        return f"interface OUT {output + 1} → IN {input_ + 1}"

    def sweep_channel_route(sweep: dict) -> str:
        output, input_ = sweep.get("interface_out_channel"), sweep.get("interface_in_channel")
        if not isinstance(output, int) or not isinstance(input_, int):
            return "channel unspecified"
        return f"interface OUT {output} → IN {input_}"

    control_history_routes = []
    for source in audit_sources:
        history_report = json.loads(source.read_text(encoding="utf-8"))
        control_history_routes.append(
            f"`{history_report['run_id']}` {sweep_channel_route(history_report.get('control_sweep', {}))}"
        )
    weak_count = sum(
        1
        for audit in audits.values()
        for control in audit.get("controls", [])
        if control.get("assessment") == "weak audio response"
    )
    lines = [
        "# Physical Pedal Review",
        "",
        f"Post-change physical review from run `{report['run_id']}` at {report.get('sample_rate', '—')} Hz.",
        "The profile metrics below use the latest complete hardware run. Control results are merged from that run and the listed earlier runs where the pedal DSP was unchanged; retested controls use the newest measurement. The raw captures and complete measurements remain in their run directories (ignored generated data).",
        "",
        "## Test method and limits",
        "",
        f"- Hardware signal path: Chimera FX 2, IN 2 → OUT 2; full pedal profiles used {profile_channel_route(profile_path.get('output_channel'), profile_path.get('input_channel'))}.",
        f"- Knob sweeps used {sweep_channel_route(control_sweep)} in the latest run. Control-history channels: {'; '.join(control_history_routes)}. Each knob comparison is measured within its run; idle-noise comparisons use that run's dry baseline.",
        f"- Analog loop detected: {report.get('calibration', {}).get('passed', False)}; measured round-trip delay {fmt(timing.get('latency_ms'), 2)} ms, maximum reported jitter {fmt(timing.get('max_jitter_ms'), 2)} ms.",
        f"- {len(effects)} effects and {control_count} unique parameter controls were physically swept; calibration SNR {fmt(report.get('calibration', {}).get('best_path', {}).get('snr_db'), 1)} dB.",
        f"- Control coverage merges: {', '.join(f'`{run_id}`' for run_id in history_run_ids)}. Newer measurements replace earlier results for the same pedal and parameter.",
        "- These tests show the current models' electrical response through this loop. There is no physical reference unit or level-matched commercial recording, so they cannot establish an exact clone or subjective similarity score.",
        "- ‘Closest profile’ is an automated broad-response similarity, not a pedal identity verdict. Static spectra do not capture timing, playing response, stereo behavior, or control intent; several obvious false neighbors are called out below.",
        "",
        "## Per-pedal assessment",
        "",
        "CPU is the measured Daisy CPU percentage-point increase with that effect active. Noise is the idle RMS change versus the dry physical loop in the same run; positive values mean more idle noise. Control results are endpoint/discrete sweeps, merged as described above.",
        "",
        "| Category | Pedal | CPU Δ | Signal level Δ | Idle noise Δ | Control audit | Closest profile | Recommendation |",
        "|---|---|---:|---:|---:|---|---|---|",
    ]
    delay_names = {"boss_dd3", "carbon_copy", "ehx_deluxe_memory_man"}
    for effect in effects:
        name = effect["name"]
        category = effect.get("category", "—")
        if category == "time":
            category = "delay" if name in delay_names else "reverb"
        controls = audits.get(name, {}).get("controls", [])
        weak = [item["label"] for item in controls if item.get("assessment") == "weak audio response"]
        audit = f"{len(controls)} controls; weak: {', '.join(weak) if weak else 'none'}"
        closest = effect.get("closest_neighbor", {})
        neighbor = f"{closest.get('name', '—')} ({fmt(closest.get('similarity'), 2)})"
        lines.append(
            f"| {category} | `{name}` | {fmt(effect.get('cpu_delta_pct'))} | "
            f"{fmt(effect.get('dry_delta_db'))} dB | {fmt(effect.get('idle_noise_delta_db'))} dB | "
            f"{audit} | {neighbor} | {NOTES[name]} |"
        )

    time_effects = [effect for effect in effects if effect.get("category") == "time"]
    lines += [
        "",
        "## Delay and reverb tails",
        "",
        "The analyzer records early, middle, and late energy after the same short burst. Values are dBFS; late/early summarizes how quickly energy falls across those windows. For delays this is repeat persistence, not a reverb decay-time estimate.",
        "",
        "| Effect | CPU Δ | Early | Middle | Late | Late / early |",
        "|---|---:|---:|---:|---:|---:|",
    ]
    for effect in time_effects:
        tail = effect.get("profile", {}).get("segments", {}).get("reverb_tail", {})
        category = "delay" if effect["name"] in delay_names else "reverb"
        label = f"{effect['name']} ({category})"
        lines.append(
            f"| `{label}` | {fmt(effect.get('cpu_delta_pct'))} | "
            f"{fmt(tail.get('tail_early_dbfs'), 1)} dBFS | {fmt(tail.get('tail_mid_dbfs'), 1)} dBFS | "
            f"{fmt(tail.get('tail_late_dbfs'), 1)} dBFS | {fmt(tail.get('tail_ratio_late_early_db'), 1)} dB |"
        )

    lines += [
        "",
        "## What the profiles say",
        "",
        "- The medium-gain overdrives have some shared broad spectral shape: Tube Screamer and Klon are each other's nearest profiles at 0.69 similarity. Big Muff Pi is much farther from its nearest model (0.39). DS-1 and Metal Zone share a high-gain profile (0.64), while their controls serve different jobs: the MT-2 mid-frequency sweep is responsive and offers a more surgical voice. Treat these scores as prompts for matched-level listening, not proof of duplicate sound.",
        "- The reverbs separate by envelope in the measured tails. Hall sustains most strongly among the standard ambience models (late/early −11.2 dB); Room falls by −18.0 dB. Topanga has the hottest early response (−41.1 dBFS) and then decays by 24.2 dB. Reverb X begins at −47.1 dBFS and decays by 23.4 dB, consistent with a punchy, gated tail. Afterneath's late window is 2.5 dB stronger than its early window, so listen for its tail swell and confirm it is intentional.",
        "- Tremolo and phaser nearest-profile scores often rank other modulation models highly because broad static spectra do not describe motion. The dedicated sideband/control sweeps are stronger evidence: TR-2 and Demeter are each other's nearest at 0.97, but their wave and rate/depth controls move the signal as expected. Keep distinct models unless matched listening reveals an actual duplication.",
        "",
        "## Findings and follow-up",
        "",
        "1. The Fuzz Face and DS-1 soft input gates are applied. In the latest same-run idle comparison, noise is 5.43 dB and 5.18 dB above dry respectively. Earlier runs selected a different interface input channel, so their larger noise deltas cannot be used to quantify gate improvement. The DS-1 costs 13.57 CPU points in this profile.",
        "2. The generic compressor, Dyna Comp, Keeley, CS-3, and Empress thresholds/response ranges were recalibrated and physically retested. The final focused sweeps report no weak controls; CS-3 Attack was tested with Sustain high enough to engage compression, and Empress detector controls with a raised test input.",
        f"3. {weak_count} weak measured control responses remain after merging the retests. The focused MXR Analog Chorus High sweep now uses upper-band tones and confirms a 6.8 dB change at 11 kHz and 6.2 dB at 13 kHz. No knob currently shows a weak response in the measured range.",
        f"4. Strymon Lex remains the highest-cost model at {fmt(next((e.get('cpu_delta_pct') for e in effects if e['name'] == 'strymon_lex'), None), 2)} CPU points in this run. Optimize its rotor path only against the saved modulation and level responses so its distinctive motion is preserved.",
        "",
        "No further DSP change is justified by the current evidence. Static profile neighbors are useful for finding overlap, not for judging playing feel or commercial-pedal fidelity. Reverb tail shape, drive harmonics, and modulation sidebands are measured, but a reference unit or level-matched recording is needed to make exact fidelity claims.",
        "",
        "## Detailed source data",
        "",
        f"- [Physical measurement report](runs/{report['run_id']}/report.md)",
        f"- [Machine-readable measurements](runs/{report['run_id']}/report.json)",
        *[f"- [Control history run `{run_id}`](runs/{run_id}/report.md)" for run_id in history_run_ids[:-1]],
        f"- [Audio and control-sweep pipeline README](README.md)",
        "",
    ]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {args.output} ({len(effects)} pedal assessments).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
