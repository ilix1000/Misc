# Wiring — C5 OLED Tool (ESP32-C5-DevKitC)

All pins are defined in `src/config.h`. Change them there and rebuild if your
layout differs. Avoid strapping pins (GPIO2, GPIO7, GPIO27, GPIO28) and the
USB-JTAG pins (GPIO13/14) for your own peripherals.

## SSD1306 OLED (I2C)
| OLED | ESP32-C5 |
|------|----------|
| VCC  | 3V3 |
| GND  | GND |
| SDA  | GPIO4 |
| SCL  | GPIO5 |

(If your OLED address is 0x3D not 0x3C, change `OLED_ADDR` in config.h.)

## Buttons (each between the pin and GND — internal pull-ups are enabled)
| Button | ESP32-C5 |
|--------|----------|
| UP     | GPIO1 |
| DOWN   | GPIO3 |
| SELECT | GPIO8 |

Controls: UP/DOWN move, **short SELECT** = pick, **hold SELECT (~0.6s)** = back/exit.

## nRF24L01 modules (1 to 3). Shared SPI bus; each module its own CE/CSN.
| nRF pin | ESP32-C5 |
|---------|----------|
| VCC | **3V3** (NOT 5V) |
| GND | GND |
| SCK | GPIO6 |
| MISO| GPIO9 |
| MOSI| GPIO10 |
| CE  (module 0) | GPIO18 |
| CSN (module 0) | GPIO19 |
| CE  (module 1) | GPIO20 |
| CSN (module 1) | GPIO21 |
| CE  (module 2) | GPIO22 |
| CSN (module 2) | GPIO23 |

**nRF24 power tip:** these modules glitch on 2.4GHz TX if power is noisy. Solder
a **10µF (or 100µF) capacitor across VCC–GND** on each module, or use the little
"nRF24 + regulator" adapter boards. Wire only as many modules as you have — the
firmware auto-detects 1, 2, or 3 and uses whatever is present.
