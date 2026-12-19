# ESP32-S3 Touchscreen GPS

A handheld GPS with three screens, picked from the tab bar at the bottom:

- **INFO**: latitude/longitude, altitude, speed, course, time, date, satellites and HDOP
- **MAP**: offline map from tiles on the SD card, showing your position, heading and waypoints, with +/- zoom buttons
- **NAV**: saves waypoints and shows an arrow, distance, bearing and ETA to the selected one

## Parts

- ESP32-S3 board **with PSRAM** (e.g. N16R8 or N8R2 dev kit)
- NEO-6M or NEO-M8N GPS module, with its antenna facing the sky
- SPI TFT with XPT2046 touch: ILI9341 (2.4"/2.8"), ST7789 or ILI9488 (3.5")
- microSD card (FAT32) in the screen module's SD slot

## Wiring

All pins can be changed in `include/config.h`.

| Screen pin | ESP32-S3 | | SD slot pin | ESP32-S3 |
|---|---|---|---|---|
| VCC | 3.3V (or 5V if the board has a regulator) | | SD_CS | 15 |
| GND | GND | | SD_SCK | 16 |
| CS | 10 | | SD_MOSI | 17 |
| RESET | 8 | | SD_MISO | 18 |
| DC / RS | 9 | | | |
| SDI / MOSI | 11 | | **GPS pin** | **ESP32-S3** |
| SCK | 12 | | VCC | 3.3V or 5V |
| LED | 7 (or 3.3V) | | GND | GND |
| SDO / MISO | 13 | | TX | 4 |
| T_CLK | 12 (same as SCK) | | RX | 5 |
| T_DIN | 11 (same as MOSI) | | | |
| T_DO | 13 (same as MISO) | | | |
| T_CS | 6 | | | |
| T_IRQ | not connected | | | |

GPS TX goes to ESP32 RX (pin 4), and GPS RX goes to ESP32 TX (pin 5): the wires cross over.

## Build and flash

1. Install [PlatformIO](https://platformio.org/) (the VS Code extension, or `pip install platformio`).
2. Open `include/config.h` and choose your screen type (`PANEL_ILI9341` / `PANEL_ST7789` / `PANEL_ILI9488`). Set `UTC_OFFSET_MIN` for your time zone and `DEFAULT_LAT`/`DEFAULT_LON` for your area.
3. Plug in the board and run:
   ```
   pio run -t upload            # N16R8 board (default)
   pio run -e esp32-s3-n8r2 -t upload   # N8R2 board
   pio device monitor           # optional: debug output
   ```
4. On first boot it asks you to **calibrate the touchscreen**: tap the arrow in each corner. To recalibrate later, hold a finger on the screen while it boots.

## Offline maps

The map reads standard 256x256 tiles from the SD card: `/tiles/<zoom>/<x>/<y>.png` (or `.jpg`).

Download tiles for your area on a PC with `tools/download_tiles.py`. You need a tile provider that allows offline use, usually with a free API key. MapTiler, Thunderforest and Stadia Maps are common options; check their terms before downloading. **Don't use tile.openstreetmap.org**: its policy forbids bulk downloading. You can also make your own tiles from OpenStreetMap data with free tools like Maperitive or QGIS ("Generate XYZ tiles"), which is free and has no limits.

```
python3 tools/download_tiles.py --lat 48.8584 --lon 2.2945 --radius-km 5 \
    --zoom 10-16 --out /path/to/sdcard \
    --url "https://api.maptiler.com/maps/streets-v2/256/{z}/{x}/{y}.png?key=YOUR_KEY"
```

A 5 km radius at zoom 10-16 is roughly 1,000 tiles, or about 15-30 MB.

## Tips

- **First fix takes 30 s to a few minutes**, and only works outdoors or by a window. The NEO-6M's blue LED starts blinking once it has a fix.
- **"No GPS data"** on the INFO screen means nothing is arriving over serial. Check that TX/RX are crossed and the baud rate is 9600.
- **The arrow on NAV**: the NEO-6M has no compass, so heading comes from your movement. While you walk, "up" is the direction you're going. When you stand still, the arrow is drawn north-up.
- **Wrong colours**: set `PANEL_INVERT` or `PANEL_BGR` to `true` in `config.h`.
- **Waypoints**, zoom level, last position and touch calibration are stored in flash and survive power-off.
