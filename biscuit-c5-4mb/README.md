# Biscuit DIY C5 Dev — 4 MB flash port (ESP32-C5 **N4R2**)

A repackaging of the official **Biscuit DIY C5 Dev** firmware (CodeHedge, v1.4.16)
so it fits an ESP32-C5 module with only **4 MB flash** (the N4R2 variant:
4 MB flash + 2 MB PSRAM), instead of the 8 MB the official build requires.

**The app and mobile-app / BLE compatibility are unchanged.** The actual
firmware binary is the official one, byte-for-byte. Only the flash *partition
layout* was changed to fit 4 MB. Your phone pairs with it exactly as it would
with an official 8 MB board.

## Why this was needed

The official build ships an 8 MB layout with two 4032 KB OTA app slots — the
second slot starts at the 4 MB mark, so it can't physically exist on a 4 MB
chip. But the app itself is only ~1.9 MB, so it fits in 4 MB easily. This port
drops the second (unused) OTA slot:

| Partition | Offset | Size | Purpose |
|-----------|--------|------|---------|
| nvs | 0x9000 | 20 KB | settings |
| otadata | 0xE000 | 8 KB | boot select |
| ota_0 | 0x10000 | 4032 KB | the app (fills flash to exactly 4 MB) |

## Files

- `bootloader.bin` — stock, unchanged
- `app.bin` — stock Biscuit v1.4.16 app, unchanged (SHA-256 intact)
- `partitions.bin` — **custom 4 MB** table (the only changed piece)
- `partitions.csv` — human-readable source of the above
- `flash.sh` — one-command flasher (needs `esptool`)
- `manifest-4mb.json` — for flashing with a local esp-web-tools page

## How to flash

### Option A — esptool (recommended)

```bash
pip install esptool
./flash.sh /dev/ttyACM0        # Linux
./flash.sh COM7                # Windows
./flash.sh /dev/cu.usbmodem101 # macOS
```

Or the raw command:

```bash
esptool.py --chip esp32c5 --port <PORT> --baud 921600 \
  write_flash --flash_mode dio --flash_freq 80m --flash_size keep \
  0x2000 bootloader.bin  0x8000 partitions.bin  0x10000 app.bin
```

### Option B — browser flasher

The official flasher at `flasher.biscuitshop.us` loads its own 8 MB partition
files and can't be pointed at these. To use a browser instead, serve this
folder locally with any esp-web-tools page using `manifest-4mb.json`:

```bash
python3 -m http.server 8000   # then open an esp-web-tools install-button page
```

## After flashing

1. Tap **RST** once if it doesn't boot on its own.
2. In your phone's Bluetooth settings, **forget "Biscuit"**, then re-pair from
   the Biscuit app (pairing is reset by a fresh flash).

## Notes / limits

- **No in-app OTA updates.** With a single app slot there's no second slot to
  OTA into. Normal use (scanning, BLE, the mobile app) is unaffected; you just
  re-flash with this method to update. This is the only trade-off of 4 MB.
- The bootloader and app image headers have been patched from 8 MB to 4 MB and
  their appended SHA-256 digests recomputed. This is required: the ESP32-C5
  aborts at boot (`spi_flash ... Probe failed`) if the header flash size is
  larger than the real chip. `--flash_size keep` in the flash command is then
  correct — the images are already set to 4 MB, so esptool must not touch them.
- Captures (PCAP, etc.) are written to the SD card, not flash, so the smaller
  flash doesn't reduce storage.
- Built from official binaries: Biscuit DIY C5 Dev **v1.4.16**
  (CodeHedge `diy_node_web_flasher`, `resources/BISCUIT/CURRENT`).

This repackaging only rearranges the flash map; it ships CodeHedge's unmodified
firmware. All firmware rights remain with CodeHedge.
