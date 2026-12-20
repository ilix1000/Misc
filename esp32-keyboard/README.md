# ESP32-S3 Touchscreen USB Keyboard

Turns the ESP32-S3 and the 2.8" touchscreen into a USB keyboard. Plug it into a PC and tapping keys on the screen types on the PC. No drivers are needed; it shows up as a normal keyboard named "ESP32 Touch Keyboard".

Uses the same display and touch wiring as the GPS project (see `include/config.h`). The GPS and SD card aren't used.

## Layout

Three layers, switched with the bottom-left key:

- **abc**: letters. The Croatian/Serbian layout has š đ č ć ž.
- **123**: numbers and symbols.
- **Fn** (from 123): Esc, Tab, F1-F12, arrows, Home/End, PgUp/PgDn, Del/Ins, and [ ] { } \ | ~.

**Shift / Ctrl / Alt / Win**: tap once and it applies to the next key (orange outline). Tap again to lock it on (orange fill, so Shift becomes caps lock). A third tap turns it off. For example, Ctrl then C sends Ctrl+C.

A key stays held on the PC for as long as your finger is on it, so holding Backspace or an arrow repeats.

The top bar shows a rough echo of what you typed. The dot on the right is green when the PC has connected to it.

## Works in the BIOS too

It's a USB **boot keyboard**, so it also works before Windows starts: BIOS/UEFI setup, "Press F1 to continue", boot menus. USB starts first thing at power-on so the BIOS finds it in time. On old PCs, "USB Legacy Support" / "USB Keyboard Support" must be enabled in the BIOS; it usually is by default.

## Important: match the PC's keyboard layout

The device sends key positions, exactly like a real keyboard, so the PC's layout setting decides which character appears. Set `LAYOUT_HR` (Croatian/Serbian Latin QWERTZ, the default) or `LAYOUT_US` in `include/config.h` to match your PC. If the PC is set to the other layout, z/y and symbols come out wrong.

## Flashing

Flash `release/esp32-keyboard-n16r8-merged.bin` (or `-n8r2-`) to address `0x0`, e.g. with https://espressif.github.io/esptool-js/

- **Use the board's native USB port**: on boards with two ports, the one labelled `USB` (not `COM`/`UART`). That's the port that becomes the keyboard.
- Once this firmware runs, the native port is a keyboard, not a serial port. To flash again, **hold BOOT, tap RESET, release BOOT**, then flash. Or flash through the `COM`/`UART` port if your board has one.

## Build from source

```
pio run -t upload            # N16R8
pio run -e esp32-s3-n8r2 -t upload
```
