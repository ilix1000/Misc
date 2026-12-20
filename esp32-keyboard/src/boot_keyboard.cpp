#include <Arduino.h>
#include "USB.h"
#include "esp32-hal-tinyusb.h"
#include "tusb.h"
#include "boot_keyboard.h"

// Standard boot keyboard report: modifiers, reserved, 6 keys. No report ID, as boot protocol requires.
static const uint8_t reportDesc[] = {TUD_HID_REPORT_DESC_KEYBOARD()};

static uint16_t loadDescriptor(uint8_t* dst, uint8_t* itf) {
  uint8_t str = tinyusb_add_string_descriptor("Touch Keyboard");
  uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  // Interface subclass = boot, protocol = keyboard, 8-byte endpoint, polled every 10 ms
  uint8_t desc[TUD_HID_DESC_LEN] = {
      TUD_HID_DESCRIPTOR(*itf, str, HID_ITF_PROTOCOL_KEYBOARD, sizeof(reportDesc), (uint8_t)(0x80 | epIn), 8, 10)};
  *itf += 1;
  memcpy(dst, desc, sizeof(desc));
  return sizeof(desc);
}

// TinyUSB HID callbacks
uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance) { return reportDesc; }
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer,
                               uint16_t reqlen) {
  return 0;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer,
                           uint16_t bufsize) {}  // keyboard LEDs (caps lock etc.): ignored

void bootKeyboardBegin() { tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadDescriptor); }

bool bootKeyboardConnected() { return tud_mounted() && !tud_suspended(); }

bool bootKeyboardSend(uint8_t mods, uint8_t key) {
  if (!tud_mounted()) return false;
  if (tud_suspended()) tud_remote_wakeup();
  // wait (briefly) until the previous report has been collected by the host
  for (int i = 0; i < 50 && !tud_hid_ready(); i++) delay(1);
  if (!tud_hid_ready()) return false;
  uint8_t keys[6] = {key, 0, 0, 0, 0, 0};
  return tud_hid_keyboard_report(0, mods, keys);
}
