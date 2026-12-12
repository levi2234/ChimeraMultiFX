# ESP32 control firmware

This firmware runs on the ESP32 and provides the pedal's control surface, Wi-Fi bridge, and browser UI host.

## What it does

- Connects to Wi-Fi and exposes a small HTTP/WebSocket API
- Bridges serial commands to the Daisy Seed over UART
- Reads four active-low footswitches on MCP23017 GPA0-GPA3 over I2C
- Saves and loads complete presets from the ESP32 SD card
- Serves the frontend from LittleFS so the UI can run without Node.js on the device

## Setup

1. Copy [firmware/esp32/src/wifi_credentials.example.h](firmware/esp32/src/wifi_credentials.example.h) to [firmware/esp32/src/wifi_credentials.h](firmware/esp32/src/wifi_credentials.h).
2. Add your local 2.4 GHz Wi-Fi credentials to the new file.
3. Install PlatformIO.

## Footswitch wiring and assignments

Connect the MCP23017 SDA and SCL lines to ESP32 GPIO21 and GPIO22. Connect four normally-open momentary switches from GPA0-GPA3 to ground. The firmware enables the MCP23017 pull-ups, discovers addresses `0x20` through `0x27`, and debounces each switch.

By default, switches 1-4 toggle slots 1-4 in lane 1. Long-press an effect and select its `F+`/`F#` action to open the assignment panel. Select `+ Assign`, then press a physical footswitch within 20 seconds. Learning adds the effect to that switch, so one switch can independently invert several effects. Select an `F# ×` chip to remove only that switch/effect mapping. Saved board patches also have a `+ FSW` control; assign one to recall its complete effect on/off state in one Daisy command. A patch recall replaces the other actions assigned to that same switch so the resulting patch state stays exact. Patch recall assignments and effect mappings are stored in ESP32 NVS across restarts.

## SD presets

Connect the SD card over SPI using CS GPIO5, SCK GPIO18, MISO GPIO19, and MOSI GPIO23. The optional SD subsystem never blocks normal startup. When writable storage is available, the firmware creates `/presets` automatically.

Select the bank/slot mark in the top-left of the UI to browse banks 1-99 and slots A-D. A preset stores its ID and name, BPM, all four lane routes and levels, the ordered effects with parameters and bypass states, compatible board patches, and footswitch assignments. Theme choices, open panels, diagnostics, CPU readings, and other transient browser state are not stored. Existing slots require overwrite confirmation. Interrupted overwrites retain a recoverable backup which is restored on the next boot.

## Build and upload

```bash
cd frontend
npm install
npm run build

pio run --target uploadfs
```

### Upload steps

1. Connect the ESP32 board over USB.
2. Build the frontend assets if you changed the UI:
   ```bash
   cd frontend
   npm install
   npm run build
   ```
3. Upload the firmware:
   ```bash
   cd ../firmware/esp32
   pio run --target upload
   ```
4. Upload the web UI files to LittleFS:
   ```bash
   pio run --target uploadfs
   ```
5. Open the serial monitor if you want to confirm startup:
   ```bash
   pio run --target monitor
   ```

- `upload` flashes the ESP32 firmware.
- `uploadfs` updates the web UI assets in LittleFS.
- `pio run --target buildfs` builds the filesystem image without uploading it.

## Useful endpoints

- `GET /health`
- `GET /api/v1/system` — versioned system, Wi-Fi, storage, and bridge status
- `POST /api/v1/system/restart/daisy` — restart the Daisy audio engine
- `POST /api/v1/system/restart/esp32` — restart the ESP32 controller
- `GET /api/v1/footswitches` — MCP23017 status, current assignments, and active learn target
- `POST /api/v1/footswitches?button=0&lane=0&slot=0` — add one switch/effect mapping
- `DELETE /api/v1/footswitches?button=0&lane=0&slot=0` — remove one switch/effect mapping
- `POST /api/v1/footswitches/learn?lane=0&slot=0` — wait up to 20 seconds for the next footswitch press and add it
- `POST /api/v1/footswitches?button=0&type=patch_select&patch_key=0123abcd&mask=0000000f` — assign a switch to recall a patch mask
- `POST /api/v1/footswitches/learn?type=patch_select&patch_key=0123abcd&mask=0000000f` — learn a switch for a patch mask
- `DELETE /api/v1/footswitches/learn` — cancel active assignment learning
- `GET /api/v1/presets` — list stored preset IDs and names
- `GET /api/v1/presets?id=1A` — retrieve a preset
- `POST /api/v1/presets?id=1A` — save, rename, or overwrite a preset document
- `DELETE /api/v1/presets?id=1A` — permanently remove a preset document
- `GET /api/daisy/command?cmd=ping`
- `GET /api/bridge/selftest`

Restart actions require confirmation in the browser UI. The LAN API is not authenticated yet, so do not expose the controller outside a trusted network.

After boot, the board prints its IP address to the serial monitor. Use that address for the UI and API.

## Quick troubleshooting

If the Daisy bridge times out, run the protocol test from [firmware/daisy/Utils/bridge_protocol_test.py](firmware/daisy/Utils/bridge_protocol_test.py) and verify the UART wiring and ground connection between the two MCUs.

The bridge automatically tags UART requests with a request ID and ignores replies from older transactions. It also falls back to the legacy untagged protocol when paired with older Daisy firmware, but updating both devices is recommended.

After a timeout, recovery fully restarts UART2. It briefly drives TX low to signal a break to a powered Daisy, then releases TX before restarting so an unpowered Daisy cannot be back-powered through its UART input.
