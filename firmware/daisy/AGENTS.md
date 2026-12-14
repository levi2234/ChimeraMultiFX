# ChimeraMultiFX Daisy Firmware Agent Guide

## Project Purpose

This workspace contains the Daisy Seed firmware for ChimeraMultiFX: a real-time, serial-controlled multi-effect audio router for the Electrosmith Daisy Seed / STM32H750.

The firmware is built around dynamically adding, removing, routing, and parameterizing mono effects at runtime over a shared serial command profile. The same newline-terminated ASCII protocol is accepted from USB CDC and from the ESP32 control bridge over USART1. The audio callback is intentionally small: it reads stereo input, asks the router to process it, and writes stereo output.

## Main Entry Points

- `main.cpp`: hardware initialization, USB CDC receive callback, ESP32 UART polling, audio callback, main loop, deferred serial actions.
- `SerialController.h`: human-readable USB serial command parser and dispatcher.
- `Router.h`: four-lane effect routing engine, lane input/output selection, lane-to-lane feeds, effect slot management.
- `Effect.h`: base effect interface and parameter metadata contract.
- `include/effects/**`: header-only effect implementations grouped by category.
- `Makefile`: firmware build configuration. `CPP_SOURCES = main.cpp`; effects are included through headers.
- `SerialPCInterface.py`: simple Python serial terminal for sending commands to the device.

## Runtime Architecture

`main.cpp` owns these globals:

- `DaisySeed hw`
- `Router router`
- `SerialController serial`

Serial receive flow:

1. USB CDC bytes arrive through `UsbRxCallback()` from `hw.usb_handle`.
2. ESP32 bridge bytes are polled from `esp_uart` in the main loop.
3. Each transport is buffered independently so interleaved USB and UART bytes cannot corrupt a command.
4. `SerialController` buffers each frame until newline or carriage return.
5. A complete command is tokenized and dispatched through the same command handlers; its reply returns only on the originating transport.

Audio flow:

1. `AudioCallback()` receives input block buffers.
2. For each sample, it calls `router.Process(in[0][i], in[1][i])`.
3. Router resolves each lane's configured source and processes lanes in order.
4. A split on lane 0 or 2 processes that lane's prefix once, then sends copies
   through the remaining effects on Path A and the paired Path B lane.
5. Lane outputs are summed to `out1` and/or `out2`. Default lane routes pass
   input 1 to output 1 and input 2 to output 2, even when their effect chains
   are empty; lanes 2-3 start unpatched.

Deferred actions:

- Commands that reset or otherwise disrupt USB must not execute directly inside `UsbRxCallback()`.
- `SerialController::ProcessPendingActions()` is called from the main loop for deferred work such as rebooting to DFU.

## Serial Command Interface

Commands are newline-terminated ASCII strings. They are transport-neutral: USB CDC direct tests, ESP32 UART bridge forwarding, and ESP32 HTTP endpoints should all exercise the same command parser on the Daisy. Current command families:

- `add <lane> <effect>`
- `insert <lane> <slot> <effect>`
- `remove <lane> <slot>`
- `swap <lane> <slotA> <slotB>`
- `move <from_lane> <from_slot> <to_lane> <to_slot>`
- `set <lane> <slot> <param> <value>`
- `get <lane> <slot> <param>`
- `bypass <lane> <slot> <0|1>`
- `clear <lane>`
- `route <lane> <input> <output>`
- `split <even-lane> <slot>` / `unsplit <even-lane>`
- `connect <source-lane> <source-slot> <target-lane> <target-slot>` / `disconnect <lane> <slot>`
- `level <lane> <value>`
- `params <lane> <slot>`
- `status`
- `info`
- `effect <effect>`
- `ping`
- `dfu`

Effect names are advertised dynamically by `info` from `EffectRegistry`. The current catalog includes `boost`, `TubeScreamer`, `KlonCentaur`, `BigMuffPi`, `FulltoneOCD`, modulation effects, dynamics effects, and filters.

Input names:

- `none`, `in1`, `in2`, `mix`, `lane0`, `lane1`, `lane2`, `lane3`

Output names:

- `out1`, `out2`, `both`, `none`

Routing behavior:

- Defaults are lane 0 `in1 -> out1`, lane 1 `in2 -> out2`, and lanes 2-3 `none -> none`.
- A lane may read a hardware input or an earlier lane. Later/self-lane feeds are rejected to keep the sample graph acyclic.
- `split <lane> <slot>` splits even-numbered Path A lanes (0 or 2) to the following Path B lane. Effects before the slot are shared once; Path A's suffix and all of Path B then process separate copies. The paired Path B input selector is ignored while the split is active.
- Several lanes may read the same input to create parallel branches. Their outputs are summed at the selected hardware output; `level` balances branches.
- `both` duplicates a lane's mono signal to outputs 1 and 2. `none` suppresses the physical output while leaving the lane available to a later lane.
- Input `mix` averages hardware inputs 1 and 2 to mono. With no routed lanes, the router outputs silence rather than falling back to a hidden dry path.

Important serial implementation notes:

- `SerialController::MAX_TOKENS` is 8, so keep new commands short or increase it deliberately.
- Replies are sent through `SendBuffer()` only to the transport that issued the command. Direct `Feed()` callers retain the legacy broadcast behavior.
- `status`, `info`, and `effect <effect>` should emit valid single-line JSON for host tooling.
- `effect <effect>` returns parameter metadata for one effect.
- `ping` is the cheapest link check and should reply with `PONG`.
- The `dfu` command should only request DFU, not reset immediately from the USB callback.

## Daisy Communication Profile

Use this profile when interpreting Daisy/ESP32 bridge behavior:

- USB CDC and ESP32 UART are peer command transports with independent framing state and shared command handlers.
- The ESP32 bridge prefixes UART commands with an `@XXXXXXXX` request ID. The Daisy echoes that ID so delayed replies can be rejected; untagged commands remain supported.
- The ESP32 bridge forwards HTTP commands such as `ping`, `info`, `status`, and `add 0 delay` to the Daisy over UART, then returns the Daisy reply body.
- Command framing is newline or carriage-return terminated ASCII; there is no binary packet framing on the Daisy side.
- Replies must be short, newline-terminated text. JSON replies should stay on one line so bridge clients can read exactly one response.
- Daisy USART1 is configured at 115200 baud with Daisy `D13` / `PB6` as TX and `D14` / `PB7` as RX.
- Current intended wiring is Daisy physical pin 14 / `D13` / `PB6` / USART1 TX -> ESP32 GPIO16 / UART2 RX, Daisy physical pin 15 / `D14` / `PB7` / USART1 RX <- ESP32 GPIO17 / UART2 TX, plus shared GND.
- If bridge commands fail, distinguish parser failures from transport failures: test direct Daisy USB serial first, then ESP32 UART2 loopback, then ESP32 HTTP forwarding.
- Before reconnecting Daisy after flashing ESP32 bridge firmware, disconnect Daisy and jumper ESP32 GPIO17 to GPIO16, then check `http://192.168.4.1/api/uart2/loopback` for `OK uart2 loopback`.
- Use `Utils/bridge_protocol_test.py` for validation. With direct Daisy USB serial, run `python Utils/bridge_protocol_test.py --serial-port COM9` from `firmware/daisy` and adjust the COM port as needed. Add `--with-http` to include ESP32 bridge checks. With the PC connected to the `ChimeraMultiFX` AP, `python Utils/bridge_protocol_test.py` checks `/health`, `/api/bridge/selftest`, and forwarded Daisy commands.
- Repository memory may contain older UART0 wiring notes; prefer the checked-in Daisy README and `main.cpp` if they differ.

## Router Contract

`Router` has:

- `MAX_LANES = 4`
- `MAX_SLOTS = 8`
- `Lane lanes[MAX_LANES]`

Each lane has:

- `Effect* slots[MAX_SLOTS]`
- `count`
- `level`
- `active`
- `input`
- `output`
- `split_slot` (`-1` when unsplit; otherwise the number of shared Path A effects)
- `last_out`

Lane-to-lane routing may only consume an earlier lane's `last_out`. While a
paired split is active, the odd-numbered Path B lane receives the shared Path A
signal and ignores its saved standalone input.

An effect input may instead be patched directly from an earlier effect. The
target's default serial predecessor is replaced, while the source retains its
serial fan-out. The router stores source effect pointers alongside cached lane
and slot coordinates so connections follow effect moves and are cleared when a
source is removed. Lane/slot ordering rejects cycles.

Memory ownership:

- `SerialController::CreateFromName()` dynamically allocates effects with `new`.
- Commands that remove or clear effects must delete owned pointers before removing them from lanes.
- `Router::Lane::Remove()` and `Clear()` only alter slots/count; they do not delete effects.

## Effect Contract

All effects derive from `Effect` in `Effect.h` and must implement:

- `Init(float sample_rate)`
- `Process(float in)`
- `GetName() const`
- `GetCategory() const`

Optional but expected for serial/UI integration:

- `SetParam(const char* name, float value)`
- `GetParam(const char* name)`
- `SetBoolParam(const char* name, bool value)`
- `GetBoolParam(const char* name)`
- `GetParamList() const`
- `GetParamCount() const`
- `GetParamInfo(int index, EffectParamInfo& info) const`

`Tick(float in)` wraps `Process()` with per-effect bypass behavior. Effects should generally put audio processing in `Process()` and rely on `Tick()` for bypass.

When adding a new effect:

1. Add the header under the appropriate `include/effects/<category>/` folder.
2. Include it and add one descriptor to `include/core/EffectRegistry.h`. The
   serial `add`, `insert`, and `info` paths use this registry; do not add a
   second effect map to `SerialController.h`.
3. Implement useful parameter metadata so host tools can build controls.
4. Add a design record under `analysis/effects/<effect-slug>/` and focused
   signal-character tests in `Utils/dsp_model_smoke_test.cpp`.
5. Add the UI label, icon, color, category, and subcategory in
   `frontend/src/effects.js` so the effect is discoverable in the drawer.
6. Run `python firmware/daisy/Utils/run_pedal_validation.py` from the
   repository root for the host DSP suite and a clean Daisy firmware build.

## Build And Flash

Primary workspace path:

```bash
cd firmware/daisy
```

Build firmware:

```bash
make clean; make
```

Build dependencies if needed:

```bash
cd deps/libDaisy && make
cd ../DaisySP && make
```
The Makefile targets `BOOT_QSPI`. Read `README.md` for the distinction
between the Daisy bootloader's QSPI DFU and the STM32 ROM's internal-flash
DFU. For normal updates, enter the Daisy bootloader's QSPI DFU, confirm it
with `dfu-util -l`, then run:

```bash
python Utils/enter_dfu.py --port COMx
dfu-util -l
make program-dfu
```

The USB device must expose external QSPI flash at `0x90000000`; STM32 ROM DFU
cannot upload the QSPI application. Use `make program-boot` only when the
Daisy bootloader itself needs installing or recovery. `make program` is not
the upload path for this QSPI application.

VS Code tasks exist for:

- `build`
- `build_and_program`
- `build_and_program_dfu`
- `build_all`
- `build_all_debug`
- `program`
- `program-dfu`
- `build_libdaisy`
- `build_daisysp`

Use `build` for normal validation after code changes.

## DFU Notes

The Makefile is configured as `APP_TYPE = BOOT_QSPI`, and `program-dfu`
writes the application to external QSPI. The serial `dfu` command requests
the Daisy bootloader's persistent DFU mode using:

```cpp
daisy::System::ResetToBootloader(
    daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
```

Do not call that reset directly inside `UsbRxCallback()` or directly inside command dispatch called by the USB callback. Request it, return from the callback, then handle reset from the main loop after a short delay so the USB acknowledgement and host disconnect can settle.

## Python Serial Host

`SerialPCInterface.py` opens `COM9` at `115200` baud by default. Change the COM port as needed for the machine.

Run from `firmware/daisy`:

```bash
python SerialPCInterface.py
```

The script sends newline-terminated commands and drains the immediate response.

## Coding Guidelines For Agents

- Keep audio callback work deterministic and allocation-free.
- Do not allocate or delete effects in the audio callback.
- Treat serial command handling as host-control code, not audio-rate code.
- Keep command responses short and newline-terminated.
- Be careful with dynamic allocation; this firmware currently uses `new`/`delete` for effects, but avoid adding background allocation churn.
- Preserve the header-only effect pattern unless intentionally refactoring the build.
- Prefer existing libDaisy and DaisySP primitives over hand-rolling hardware/DSP utilities.
- Avoid broad formatting churn; existing files have uneven formatting in places.
- After firmware edits, run the `build` task or `make clean; make`.
- Do not assume README architecture details are fully current; verify against `main.cpp`, `SerialController.h`, `Router.h`, and `Effect.h`.
