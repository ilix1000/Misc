// Minimal USB keyboard that supports the HID *boot protocol*, so it also works
// in a PC's BIOS / UEFI setup and boot prompts ("Press F1 to continue").
// (The Arduino USBHIDKeyboard class doesn't declare boot support, so BIOSes ignore it.)
#pragma once
#include <stdint.h>

void bootKeyboardBegin();                       // call before USB.begin()
bool bootKeyboardSend(uint8_t mods, uint8_t key);  // key = HID usage, 0 = release all
bool bootKeyboardConnected();                   // enumerated by a PC/BIOS and not suspended
