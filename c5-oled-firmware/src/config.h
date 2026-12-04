#pragma once
// ============================================================================
//  PIN MAP  —  EDIT THESE to match how you wire your board.
//  ESP32-C5-DevKitC. Avoid strapping pins (GPIO2, GPIO7, GPIO27, GPIO28) and
//  the USB-JTAG pins (GPIO13/14) for your own peripherals.
// ============================================================================

// ---- SSD1306 128x64 OLED (I2C) ----
#define OLED_SDA      4
#define OLED_SCL      5
#define OLED_ADDR     0x3C      // most SSD1306 are 0x3C; a few are 0x3D

// ---- 3 navigation buttons (wire each between the pin and GND; internal pull-ups used) ----
#define BTN_UP        1
#define BTN_DOWN      3
#define BTN_SELECT    8
#define BTN_ACTIVE_LOW 1        // 1 = pressed reads LOW (button to GND)

// ---- nRF24L01 modules (up to 3). Shared SPI bus, separate CE/CSN per module. ----
#define NRF_SCK       6
#define NRF_MISO      9
#define NRF_MOSI      10
// CE / CSN for each module. Leave a module unwired and the firmware just skips it.
#define NRF0_CE       18
#define NRF0_CSN      19
#define NRF1_CE       20
#define NRF1_CSN      21
#define NRF2_CE       22
#define NRF2_CSN      23
#define NRF_MAX       3

// ---- Status NeoPixel (optional, on the C5 DevKit it's GPIO27 — strapping, leave off by default) ----
// #define STATUS_LED  27

// ---- Behaviour ----
#define BTN_DEBOUNCE_MS   40
#define BTN_LONG_MS       600    // hold SELECT this long = "back/exit"
#define SCREEN_W          128
#define SCREEN_H          64
