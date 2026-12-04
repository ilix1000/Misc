#include <Arduino.h>
#include <SPI.h>
#include <RF24.h>
#include "ui.h"
#include "input.h"
#include "features.h"
#include "config.h"

static RF24 radios[NRF_MAX] = {
  RF24(NRF0_CE, NRF0_CSN),
  RF24(NRF1_CE, NRF1_CSN),
  RF24(NRF2_CE, NRF2_CSN),
};
static bool present[NRF_MAX] = { false, false, false };
static bool spiReady = false;

static void nrfInit() {
  if (!spiReady) {
    SPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, NRF0_CSN);
    spiReady = true;
  }
  for (int i = 0; i < NRF_MAX; i++) {
    present[i] = radios[i].begin() && radios[i].isChipConnected();
    if (present[i]) {
      radios[i].setAutoAck(false);
      radios[i].disableCRC();
      radios[i].setDataRate(RF24_1MBPS);
      radios[i].stopListening();
    }
  }
}

static int nrfCount() { int c = 0; for (int i=0;i<NRF_MAX;i++) if (present[i]) c++; return c; }

// --------------------------------------------------------------- detect
void nrfDetectUI() {
  nrfInit();
  for (;;) {
    oled.firstPage();
    do {
      uiHeader("nRF24 modules");
      oled.setFont(u8g2_font_6x12_tf);
      char b[24];
      for (int i = 0; i < NRF_MAX; i++) {
        snprintf(b, sizeof(b), "nRF%d  %s", i, present[i] ? "PRESENT" : "--");
        oled.drawStr(4, 28 + i * 12, b);
      }
      oled.setFont(u8g2_font_5x8_tf);
      oled.drawStr(0, 63, "SEL=recheck  holdSEL=back");
    } while (oled.nextPage());
    BtnEvent e; do { e = inputPoll(); delay(5);} while (e==EV_NONE);
    if (e == EV_BACK) return;
    if (e == EV_SELECT) nrfInit();
  }
}

// ---------------------------------------------- 2.4GHz channel activity scan
// Poor-man's spectrum analyser: sweep channels, count carrier hits, draw bars.
// With multiple modules present, each covers a stripe of the band in parallel.
void nrfScanUI() {
  nrfInit();
  if (nrfCount() == 0) { uiToast("No nRF24 found", "wire one up"); return; }
  for (int i=0;i<NRF_MAX;i++) if (present[i]) radios[i].startListening();

  const int CH = 126;              // nRF channels 0..125 == 2400..2525 MHz
  static uint8_t val[CH];
  memset(val, 0, sizeof(val));
  int active = nrfCount();

  for (;;) {
    // one sweep: divide channels among present modules
    int mi = 0;
    for (int ch = 0; ch < CH; ch++) {
      // find next present module (round-robin)
      int guard = 0; while (!present[mi] && guard++ < NRF_MAX) mi = (mi+1)%NRF_MAX;
      RF24& r = radios[mi];
      r.setChannel(ch);
      r.startListening();
      delayMicroseconds(140);
      r.stopListening();
      if (r.testCarrier()) { if (val[ch] < 60) val[ch] += 3; }
      else if (val[ch] > 0) val[ch]--;     // decay
      mi = (mi+1) % NRF_MAX;
    }

    oled.firstPage();
    do {
      uiHeader("nRF 2.4GHz scan");
      // 126 channels -> 126 px columns, height up to ~46
      for (int ch = 0; ch < CH && ch < SCREEN_W; ch++) {
        int h = val[ch]; if (h > 46) h = 46;
        if (h > 0) oled.drawVLine(ch, 62 - h, h);
      }
      oled.drawHLine(0, 62, SCREEN_W);
      oled.setFont(u8g2_font_4x6_tf);
      char b[20]; snprintf(b, sizeof(b), "%dx nRF  WiFi1..13", active);
      oled.drawStr(0, 63, b);
    } while (oled.nextPage());

    BtnEvent e = inputPoll();
    if (e == EV_BACK) break;
  }
}

// --------------------------------------------- promiscuous address sniff (research)
// Classic nRF24 trick: 2-byte address, CRC off, listen for noise that looks like
// a preamble+address. Shows activity and recently seen address bytes per channel.
void nrfSniffUI() {
  nrfInit();
  if (nrfCount() == 0) { uiToast("No nRF24 found", "wire one up"); return; }
  int m = 0; while (!present[m]) m++;
  RF24& r = radios[m];

  r.setAutoAck(false);
  r.disableCRC();
  r.setDataRate(RF24_2MBPS);
  r.setAddressWidth(2);
  uint8_t sniff[2] = { 0x00, 0xAA };     // common "promiscuous" preamble-ish
  r.openReadingPipe(0, sniff);
  uint8_t ch = 1;
  uint32_t pkts = 0; uint8_t last[6] = {0};
  uint32_t hop = millis();
  r.setChannel(ch);
  r.startListening();

  for (;;) {
    if (r.available()) {
      r.read(last, sizeof(last));
      pkts++;
    }
    if (millis() - hop > 400) {           // channel hop
      ch = (ch % 80) + 1;
      r.stopListening(); r.setChannel(ch); r.startListening();
      hop = millis();
    }
    oled.firstPage();
    do {
      uiHeader("nRF sniff (research)");
      oled.setFont(u8g2_font_6x12_tf);
      char b[26];
      snprintf(b, sizeof(b), "ch %d", ch);            oled.drawStr(0, 28, b);
      snprintf(b, sizeof(b), "frames %lu", (unsigned long)pkts); oled.drawStr(0, 40, b);
      oled.setFont(u8g2_font_5x8_tf);
      snprintf(b, sizeof(b), "%02X %02X %02X %02X %02X %02X", last[0],last[1],last[2],last[3],last[4],last[5]);
      oled.drawStr(0, 52, b);
      oled.drawStr(0, 63, "hold SEL = back");
    } while (oled.nextPage());
    BtnEvent e = inputPoll();
    if (e == EV_BACK) break;
    delay(20);
  }
  r.stopListening();
}
