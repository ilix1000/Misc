#include "input.h"
#include "config.h"

static uint8_t pins[3] = { BTN_UP, BTN_DOWN, BTN_SELECT };
static bool    lastStable[3] = { false, false, false };
static bool    lastRead[3]   = { false, false, false };
static uint32_t lastChange[3]= { 0, 0, 0 };
static uint32_t selDownAt    = 0;
static bool     selLongSent  = false;

bool btnDown(uint8_t pin) {
  int v = digitalRead(pin);
#if BTN_ACTIVE_LOW
  return v == LOW;
#else
  return v == HIGH;
#endif
}

void inputBegin() {
  for (int i = 0; i < 3; i++) {
#if BTN_ACTIVE_LOW
    pinMode(pins[i], INPUT_PULLUP);
#else
    pinMode(pins[i], INPUT_PULLDOWN);
#endif
  }
}

// Debounce each button; emit press events on the stable rising edge of "pressed".
BtnEvent inputPoll() {
  uint32_t now = millis();
  BtnEvent ev = EV_NONE;

  for (int i = 0; i < 3; i++) {
    bool r = btnDown(pins[i]);
    if (r != lastRead[i]) { lastRead[i] = r; lastChange[i] = now; }
    if ((now - lastChange[i]) >= BTN_DEBOUNCE_MS && r != lastStable[i]) {
      lastStable[i] = r;
      if (i == 2) {                       // SELECT
        if (r) { selDownAt = now; selLongSent = false; }
        else if (!selLongSent) { ev = EV_SELECT; }   // short press on release
      } else if (r) {                     // UP / DOWN fire on press
        ev = (i == 0) ? EV_UP : EV_DOWN;
      }
    }
  }

  // long-press SELECT -> BACK (fires while still held, once)
  if (lastStable[2] && !selLongSent && (now - selDownAt) >= BTN_LONG_MS) {
    selLongSent = true;
    ev = EV_BACK;
  }
  return ev;
}
