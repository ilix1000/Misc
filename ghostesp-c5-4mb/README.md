# GhostESP — generic ESP32-C5 (runs on N4R2, 4 MB)

Open-source alternative to Biscuit for this board. Unlike Biscuit, GhostESP runs
on no-PSRAM 4 MB ESP32s, so it works on the N4R2 (where Biscuit's PSRAM-required
scanner builds crash). **Does NOT use the Biscuit mobile app** — GhostESP is
driven over USB serial, its own web UI, the GhostESP Control App, or a Flipper.

- Source: GhostESP-Revival/GhostESP **v2.2.2**, asset `esp32c5-generic-v01.zip`
  sha256 `2d5aa64dcc3806458918df5a4a36e498273cf7058fd08ee60f745d3feafb6fcc` (verified).
- Stock binaries, unmodified. Already a native 4 MB build:
  nvs 28K · app0 3968K @0x10000 · coredump 64K — ends exactly at 4 MB.

## Flash
ESPFlash (phone): `ghostesp_c5_generic_merged.bin` → address **0x0**, As Raw,
Chip **ESP32-C5**, Compress **OFF**.

esptool: `esptool.py --chip esp32c5 -p <PORT> -b 921600 write_flash
--flash_size keep 0x0 ghostesp_c5_generic_merged.bin`
(or separate: 0x2000 bootloader.bin, 0x8000 partitions.bin, 0x10000 firmware.bin)

## Using it
- **Serial CLI:** open the serial monitor at 115200 and type `help`.
- **Web UI / Control App:** see https://docs.ghostesp.net (Companion Tools).
