#include "ui.h"
#include "config.h"
#include "input.h"

U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

void uiBegin() {
  oled.setI2CAddress(OLED_ADDR << 1);
  oled.begin();
  oled.setFontMode(1);
}

void uiHeader(const char* title) {
  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(0, 10, title);
  oled.drawHLine(0, 13, SCREEN_W);
}

void uiToast(const char* l1, const char* l2, uint16_t ms) {
  oled.firstPage();
  do {
    oled.setFont(u8g2_font_6x12_tf);
    oled.drawStr(4, 28, l1);
    if (l2) oled.drawStr(4, 44, l2);
  } while (oled.nextPage());
  delay(ms);
}

// rows that fit under the header
#define ROWS 4
#define ROW_H 12
#define ROW_TOP 25

int uiMenu(const char* title, const char* const* items, int count, int start) {
  int sel = start;
  int top = 0;
  for (;;) {
    if (sel < top) top = sel;
    if (sel >= top + ROWS) top = sel - ROWS + 1;

    oled.firstPage();
    do {
      uiHeader(title);
      oled.setFont(u8g2_font_6x12_tf);
      for (int r = 0; r < ROWS && (top + r) < count; r++) {
        int idx = top + r;
        int y = ROW_TOP + r * ROW_H;
        if (idx == sel) {
          oled.drawBox(0, y - 10, SCREEN_W, ROW_H);
          oled.setDrawColor(0);
          oled.drawStr(3, y, items[idx]);
          oled.setDrawColor(1);
        } else {
          oled.drawStr(3, y, items[idx]);
        }
      }
      // scroll indicator
      if (count > ROWS) {
        int barH = SCREEN_H - 15;
        int th = max(6, barH * ROWS / count);
        int ty = 15 + (barH - th) * top / max(1, count - ROWS);
        oled.drawFrame(SCREEN_W - 2, 15, 2, barH);
        oled.drawBox(SCREEN_W - 2, ty, 2, th);
      }
    } while (oled.nextPage());

    BtnEvent e;
    do { e = inputPoll(); delay(5); } while (e == EV_NONE);
    switch (e) {
      case EV_UP:     sel = (sel - 1 + count) % count; break;
      case EV_DOWN:   sel = (sel + 1) % count; break;
      case EV_SELECT: return sel;
      case EV_BACK:   return -1;
      default: break;
    }
  }
}
