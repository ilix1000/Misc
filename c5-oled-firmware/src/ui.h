#pragma once
#include <Arduino.h>
#include <U8g2lib.h>

extern U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled;  // page-buffer mode (low RAM)

void uiBegin();
void uiHeader(const char* title);                 // top bar with title
void uiToast(const char* line1, const char* line2 = nullptr, uint16_t ms = 900);

// Simple scrolling list menu. items = array of C-strings.
// Returns selected index, or -1 if the user pressed BACK. Blocks.
int uiMenu(const char* title, const char* const* items, int count, int start = 0);
