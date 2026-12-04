#pragma once
#include <Arduino.h>

enum BtnEvent { EV_NONE, EV_UP, EV_DOWN, EV_SELECT, EV_BACK };  // EV_BACK = long-press SELECT

void inputBegin();
// Returns one event per call (edge-triggered). Call frequently.
BtnEvent inputPoll();
// Raw helpers
bool btnDown(uint8_t pin);
