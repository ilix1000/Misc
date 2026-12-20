// ESP32-S3 touchscreen USB keyboard
// Plug the S3's native USB port into a PC: it appears as a normal USB keyboard,
// and tapping keys on the touchscreen types on the PC.
//
// Layers: letters (abc), numbers/symbols (123), function keys/arrows (Fn).
// Shift / Ctrl / Alt / Win: tap once = applies to the next key, tap again = locked, third tap = off.
// A key is held on the PC for as long as your finger stays on it, so the PC's own key repeat works.

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "config.h"

#if ARDUINO_USB_MODE
#error "USB keyboard needs ARDUINO_USB_MODE=0 (TinyUSB). Check platformio.ini."
#endif
#include "lgfx_config.h"

// ---------------------------------------------------------------- HID constants
enum : uint8_t {
  M_LCTRL = 0x01, M_LSHIFT = 0x02, M_LALT = 0x04, M_LGUI = 0x08, M_RALT = 0x40,
};
enum : uint8_t {
  U_ENTER = 0x28, U_ESC = 0x29, U_BKSP = 0x2A, U_TAB = 0x2B, U_SPACE = 0x2C,
  U_MINUS = 0x2D, U_EQUAL = 0x2E, U_LBRACKET = 0x2F, U_RBRACKET = 0x30, U_BACKSLASH = 0x31,
  U_SEMICOLON = 0x33, U_APOSTROPHE = 0x34, U_GRAVE = 0x35, U_COMMA = 0x36, U_PERIOD = 0x37,
  U_SLASH = 0x38, U_F1 = 0x3A, U_PRTSC = 0x46, U_INSERT = 0x49, U_HOME = 0x4A, U_PGUP = 0x4B,
  U_DELETE = 0x4C, U_END = 0x4D, U_PGDN = 0x4E, U_RIGHT = 0x4F, U_LEFT = 0x50, U_DOWN = 0x51,
  U_UP = 0x52, U_NONUS_BACKSLASH = 0x64,
};
static uint8_t U_LETTER(char c) { return 0x04 + (c - 'a'); }
static uint8_t U_DIGIT(char c) { return c == '0' ? 0x27 : 0x1E + (c - '1'); }

// Usage + modifiers that type an ASCII symbol on the PC's layout
static bool hidForChar(char c, uint8_t& u, uint8_t& m) {
  m = 0;
  if (c >= '0' && c <= '9') { u = U_DIGIT(c); return true; }
  const uint8_t S = M_LSHIFT;
#if defined(LAYOUT_US)
  switch (c) {
    case '!': u = U_DIGIT('1'); m = S; return true;
    case '@': u = U_DIGIT('2'); m = S; return true;
    case '#': u = U_DIGIT('3'); m = S; return true;
    case '$': u = U_DIGIT('4'); m = S; return true;
    case '%': u = U_DIGIT('5'); m = S; return true;
    case '^': u = U_DIGIT('6'); m = S; return true;
    case '&': u = U_DIGIT('7'); m = S; return true;
    case '*': u = U_DIGIT('8'); m = S; return true;
    case '(': u = U_DIGIT('9'); m = S; return true;
    case ')': u = U_DIGIT('0'); m = S; return true;
    case '-': u = U_MINUS; return true;
    case '_': u = U_MINUS; m = S; return true;
    case '=': u = U_EQUAL; return true;
    case '+': u = U_EQUAL; m = S; return true;
    case '[': u = U_LBRACKET; return true;
    case '{': u = U_LBRACKET; m = S; return true;
    case ']': u = U_RBRACKET; return true;
    case '}': u = U_RBRACKET; m = S; return true;
    case '\\': u = U_BACKSLASH; return true;
    case '|': u = U_BACKSLASH; m = S; return true;
    case ';': u = U_SEMICOLON; return true;
    case ':': u = U_SEMICOLON; m = S; return true;
    case '\'': u = U_APOSTROPHE; return true;
    case '"': u = U_APOSTROPHE; m = S; return true;
    case '`': u = U_GRAVE; return true;
    case '~': u = U_GRAVE; m = S; return true;
    case ',': u = U_COMMA; return true;
    case '<': u = U_COMMA; m = S; return true;
    case '.': u = U_PERIOD; return true;
    case '>': u = U_PERIOD; m = S; return true;
    case '/': u = U_SLASH; return true;
    case '?': u = U_SLASH; m = S; return true;
  }
#else  // Croatian / Serbian Latin QWERTZ
  const uint8_t AG = M_RALT;  // AltGr
  switch (c) {
    case '!': u = U_DIGIT('1'); m = S; return true;
    case '"': u = U_DIGIT('2'); m = S; return true;
    case '#': u = U_DIGIT('3'); m = S; return true;
    case '$': u = U_DIGIT('4'); m = S; return true;
    case '%': u = U_DIGIT('5'); m = S; return true;
    case '&': u = U_DIGIT('6'); m = S; return true;
    case '/': u = U_DIGIT('7'); m = S; return true;
    case '(': u = U_DIGIT('8'); m = S; return true;
    case ')': u = U_DIGIT('9'); m = S; return true;
    case '=': u = U_DIGIT('0'); m = S; return true;
    case '\'': u = U_MINUS; return true;
    case '?': u = U_MINUS; m = S; return true;
    case '+': u = U_EQUAL; return true;
    case '*': u = U_EQUAL; m = S; return true;
    case '-': u = U_SLASH; return true;
    case '_': u = U_SLASH; m = S; return true;
    case ',': u = U_COMMA; return true;
    case ';': u = U_COMMA; m = S; return true;
    case '.': u = U_PERIOD; return true;
    case ':': u = U_PERIOD; m = S; return true;
    case '<': u = U_NONUS_BACKSLASH; return true;
    case '>': u = U_NONUS_BACKSLASH; m = S; return true;
    case '@': u = U_LETTER('v'); m = AG; return true;
    case '[': u = U_LETTER('f'); m = AG; return true;
    case ']': u = U_LETTER('g'); m = AG; return true;
    case '{': u = U_LETTER('b'); m = AG; return true;
    case '}': u = U_LETTER('n'); m = AG; return true;
    case '\\': u = U_LETTER('q'); m = AG; return true;
    case '|': u = U_LETTER('w'); m = AG; return true;
    case '~': u = U_DIGIT('1'); m = AG; return true;
  }
#endif
  return false;
}

// ---------------------------------------------------------------- key model
// Special label codes (first byte), drawn as shapes because the fonts are ASCII only
#define LBL_CARON  "\x01"  // e.g. "\x01s" = š
#define LBL_ACUTE  "\x02"  // "\x02c" = ć
#define LBL_STROKE "\x03"  // "\x03d" = đ
#define LBL_ARROW  "\x04"  // "\x04U" / D / L / R
#define LBL_SHIFT  "\x05"
#define LBL_BKSP   "\x06"
#define LBL_ENTER  "\x07"

enum Action : uint8_t { A_KEY, A_MOD, A_LAYER };
struct Key {
  const char* label;
  const char* shiftLabel;  // nullptr = same as label
  Action action;
  uint8_t usage;  // A_KEY: HID usage. A_MOD: modifier bit. A_LAYER: layer number
  uint8_t mods;   // A_KEY: modifiers always sent with it (symbols)
  float w;        // width in key units
  bool special;   // darker colour
  // computed geometry
  int x, y, wpx, hpx;
};

enum { LAYER_ABC, LAYER_123, LAYER_FN, LAYER_COUNT };
static std::vector<Key> layers[LAYER_COUNT];
static int curRow;  // used while building
static float curX;

static const int COLS = 11;
static const int BAR_H = 34;  // text bar at the top
static int W, H, keyW, keyH;

static void addKey(int L, const char* lab, const char* sl, Action a, uint8_t u, uint8_t m = 0, float w = 1,
                   bool special = false) {
  Key k{lab, sl, a, u, m, w, special, 0, 0, 0, 0};
  k.x = (int)(curX * keyW);
  k.y = BAR_H + curRow * keyH;
  k.wpx = (int)((curX + w) * keyW) - k.x;
  k.hpx = keyH;
  curX += w;
  layers[L].push_back(k);
}
static void row(int r) { curRow = r; curX = (W - COLS * keyW) / 2.0f / keyW; }
static void letter(int L, const char* lo, const char* up, uint8_t u) { addKey(L, lo, up, A_KEY, u); }
static void sym(int L, const char* s) {
  uint8_t u, m;
  if (hidForChar(s[0], u, m)) addKey(L, s, nullptr, A_KEY, u, m);
}
static void key(int L, const char* lab, uint8_t u, float w = 1) { addKey(L, lab, nullptr, A_KEY, u, 0, w, true); }
static void modKey(int L, const char* lab, uint8_t bit, float w = 1) { addKey(L, lab, nullptr, A_MOD, bit, 0, w, true); }
static void layerKey(int L, const char* lab, int target, float w = 1) {
  addKey(L, lab, nullptr, A_LAYER, (uint8_t)target, 0, w, true);
}

static void bottomRow(int L, const char* layerLabel, int target) {
  row(3);
  layerKey(L, layerLabel, target, 1.5);
  modKey(L, "Ctrl", M_LCTRL, 1.5);
  modKey(L, "Alt", M_LALT);
  modKey(L, "Win", M_LGUI);
  addKey(L, "space", nullptr, A_KEY, U_SPACE, 0, 3, false);
#if defined(LAYOUT_US)
  letter(L, ",", "<", U_COMMA);
  letter(L, ".", ">", U_PERIOD);
#else
  letter(L, ",", ";", U_COMMA);
  letter(L, ".", ":", U_PERIOD);
#endif
  key(L, LBL_ENTER, U_ENTER);
}

static void buildLayout() {
  static const char* const lo[] = {"a","b","c","d","e","f","g","h","i","j","k","l","m",
                                   "n","o","p","q","r","s","t","u","v","w","x","y","z"};
  static const char* const up[] = {"A","B","C","D","E","F","G","H","I","J","K","L","M",
                                   "N","O","P","Q","R","S","T","U","V","W","X","Y","Z"};
  auto L0 = [&](char c) { letter(LAYER_ABC, lo[c - 'a'], up[c - 'a'], U_LETTER(c)); };
  // On QWERTZ the key in the US "Y" position types Z and vice versa
  auto L0hr = [&](char shown, char usPos) { letter(LAYER_ABC, lo[shown - 'a'], up[shown - 'a'], U_LETTER(usPos)); };

  // ----- abc
  row(0);
#if defined(LAYOUT_US)
  for (char c : {'q','w','e','r','t','y','u','i','o','p'}) L0(c);
  letter(LAYER_ABC, "-", "_", U_MINUS);
  row(1);
  for (char c : {'a','s','d','f','g','h','j','k','l'}) L0(c);
  letter(LAYER_ABC, ";", ":", U_SEMICOLON);
  letter(LAYER_ABC, "'", "\"", U_APOSTROPHE);
  row(2);
  modKey(LAYER_ABC, LBL_SHIFT, M_LSHIFT);
  for (char c : {'z','x','c','v','b','n','m'}) L0(c);
  letter(LAYER_ABC, "/", "?", U_SLASH);
  letter(LAYER_ABC, "=", "+", U_EQUAL);
  key(LAYER_ABC, LBL_BKSP, U_BKSP);
#else
  for (char c : {'q','w','e','r','t'}) L0(c);
  L0hr('z', 'y');
  for (char c : {'u','i','o','p'}) L0(c);
  letter(LAYER_ABC, LBL_CARON "s", LBL_CARON "S", U_LBRACKET);   // š
  row(1);
  for (char c : {'a','s','d','f','g','h','j','k','l'}) L0(c);
  letter(LAYER_ABC, LBL_CARON "c", LBL_CARON "C", U_SEMICOLON);  // č
  letter(LAYER_ABC, LBL_ACUTE "c", LBL_ACUTE "C", U_APOSTROPHE); // ć
  row(2);
  modKey(LAYER_ABC, LBL_SHIFT, M_LSHIFT);
  L0hr('y', 'z');
  for (char c : {'x','c','v','b','n','m'}) L0(c);
  letter(LAYER_ABC, LBL_STROKE "d", LBL_STROKE "D", U_RBRACKET); // đ
  letter(LAYER_ABC, LBL_CARON "z", LBL_CARON "Z", U_BACKSLASH);  // ž
  key(LAYER_ABC, LBL_BKSP, U_BKSP);
#endif
  bottomRow(LAYER_ABC, "123", LAYER_123);

  // ----- 123
  row(0);
  for (const char* s : {"1","2","3","4","5","6","7","8","9","0","+"}) sym(LAYER_123, s);
  row(1);
  for (const char* s : {"!","\"","#","$","%","&","/","(",")","=","?"}) sym(LAYER_123, s);
  row(2);
  layerKey(LAYER_123, "Fn", LAYER_FN);
  for (const char* s : {"@","-","_",":",";","*","<",">","'"}) sym(LAYER_123, s);
  key(LAYER_123, LBL_BKSP, U_BKSP);
  bottomRow(LAYER_123, "abc", LAYER_ABC);

  // ----- Fn
  static const char* const fn[] = {"F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12"};
  row(0);
  key(LAYER_FN, "Esc", U_ESC);
  for (int i = 0; i < 10; i++) key(LAYER_FN, fn[i], U_F1 + i);
  row(1);
  key(LAYER_FN, "Tab", U_TAB);
  key(LAYER_FN, fn[10], U_F1 + 10);
  key(LAYER_FN, fn[11], U_F1 + 11);
  key(LAYER_FN, "Home", U_HOME);
  key(LAYER_FN, LBL_ARROW "U", U_UP);
  key(LAYER_FN, "End", U_END);
  key(LAYER_FN, "PgUp", U_PGUP);
  for (const char* s : {"[","]","{","}"}) sym(LAYER_FN, s);
  row(2);
  layerKey(LAYER_FN, "123", LAYER_123);
  key(LAYER_FN, "Del", U_DELETE);
  key(LAYER_FN, "Ins", U_INSERT);
  key(LAYER_FN, LBL_ARROW "L", U_LEFT);
  key(LAYER_FN, LBL_ARROW "D", U_DOWN);
  key(LAYER_FN, LBL_ARROW "R", U_RIGHT);
  key(LAYER_FN, "PgDn", U_PGDN);
  for (const char* s : {"\\","|","~"}) sym(LAYER_FN, s);
  key(LAYER_FN, LBL_BKSP, U_BKSP);
  bottomRow(LAYER_FN, "abc", LAYER_ABC);
}

// ---------------------------------------------------------------- state
static LGFX lcd;
static LGFX_Sprite canvas(&lcd);
static Preferences prefs;
static USBHIDKeyboard Keyboard;

static int layer = LAYER_ABC;
static uint8_t modOnce = 0;    // applies to the next key
static uint8_t modLocked = 0;  // stays on
static const Key* pressed = nullptr;
static bool dirty = true;

static volatile bool usbUp = false;
static const char* flashText = nullptr;  // e.g. "Ctrl+C" shown briefly
static char flashBuf[24];
static uint32_t flashUntil = 0;

// approximate echo of what was typed (labels), shown in the top bar
static std::vector<const char*> echo;

static const uint16_t COL_BG = 0x0000, COL_FG = 0xFFFF, COL_KEY = 0x39E7, COL_SPECIAL = 0x2104,
                      COL_PRESS = 0x07FF, COL_ONCE = 0xFD20, COL_BAR = 0x1082, COL_DIM = 0x8410;

static void usbEvent(void*, esp_event_base_t base, int32_t id, void*) {
  if (base != ARDUINO_USB_EVENTS) return;
  if (id == ARDUINO_USB_STARTED_EVENT || id == ARDUINO_USB_RESUME_EVENT) usbUp = true;
  if (id == ARDUINO_USB_STOPPED_EVENT || id == ARDUINO_USB_SUSPEND_EVENT) usbUp = false;
  dirty = true;
}

// ---------------------------------------------------------------- drawing
static void drawMark(LGFX_Sprite& g, char code, int cx, int top, int baseW, uint16_t c) {
  if (code == 1) {  // caron: small v
    g.drawLine(cx - 3, top - 4, cx, top - 1, c);
    g.drawLine(cx, top - 1, cx + 3, top - 4, c);
    g.drawLine(cx - 3, top - 5, cx, top - 2, c);
    g.drawLine(cx, top - 2, cx + 3, top - 5, c);
  } else if (code == 2) {  // acute
    g.drawLine(cx - 1, top - 1, cx + 2, top - 5, c);
    g.drawLine(cx, top - 1, cx + 3, top - 5, c);
  }
}

static void drawLabel(LGFX_Sprite& g, const char* s, int cx, int cy, uint16_t c) {
  g.setTextColor(c);
  g.setTextDatum(textdatum_t::middle_center);
  uint8_t code = (uint8_t)s[0];
  if (code >= 1 && code <= 3) {
    char base[2] = {s[1], 0};
    g.setFont(&fonts::DejaVu18);
    g.drawString(base, cx, cy);
    bool upper = s[1] >= 'A' && s[1] <= 'Z';
    int top = cy - (upper ? 8 : 4);
    if (code == 3) {  // stroke through d / D
      int sx = upper ? cx - 6 : cx + 1;
      g.drawLine(sx - 2, cy - 4, sx + 4, cy - 4, c);
      g.drawLine(sx - 2, cy - 3, sx + 4, cy - 3, c);
    } else {
      drawMark(g, code, cx, top - (upper ? 1 : 0), 8, c);
    }
  } else if (code == 4) {  // arrows
    int r = 7;
    switch (s[1]) {
      case 'U': g.fillTriangle(cx, cy - r, cx - r, cy + r / 2, cx + r, cy + r / 2, c); break;
      case 'D': g.fillTriangle(cx, cy + r, cx - r, cy - r / 2, cx + r, cy - r / 2, c); break;
      case 'L': g.fillTriangle(cx - r, cy, cx + r / 2, cy - r, cx + r / 2, cy + r, c); break;
      case 'R': g.fillTriangle(cx + r, cy, cx - r / 2, cy - r, cx - r / 2, cy + r, c); break;
    }
  } else if (code == 5) {  // shift: hollow up arrow
    g.drawTriangle(cx, cy - 9, cx - 8, cy, cx + 8, cy, c);
    g.drawRect(cx - 4, cy, 9, 7, c);
  } else if (code == 6) {  // backspace
    g.fillTriangle(cx - 10, cy, cx - 4, cy - 6, cx - 4, cy + 6, c);
    g.fillRect(cx - 4, cy - 2, 13, 5, c);
  } else if (code == 7) {  // enter
    g.fillRect(cx + 4, cy - 8, 3, 10, c);
    g.fillRect(cx - 4, cy, 10, 3, c);
    g.fillTriangle(cx - 10, cy + 1, cx - 4, cy - 5, cx - 4, cy + 7, c);
  } else {
    g.setFont(strlen(s) > 3 ? &fonts::DejaVu9 : (strlen(s) > 1 ? &fonts::DejaVu12 : &fonts::DejaVu18));
    g.drawString(s, cx, cy);
  }
  g.setTextDatum(textdatum_t::top_left);
}

static bool shiftActive() { return (modOnce | modLocked) & M_LSHIFT; }

static const char* labelFor(const Key& k) {
  if (layer == LAYER_ABC && shiftActive() && k.shiftLabel) return k.shiftLabel;
  return k.label;
}

static int labelWidth(const char* s) {
  uint8_t code = (uint8_t)s[0];
  if (code >= 1 && code <= 3) return 11;
  canvas.setFont(&fonts::DejaVu18);
  return canvas.textWidth(s);
}

static void drawBar() {
  LGFX_Sprite& g = canvas;
  g.fillRect(0, 0, W, BAR_H, COL_BAR);
  // USB status dot
  g.fillCircle(W - 14, BAR_H / 2, 6, usbUp ? 0x07E0 : 0xF800);
  g.setFont(&fonts::DejaVu9);
  g.setTextColor(COL_DIM);
  g.setTextDatum(textdatum_t::middle_right);
  g.drawString(usbUp ? "PC" : "no USB", W - 24, BAR_H / 2);
  g.setTextDatum(textdatum_t::top_left);

  const int right = W - 64;
  if (flashText && millis() < flashUntil) {
    g.setFont(&fonts::DejaVu18);
    g.setTextColor(COL_ONCE);
    g.setTextDatum(textdatum_t::middle_left);
    g.drawString(flashText, 8, BAR_H / 2);
    g.setTextDatum(textdatum_t::top_left);
    return;
  }
  // draw the tail of the echo buffer that fits, right-aligned against the cursor
  int x = right;
  int i = (int)echo.size() - 1;
  for (; i >= 0; i--) {
    int w = labelWidth(echo[i]);
    if (x - w < 8) break;
    x -= w;
  }
  for (int j = i + 1; j < (int)echo.size(); j++) {
    const char* s = echo[j];
    int w = labelWidth(s);
    if (s[0] == ' ') { x += w; continue; }
    drawLabel(g, s, x + w / 2, BAR_H / 2, COL_FG);
    x += w;
  }
  if ((millis() / 500) & 1) g.fillRect(x + 1, 8, 2, BAR_H - 16, COL_PRESS);  // cursor
}

static void drawKeyboard() {
  LGFX_Sprite& g = canvas;
  g.fillRect(0, BAR_H, W, H - BAR_H, COL_BG);
  for (const Key& k : layers[layer]) {
    uint16_t bg = k.special ? COL_SPECIAL : COL_KEY;
    uint16_t fg = COL_FG;
    if (&k == pressed) {
      bg = COL_PRESS;
      fg = COL_BG;
    }
    if (k.action == A_MOD) {
      if (modLocked & k.usage) { bg = COL_ONCE; fg = COL_BG; }
    }
    g.fillRoundRect(k.x + 2, k.y + 2, k.wpx - 4, k.hpx - 4, 5, bg);
    if (k.action == A_MOD && (modOnce & k.usage)) g.drawRoundRect(k.x + 2, k.y + 2, k.wpx - 4, k.hpx - 4, 5, COL_ONCE);
    if (k.action == A_MOD && (modOnce & k.usage)) g.drawRoundRect(k.x + 3, k.y + 3, k.wpx - 6, k.hpx - 6, 4, COL_ONCE);
    drawLabel(g, labelFor(k), k.x + k.wpx / 2, k.y + k.hpx / 2, fg);
  }
}

static void render() {
  drawBar();
  if (dirty) drawKeyboard();
  canvas.pushSprite(0, 0);
  dirty = false;
}

// ---------------------------------------------------------------- key handling
static void sendKeys(uint8_t mods, uint8_t usage) {
  KeyReport r{};
  r.modifiers = mods;
  r.keys[0] = usage;
  Keyboard.sendReport(&r);
}

static void showCombo(uint8_t mods, const Key& k) {
  flashBuf[0] = 0;
  if (mods & M_LCTRL) strcat(flashBuf, "Ctrl+");
  if (mods & M_LALT) strcat(flashBuf, "Alt+");
  if (mods & M_LGUI) strcat(flashBuf, "Win+");
  if (mods & M_LSHIFT) strcat(flashBuf, "Shift+");
  const char* l = k.label;
  if ((uint8_t)l[0] < 8) {
    static const char* names[] = {"", "", "", "", "Arrow", "", "Bksp", "Enter"};
    if ((uint8_t)l[0] <= 3) { char b[2] = {(char)toupper(l[1]), 0}; strcat(flashBuf, b); }
    else strcat(flashBuf, names[(uint8_t)l[0]]);
  } else {
    strncat(flashBuf, k.usage == U_SPACE ? "Space" : l, sizeof(flashBuf) - strlen(flashBuf) - 1);
    if (strlen(l) == 1) flashBuf[strlen(flashBuf) - 1] = toupper(flashBuf[strlen(flashBuf) - 1]);
  }
  flashText = flashBuf;
  flashUntil = millis() + 1200;
}

static void keyDown(const Key& k) {
  pressed = &k;
  dirty = true;
  if (k.action == A_MOD) {
    uint8_t b = k.usage;
    if (modLocked & b) modLocked &= ~b;                       // locked -> off
    else if (modOnce & b) { modOnce &= ~b; modLocked |= b; }  // once -> locked
    else modOnce |= b;                                        // off -> once
    return;
  }
  if (k.action == A_LAYER) {
    layer = k.usage;
    return;
  }
  uint8_t userMods = modOnce | modLocked;
  // Shift only affects the letter layer; symbols carry their own modifiers
  if (layer != LAYER_ABC || k.mods) userMods &= ~M_LSHIFT;
  uint8_t mods = userMods | k.mods;
  sendKeys(mods, k.usage);

  // on-screen echo
  if (userMods & (M_LCTRL | M_LALT | M_LGUI)) {
    showCombo(userMods, k);
  } else if (k.usage == U_BKSP) {
    if (!echo.empty()) echo.pop_back();
  } else if (k.usage == U_ENTER) {
    echo.clear();
  } else if (k.usage == U_SPACE) {
    echo.push_back(" ");
  } else if ((uint8_t)k.label[0] <= 3 || strlen(k.label) == 1) {
    echo.push_back(labelFor(k));
  }
  if (echo.size() > 64) echo.erase(echo.begin());
}

static void keyUp() {
  if (!pressed) return;
  if (pressed->action == A_KEY) {
    sendKeys(0, 0);  // release everything
    if (modOnce) modOnce = 0;  // one-shot modifiers are used up
  }
  pressed = nullptr;
  dirty = true;
}

static const Key* keyAt(int x, int y) {
  for (const Key& k : layers[layer])
    if (x >= k.x && x < k.x + k.wpx && y >= k.y && y < k.y + k.hpx) return &k;
  return nullptr;
}

// ---------------------------------------------------------------- touch calibration
static void calibrateTouch(bool force) {
  uint16_t cal[8];
  if (!force && prefs.getBytesLength("touchcal") == sizeof(cal)) {
    prefs.getBytes("touchcal", cal, sizeof(cal));
    lcd.setTouchCalibrate(cal);
    return;
  }
  lcd.fillScreen(COL_BG);
  lcd.setFont(&fonts::DejaVu18);
  lcd.setTextColor(COL_FG);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.drawString("Touch calibration", W / 2, H / 2 - 14);
  lcd.drawString("Tap each corner arrow", W / 2, H / 2 + 14);
  lcd.setTextDatum(textdatum_t::top_left);
  lcd.calibrateTouch(cal, COL_FG, COL_BG, 20);
  lcd.setTouchCalibrate(cal);
  prefs.putBytes("touchcal", cal, sizeof(cal));
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  lcd.init();
  lcd.setRotation(SCREEN_ROTATION);
  lcd.setBrightness(200);
  W = lcd.width();
  H = lcd.height();
  keyW = W / COLS;
  keyH = (H - BAR_H) / 4;

  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(W, H)) {
    lcd.fillScreen(0xF800);
    lcd.setTextColor(COL_FG);
    lcd.drawString("Out of memory (needs PSRAM)", 6, 6);
    while (true) delay(1000);
  }

  prefs.begin("kbd", false);

  // Hold a finger on the screen during the first 1.5 s to redo touch calibration.
  lcd.fillScreen(COL_BG);
  lcd.setFont(&fonts::DejaVu18);
  lcd.setTextColor(COL_FG);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.drawString("Touch Keyboard", W / 2, H / 2 - 14);
  lcd.setTextColor(COL_DIM);
  lcd.drawString("hold screen to recalibrate touch", W / 2, H / 2 + 14);
  lcd.setTextDatum(textdatum_t::top_left);
  bool held = false;
  for (uint32_t t0 = millis(); millis() - t0 < 1500;) {
    int32_t x, y;
    if (lcd.getTouchRaw(&x, &y)) held = true;
    delay(20);
  }
  calibrateTouch(held);

  buildLayout();

  USB.onEvent(usbEvent);
  USB.productName(USB_PRODUCT_NAME);
  USB.manufacturerName("ESP32");
  Keyboard.begin();
  USB.begin();

  render();
}

void loop() {
  int32_t x, y;
  bool down = lcd.getTouch(&x, &y);
  static bool wasDown = false;
  if (down && !wasDown) {
    if (const Key* k = keyAt(x, y)) keyDown(*k);
  } else if (!down && wasDown) {
    keyUp();
  }
  wasDown = down;

  static uint32_t lastFrame = 0;
  if (dirty || millis() - lastFrame > 250) {  // 250 ms keeps the cursor blinking
    lastFrame = millis();
    render();
  }
  delay(5);
}
