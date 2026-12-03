# Standalone microSD tests

These temporary firmware targets do not compile or modify either production application. Each test mounts its card, prints capacity and the root directory, writes and verifies `chimera_sd_test.txt`, deletes it, and reports `RESULT: PASS` or `RESULT: FAIL`.

Use a FAT32-formatted microSD card. Back up important card contents before testing.

## ESP32 SPI card

Wiring used by the carrier: GPIO18 SCK, GPIO19 MISO, GPIO23 MOSI, and GPIO5 CS.

```powershell
cd firmware\tests\esp32_sd_card
pio run -t upload
pio device monitor -b 115200
```

If automatic upload-port detection fails, append `--upload-port COM8` to the upload command. Press ESP32 RESET after opening the monitor if the result is not visible.

Restore the production ESP32 firmware afterward:

```powershell
cd firmware\esp32
pio run -t upload
```

## Daisy Seed SDMMC card

The test uses Daisy SDMMC1 in 4-bit mode: PC12 CLK, PD2 CMD, and PC8-PC11 DAT0-DAT3. USB serial output uses the Daisy Seed's USB connector. A solid user LED also indicates success; a slow blink indicates SDMMC initialization failure.

Build and upload through the installed Daisy QSPI bootloader:

```powershell
cd firmware\tests\daisy_sd_card
make clean
make
make program-dfu
```

Open the Daisy USB serial port at 115200 baud after the application starts. `hw.StartLog(true)` waits for the serial connection before running the test.

Restore the production Daisy firmware afterward:

```powershell
cd firmware\daisy
make clean
make
make program-dfu
```
