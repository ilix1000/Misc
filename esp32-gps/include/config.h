// ===== User configuration: change these to match your hardware =====
#pragma once

// ---- Display controller (uncomment exactly one) ----
#define PANEL_ILI9341      // most 2.4" / 2.8" red SPI touch modules (240x320)
// #define PANEL_ST7789    // many 2.0" / 2.4" IPS modules (240x320)
// #define PANEL_ILI9488   // 3.5" modules (320x480)

// Set to true if colours look inverted (common on ST7789 IPS screens)
#define PANEL_INVERT   false
// Set to true if red and blue are swapped
#define PANEL_BGR      false
// 1 or 3 = landscape, 0 or 2 = portrait
#define SCREEN_ROTATION 1

// ---- Display + touch SPI bus (SPI2) ----
#define PIN_TFT_SCLK   21
#define PIN_TFT_MOSI   47
#define PIN_TFT_MISO   14   // display SDO not connected; this is the touch T_DO line
#define PIN_TFT_CS      1
#define PIN_TFT_DC      2
#define PIN_TFT_RST    42
#define PIN_TFT_BL     -1   // LED wired to 3V3 (always on)
#define PIN_TOUCH_CS   40   // T_CS
#define PIN_TOUCH_IRQ  39   // T_IRQ

// ---- SD card (separate SPI bus, SPI3) ----
#define PIN_SD_CS      15
#define PIN_SD_SCK     16
#define PIN_SD_MOSI    17
#define PIN_SD_MISO    18

// ---- GPS (UART1) ----
#define PIN_GPS_RX      4   // ESP32 receives here  <- GPS TX
#define PIN_GPS_TX      5   // ESP32 transmits here -> GPS RX
#define GPS_BAUD     9600   // NEO-6M / NEO-M8N default

// ---- Behaviour ----
#define UTC_OFFSET_MIN     60     // your time zone in minutes, without summer time (60 = UTC+1, CET)
#define EU_DST              1     // 1 = add 1 h of summer time (last Sunday of March to last Sunday of October)
#define MAX_WAYPOINTS      20
#define DEFAULT_ZOOM       15
#define MIN_ZOOM            3
#define MAX_ZOOM           18
// Map centre before the first fix (set to your area so the map works indoors)
#define DEFAULT_LAT     0.0
#define DEFAULT_LON     0.0
// Below this speed the GPS course is unreliable, so the compass goes north-up
#define MOVING_KMPH         2.0
