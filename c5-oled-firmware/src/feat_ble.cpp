#include <Arduino.h>
#include <WiFi.h>
#include <NimBLEDevice.h>
#include "ui.h"
#include "input.h"
#include "features.h"

void bleScanUI() {
  WiFi.mode(WIFI_OFF);            // free the radio + RAM for BLE
  delay(60);
  NimBLEDevice::init("");
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);

  for (;;) {
    uiToast("BLE scan...", "5 seconds");
    NimBLEScanResults res = scan->getResults(5000, false);  // NimBLE 2.x blocking scan, ms
    int n = res.getCount();
    scan->clearResults();
    if (n <= 0) {
      uiToast("No BLE devices", "SELECT=rescan");
    } else {
      static char lines[32][24]; const char* ptrs[32];
      int shown = n < 32 ? n : 32;
      for (int i = 0; i < shown; i++) {
        const NimBLEAdvertisedDevice* d = res.getDevice(i);
        String nm = d->getName().c_str();
        if (!nm.length()) nm = d->getAddress().toString().c_str();
        snprintf(lines[i], sizeof(lines[i]), "%d %.11s", d->getRSSI(), nm.c_str());
        ptrs[i] = lines[i];
      }
      int sel = uiMenu("BLE devices", ptrs, shown, 0);
      if (sel < 0) break;
      const NimBLEAdvertisedDevice* d = res.getDevice(sel);
      oled.firstPage();
      do {
        uiHeader("BLE detail");
        oled.setFont(u8g2_font_5x8_tf);
        String nm = d->getName().c_str();
        oled.drawStr(0, 24, nm.length() ? nm.c_str() : "(no name)");
        oled.drawStr(0, 36, d->getAddress().toString().c_str());
        char b[24]; snprintf(b, sizeof(b), "RSSI %d", d->getRSSI());
        oled.drawStr(0, 48, b);
        oled.drawStr(0, 62, "hold SEL = back");
      } while (oled.nextPage());
      BtnEvent e; do { e = inputPoll(); delay(5); } while (e == EV_NONE);
    }
  }
  NimBLEDevice::deinit(true);
}
