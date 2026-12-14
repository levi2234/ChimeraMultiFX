#!/usr/bin/env python3
"""Measure Chimera effects through a PC audio interface loopback.

The bench uses the empty FX 2 lane (IN 2 -> OUT 2) and the host audio device
connected to that pair. It refuses to overwrite a non-empty lane. Captures are
level-safe, compared with a dry hardware baseline, and summarized by category.
"""

from __future__ import annotations

import argparse
import csv
from datetime import datetime
import json
import math
from pathlib import Path
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

import numpy as np
import sounddevice as sd
import soundfile as sf
from scipy.signal import correlate


ROOT = Path(__file__).resolve().parents[2]
RUNS = Path(__file__).resolve().parent / "runs"
FS = 48_000
DEFAULT_BRIDGE = "http://192.168.2.32"
TARGET_LANE = 1  # FX 2, default hardware route IN 2 -> OUT 2.
MAX_DAC_PEAK = 0.08  # -21.9 dBFS, deliberately conservative for first pass.


class BenchError(RuntimeError):
    pass


class Bridge:
    def __init__(self, base_url: str, timeout: float) -> None:
        self.base_url = base_url.rstrip("/")
        self.timeout = timeout

    def command(self, text: str) -> str:
        query = urllib.parse.urlencode({"cmd": text})
        url = f"{self.base_url}/api/daisy/command?{query}"
        try:
            with urllib.request.urlopen(url, timeout=self.timeout) as response:
                body = response.read(8192).decode("utf-8", errors="replace").strip()
        except (OSError, urllib.error.URLError) as exc:
            raise BenchError(f"Daisy bridge command failed ({text!r}): {exc}") from exc
        if body.startswith("ERR"):
            raise BenchError(f"Daisy rejected {text!r}: {body}")
        return body

    def json_command(self, text: str):
        body = self.command(text)
        try:
            return json.loads(body)
        except json.JSONDecodeError as exc:
            raise BenchError(f"Expected JSON for {text!r}, received: {body[:240]}") from exc


def rms(x: np.ndarray) -> float:
    return float(np.sqrt(np.mean(np.square(x, dtype=np.float64)))) if x.size else 0.0


def dbfs(value: float) -> float:
    return 20.0 * math.log10(max(value, 1e-12))


def tone_amplitude(x: np.ndarray, fs: int, hz: float) -> float:
    if len(x) < 16:
        return 0.0
    t = np.arange(len(x), dtype=np.float64) / fs
    phase = 2.0 * np.pi * hz * t
    a = 2.0 * float(np.dot(x, np.sin(phase))) / len(x)
    b = 2.0 * float(np.dot(x, np.cos(phase))) / len(x)
    return math.hypot(a, b)


def find_device(name_hint: str, direction: str, api_hint: str | None) -> int:
    hostapis = sd.query_hostapis()
    candidates = []
    for index, device in enumerate(sd.query_devices()):
        channels = device["max_input_channels"] if direction == "input" else device["max_output_channels"]
        api_name = hostapis[device["hostapi"]]["name"]
        if channels >= 2 and name_hint.casefold() in device["name"].casefold():
            if api_hint and api_hint.casefold() not in api_name.casefold():
                continue
            candidates.append((index, device, api_name))
    if not candidates:
        available = "; ".join(
            f"{i}: {d['name']} ({hostapis[d['hostapi']]['name']})"
            for i, d in enumerate(sd.query_devices())
            if (d["max_input_channels"] if direction == "input" else d["max_output_channels"]) >= 2
        )
        raise BenchError(f"No stereo {direction} device matched {name_hint!r}. Available: {available}")
    # Prefer WASAPI and a shared host API, then prefer the endpoint's 48 kHz entry.
    candidates.sort(key=lambda c: ("WASAPI" not in c[2], abs(float(c[1]["default_samplerate"]) - FS), c[0]))
    return int(candidates[0][0])


class AudioLoop:
    def __init__(self, input_id: int, output_id: int, max_output: float, save_audio: bool) -> None:
        self.input_id = input_id
        self.output_id = output_id
        self.max_output = max_output
        self.save_audio = save_audio
        self.input_channel = 0
        self.output_channel = 0
        self.loop_latency_samples = 0
        self.trailing_pad_samples = round(0.40 * FS)

    def capture(self, output: np.ndarray) -> np.ndarray:
        if output.ndim != 2 or output.shape[1] != 2:
            raise BenchError("Audio stimulus must be two-channel float32.")
        peak = float(np.max(np.abs(output))) if output.size else 0.0
        if peak > self.max_output + 1e-7:
            raise BenchError(f"Stimulus peak {peak:.4f} exceeds safety ceiling {self.max_output:.4f}.")
        try:
            return sd.playrec(
                np.asarray(output, dtype=np.float32),
                samplerate=FS,
                channels=2,
                dtype="float32",
                device=(self.input_id, self.output_id),
                blocking=True,
            )
        except Exception as exc:
            raise BenchError(f"Could not stream the USB audio loop at {FS} Hz: {exc}") from exc

    def playback(self, mono: np.ndarray) -> np.ndarray:
        padded = self.padded_stimulus(mono)
        stereo = np.zeros((len(padded), 2), dtype=np.float32)
        stereo[:, self.output_channel] = padded
        return self.capture(stereo)

    def padded_stimulus(self, mono: np.ndarray) -> np.ndarray:
        """Keep the return stream open long enough to capture MME's delayed tail."""
        mono = np.asarray(mono, dtype=np.float32)
        if not self.trailing_pad_samples:
            return mono
        return np.pad(mono, (0, self.trailing_pad_samples))


def measure_loop_latency(audio: AudioLoop, repeats: int = 3) -> dict:
    """Measure the round-trip delay on the known-dry FX2 lane via a tone code."""
    parts = [silence(FS, 0.25)]
    for hz in (311.0, 659.0, 997.0, 1733.0):
        parts.extend((tone(FS, 0.22, hz, 0.018), silence(FS, 0.08)))
    parts.append(silence(FS, 0.40))
    stimulus = np.concatenate(parts).astype(np.float32)
    stereo = np.zeros((len(stimulus), 2), dtype=np.float32)
    stereo[:, audio.output_channel] = stimulus
    max_lag = round(0.35 * FS)
    estimates = []
    correlations = []
    reference = stimulus.astype(np.float64)
    for _ in range(repeats):
        captured = audio.capture(stereo)
        returned = captured[:, audio.input_channel].astype(np.float64)
        corr = correlate(returned, reference, mode="full", method="fft")
        zero = len(reference) - 1
        search_end = min(len(corr), zero + max_lag + 1)
        best = zero + int(np.argmax(corr[zero:search_end]))
        lag = best - zero
        if lag <= 0 or lag >= max_lag:
            raise BenchError(f"Audio-loop delay {lag / FS * 1000:.1f} ms is outside the expected 0–350 ms range.")
        source_start = max(0, -lag)
        return_start = max(0, lag)
        length = min(len(reference) - source_start, len(returned) - return_start)
        source = reference[source_start:source_start + length]
        returned_aligned = returned[return_start:return_start + length]
        coefficient = float(np.dot(source, returned_aligned) / max(np.sqrt(np.dot(source, source) * np.dot(returned_aligned, returned_aligned)), 1e-20))
        if coefficient < 0.35:
            raise BenchError(f"Audio-loop delay probe correlation is too low ({coefficient:.2f}); check the IN 2 → OUT 2 loop.")
        estimates.append(lag)
        correlations.append(coefficient)
    jitter = max(estimates) - min(estimates)
    if jitter > round(0.025 * FS):
        raise BenchError(f"Audio-loop delay varied by {jitter / FS * 1000:.1f} ms across probes; stable segment timing cannot be guaranteed.")
    audio.loop_latency_samples = int(round(float(np.median(estimates))))
    return {
        "latency_samples": audio.loop_latency_samples,
        "latency_ms": round(audio.loop_latency_samples * 1000.0 / FS, 2),
        "repeat_estimates_ms": [round(value * 1000.0 / FS, 2) for value in estimates],
        "repeat_correlation": [round(value, 4) for value in correlations],
        "max_jitter_ms": round(jitter * 1000.0 / FS, 2),
        "trailing_pad_ms": round(audio.trailing_pad_samples * 1000.0 / FS, 2),
    }


def tone(fs: int, seconds: float, hz: float, peak: float) -> np.ndarray:
    n = max(1, round(fs * seconds))
    t = np.arange(n, dtype=np.float64) / fs
    return (peak * np.sin(2 * np.pi * hz * t)).astype(np.float32)


def silence(fs: int, seconds: float) -> np.ndarray:
    return np.zeros(max(1, round(fs * seconds)), dtype=np.float32)


def probe_wave(fs: int, amplitude: float) -> tuple[np.ndarray, list[dict]]:
    """Give each hardware output a distinct tone, then collect both inputs."""
    chunks = [np.zeros((round(fs * 0.25), 2), dtype=np.float32)]
    labels = []
    for output_channel, hz in ((0, 311.0), (1, 659.0)):
        start = sum(len(c) for c in chunks)
        active = np.zeros((round(fs * 0.85), 2), dtype=np.float32)
        active[:, output_channel] = tone(fs, 0.85, hz, amplitude)
        chunks.append(active)
        labels.append({"output_channel": output_channel, "frequency": hz, "start": start, "length": len(active)})
        chunks.append(np.zeros((round(fs * 0.25), 2), dtype=np.float32))
    return np.concatenate(chunks), labels


def run_calibration(audio: AudioLoop, run_dir: Path, save_audio: bool) -> dict:
    noise_capture = audio.playback(silence(FS, 0.75))
    noise_by_channel = [rms(noise_capture[int(FS * 0.2):, c]) for c in range(2)]
    candidates = []
    attempts = []
    for amplitude in (0.02, 0.04, 0.08):
        signal, labels = probe_wave(FS, amplitude)
        captured = audio.capture(signal)
        attempt_candidates = []
        for label in labels:
            first = label["start"] + int(0.25 * FS)
            last = label["start"] + int(0.75 * FS)
            for input_channel in range(2):
                segment = captured[first:last, input_channel]
                observed = tone_amplitude(segment, FS, label["frequency"])
                noise = max(noise_by_channel[input_channel], 1e-8)
                snr_db = dbfs(observed / noise)
                item = {
                    "output_channel": label["output_channel"],
                    "input_channel": input_channel,
                    "hz": label["frequency"],
                    "input_peak": observed,
                    "snr_db": snr_db,
                    "test_peak": amplitude,
                }
                candidates.append(item)
                attempt_candidates.append(item)
        attempts.append({"amplitude": amplitude, "candidates": attempt_candidates})
        strongest = max(attempt_candidates, key=lambda item: item["input_peak"])
        # A 16 dB increase over captured noise is a clear analog return.
        if strongest["input_peak"] > 1e-5 and strongest["snr_db"] >= 16.0:
            break
    strongest = max(candidates, key=lambda item: item["input_peak"])
    result = {
        "sample_rate": FS,
        "input_device_id": audio.input_id,
        "output_device_id": audio.output_id,
        "silence_rms_by_input_channel": noise_by_channel,
        "best_path": strongest,
        "attempts": attempts,
        "passed": strongest["input_peak"] > 1e-5 and strongest["snr_db"] >= 16.0,
        "noise_floor_dbfs": [dbfs(n) for n in noise_by_channel],
    }
    if result["passed"]:
        audio.output_channel = int(strongest["output_channel"])
        audio.input_channel = int(strongest["input_channel"])
    if save_audio:
        sf.write(run_dir / "calibration_silence.wav", noise_capture, FS)
        sf.write(run_dir / "calibration_probe.wav", captured, FS)
    return result


def build_profile(fs: int, category: str, peak_limit: float) -> tuple[np.ndarray, list[dict]]:
    chunks: list[np.ndarray] = []
    markers: list[dict] = []

    def add(kind: str, data: np.ndarray, **metadata) -> None:
        start = sum(len(c) for c in chunks)
        chunks.append(data)
        markers.append({"kind": kind, "start": start, "length": len(data), **metadata})
        chunks.append(silence(fs, 0.08))

    # A clean startup window captures the effect's own idle floor before it has
    # any reverb/delay tail from the later musical stimuli.
    add("idle_noise", silence(fs, 0.35))

    if category in ("distortion", "boost"):
        frequencies = (82.4, 110.0, 220.0, 440.0, 880.0, 1760.0, 3520.0, 7040.0)
        for hz in frequencies:
            add("sine", tone(fs, 0.32, hz, min(0.018, peak_limit * 0.22)), hz=hz, peak=min(0.018, peak_limit * 0.22))
        add("two_tone", make_multitone(fs, 0.45, (110, 220, 659), 0.012), hz=220.0)
        add("chord", make_multitone(fs, 0.48, (110, 146.8, 196, 246.9, 329.6), 0.009), hz=220.0)
        add("loud_sine", tone(fs, 0.32, 220, min(0.05, peak_limit * 0.65)), hz=220.0, peak=min(0.05, peak_limit * 0.65))
    elif category == "time":
        for hz in (82.4, 220.0, 440.0, 880.0):
            add("sine", tone(fs, 0.32, hz, min(0.018, peak_limit * 0.22)), hz=hz)
        add("chord", make_multitone(fs, 0.48, (110, 146.8, 196, 246.9, 329.6), 0.009), hz=220.0)
        burst = np.concatenate([tone(fs, 0.14, 220, min(0.035, peak_limit * 0.5)), silence(fs, 2.5)])
        add("reverb_tail", burst, hz=220.0, burst_samples=round(0.14 * fs))
    elif category == "modulation":
        for hz in (110.0, 220.0, 440.0, 880.0, 1760.0, 3520.0, 7040.0):
            add("sine", tone(fs, 0.36, hz, min(0.016, peak_limit * 0.2)), hz=hz)
        add("mod_sweep_tone", tone(fs, 2.4, 220.0, min(0.018, peak_limit * 0.22)), hz=220.0)
        add("chord", make_multitone(fs, 0.42, (110, 146.8, 196, 246.9, 329.6), 0.008), hz=220.0)
    elif category == "dynamics":
        # Mains harmonics distinguish the Hum Debugger from compressors whose
        # broad-band profiles otherwise look nearly identical. Run the same
        # test tones for every dynamics model.
        for hz in (50.0, 60.0, 100.0, 120.0, 150.0, 180.0):
            add("sine", tone(fs, 0.28, hz, min(0.014, peak_limit * 0.20)), hz=hz)
        for hz, amp, label in ((220, .009, "quiet"), (220, .045, "loud"), (220, .009, "recovery")):
            add(label, tone(fs, .38, hz, min(amp, peak_limit * .55)), hz=hz, peak=min(amp, peak_limit * .55))
        add("chord", make_multitone(fs, .45, (110, 146.8, 196, 246.9, 329.6), .008), hz=220.0)
    elif category == "filter":
        rng = np.random.default_rng(0xC41E)
        noise = (rng.standard_normal(round(fs * 1.0)) * min(.012, peak_limit * .15)).astype(np.float32)
        noise = np.clip(noise, -peak_limit * .4, peak_limit * .4)
        add("noise", noise, hz=0.0)
        for hz in (50.0, 82.4, 220, 440, 880, 1600, 3520, 6400, 8000):
            add("sine", tone(fs, .3, hz, min(.015, peak_limit * .2)), hz=hz)
    else:
        for hz in (110, 220, 440, 880):
            add("sine", tone(fs, .4, hz, min(.016, peak_limit * .2)), hz=hz)
        add("chord", make_multitone(fs, .5, (110, 146.8, 196, 246.9, 329.6), .009), hz=220.0)

    profile = np.concatenate(chunks)
    actual_peak = float(np.max(np.abs(profile)))
    if actual_peak > peak_limit + 1e-7:
        raise BenchError(f"Generated profile peaks at {actual_peak:.4f}; configured ceiling is {peak_limit:.4f}.")
    return profile, markers


def make_multitone(fs: int, seconds: float, frequencies: tuple[float, ...], peak_each: float) -> np.ndarray:
    n = max(1, round(fs * seconds))
    t = np.arange(n, dtype=np.float64) / fs
    x = np.zeros(n, dtype=np.float64)
    for i, hz in enumerate(frequencies):
        x += peak_each * np.sin(2 * np.pi * hz * t + i * 0.71)
    return np.asarray(x / max(1.0, float(np.max(np.abs(x))) / 0.07), dtype=np.float32)


def measure_profile(captured: np.ndarray, markers: list[dict], channel: int, latency_samples: int = 0) -> dict:
    result: dict[str, object] = {
        "segments": {}, "spectral_vector": [], "spectral_vector_db": [],
        "harmonic_profiles": [], "modulation_sideband_db": None,
    }
    y = captured[:, channel]
    gains = []
    for marker in markers:
        start = marker["start"] + latency_samples
        end = start + marker["length"]
        segment = y[start:end]
        kind = marker["kind"]
        if kind == "reverb_tail":
            offset = int(marker["burst_samples"])
            tail = segment[offset:]
            windows = [rms(tail[: int(.35 * FS)]), rms(tail[int(.35 * FS):int(1.2 * FS)]), rms(tail[int(1.2 * FS):])]
            result["segments"][kind] = {
                "tail_early_dbfs": dbfs(windows[0]),
                "tail_mid_dbfs": dbfs(windows[1]),
                "tail_late_dbfs": dbfs(windows[2]),
                "tail_ratio_late_early_db": dbfs(windows[2] / max(windows[0], 1e-12)),
            }
            continue
        hz = float(marker.get("hz", 0.0))
        if kind in ("noise", "idle_noise"):
            rms_out = rms(segment)
            result["segments"][kind] = {
                "rms_dbfs": dbfs(rms_out),
                "peak_dbfs": dbfs(float(np.max(np.abs(segment)))),
            }
            if kind == "noise":
                spectrum = np.abs(np.fft.rfft(segment * np.hanning(len(segment)))) ** 2
                frequencies = np.fft.rfftfreq(len(segment), 1.0 / FS)
                total_power = float(np.sum(spectrum))
                bands = {}
                for label, lo, hi in (("low", 20, 200), ("low_mid", 200, 800), ("mid", 800, 3000), ("high", 3000, 8000), ("air", 8000, 18000)):
                    power = float(np.sum(spectrum[(frequencies >= lo) & (frequencies < hi)]))
                    bands[label] = round(dbfs(math.sqrt(power / max(total_power, 1e-30))), 2)
                result["segments"][kind]["band_energy_relative_db"] = bands
            continue
        amp = tone_amplitude(segment, FS, hz) if hz > 0 else 0.0
        fundamental_dbfs = dbfs(amp)
        is_sine = kind in ("sine", "loud_sine", "quiet", "loud", "recovery", "attack_step", "mod_sweep_tone")
        harmonic_amps = [tone_amplitude(segment, FS, hz * multiple) for multiple in range(2, 8) if hz * multiple < FS * .48] if is_sine else []
        thd = math.sqrt(sum(value * value for value in harmonic_amps)) / max(amp, 1e-12) if is_sine else 0.0
        segment_rms = rms(segment)
        segment_result = {
            "rms_dbfs": dbfs(segment_rms),
            "fundamental_dbfs": fundamental_dbfs,
            "crest_db": dbfs(float(np.max(np.abs(segment))) / max(segment_rms, 1e-12) / math.sqrt(2.0)),
            "thd_pct": 100.0 * thd,
        }
        if kind == "attack_step" and len(segment) >= round(0.30 * FS):
            windows = marker.get("attack_windows") or {"early": (.015, .055), "steady": (.12, .30)}
            early_start, early_end = windows["early"]
            steady_start, steady_end = windows["steady"]
            early = rms(segment[int(early_start * FS):int(early_end * FS)])
            steady = rms(segment[int(steady_start * FS):int(steady_end * FS)])
            segment_result["attack_transient_db"] = round(dbfs(early / max(steady, 1e-12)), 2)
        elif kind == "recovery" and len(segment) >= round(0.45 * FS):
            windows = marker.get("recovery_windows") or {"early": (.025, .10), "late": (.30, .45)}
            early_start, early_end = windows["early"]
            late_start, late_end = windows["late"]
            early = rms(segment[int(early_start * FS):int(early_end * FS)])
            late = rms(segment[int(late_start * FS):int(late_end * FS)])
            segment_result["recovery_rise_db"] = round(dbfs(late / max(early, 1e-12)), 2)
        if is_sine:
            harmonic_db = [round(dbfs(h / max(amp, 1e-12)), 2) for h in harmonic_amps]
            segment_result["harmonics_relative_db"] = harmonic_db
            result["harmonic_profiles"].append({"kind": kind, "hz": hz, "harmonics_relative_db": harmonic_db})
        if kind == "mod_sweep_tone" and hz > 0:
            power = np.abs(np.fft.rfft(segment * np.hanning(len(segment)))) ** 2
            frequencies = np.fft.rfftfreq(len(segment), 1.0 / FS)
            local = np.abs(frequencies - hz) <= 24.0
            carrier = np.abs(frequencies - hz) <= 1.5
            sideband_power = float(np.sum(power[local & ~carrier]))
            carrier_power = float(np.sum(power[carrier]))
            result["modulation_sideband_db"] = round(dbfs(math.sqrt(sideband_power / max(carrier_power, 1e-30))), 2)
        result["segments"][kind + (f"_{int(hz)}" if hz else "")] = segment_result
        if kind in ("sine", "loud_sine", "quiet", "loud", "recovery", "mod_sweep_tone"):
            gains.append({"kind": kind, "hz": hz, "amplitude": amp})
    result["tone_gains"] = gains
    result["profile_rms_dbfs"] = dbfs(rms(y))
    result["profile_peak_dbfs"] = dbfs(float(np.max(np.abs(y))))
    result["clip_samples"] = int(np.count_nonzero(np.abs(y) >= .999))
    return result


def cosine_similarity(a: list[float], b: list[float]) -> float:
    if not a or not b:
        return 0.0
    length = min(len(a), len(b))
    left, right = np.asarray(a[:length]), np.asarray(b[:length])
    denom = float(np.linalg.norm(left) * np.linalg.norm(right))
    return float(np.dot(left, right) / denom) if denom else 0.0


def response_distance(a: dict, b: dict) -> float | None:
    ga = {int(item["hz"]): float(item["amplitude"]) for item in a.get("tone_gains", []) if item.get("kind") == "sine"}
    gb = {int(item["hz"]): float(item["amplitude"]) for item in b.get("tone_gains", []) if item.get("kind") == "sine"}
    shared = sorted(set(ga) & set(gb))
    if not shared:
        return None
    vector_a = np.asarray([dbfs(ga[k]) for k in shared], dtype=np.float64)
    vector_b = np.asarray([dbfs(gb[k]) for k in shared], dtype=np.float64)
    # Remove overall level so clean boosts aren't called unique only for being louder.
    vector_a -= np.mean(vector_a)
    vector_b -= np.mean(vector_b)
    return float(np.sqrt(np.mean(np.square(vector_a - vector_b))))


def effect_family(effect: dict) -> str:
    if effect.get("category") != "time":
        return str(effect.get("category", "other"))
    name = str(effect.get("name", "")).casefold()
    params = effect.get("metadata", {}).get("params", {})
    if any(token in name for token in ("dd3", "carbon_copy", "memory_man")) or any(token in params for token in ("delay", "feedback", "regen")):
        return "delay"
    return "reverb"


def feature_vector(effect: dict) -> list[float]:
    profile = effect.get("profile", {})
    category = effect_family(effect)
    gains = {}
    for item in profile.get("tone_gains", []):
        if item.get("kind") == "sine":
            gains[int(round(item["hz"]))] = dbfs(float(item["amplitude"]))
    base = np.asarray([gains[key] for key in sorted(gains)], dtype=np.float64)
    if base.size:
        base -= np.mean(base)
    vector = base.tolist()
    if category == "distortion":
        harmonics = []
        for item in profile.get("harmonic_profiles", []):
            if int(round(item.get("hz", 0))) == 220 and item.get("kind") in ("sine", "loud_sine"):
                harmonics.extend(item.get("harmonics_relative_db", []))
        vector.extend(harmonics)
    elif category in ("reverb", "delay"):
        tail = profile.get("segments", {}).get("reverb_tail", {})
        early = float(tail.get("tail_early_dbfs", -120.0))
        vector.extend([
            early,
            float(tail.get("tail_mid_dbfs", -120.0)) - early,
            float(tail.get("tail_late_dbfs", -120.0)) - early,
        ])
    elif category == "modulation":
        sideband = profile.get("modulation_sideband_db")
        vector.append(float(sideband if sideband is not None else -120.0))
    elif category == "dynamics":
        levels = {}
        for item in profile.get("tone_gains", []):
            if int(round(item.get("hz", 0))) == 220:
                levels[item["kind"]] = dbfs(float(item["amplitude"]))
        expected_input_step = dbfs(.045 / .009)
        vector.extend([
            levels.get("loud", -120.0) - levels.get("quiet", -120.0) - expected_input_step,
            levels.get("recovery", -120.0) - levels.get("quiet", -120.0),
        ])
        mains = {}
        for item in profile.get("tone_gains", []):
            if item.get("kind") == "sine" and int(round(item.get("hz", 0))) in (50, 60, 100, 120, 150, 180):
                mains[int(round(item["hz"]))] = dbfs(float(item["amplitude"]))
        reference = dbfs(.014)
        vector.extend(mains.get(hz, -120.0) - reference for hz in (50, 60, 100, 120, 150, 180))
    elif category == "filter":
        vector.extend(float(value) for value in profile.get("segments", {}).get("noise", {}).get("band_energy_relative_db", {}).values())
    return vector


def feature_distance(a: dict, b: dict) -> float:
    left, right = feature_vector(a), feature_vector(b)
    if not left or len(left) != len(right):
        return float("inf")
    return float(np.sqrt(np.mean(np.square(np.asarray(left) - np.asarray(right)))))


def report_markdown(report: dict) -> str:
    lines = [
        "# Chimera physical audio analysis",
        "",
        f"Run: `{report['run_id']}` · {report['sample_rate']} Hz · {len(report['effects'])} effects",
        "",
        "## Calibration and limits",
        "",
        f"Analog loop detected: **{report['calibration']['passed']}**. Chimera route: FX 2 IN 2 → OUT 2. Calibrated USB interface channel: out {report['calibration']['best_path']['output_channel'] + 1} → in {report['calibration']['best_path']['input_channel'] + 1} (observed SNR {report['calibration']['best_path']['snr_db']:.1f} dB).",
        f"Measured USB/MME round-trip delay: {report.get('round_trip_timing', {}).get('latency_ms', 'not measured')} ms; segment metrics are shifted to the return and captures include {report.get('round_trip_timing', {}).get('trailing_pad_ms', 0)} ms of tail padding.",
        "",
        "Scores compare the running models on the same physical loop. They show measured differences and control authority, not exact similarity to a commercial reference pedal.",
        "",
        "## Effects",
        "",
        "| Category | Effect | CPU delta | Tone response vs dry | Idle noise vs dry | Peak | Control notes | Closest model |",
        "|---|---|---:|---:|---:|---:|---|---|",
    ]
    for effect in report["effects"]:
        closest = effect.get("closest_neighbor", {})
        similarity = f"{closest.get('similarity', 0):.2f}" if closest else "—"
        lines.append(
            f"| {effect_family(effect)} | `{effect['name']}` | {effect.get('cpu_delta_pct', '—')} | {effect.get('dry_delta_db', '—')} dB | {effect.get('idle_noise_delta_db', '—')} dB | {effect.get('profile', {}).get('profile_peak_dbfs', '—')} dBFS | {effect.get('assessment', '—')} | {closest.get('name', '—')} ({similarity}) |"
        )
    controls = report.get("control_audits", [])
    if controls:
        lines += [
            "",
            "## Knob response audit",
            "",
            "Each control was measured at its advertised endpoints and discrete modes through the physical Chimera loop.",
            "",
            "| Effect | Controls tested | Controls with weak measured response |",
            "|---|---|---|",
        ]
        for audit in controls:
            tested = ", ".join(f"{control['label']} ({len(control.get('tests', []))})" for control in audit.get("controls", [])) or "no audio controls"
            weak = [control["label"] for control in audit.get("controls", []) if control.get("assessment") == "weak audio response"]
            lines.append(f"| `{audit['name']}` | {tested} | {', '.join(weak) or 'none'} |")
    lines += ["", "## Report files", "", "- `report.json`: complete metrics and device/path details", "- `effects.csv`: compact per-model table"]
    if report["calibration"]["passed"] is False:
        lines += ["", "**No pedal measurements were run because the audio loop did not pass calibration.**"]
    return "\n".join(lines) + "\n"


def write_outputs(run_dir: Path, report: dict) -> None:
    (run_dir / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    with (run_dir / "effects.csv").open("w", newline="", encoding="utf-8") as handle:
        rows = []
        for effect in report["effects"]:
            rows.append({
                "name": effect["name"],
                "category": effect_family(effect),
                "cpu_delta_pct": effect.get("cpu_delta_pct"),
                "dry_delta_db": effect.get("dry_delta_db"),
                "idle_noise_dbfs": effect.get("idle_noise_dbfs"),
                "idle_noise_delta_db": effect.get("idle_noise_delta_db"),
                "peak_dbfs": effect.get("profile", {}).get("profile_peak_dbfs"),
                "clip_samples": effect.get("profile", {}).get("clip_samples"),
                "closest_neighbor": effect.get("closest_neighbor", {}).get("name"),
                "similarity": effect.get("closest_neighbor", {}).get("similarity"),
                "assessment": effect.get("assessment"),
            })
        if rows:
            writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
    (run_dir / "report.md").write_text(report_markdown(report), encoding="utf-8")


def query_cpu(bridge: Bridge) -> float | None:
    body = bridge.command("cpu_usage")
    match = re.search(r"([0-9]+(?:\.[0-9]+)?)\s*%", body)
    return float(match.group(1)) if match else None


def query_cpu_median(bridge: Bridge, samples: int = 3) -> float | None:
    values = [value for value in (query_cpu(bridge) for _ in range(samples)) if value is not None]
    return float(np.median(values)) if values else None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bridge-url", default=DEFAULT_BRIDGE)
    parser.add_argument("--input-name", default="USB Audio CODEC")
    parser.add_argument("--output-name", default="USB Audio CODEC")
    parser.add_argument("--host-api", default="MME", help="Prefer a host API name (MME is the verified choice on this PC)")
    parser.add_argument("--lane", type=int, default=TARGET_LANE, help="Daisy lane to use (0-based); must be empty and routed IN 2 -> OUT 2")
    parser.add_argument("--timeout", type=float, default=8.0)
    parser.add_argument("--max-output", type=float, default=MAX_DAC_PEAK, help="Hard output peak ceiling, 0.08 = -21.9 dBFS")
    parser.add_argument("--probe-only", action="store_true", help="Run only loopback calibration; never add or clear effects")
    parser.add_argument("--save-audio", action="store_true", help="Save calibration and per-effect WAV files (uses substantial disk space)")
    args = parser.parse_args()

    if args.lane < 0 or args.lane > 3:
        parser.error("--lane must be 0 through 3")
    if not 0.01 <= args.max_output <= 0.08:
        parser.error("--max-output must be between 0.01 and 0.08 for safe hardware stimulus")

    run_id = datetime.now().strftime("%Y%m%d-%H%M%S")
    run_dir = RUNS / run_id
    run_dir.mkdir(parents=True, exist_ok=False)
    bridge = Bridge(args.bridge_url, args.timeout)
    try:
        info = bridge.json_command("info")
        if int(info.get("sample_rate", 0)) != FS:
            raise BenchError(f"Daisy runs at {info.get('sample_rate')} Hz; this bench is fixed at {FS} Hz.")
        lane_states = [bridge.json_command(f"status lane {i}") for i in range(int(info.get("max_lanes", 0)))]
        lane = lane_states[args.lane]
        if lane.get("effects"):
            raise BenchError(f"FX {args.lane + 1} contains effects. Save/clear it first; the bench never overwrites an occupied lane.")
        if lane.get("input") != "in2" or lane.get("output") != "out2":
            raise BenchError(f"FX {args.lane + 1} must be routed IN 2 -> OUT 2; current route is {lane.get('input')} -> {lane.get('output')}.")
        if args.lane % 2 == 1 and lane_states[args.lane - 1].get("split_slot", -1) >= 0:
            raise BenchError(f"FX {args.lane + 1} is part of an active split. End the split before using this lane.")

        input_id = find_device(args.input_name, "input", args.host_api)
        output_id = find_device(args.output_name, "output", args.host_api)
        api_in = sd.query_hostapis(sd.query_devices(input_id)["hostapi"])["name"]
        api_out = sd.query_hostapis(sd.query_devices(output_id)["hostapi"])["name"]
        if api_in != api_out:
            raise BenchError(f"Selected input/output host APIs differ ({api_in} vs {api_out}).")
        audio = AudioLoop(input_id, output_id, args.max_output, args.save_audio)
        calibration = run_calibration(audio, run_dir, args.save_audio)
        report = {
            "run_id": run_id,
            "sample_rate": FS,
            "bridge_url": args.bridge_url,
            "devices": {
                "input_id": input_id,
                "input": sd.query_devices(input_id)["name"],
                "output_id": output_id,
                "output": sd.query_devices(output_id)["name"],
                "host_api": api_in,
            },
            "lane_before": lane,
            "lane_index": args.lane,
            "stimulus_peak_ceiling": args.max_output,
            "calibration": calibration,
            "dry_baseline": None,
            "effects": [],
        }
        if not calibration["passed"]:
            report["calibration_action"] = (
                "No effect was added. The return did not rise 16 dB above the captured input noise. "
                "Check the interface output level and cable into Chimera IN 2, then the OUT 2 cable, "
                "interface input selection/gain, and Windows USB Audio CODEC endpoint levels; rerun --probe-only."
            )
            write_outputs(run_dir, report)
            print(f"Calibration failed. No pedal was changed. Diagnostics saved to {run_dir}")
            print(json.dumps(calibration, indent=2))
            return 3

        print(
            f"Chimera FX {args.lane + 1} (IN 2 -> OUT 2) calibrated via USB interface "
            f"OUT {audio.output_channel + 1} -> IN {audio.input_channel + 1}; "
            f"SNR {calibration['best_path']['snr_db']:.1f} dB."
        )
        if args.probe_only:
            report["probe_only"] = True
            write_outputs(run_dir, report)
            print(f"Probe passed. Diagnostics saved to {run_dir}")
            return 0

        round_trip_timing = measure_loop_latency(audio)
        report["round_trip_timing"] = round_trip_timing
        print(
            f"Return timing aligned at {round_trip_timing['latency_ms']:.2f} ms "
            f"(jitter {round_trip_timing['max_jitter_ms']:.2f} ms)."
        )

        baseline_wave, baseline_markers = build_profile(FS, "other", args.max_output)
        baseline_capture = audio.playback(baseline_wave)
        baseline = measure_profile(baseline_capture, baseline_markers, audio.input_channel, audio.loop_latency_samples)
        report["dry_baseline"] = baseline
        if args.save_audio:
            sf.write(run_dir / "dry_input.wav", audio.padded_stimulus(baseline_wave), FS)
            sf.write(run_dir / "dry_output.wav", baseline_capture, FS)
        dry_noise = float(baseline.get("segments", {}).get("idle_noise", {}).get("rms_dbfs", -160.0))
        baseline_cpu = query_cpu_median(bridge)

        models = info.get("effects", [])
        for index, model in enumerate(models, 1):
            name = str(model["name"])
            category = str(model.get("category", "other"))
            print(f"[{index}/{len(models)}] {name} ({category})", flush=True)
            metadata = bridge.json_command(f"effect {name}")
            effect_meta = metadata.get(name, {})
            add_reply = bridge.command(f"add {args.lane} {name}")
            time.sleep(0.08)
            try:
                params = bridge.json_command(f"status slot {args.lane} 0")
                profile_wave, markers = build_profile(FS, category, args.max_output)
                captured = audio.playback(profile_wave)
                profile_result = measure_profile(captured, markers, audio.input_channel, audio.loop_latency_samples)
                time.sleep(0.04)
                after_cpu = query_cpu_median(bridge)
            finally:
                bridge.command(f"clear {args.lane}")
            delta_db = round(profile_result["profile_rms_dbfs"] - baseline["profile_rms_dbfs"], 2)
            clipped = profile_result["clip_samples"] > 0
            peak = profile_result["profile_peak_dbfs"]
            effect_noise = float(profile_result.get("segments", {}).get("idle_noise", {}).get("rms_dbfs", -160.0))
            noise_delta = round(effect_noise - dry_noise, 2)
            cpu_delta = round(after_cpu - baseline_cpu, 2) if after_cpu is not None and baseline_cpu is not None else None
            flags = []
            if clipped:
                flags.append("ADC capture clipped")
            if peak > -1.0:
                flags.append("high return peak")
            if abs(delta_db) < 1.0:
                flags.append("near dry at defaults")
            if effect_noise > -75.0 and noise_delta > 8.0:
                flags.append("idle noise raised vs dry")
            if cpu_delta is not None and cpu_delta > 15.0:
                flags.append("high CPU cost")
            effect_result = {
                "name": name,
                "category": category,
                "add_reply": add_reply,
                "metadata": effect_meta,
                "slot_state": params,
                "cpu_after_pct": after_cpu,
                "cpu_delta_pct": cpu_delta,
                "dry_delta_db": delta_db,
                "idle_noise_dbfs": round(effect_noise, 2),
                "idle_noise_delta_db": noise_delta,
                "profile": profile_result,
                "assessment": "; ".join(flags) if flags else "signal path active; no automatic red flags",
            }
            report["effects"].append(effect_result)
            if args.save_audio:
                safe_name = re.sub(r"[^a-zA-Z0-9_-]+", "_", name)
                sf.write(run_dir / f"{safe_name}_input.wav", audio.padded_stimulus(profile_wave), FS)
                sf.write(run_dir / f"{safe_name}_output.wav", captured, FS)

        # Compare category-specific shapes after removing overall level.
        for effect in report["effects"]:
            peers = [candidate for candidate in report["effects"] if effect_family(candidate) == effect_family(effect) and candidate["name"] != effect["name"]]
            if peers:
                closest = min(peers, key=lambda peer: feature_distance(effect, peer))
                distance = feature_distance(effect, closest)
                effect["closest_neighbor"] = {
                    "name": closest["name"],
                    "similarity": round(math.exp(-distance / 12.0), 4) if math.isfinite(distance) else None,
                    "feature_distance": round(distance, 3) if math.isfinite(distance) else None,
                    "tone_shape_distance_db": round(distance_db, 2) if (distance_db := response_distance(effect["profile"], closest["profile"])) is not None else None,
                }
        write_outputs(run_dir, report)
        print(f"Completed {len(report['effects'])} effects. Report: {run_dir / 'report.md'}")
        return 0
    except BenchError as exc:
        (run_dir / "error.txt").write_text(str(exc) + "\n", encoding="utf-8")
        print(f"ERROR: {exc}\nDiagnostics directory: {run_dir}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        try:
            bridge.command(f"clear {args.lane}")
            print("\nInterrupted; analysis lane cleared.", file=sys.stderr)
        except Exception:
            print("\nInterrupted; check FX lane state before continuing.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
