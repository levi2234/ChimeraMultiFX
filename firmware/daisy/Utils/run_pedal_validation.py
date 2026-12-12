#!/usr/bin/env python3
"""Run the repeatable host DSP and Daisy firmware validation gates."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile


REPO_ROOT = Path(__file__).resolve().parents[3]
DAISY_DIR = REPO_ROOT / "firmware" / "daisy"
SMOKE_TEST = DAISY_DIR / "Utils" / "dsp_model_smoke_test.cpp"


def run_step(label: str, command: list[str], cwd: Path) -> None:
    print(f"\n=== {label} ===", flush=True)
    print("$ " + shlex.join(command), flush=True)
    subprocess.run(command, cwd=cwd, check=True)


def compiler_command(override: str | None) -> list[str]:
    configured = override or os.environ.get("CXX") or "g++"
    command = shlex.split(configured, posix=os.name != "nt")
    if not command or shutil.which(command[0]) is None:
        raise RuntimeError(
            f"C++ compiler '{configured}' was not found; install g++/clang++ or pass --compiler"
        )
    return command


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--compiler",
        help="host C++ compiler command (defaults to CXX, then g++)",
    )
    parser.add_argument(
        "--host-only",
        action="store_true",
        help="run the host DSP suite without rebuilding Daisy firmware",
    )
    args = parser.parse_args()

    try:
        cxx = compiler_command(args.compiler)
        with tempfile.TemporaryDirectory(prefix="chimera-pedal-validation-") as temp_dir:
            executable = Path(temp_dir) / ("dsp_model_smoke_test.exe" if os.name == "nt" else "dsp_model_smoke_test")
            run_step(
                "Compile host DSP suite",
                cxx + [
                    "-std=c++17",
                    "-O2",
                    "-I.",
                    "-Iinclude",
                    str(SMOKE_TEST.relative_to(DAISY_DIR)),
                    "-o",
                    str(executable),
                ],
                DAISY_DIR,
            )
            run_step("Run DSP character, registry, and stability checks", [str(executable)], DAISY_DIR)

        if args.host_only:
            print("\nPedal validation passed (host-only).", flush=True)
            return 0

        make = shutil.which("make")
        if make is None:
            raise RuntimeError("make was not found; install GNU Make or rerun with --host-only")
        build_dir = DAISY_DIR / "build"
        if build_dir.exists():
            if build_dir.resolve().parent != DAISY_DIR.resolve() or build_dir.name != "build":
                raise RuntimeError(f"refusing to remove unexpected Daisy build path: {build_dir}")
            if build_dir.is_dir():
                shutil.rmtree(build_dir)
            else:
                build_dir.unlink()
        print("\n=== Clean Daisy build ===\nRemoved firmware/daisy/build", flush=True)
        run_step("Build Daisy firmware", [make], DAISY_DIR)
        print("\nPedal validation passed (host DSP and Daisy firmware).", flush=True)
        return 0
    except subprocess.CalledProcessError as error:
        print(f"\nPedal validation failed with exit code {error.returncode}.", file=sys.stderr)
        return error.returncode or 1
    except RuntimeError as error:
        print(f"Pedal validation could not start: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
