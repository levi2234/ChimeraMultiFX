# Pedal Model Validation Pipeline

Use this pipeline for each new pedal model. It combines focused effect tests,
checks shared by every registered effect, and a Daisy firmware build. A passing
build proves integration and runtime safety; it does not prove that the model
sounds like a particular reference pedal.

## Before DSP work

Create `analysis/effects/<effect-slug>/design.md` from the
`daisy-pedal-designer` skill template. Complete these before tuning:

- State whether the target is measured, circuit modeled, circuit inspired, or
  creative, and cite the sources used.
- Define the controls, signal path, expected resource use, and known limits.
- Choose at least one measurable behavior that could show the model is wrong.
  Pick metrics for the effect family: response/center frequency, clipping
  onset and harmonics, attack/release, pitch/latency, delay timing/decay, or
  modulation range.
- Record the stimulus, control settings, target, tolerance, and evidence source
  in the acceptance table before implementation.
- Add an allowlist entry for the authored design record in `analysis/.gitignore`
  so it is included in version control; keep regenerable scratch output ignored.

Do not treat a generic finite-output test as evidence for the pedal's defining
character. For high-gain pedals, include a no-signal/noise test and a quiet-note
test. For any intended cleanup behavior, test a low-to-high input-level sweep.

## Automated gates

From the repository root, run:

```powershell
python firmware/daisy/Utils/run_pedal_validation.py
```

The command:

1. Compiles and runs `dsp_model_smoke_test.cpp` with the host C++ compiler.
2. Runs effect-specific character measurements already in that suite.
3. Checks every registered effect for unique registry names, category agreement,
   complete and in-range parameter metadata, advertised parameter names,
   setter/getter bounds, and finite bounded output.
4. Reinitializes each registered effect at 44.1 and 48 kHz, sweeps all numeric
   controls between their endpoints, and processes silence, DC, a guitar-range
   sine, and bounded extreme samples.
5. Removes only the generated `firmware/daisy/build` directory and rebuilds the
   Daisy firmware. (The Python cleanup keeps this reproducible on Windows,
   where the Makefile's Unix `rm` command may not be present.)

For a quick iteration that does not need the ARM toolchain:

```powershell
python firmware/daisy/Utils/run_pedal_validation.py --host-only
```



## Per-pedal acceptance tests

Add the new effect's discriminating assertions to the existing DSP smoke suite,
or make a focused adjacent host test if the suite becomes hard to navigate.
Prefer objective measurements over snapshots of output samples. Use coherent
tones or direct sine/cosine projections, discard warmup, keep input level and
latency alignment consistent, and preserve the measured results in the design
record.

After the focused test passes, rerun the full command above. Do not reduce a
predeclared tolerance just to make the implementation pass. If it fails, record
the mismatch, likely cause, and next model change. After five focused attempts
at the same mismatch, reconsider the DSP architecture or the evidence.

## Hardware and listening gate

When the device is available, query `info` and `effect <name>` over Daisy USB
serial to confirm registry and parameter metadata. Compare to a reference unit
only with level-matched settings and identical stimuli. Listen for behavior the
measurements cannot capture, including noise, feel, artifacts, and control
response. For stateful or CPU-heavy models, record worst-case CPU load, memory,
latency, and underrun behavior at the maximum intended chain size. Keep measured,
listening, and inferred evidence separate in the design record. An untested
perceptual match remains uncertain even when the automated gates pass.

The Daisy firmware build does not flash hardware. Flash only when requested.
