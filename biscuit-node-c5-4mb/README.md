# Biscuit Node (ESP32-C5) — stock, runs on 4 MB N4R2

Why this instead of the DIY C5 Dev build: every full Biscuit **scanner** build
(DIY C5 Dev, XIAO, T-Dongle, Waveshare, AWOK) is compiled to **require PSRAM**.
On the N4R2 the PSRAM doesn't initialize in the mode the firmware expects
(`quad_psram: not connected / wrong line mode`), so a PSRAM allocation returns
NULL and the app **panics (Store access fault) right as the phone connects**.
Closed-source, so PSRAM can't be disabled.

**Biscuit Node** is the one build with **no PSRAM requirement**, and it already
ships a **native 4 MB** layout (dual OTA 1920 K + spiffs + coredump). These are
the stock CodeHedge binaries, unmodified — only bundled here as a merged image.

## Flash (ESPFlash on phone, or esptool)
- `biscuit_node_c5_4mb_merged.bin` → address **0x0**, As Raw, Chip **ESP32-C5**,
  Compress **OFF**.
- esptool: `esptool.py --chip esp32c5 -p <PORT> -b 921600 write_flash
  --flash_size keep 0x0 biscuit_node_c5_4mb_merged.bin`

Source: CodeHedge `diy_node_web_flasher`, Biscuit Node **v1.2.6**.
