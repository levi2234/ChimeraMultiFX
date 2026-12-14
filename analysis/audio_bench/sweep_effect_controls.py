#!/usr/bin/env python3
"""Sweep each registered pedal's real Daisy parameters over the analog loop."""

from __future__ import annotations

import argparse
from datetime import datetime
import json
import math
from pathlib import Path
import re
import sys
import time

import numpy as np
import soundfile as sf

import run_effect_analysis as bench


def control_profile(
    category: str,
    name: str,
    peak_limit: float,
    focus_parameter: str = "",
    parameter_definition: dict | None = None,
) -> tuple[np.ndarray, list[dict]]:
    fs = bench.FS
    chunks: list[np.ndarray] = []
    markers: list[dict] = []

    def add(kind: str, data: np.ndarray, **meta) -> None:
        start = sum(len(chunk) for chunk in chunks)
        chunks.append(data)
        markers.append({"kind": kind, "start": start, "length": len(data), **meta})
        chunks.append(bench.silence(fs, 0.07))

    def noise(seconds: float, peak: float, seed: int) -> np.ndarray:
        rng = np.random.default_rng(seed)
        data = rng.standard_normal(round(fs * seconds)) * peak
        return np.asarray(np.clip(data, -peak * 3.0, peak * 3.0), dtype=np.float32)

    add("idle_noise", bench.silence(fs, 0.28))
    if category == "distortion":
        add("quiet", bench.tone(fs, .26, 220, .004), hz=220.0)
        for hz in (82.4, 110.0, 220.0, 440.0, 880.0, 1760.0, 3520.0, 7040.0):
            add("sine", bench.tone(fs, .22, hz, .014), hz=hz)
        add("loud_sine", bench.tone(fs, .26, 220, .036), hz=220.0)
        add("noise", noise(.55, .006, 0xD157))
        add("chord", bench.make_multitone(fs, .38, (110, 146.8, 196, 246.9, 329.6), .009))
    elif category == "time":
        add("sine", bench.tone(fs, .28, 220, .014), hz=220.0)
        add("sine", bench.tone(fs, .28, 440, .014), hz=440.0)
        add("noise", noise(.45, .007, 0x7E11))
        burst_samples = round(.14 * fs)
        burst = np.concatenate([bench.tone(fs, .14, 220, .025), bench.silence(fs, 2.45)])
        add("reverb_tail", burst, hz=220.0, burst_samples=burst_samples)
    elif category == "modulation":
        if name == "mxr_analog_chorus" and focus_parameter == "high":
            # High is the wet-path low-pass control. Put most probe energy
            # around and above its 2.2–14 kHz cutoff range, while staying below
            # the conservative DAC ceiling, so the dry half cannot mask it.
            for hz, peak in ((1760.0, .020), (3520.0, .030), (7040.0, .035), (11000.0, .035), (13000.0, .035)):
                add("sine", bench.tone(fs, .28, hz, min(peak, peak_limit * .7)), hz=hz)
        else:
            for hz in (110.0, 220.0, 440.0, 880.0, 1760.0, 3520.0, 7040.0):
                add("sine", bench.tone(fs, .24, hz, .013), hz=hz)
        add("mod_sweep_tone", bench.tone(fs, 2.6, 220.0, .016), hz=220.0)
        add("chord", bench.make_multitone(fs, .36, (110, 146.8, 196, 246.9, 329.6), .008))
    elif category == "dynamics":
        for hz in (50.0, 60.0, 100.0, 120.0, 150.0, 180.0):
            add("sine", bench.tone(fs, .24, hz, .014), hz=hz)
        # Dynamics pedals with tone/tilt controls need an audible high-frequency
        # stimulus; mains-band and low guitar fundamentals cannot exercise a shelf.
        for hz in (220.0, 440.0, 880.0, 1760.0, 3520.0, 7040.0):
            add("sine", bench.tone(fs, .24, hz, .014), hz=hz)
        if name == "ehx_hum_debugger":
            for hz in (200.0, 240.0, 250.0, 300.0, 360.0, 400.0):
                add("sine", bench.tone(fs, .24, hz, .014), hz=hz)
        add("quiet", bench.tone(fs, .34, 220, .008), hz=220.0)
        add("loud", bench.tone(fs, .36, 220, .042), hz=220.0)
        recovery_seconds = .5
        recovery_windows = None
        attack_seconds = .55
        attack_windows = None
        definition = parameter_definition or {}
        maximum = float(definition.get("max", 0.0) or 0.0)
        if focus_parameter == "release":
            maximum_seconds = maximum if name == "compressor" else maximum * .001
            recovery_seconds = max(.65, maximum_seconds * 1.25 + .2)
            recovery_windows = {
                "early": (.025, .10),
                "late": (max(.30, maximum_seconds * .75), max(.45, maximum_seconds * 1.10)),
            }
        if focus_parameter == "attack":
            maximum_seconds = maximum if name == "compressor" else maximum * .001
            attack_seconds = max(.65, maximum_seconds * 1.25 + .2)
            attack_windows = {
                "early": (.005, .045),
                "steady": (max(.20, maximum_seconds * .75), max(.40, maximum_seconds * 1.10)),
            }
        if recovery_windows and recovery_seconds <= recovery_windows["late"][1]:
            recovery_seconds = recovery_windows["late"][1] + .1
        if attack_windows and attack_seconds <= attack_windows["steady"][1]:
            attack_seconds = attack_windows["steady"][1] + .1
        add("recovery", bench.tone(fs, recovery_seconds, 220, .008), hz=220.0, recovery_windows=recovery_windows)
        add("attack_step", ramped_tone(fs, attack_seconds, 220, .042), hz=220.0, attack_windows=attack_windows)
        add("noise", noise(.48, .006, 0xD1A0))
        if name == "ehx_hum_debugger":
            add("sine", bench.tone(fs, .28, 50, .025), hz=50.0)
            add("sine", bench.tone(fs, .28, 60, .025), hz=60.0)
    elif category == "filter":
        add("noise", noise(.65, .008, 0xF117))
        frequencies = (100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0) if name == "notch" else (
            50.0, 60.0, 82.4, 100.0, 220.0, 440.0, 880.0, 1600.0, 3520.0, 6400.0
        )
        for hz in frequencies:
            add("sine", bench.tone(fs, .24, hz, .014), hz=hz)
        add("quiet", bench.tone(fs, .24, 220, .006), hz=220.0)
        add("loud_sine", bench.tone(fs, .24, 220, .036), hz=220.0)
    else:
        for hz in (110.0, 220.0, 440.0, 880.0):
            add("sine", bench.tone(fs, .3, hz, .014), hz=hz)

    waveform = np.concatenate(chunks)
    actual = float(np.max(np.abs(waveform)))
    if actual > peak_limit + 1e-7:
        raise bench.BenchError(f"Control stimulus peak {actual:.4f} exceeds {peak_limit:.4f}.")
    return waveform, markers


def ramped_tone(fs: int, seconds: float, hz: float, peak: float) -> np.ndarray:
    x = bench.tone(fs, seconds, hz, peak)
    ramp = max(1, round(.008 * fs))
    x[:ramp] *= np.linspace(0.0, 1.0, ramp, dtype=np.float32)
    x[-ramp:] *= np.linspace(1.0, 0.0, ramp, dtype=np.float32)
    return x


def discrete_values(parameter: dict, effect_name: str = "") -> list[tuple[float, str]]:
    try:
        low, high = float(parameter.get("min", 0.0)), float(parameter.get("max", 1.0))
    except (TypeError, ValueError):
        return []
    if high <= low:
        return []
    if effect_name == "notch" and str(parameter.get("key", "")) == "frequency":
        return [(value, f"{value:g} Hz") for value in (100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0)]
    kind = str(parameter.get("type", "float")).casefold()
    options = parameter.get("options") or []
    if kind in ("enum", "switch", "toggle", "bool", "boolean"):
        if options:
            count = min(len(options), 12)
            return [(low + index, str(options[index])) for index in range(count) if low + index <= high]
        return [(low, "min"), (high, "max")]
    return [(low, "min"), (high, "max")]


def role_for(category: str, effect_name: str, parameter: str, definition: dict) -> str:
    key = (parameter + " " + str(definition.get("label", ""))).casefold().replace("_", " ")
    if effect_name == "tuner" and "reference" in key:
        return "analysis reference (should not change audio)"
    if category == "dynamics" and any(x in key for x in ("threshold", "ratio", "attack", "release", "sensitivity", "sustain", "sidechain")):
        return "dynamics/envelope"
    if any(x in key for x in ("mode", "type", "algorithm", "wave")):
        return "mode/voicing"
    if category == "modulation" and any(x in key for x in ("rate", "speed", "depth", "width", "manual", "lfo", "intensity", "resonance", "color", "colour", "horn", "distance", "rotor", "range")):
        return "modulation/sweep"
    if any(x in key for x in ("mix", "blend", "wet")):
        return "dry/wet balance"
    if any(x in key for x in ("volume", "level", "output", "makeup")):
        return "output level"
    if any(x in key for x in ("tone", "filter", "treble", "bass", "high", "low", "damp", "colour", "color")):
        return "tone/EQ"
    if category == "distortion" and any(x in key for x in ("drive", "distortion", "fuzz", "sustain", "attack")):
        return "drive/clipping"
    if category == "time" and any(x in key for x in ("time", "decay", "size", "feedback", "regen", "length", "delay", "dwell", "diffuse", "reflect")):
        return "delay/reverb envelope"
    if category == "filter" and any(x in key for x in ("cutoff", "frequency", "peak", "range", "sensitivity", "resonance")):
        return "filter/envelope"
    return "general control"


def pair_metrics(low: dict, high: dict) -> dict:
    def event_gains(profile: dict) -> dict[tuple[str, int], float]:
        return {
            (str(item["kind"]), int(round(item["hz"]))): bench.dbfs(float(item["amplitude"]))
            for item in profile.get("tone_gains", [])
        }

    left, right = event_gains(low), event_gains(high)
    common = sorted(set(left) & set(right))
    delta = np.asarray([right[key] - left[key] for key in common], dtype=np.float64)
    shape = delta - float(np.mean(delta)) if delta.size else delta
    low_harm = {(x["kind"], int(round(x["hz"]))): x.get("harmonics_relative_db", []) for x in low.get("harmonic_profiles", [])}
    high_harm = {(x["kind"], int(round(x["hz"]))): x.get("harmonics_relative_db", []) for x in high.get("harmonic_profiles", [])}
    harmonic_differences = []
    for key in set(low_harm) & set(high_harm):
        a, b = low_harm[key], high_harm[key]
        harmonic_differences.extend(abs(float(x) - float(y)) for x, y in zip(a, b))
    tail_low = low.get("segments", {}).get("reverb_tail", {})
    tail_high = high.get("segments", {}).get("reverb_tail", {})
    band_low = low.get("segments", {}).get("noise", {}).get("band_energy_relative_db", {})
    band_high = high.get("segments", {}).get("noise", {}).get("band_energy_relative_db", {})
    bands_common = set(band_low) & set(band_high)
    metrics = {
        "mean_tone_level_delta_db": round(float(np.mean(delta)), 2) if delta.size else None,
        "tone_shape_change_db": round(float(np.sqrt(np.mean(np.square(shape)))), 2) if shape.size else None,
        "harmonic_shape_change_db": round(float(np.mean(harmonic_differences)), 2) if harmonic_differences else None,
        "noise_spectrum_change_db": round(float(np.sqrt(np.mean([(float(band_high[k]) - float(band_low[k])) ** 2 for k in bands_common]))), 2) if bands_common else None,
        "modulation_sideband_change_db": round(float(high["modulation_sideband_db"] - low["modulation_sideband_db"]), 2)
            if low.get("modulation_sideband_db") is not None and high.get("modulation_sideband_db") is not None else None,
        "tail_early_change_db": round(float(tail_high["tail_early_dbfs"] - tail_low["tail_early_dbfs"]), 2)
            if "tail_early_dbfs" in tail_low and "tail_early_dbfs" in tail_high else None,
        "tail_mid_change_db": round(float(tail_high["tail_mid_dbfs"] - tail_low["tail_mid_dbfs"]), 2)
            if "tail_mid_dbfs" in tail_low and "tail_mid_dbfs" in tail_high else None,
        "tail_late_change_db": round(float(tail_high["tail_late_dbfs"] - tail_low["tail_late_dbfs"]), 2)
            if "tail_late_dbfs" in tail_low and "tail_late_dbfs" in tail_high else None,
        "profile_rms_change_db": round(float(high.get("profile_rms_dbfs", 0.0) - low.get("profile_rms_dbfs", 0.0)), 2),
        "high_level_thd_change_pp": None,
        "compression_spread_change_db": None,
        "attack_transient_change_db": None,
        "recovery_rise_change_db": None,
    }
    def amplitude(profile: dict, kind: str) -> float | None:
        segment = profile.get("segments", {}).get(kind, {})
        value = segment.get("fundamental_dbfs")
        return float(value) if isinstance(value, (float, int)) else None

    low_quiet, low_loud = amplitude(low, "quiet_220"), amplitude(low, "loud_220")
    high_quiet, high_loud = amplitude(high, "quiet_220"), amplitude(high, "loud_220")
    if None not in (low_quiet, low_loud, high_quiet, high_loud):
        metrics["compression_spread_change_db"] = round((high_loud - high_quiet) - (low_loud - low_quiet), 2)
    low_attack = low.get("segments", {}).get("attack_step_220", {}).get("attack_transient_db")
    high_attack = high.get("segments", {}).get("attack_step_220", {}).get("attack_transient_db")
    if isinstance(low_attack, (float, int)) and isinstance(high_attack, (float, int)):
        metrics["attack_transient_change_db"] = round(float(high_attack - low_attack), 2)
    low_recovery = low.get("segments", {}).get("recovery_220", {}).get("recovery_rise_db")
    high_recovery = high.get("segments", {}).get("recovery_220", {}).get("recovery_rise_db")
    if isinstance(low_recovery, (float, int)) and isinstance(high_recovery, (float, int)):
        metrics["recovery_rise_change_db"] = round(float(high_recovery - low_recovery), 2)
    if "loud_sine_220" in low.get("segments", {}) and "loud_sine_220" in high.get("segments", {}):
        metrics["high_level_thd_change_pp"] = round(
            float(high["segments"]["loud_sine_220"]["thd_pct"] - low["segments"]["loud_sine_220"]["thd_pct"]), 2
        )
    return metrics


def assess_response(role: str, metrics: dict, parameter: str = "") -> str:
    vals = {key: abs(value) for key, value in metrics.items() if isinstance(value, (float, int))}
    parameter = parameter.casefold().replace("_", " ")
    if role == "analysis reference (should not change audio)":
        return "audio response not expected; check by changing tuner indication"
    if role == "output level":
        score = max(
            abs(float(metrics.get("mean_tone_level_delta_db") or 0.0)),
            abs(float(metrics.get("profile_rms_change_db") or 0.0)),
        )
        return "responds" if score >= 2.0 else "weak audio response"
    if role == "tone/EQ":
        score = max(abs(float(metrics.get("tone_shape_change_db") or 0.0)), abs(float(metrics.get("noise_spectrum_change_db") or 0.0)), abs(float(metrics.get("mean_tone_level_delta_db") or 0.0)))
        return "responds" if score >= 2.0 else "weak audio response"
    if role == "delay/reverb envelope":
        score = max(abs(float(metrics.get(key) or 0.0)) for key in ("tail_early_change_db", "tail_mid_change_db", "tail_late_change_db", "tone_shape_change_db", "harmonic_shape_change_db", "mean_tone_level_delta_db"))
        return "responds" if score >= 3.0 else "weak audio response"
    if role == "modulation/sweep":
        score = max(abs(float(metrics.get("modulation_sideband_change_db") or 0.0)), abs(float(metrics.get("tone_shape_change_db") or 0.0)), abs(float(metrics.get("harmonic_shape_change_db") or 0.0)))
        return "responds" if score >= 2.0 else "weak audio response"
    if role == "dynamics/envelope":
        if "attack" in parameter:
            score = max(
                abs(float(metrics.get("attack_transient_change_db") or 0.0)),
                abs(float(metrics.get("compression_spread_change_db") or 0.0)),
                abs(float(metrics.get("profile_rms_change_db") or 0.0)),
            )
            return "responds" if score >= 1.0 else "weak audio response"
        elif "release" in parameter:
            score = max(
                abs(float(metrics.get("recovery_rise_change_db") or 0.0)),
                abs(float(metrics.get("profile_rms_change_db") or 0.0)),
            )
            return "responds" if score >= 0.5 else "weak audio response"
        elif any(word in parameter for word in ("ratio", "threshold", "sensitivity", "sustain", "sidechain")):
            score = max(
                abs(float(metrics.get("compression_spread_change_db") or 0.0)),
                abs(float(metrics.get("profile_rms_change_db") or 0.0)),
                abs(float(metrics.get("recovery_rise_change_db") or 0.0)),
            )
            return "responds" if score >= 1.0 else "weak audio response"
        else:
            score = max(abs(float(metrics.get("profile_rms_change_db") or 0.0)), abs(float(metrics.get("high_level_thd_change_pp") or 0.0)), abs(float(metrics.get("compression_spread_change_db") or 0.0)), abs(float(metrics.get("attack_transient_change_db") or 0.0)), abs(float(metrics.get("recovery_rise_change_db") or 0.0)))
        return "responds" if score >= 1.5 else "weak audio response"
    if role == "filter/envelope":
        score = max(abs(float(metrics.get("tone_shape_change_db") or 0.0)), abs(float(metrics.get("noise_spectrum_change_db") or 0.0)), abs(float(metrics.get("profile_rms_change_db") or 0.0)))
        return "responds" if score >= 2.0 else "weak audio response"
    score = max(vals.values(), default=0.0)
    return "responds" if score >= 2.0 else "weak audio response"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="report.json from the physical effect profile run")
    parser.add_argument("--bridge-url", default=bench.DEFAULT_BRIDGE)
    parser.add_argument("--input-name", default="USB Audio CODEC")
    parser.add_argument("--output-name", default="USB Audio CODEC")
    parser.add_argument("--host-api", default="MME")
    parser.add_argument("--max-output", type=float, default=bench.MAX_DAC_PEAK)
    parser.add_argument("--timeout", type=float, default=20.0, help="ESP32-to-Daisy command timeout in seconds")
    parser.add_argument("--save-audio", action="store_true", help="Keep a WAV for every parameter value (can use substantial disk space)")
    parser.add_argument("--effects", help="Comma-separated model names; defaults to every effect in the report")
    parser.add_argument("--parameters", help="Comma-separated parameter keys to test on the selected effects")
    args = parser.parse_args()
    report_path = args.report.resolve()
    if not report_path.is_file():
        parser.error(f"report not found: {report_path}")
    if not 0.01 <= args.max_output <= 0.08:
        parser.error("--max-output must be between 0.01 and 0.08")

    report = json.loads(report_path.read_text(encoding="utf-8"))
    run_dir = report_path.parent
    bridge = bench.Bridge(args.bridge_url, args.timeout)
    audio = None
    lane_index = int(report.get("lane_index", 1))
    target_names = {name.strip() for name in args.effects.split(",")} if args.effects else None
    target_parameters = {name.strip() for name in args.parameters.split(",")} if args.parameters else None
    try:
        info = bridge.json_command("info")
        if int(info.get("sample_rate", 0)) != bench.FS:
            raise bench.BenchError(f"Daisy is at {info.get('sample_rate')} Hz, expected {bench.FS} Hz.")
        lane_states = [bridge.json_command(f"status lane {i}") for i in range(int(info["max_lanes"]))]
        lane = lane_states[lane_index]
        if lane.get("effects") or lane.get("input") != "in2" or lane.get("output") != "out2":
            raise bench.BenchError(f"FX {lane_index + 1} must be empty and routed IN 2 -> OUT 2 before control sweeps.")
        if lane_index % 2 == 1 and lane_states[lane_index - 1].get("split_slot", -1) >= 0:
            raise bench.BenchError(f"FX {lane_index + 1} is paired in an active split.")
        input_id = bench.find_device(args.input_name, "input", args.host_api)
        output_id = bench.find_device(args.output_name, "output", args.host_api)
        audio = bench.AudioLoop(input_id, output_id, args.max_output, args.save_audio)
        calibration = bench.run_calibration(audio, run_dir, args.save_audio)
        if not calibration["passed"]:
            raise bench.BenchError("Physical analog loop did not pass calibration; control tests were not run.")
        round_trip_timing = bench.measure_loop_latency(audio)
        report.pop("control_sweep_error", None)
        report.pop("control_sweep_interrupted", None)
        report["control_sweep"] = {
            "started_at": datetime.now().isoformat(timespec="seconds"),
            "hardware_route": "Chimera FX2 IN 2 -> OUT 2",
            "interface_out_channel": audio.output_channel + 1,
            "interface_in_channel": audio.input_channel + 1,
            "calibration_snr_db": calibration["best_path"]["snr_db"],
            "sample_rate": bench.FS,
            "round_trip_timing": round_trip_timing,
        }
        existing = {item["name"]: item for item in report.get("control_audits", [])}
        selected = [item for item in report.get("effects", []) if target_names is None or item["name"] in target_names]
        for index, effect in enumerate(selected, 1):
            name, category = effect["name"], effect["category"]
            definitions = effect.get("metadata", {}).get("params", {})
            audit = {"name": name, "category": category, "controls": []}
            print(f"[{index}/{len(selected)}] {name}: {len(definitions)} parameters", flush=True)
            for parameter, definition in definitions.items():
                if target_parameters is not None and parameter not in target_parameters:
                    continue
                parameter_definition = {**definition, "key": parameter}
                values = discrete_values(parameter_definition, name)
                if not values:
                    continue
                label = str(definition.get("label") or parameter)
                role = role_for(category, name, parameter, definition)
                test_overrides = {}
                if name == "boss_cs3" and parameter == "attack":
                    # Attack is only meaningful when the compressor is reducing gain.
                    test_overrides["sustain"] = 1.0
                elif name == "empress_compressor_mkii" and parameter in ("attack", "release", "ratio", "sidechain_filter"):
                    test_overrides["input"] = 1.5
                    if parameter == "sidechain_filter":
                        # Exaggerate detector changes enough to measure the
                        # selectable sidechain high-pass modes.
                        test_overrides["ratio"] = 2.0
                elif name == "mxr_analog_chorus" and parameter == "high":
                    # Keep a strong wet chorus signal present while the probe
                    # focuses on the wet-path treble cutoff.
                    test_overrides["depth"] = 1.0
                measurements = []
                profiles_by_value = []
                for value, position in values:
                    value_text = f"{value:.8g}"
                    bridge.command(f"clear {lane_index}")
                    bridge.command(f"add {lane_index} {name}")
                    try:
                        for override, override_value in test_overrides.items():
                            bridge.command(f"set {lane_index} 0 {override} {override_value:.8g}")
                        bridge.command(f"set {lane_index} 0 {parameter} {value_text}")
                        slot = bridge.json_command(f"status slot {lane_index} 0")
                        waveform, markers = control_profile(category, name, args.max_output, parameter, definition)
                        captured = audio.playback(waveform)
                        measured = bench.measure_profile(captured, markers, audio.input_channel, audio.loop_latency_samples)
                        measurements.append({
                            "value": value,
                            "position": position,
                            "observed_parameters": slot.get("params", {}),
                            "profile": measured,
                        })
                        profiles_by_value.append(measured)
                        if args.save_audio:
                            safe = re.sub(r"[^A-Za-z0-9_-]+", "_", name)
                            safe_parameter = re.sub(r"[^A-Za-z0-9_-]+", "_", parameter)
                            sf.write(run_dir / f"control_{safe}_{safe_parameter}_{value_text}_in.wav", audio.padded_stimulus(waveform), bench.FS)
                            sf.write(run_dir / f"control_{safe}_{safe_parameter}_{value_text}_out.wav", captured, bench.FS)
                    finally:
                        bridge.command(f"clear {lane_index}")
                low_index = min(range(len(values)), key=lambda i: values[i][0])
                high_index = max(range(len(values)), key=lambda i: values[i][0])
                deltas = pair_metrics(profiles_by_value[low_index], profiles_by_value[high_index]) if len(values) >= 2 else {}
                assessment = assess_response(role, deltas, parameter)
                audit["controls"].append({
                    "parameter": parameter,
                    "label": label,
                    "role": role,
                    "range": {"min": definition.get("min"), "max": definition.get("max"), "default": definition.get("default"), "step": definition.get("step")},
                    "test_overrides": test_overrides,
                    "tests": measurements,
                    "endpoint_change": deltas,
                    "assessment": assessment,
                })
            if target_parameters is not None and name in existing:
                merged_controls = {item["parameter"]: item for item in existing[name].get("controls", [])}
                merged_controls.update({item["parameter"]: item for item in audit["controls"]})
                audit["controls"] = [merged_controls[key] for key in sorted(merged_controls)]
            existing[name] = audit
            report["control_audits"] = [existing[key] for key in sorted(existing)]
            bench.write_outputs(run_dir, report)
        report["control_sweep"]["completed_at"] = datetime.now().isoformat(timespec="seconds")
        bench.write_outputs(run_dir, report)
        weak_count = sum(c.get("assessment") == "weak audio response" for audit in report.get("control_audits", []) for c in audit.get("controls", []))
        print(f"Control sweep complete: {len(report.get('control_audits', []))} effects, {weak_count} weak-response findings.")
        print(f"Overview: {run_dir / 'report.md'}")
        return 0
    except (bench.BenchError, OSError, ValueError) as exc:
        try:
            bridge.command(f"clear {lane_index}")
        except Exception:
            pass
        report["control_sweep_error"] = {"at": datetime.now().isoformat(timespec="seconds"), "message": str(exc)}
        bench.write_outputs(run_dir, report)
        print(f"ERROR: {exc}; progress saved to {report_path}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        try:
            bridge.command(f"clear {lane_index}")
        except Exception:
            pass
        report["control_sweep_interrupted"] = datetime.now().isoformat(timespec="seconds")
        bench.write_outputs(run_dir, report)
        print(f"Interrupted; progress saved to {report_path}", file=sys.stderr)
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
