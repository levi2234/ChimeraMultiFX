# Chimera physical audio analysis bench

This is a local measurement workflow that plays a quiet signal from the PC audio
interface, through Chimera **IN 2 → FX 2 → OUT 2**, and records the return at the
same USB interface. It complements the existing host DSP and Daisy build checks
by measuring the running firmware, converter path, and analog cabling together.

## Setup

The current Daisy firmware runs at 48 kHz. The interface needs a stereo playback
endpoint connected to Chimera input 2 and a stereo capture endpoint connected
from Chimera output 2. Windows should expose both endpoints under the same
`USB Audio CODEC` device. This PC's MME host API was verified for the duplex
loop; the script defaults to MME and permits another API with `--host-api`.

From PowerShell in the repository root:

```powershell
py -m venv .venv-audio-bench
.\.venv-audio-bench\Scripts\python.exe -m pip install -r analysis\audio_bench\requirements.txt
```

The ESP32 needs to be reachable at `192.168.2.32` because its Daisy command
bridge is used to load and unload one model at a time. This workflow does not
flash either device.

## Safe first run

The bench automatically chooses the preferred stereo MME endpoints and
sends calibration tones at -34, -28, and at most -22 dBFS. It does not add an
effect until a return tone is detected at least 16 dB above the input noise.
Before measuring pedals, it estimates the MME round-trip latency three times
with a low-level tone code, rejects unstable timing, shifts every measurement
window to the returned audio, and appends 400 ms of capture time for delayed
returns and tails.

```powershell
.\.venv-audio-bench\Scripts\python.exe analysis\audio_bench\run_effect_analysis.py --probe-only
```

If calibration passes, analyze the registered effect library:

```powershell
.\.venv-audio-bench\Scripts\python.exe analysis\audio_bench\run_effect_analysis.py
```

The full pass uses the empty FX 2 lane only. It refuses to proceed if that lane
is occupied, routed elsewhere, or participating in a split. It adds one model,
measures it, clears it, then continues. It leaves the lane empty on normal
completion and on Ctrl+C. Existing lanes and patch-switch assignments are not
modified. `--save-audio` additionally stores stereo input/output WAVs for
listening; the files are excluded from Git because they are large.

Then sweep each pedal's real controls through the same loop. Continuous knobs
are tested at both ends of their published Daisy range; discrete controls test
each advertised mode. The sweeps use broader, function-specific probes:
guitar-band and high-frequency tones for drive/modulation EQ, center-matched
tones for the movable notch, mains harmonics for the Hum Debugger, compression
envelopes, and reverb/delay tails. This avoids judging treble controls with
bass-only signals or calling a notch broken when its tested endpoints fall
outside the probe band. MXR Analog Chorus High has a focused 1.7–13 kHz probe
with its wet chorus depth engaged, since a broad profile can mask the wet-path
treble cut:

```powershell
.\.venv-audio-bench\Scripts\python.exe analysis\audio_bench\sweep_effect_controls.py analysis\audio_bench\runs\<run-id>\report.json
```

Useful options:

```powershell
--bridge-url http://192.168.2.32
--input-name "USB Audio CODEC"
--output-name "USB Audio CODEC"
--host-api MME
--lane 1
--max-output 0.05
--save-audio
--effects boss_cs3,empress_compressor_mkii
--parameters attack,sidechain_filter
```

`--effects` limits the sweep to named models; `--parameters` limits it to
selected Daisy parameter keys and preserves other completed control results in
the report.

`--max-output` accepts values from 0.01 to 0.08; keep the conservative default
unless the interface return is too quiet and its analog levels have been
checked. Run `--probe-only` after changing Windows endpoint or interface levels.

## What it records

- Dry hardware-path baseline and input noise floor.
- A common level-limited musical test profile, adjusted by effect family:
  low-to-high guitar notes and chords for drive; stepped levels for dynamics;
  a burst plus 2.5 seconds of silence for time effects; noise and sine checks
  for filters.
- Fundamental gain and harmonic distortion by test segment, peak/clipping,
  spectral-shape fingerprint, CPU delta from the Daisy's live percentage, and
  per-category nearest neighbours after removing overall level.
- Per-effect parameter metadata and active status from the Daisy itself.
- Control endpoint changes measured as level, EQ, harmonic, modulation,
  compression, or tail differences, with weak-audio-response findings for
  controls expected to alter the audio.

Each timestamped run contains `report.md`, `report.json`, and `effects.csv`.
The control sweep updates those same files with the knob and mode findings. The
uniqueness comparison is relative to the other currently registered models,
not to a physical commercial pedal. A low similarity score is a useful reason
to investigate; it does not prove a circuit or algorithm is faithful. The
captures can be level-matched and auditioned when `--save-audio` is supplied.

## Interpreting results

Use the dry baseline to spot level, cable, and conversion problems before
judging effects. For drive pedals, look for useful gain-dependent harmonic
changes, responsive tone controls, and distinct normalized harmonic profiles.
For reverbs, inspect early/mid/late tail energy and CPU delta together: a loud
or long tail with high CPU needs a different trade-off from a quiet but
featureless response. The tool flags near-dry defaults, unexpectedly high CPU,
and capture clipping; listening remains necessary for noise character, musical
feel, and the quality of modulation or reverb density.

Build the editable per-pedal recommendation table from a completed run:

```powershell
.\.venv-audio-bench\Scripts\python.exe analysis\audio_bench\build_pedal_assessment.py analysis\audio_bench\runs\<run-id>\report.json
```

When only a subset of models was control-swept after a firmware change, pass
earlier control reports in chronological order. The newest reading replaces an
older result for the same model and parameter; profile metrics always come from
the first report argument:

```powershell
.\.venv-audio-bench\Scripts\python.exe analysis\audio_bench\build_pedal_assessment.py analysis\audio_bench\runs\<latest-profile-run>\report.json `
  --control-history analysis\audio_bench\runs\<earlier-control-run>\report.json `
  --control-history analysis\audio_bench\runs\<newer-control-run>\report.json
```

The pipeline scripts and authored assessment are kept in source control. Raw
timestamped measurements and WAV captures stay local because they are
regenerable and comparatively large.
