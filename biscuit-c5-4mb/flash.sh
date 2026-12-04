#!/usr/bin/env bash
# Flash Biscuit DIY C5 Dev onto an ESP32-C5 with only 4 MB flash (N4R2).
#
# Uses the STOCK bootloader and STOCK app (unchanged, so BLE / mobile-app
# pairing is identical to the official build) plus a custom 4 MB partition
# table. Nothing is patched, so the app's appended SHA-256 stays valid.
#
# Needs esptool. Install with:  pip install esptool    (gives `esptool.py`)
# Put the board in download mode if it doesn't auto-reset (hold BOOT, tap RST).

set -euo pipefail
cd "$(dirname "$0")"

PORT="${1:-}"
if [[ -z "$PORT" ]]; then
  echo "usage: ./flash.sh <serial-port>"
  echo "  e.g. ./flash.sh /dev/ttyACM0      (Linux, USB-JTAG/serial)"
  echo "       ./flash.sh COM7              (Windows)"
  echo "       ./flash.sh /dev/cu.usbmodem* (macOS)"
  exit 1
fi

# pick whichever esptool entrypoint exists
if command -v esptool.py >/dev/null 2>&1; then ESPTOOL="esptool.py";
elif command -v esptool >/dev/null 2>&1; then ESPTOOL="esptool";
else ESPTOOL="python3 -m esptool"; fi

# --flash_size keep: do NOT rewrite image headers (keeps hashes valid).
# Offsets match the official C5 manifest: bootloader 0x2000, table 0x8000, app 0x10000.
$ESPTOOL --chip esp32c5 --port "$PORT" --baud 921600 \
  write_flash --flash_mode dio --flash_freq 80m --flash_size keep \
  0x2000  bootloader.bin \
  0x8000  partitions.bin \
  0x10000 app.bin

echo
echo "Done. If it doesn't boot, tap the RST button once."
echo "Then forget 'Biscuit' in your phone's Bluetooth and re-pair in the app."
