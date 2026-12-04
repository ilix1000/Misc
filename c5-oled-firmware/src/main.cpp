// ============================================================================
//  C5 OLED Tool  —  ESP32-C5 + SSD1306 + 3 buttons + up to 3x nRF24
//  WiFi scan · BLE scan · nRF 2.4GHz scan/sniff · deauth detect · deauth attack
//  Authorized security testing / research use only.
// ============================================================================
#include <Arduino.h>
#include "config.h"
#include "ui.h"
#include "input.h"
#include "features.h"

static const char* MENU[] = {
  "WiFi Scanner",
  "BLE Scanner",
  "nRF 2.4G Scan",
  "nRF Sniff",
  "nRF Modules",
  "Deauth Detect",
  "Deauth Attack",
  "About",
};
enum { M_WIFI, M_BLE, M_NRFSCAN, M_NRFSNIFF, M_NRFDET, M_DEDET, M_DEATK, M_ABOUT, M_COUNT };

static void aboutScreen() {
  for (;;) {
    oled.firstPage();
    do {
      uiHeader("About");
      oled.setFont(u8g2_font_5x8_tf);
      oled.drawStr(0, 24, "C5 OLED Tool v0.1");
      oled.drawStr(0, 34, "ESP32-C5 / 4MB / no PSRAM");
      oled.drawStr(0, 44, "UP/DOWN move  SEL pick");
      oled.drawStr(0, 54, "hold SEL = back/exit");
    } while (oled.nextPage());
    if (inputPoll() == EV_BACK) return;
    delay(20);
  }
}

void setup() {
  Serial.begin(115200);
  delay(150);
  Serial.println("\n[BOOT] C5 OLED Tool v0.1");
  inputBegin();
  uiBegin();
  uiToast("C5 OLED Tool", "v0.1", 900);
}

void loop() {
  int sel = uiMenu("C5 OLED Tool", MENU, M_COUNT, 0);
  switch (sel) {
    case M_WIFI:     wifiScanUI();     break;
    case M_BLE:      bleScanUI();      break;
    case M_NRFSCAN:  nrfScanUI();      break;
    case M_NRFSNIFF: nrfSniffUI();     break;
    case M_NRFDET:   nrfDetectUI();    break;
    case M_DEDET:    deauthDetectUI(); break;
    case M_DEATK:    deauthAttackUI(); break;
    case M_ABOUT:    aboutScreen();    break;
    default: break;   // -1 (BACK) just redraws the menu
  }
}
