// ===== User configuration =====
#pragma once

// ---- Keyboard layout your PC is set to (uncomment exactly one) ----
// The screen sends key positions like a real keyboard, so this must match
// the layout selected in Windows / macOS / Linux, or keys come out wrong.
#define LAYOUT_HR          // Croatian / Serbian (Latin) / Bosnian / Slovenian QWERTZ
// #define LAYOUT_US       // US English QWERTY

// ---- Display (same wiring as the GPS project) ----
#define PANEL_ILI9341
#define PANEL_INVERT   false
#define PANEL_BGR      false
#define SCREEN_ROTATION 1

#define PIN_TFT_SCLK   21
#define PIN_TFT_MOSI   47
#define PIN_TFT_MISO   14   // display SDO not connected; this is the touch T_DO line
#define PIN_TFT_CS      1
#define PIN_TFT_DC      2
#define PIN_TFT_RST    42
#define PIN_TFT_BL     -1   // LED wired to 3V3
#define PIN_TOUCH_CS   40
#define PIN_TOUCH_IRQ  39

// Name the PC shows for the device
#define USB_PRODUCT_NAME "ESP32 Touch Keyboard"
