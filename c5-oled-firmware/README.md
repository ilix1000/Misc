# C5 OLED Tool — v0.1

From-scratch ESP32-C5 firmware with a local OLED UI (no PSRAM needed, no WiFi AP
needed — unlike Biscuit/GhostESP). Built for the N4R2 (4 MB, no PSRAM).

Compiles clean (RAM 17.7%, Flash 33%) with ~260 KB heap free — plenty of headroom.

## Features (v0.1)
- 3-button menu on an SSD1306 128x64 I2C OLED
- WiFi scanner (SSID / RSSI / channel + detail)
- BLE scanner (NimBLE 2.x) — names / MAC / RSSI
- nRF24 2.4 GHz spectrum scan (1-3 modules, auto-detected)
- nRF24 promiscuous sniff (channel hopping)
- nRF module detect screen
- Deauth detector (passive / defensive)
- Deauth attack (targeted; authorized testing only)

## Flash
`dist/c5_oled_tool_v0.1_merged.bin` → ESPFlash: Chip **ESP32-C5**, address
**0x0**, As Raw, Compress **OFF**. Or esptool:
`esptool.py --chip esp32c5 -p <PORT> -b 921600 write_flash --flash_size keep 0x0 dist/c5_oled_tool_v0.1_merged.bin`

## Wiring
See `WIRING.md`. All pins are `#define`s in `src/config.h` — change + rebuild if needed.

## Build from source
PlatformIO: `pio run` (uses the pioarduino platform for C5).

Authorized security testing / research use only.
