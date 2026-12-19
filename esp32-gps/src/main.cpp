// ESP32-S3 touchscreen GPS
// Screens: INFO (position, speed, satellites...), MAP (offline tiles from SD), NAV (arrow to a waypoint)
// Hardware: ESP32-S3 with PSRAM, NEO-6M / NEO-M8N GPS, SPI TFT with XPT2046 touch, microSD card.

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <TinyGPSPlus.h>
#include <math.h>
#include "config.h"
#include "lgfx_config.h"

// ---------------------------------------------------------------- globals
static LGFX lcd;
static LGFX_Sprite canvas(&lcd);    // everything above the tab bar is drawn here, then pushed
static LGFX_Sprite mapCache(&lcd);  // decoded map tiles, re-rendered only when needed
static TinyGPSPlus gps;

// Satellites in view and signal strength, from the GSV sentences of each constellation
// (GP = GPS, GL = GLONASS, GA = Galileo, GB = BeiDou). TinyGPSPlus only reports satellites
// *used* in a fix, which stays 0 until the first fix.
static const char* GSV_NAMES[] = {"GPGSV", "GLGSV", "GAGSV", "GBGSV"};
static const int GSV_N = 4;
static TinyGPSCustom* gsvInView[GSV_N];
static TinyGPSCustom* gsvSnr[GSV_N][4];
static int satsInView[GSV_N];
static int bestSnr = 0, bestSnrWindow = 0;
static uint32_t snrWindowStart = 0;

static void setupGsv() {
  for (int i = 0; i < GSV_N; i++) {
    gsvInView[i] = new TinyGPSCustom(gps, GSV_NAMES[i], 3);
    for (int k = 0; k < 4; k++) gsvSnr[i][k] = new TinyGPSCustom(gps, GSV_NAMES[i], 7 + 4 * k);
  }
}

static void updateGsv() {
  for (int i = 0; i < GSV_N; i++) {
    if (gsvInView[i]->isUpdated()) satsInView[i] = atoi(gsvInView[i]->value());
    for (int k = 0; k < 4; k++) {
      if (gsvSnr[i][k]->isUpdated()) {
        int v = atoi(gsvSnr[i][k]->value());
        if (v > bestSnrWindow) bestSnrWindow = v;
      }
    }
  }
  // keep the best signal of the last 5 s, so it drops again when the signal goes away
  if (millis() - snrWindowStart > 5000) {
    bestSnr = bestSnrWindow;
    bestSnrWindow = 0;
    snrWindowStart = millis();
  }
}

static int totalInView() {
  int n = 0;
  for (int i = 0; i < GSV_N; i++) n += satsInView[i];
  return n;
}
static HardwareSerial gpsSerial(1);
static SPIClass sdSPI(HSPI);
static Preferences prefs;

static const int TAB_H = 32;
static int W, H, CH;  // screen width, height, content height (H - TAB_H)

enum Screen { SCR_INFO, SCR_MAP, SCR_NAV, SCR_COUNT };
static const char* TAB_NAMES[SCR_COUNT] = {"INFO", "MAP", "NAV"};
static Screen screen = SCR_INFO;

static bool sdOk = false;

struct Waypoint {
  double lat, lon;
};
static Waypoint wps[MAX_WAYPOINTS];
static int wpCount = 0;
static int wpSel = 0;
static uint32_t deleteArmedUntil = 0;  // "Del" must be tapped twice

static int zoom = DEFAULT_ZOOM;
static double curLat = DEFAULT_LAT, curLon = DEFAULT_LON;  // last known position
static bool haveFix = false;
static double savedLat = DEFAULT_LAT, savedLon = DEFAULT_LON;  // last position stored in flash

// map cache: global pixel coords of the cache centre at cacheZoom
static bool cacheValid = false;
static int cacheZoom = -1;
static double cacheCx = 0, cacheCy = 0;
static uint32_t lastMapRender = 0;
static int tilesMissing = 0;

static const uint16_t COL_BG = 0x0000;
static const uint16_t COL_FG = 0xFFFF;
static const uint16_t COL_DIM = 0x8410;
static const uint16_t COL_ACCENT = 0x07FF;  // cyan
static const uint16_t COL_OK = 0x07E0;
static const uint16_t COL_WARN = 0xFD20;
static const uint16_t COL_BAD = 0xF800;
static const uint16_t COL_BTN = 0x2945;
static const uint16_t COL_MAP_BG = 0x4208;

// ---------------------------------------------------------------- helpers
struct Btn {
  int x, y, w, h;
  bool hit(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

static void drawButton(LGFX_Sprite& g, const Btn& b, const char* label, uint16_t bg = COL_BTN) {
  g.fillRoundRect(b.x, b.y, b.w, b.h, 6, bg);
  g.drawRoundRect(b.x, b.y, b.w, b.h, 6, COL_DIM);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(COL_FG);
  g.setTextDatum(textdatum_t::middle_center);
  g.drawString(label, b.x + b.w / 2, b.y + b.h / 2);
  g.setTextDatum(textdatum_t::top_left);
}

static double distanceM(double lat1, double lon1, double lat2, double lon2) {
  return TinyGPSPlus::distanceBetween(lat1, lon1, lat2, lon2);
}

static double bearingDeg(double lat1, double lon1, double lat2, double lon2) {
  return TinyGPSPlus::courseTo(lat1, lon1, lat2, lon2);
}

static void formatDistance(double m, char* out, size_t n) {
  if (m < 1000) snprintf(out, n, "%.0f m", m);
  else if (m < 10000) snprintf(out, n, "%.2f km", m / 1000.0);
  else snprintf(out, n, "%.1f km", m / 1000.0);
}

// Web Mercator ("slippy map") global pixel coordinates, 256 px tiles
static void latLonToPixel(double lat, double lon, int z, double& px, double& py) {
  if (lat > 85.0511) lat = 85.0511;
  if (lat < -85.0511) lat = -85.0511;
  double n = 256.0 * (double)(1UL << z);
  px = (lon + 180.0) / 360.0 * n;
  double r = lat * DEG_TO_RAD;
  py = (1.0 - log(tan(r) + 1.0 / cos(r)) / PI) / 2.0 * n;
}

// Arrow pointing at angleDeg (0 = up, clockwise), centred at cx,cy
static void drawArrow(LGFX_Sprite& g, int cx, int cy, int r, double angleDeg, uint16_t col) {
  double a = angleDeg * DEG_TO_RAD;
  auto pt = [&](double ang, double rad, int& x, int& y) {
    x = cx + (int)lround(sin(ang) * rad);
    y = cy - (int)lround(cos(ang) * rad);
  };
  int tx, ty, lx, ly, rx, ry, nx, ny;
  pt(a, r, tx, ty);
  pt(a + 2.5, r * 0.8, lx, ly);
  pt(a - 2.5, r * 0.8, rx, ry);
  pt(a + PI, r * 0.3, nx, ny);
  g.fillTriangle(tx, ty, lx, ly, nx, ny, col);
  g.fillTriangle(tx, ty, nx, ny, rx, ry, col);
}

static const char* cardinal(double deg) {
  static const char* names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int i = (int)((deg + 22.5) / 45.0) & 7;
  return names[i];
}

static bool isMoving() {
  return haveFix && gps.speed.isValid() && gps.speed.kmph() >= MOVING_KMPH && gps.course.isValid();
}

// ---------------------------------------------------------------- local time
// Day number <-> calendar date (days since 1970-01-01), from Howard Hinnant's algorithms
static long daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static void civilFromDays(long z, int& y, int& m, int& d) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const long doe = z - era * 146097;
  const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400 + (m <= 2));
}

static long lastSunday(int y, int m) {
  long last = daysFromCivil(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - 1;
  int wd = (int)((last + 4) % 7);  // 0 = Sunday (1970-01-01 was a Thursday)
  return last - wd;
}

// GPS UTC date/time -> local date/time with time zone and EU summer time
static bool localDateTime(int& Y, int& Mo, int& D, int& h, int& mi, int& s) {
  if (!gps.date.isValid() || !gps.time.isValid() || gps.date.year() < 2020) return false;
  int64_t t = (int64_t)daysFromCivil(gps.date.year(), gps.date.month(), gps.date.day()) * 86400 +
              gps.time.hour() * 3600 + gps.time.minute() * 60 + gps.time.second();
  int64_t off = UTC_OFFSET_MIN * 60;
#if EU_DST
  int64_t dstStart = (int64_t)lastSunday(gps.date.year(), 3) * 86400 + 3600;   // 01:00 UTC
  int64_t dstEnd = (int64_t)lastSunday(gps.date.year(), 10) * 86400 + 3600;
  if (t >= dstStart && t < dstEnd) off += 3600;
#endif
  t += off;
  civilFromDays((long)(t / 86400), Y, Mo, D);
  long rem = (long)(t % 86400);
  h = rem / 3600;
  mi = (rem / 60) % 60;
  s = rem % 60;
  return true;
}

// ---------------------------------------------------------------- persistence
static void saveWaypoints() {
  prefs.putInt("wpCount", wpCount);
  prefs.putBytes("wps", wps, sizeof(Waypoint) * wpCount);
}

static void loadSettings() {
  wpCount = prefs.getInt("wpCount", 0);
  if (wpCount < 0 || wpCount > MAX_WAYPOINTS) wpCount = 0;
  if (wpCount) prefs.getBytes("wps", wps, sizeof(Waypoint) * wpCount);
  zoom = prefs.getInt("zoom", DEFAULT_ZOOM);
  curLat = savedLat = prefs.getDouble("lat", DEFAULT_LAT);
  curLon = savedLon = prefs.getDouble("lon", DEFAULT_LON);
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

// ---------------------------------------------------------------- tab bar
static void drawTabs() {
  int tw = W / SCR_COUNT;
  lcd.setFont(&fonts::DejaVu18);
  lcd.setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < SCR_COUNT; i++) {
    bool active = (i == screen);
    lcd.fillRect(i * tw, CH, tw, TAB_H, active ? COL_ACCENT : COL_BTN);
    lcd.drawRect(i * tw, CH, tw, TAB_H, COL_BG);
    lcd.setTextColor(active ? COL_BG : COL_FG);
    lcd.drawString(TAB_NAMES[i], i * tw + tw / 2, CH + TAB_H / 2);
  }
  lcd.setTextDatum(textdatum_t::top_left);
}

// ---------------------------------------------------------------- INFO screen
static void drawStatusLine(LGFX_Sprite& g, int y) {
  g.setFont(&fonts::DejaVu18);
  if (gps.charsProcessed() < 10 && millis() > 5000) {
    g.setTextColor(COL_BAD);
    g.drawString("No GPS data - check wiring/baud", 6, y);
  } else if (!haveFix) {
    g.setTextColor(COL_WARN);
    g.setCursor(6, y);
    g.printf("Searching  see: %d  best: %d dB", totalInView(), bestSnr);
  } else {
    g.setTextColor(COL_OK);
    g.setCursor(6, y);
    g.printf("FIX  sats: %u/%d  HDOP: %.1f", gps.satellites.value(), totalInView(), gps.hdop.hdop());
  }
}

static void drawInfo() {
  LGFX_Sprite& g = canvas;
  g.fillScreen(COL_BG);
  drawStatusLine(g, 4);

  const int rowH = (CH - 30) / 7;
  int y = 30;
  auto row = [&](const char* label, const char* value) {
    g.setFont(&fonts::DejaVu18);
    g.setTextColor(COL_DIM);
    g.drawString(label, 6, y + 2);
    g.setFont(&fonts::DejaVu24);
    g.setTextColor(COL_FG);
    g.drawString(value, W / 3, y);
    y += rowH;
  };

  char buf[48];
  const char* na = "--";
  if (gps.location.isValid()) {
    double la = gps.location.lat(), lo = gps.location.lng();
    snprintf(buf, sizeof buf, "%.6f %c", fabs(la), la >= 0 ? 'N' : 'S');
    row("Lat", buf);
    snprintf(buf, sizeof buf, "%.6f %c", fabs(lo), lo >= 0 ? 'E' : 'W');
    row("Lon", buf);
  } else {
    row("Lat", na);
    row("Lon", na);
  }
  if (gps.altitude.isValid()) snprintf(buf, sizeof buf, "%.0f m", gps.altitude.meters());
  else strcpy(buf, na);
  row("Alt", buf);
  if (gps.speed.isValid()) snprintf(buf, sizeof buf, "%.1f km/h", gps.speed.kmph());
  else strcpy(buf, na);
  row("Speed", buf);
  if (isMoving()) snprintf(buf, sizeof buf, "%.0f deg %s", gps.course.deg(), cardinal(gps.course.deg()));
  else strcpy(buf, na);
  row("Course", buf);
  int Y, Mo, D, h, mi, sec;
  bool haveDate = localDateTime(Y, Mo, D, h, mi, sec);
  if (haveDate) {
    snprintf(buf, sizeof buf, "%02d:%02d:%02d", h, mi, sec);
  } else if (gps.time.isValid() && gps.time.value() != 0) {
    // (before it has heard a satellite the module reports 00:00:00, which is not a real time)
    // no date yet, so summer time is unknown: use the base offset only
    int mins = gps.time.hour() * 60 + gps.time.minute() + UTC_OFFSET_MIN;
    mins = ((mins % 1440) + 1440) % 1440;
    snprintf(buf, sizeof buf, "%02d:%02d:%02d", mins / 60, mins % 60, gps.time.second());
  } else strcpy(buf, na);
  row("Time", buf);
  if (haveDate) snprintf(buf, sizeof buf, "%02d.%02d.%04d", D, Mo, Y);
  else strcpy(buf, na);
  row("Date", buf);
}

// ---------------------------------------------------------------- MAP screen
static Btn btnZoomIn, btnZoomOut;

static bool drawTileFile(LGFX_Sprite& g, int z, long tx, long ty, int sx, int sy) {
  if (!sdOk) return false;
  char path[48];
  snprintf(path, sizeof path, "/tiles/%d/%ld/%ld.png", z, tx, ty);
  if (SD.exists(path)) return g.drawPngFile(SD, path, sx, sy);
  snprintf(path, sizeof path, "/tiles/%d/%ld/%ld.jpg", z, tx, ty);
  if (SD.exists(path)) return g.drawJpgFile(SD, path, sx, sy);
  return false;
}

static void renderMapCache(double cx, double cy, int z) {
  mapCache.fillScreen(COL_MAP_BG);
  long left = (long)floor(cx - W / 2.0);
  long top = (long)floor(cy - CH / 2.0);
  long maxT = (1L << z) - 1;
  tilesMissing = 0;
  auto fdiv = [](long a) { return a >= 0 ? a / 256 : -((-a + 255) / 256); };
  for (long ty = fdiv(top); ty <= fdiv(top + CH - 1); ty++) {
    for (long tx = fdiv(left); tx <= fdiv(left + W - 1); tx++) {
      if (tx < 0 || ty < 0 || tx > maxT || ty > maxT) continue;
      int sx = (int)(tx * 256 - left), sy = (int)(ty * 256 - top);
      if (!drawTileFile(mapCache, z, tx, ty, sx, sy)) {
        tilesMissing++;
        mapCache.drawRect(sx, sy, 256, 256, COL_DIM);
      }
    }
  }
  cacheValid = true;
  cacheZoom = z;
  cacheCx = cx;
  cacheCy = cy;
  lastMapRender = millis();
}

static void drawMap() {
  LGFX_Sprite& g = canvas;
  double cx, cy;
  latLonToPixel(curLat, curLon, zoom, cx, cy);

  // Re-decode tiles only when the zoom changed or we drifted far from the cached centre.
  double dx = cx - cacheCx, dy = cy - cacheCy;
  bool far = fabs(dx) > 40 || fabs(dy) > 40;
  bool drift = fabs(dx) > 6 || fabs(dy) > 6;
  if (!cacheValid || cacheZoom != zoom || far || (drift && millis() - lastMapRender > 3000)) {
    renderMapCache(cx, cy, zoom);
    dx = dy = 0;
  }

  g.fillScreen(COL_MAP_BG);
  mapCache.pushSprite(&g, (int)lround(-dx), (int)lround(-dy));

  // waypoints
  for (int i = 0; i < wpCount; i++) {
    double wx, wy;
    latLonToPixel(wps[i].lat, wps[i].lon, zoom, wx, wy);
    int sx = (int)lround(wx - cx + W / 2.0), sy = (int)lround(wy - cy + CH / 2.0);
    if (sx < -10 || sy < -10 || sx > W + 10 || sy > CH + 10) continue;
    uint16_t c = (i == wpSel) ? COL_WARN : 0xF81F;
    g.fillCircle(sx, sy, 5, c);
    g.drawCircle(sx, sy, 6, COL_BG);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(COL_BG);
    g.setCursor(sx + 8, sy - 6);
    g.printf("%d", i + 1);
  }

  // own position
  int px = W / 2, py = CH / 2;
  if (isMoving()) {
    g.fillCircle(px, py, 15, COL_FG);
    drawArrow(g, px, py, 13, gps.course.deg(), 0x001F);
  } else {
    g.fillCircle(px, py, 8, COL_FG);
    g.fillCircle(px, py, 6, haveFix ? 0x001F : COL_DIM);
  }

  // overlay text
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(COL_FG, COL_BG);
  g.setCursor(4, 4);
  g.printf(" z%d ", zoom);
  if (!haveFix) {
    g.setTextColor(COL_WARN, COL_BG);
    g.print(" no fix: last known position ");
  }
  if (!sdOk) {
    g.setTextColor(COL_BAD, COL_BG);
    g.setCursor(4, CH - 16);
    g.print(" SD card not found ");
  } else if (tilesMissing) {
    g.setTextColor(COL_WARN, COL_BG);
    g.setCursor(4, CH - 16);
    g.printf(" %d tile(s) missing for z%d ", tilesMissing, zoom);
  }

  drawButton(g, btnZoomIn, "+");
  drawButton(g, btnZoomOut, "-");
}

// ---------------------------------------------------------------- NAV screen
static Btn btnPrev, btnNext, btnSave, btnDel;

static void drawNav() {
  LGFX_Sprite& g = canvas;
  g.fillScreen(COL_BG);
  const int arrowR = min(W / 4, (CH - 60) / 2) - 4;
  const int acx = W - arrowR - 14, acy = 8 + arrowR + 4;
  char buf[48];

  if (wpCount == 0) {
    g.setFont(&fonts::DejaVu18);
    g.setTextColor(COL_DIM);
    g.drawString("No waypoints yet.", 8, 16);
    g.drawString("Tap Save to store", 8, 46);
    g.drawString("your current position.", 8, 70);
  } else {
    if (wpSel >= wpCount) wpSel = wpCount - 1;
    const Waypoint& wp = wps[wpSel];
    g.setFont(&fonts::DejaVu18);
    g.setTextColor(COL_ACCENT);
    g.setCursor(8, 8);
    g.printf("Waypoint %d/%d", wpSel + 1, wpCount);

    if (haveFix) {
      double d = distanceM(curLat, curLon, wp.lat, wp.lon);
      double b = bearingDeg(curLat, curLon, wp.lat, wp.lon);
      formatDistance(d, buf, sizeof buf);
      g.setFont(&fonts::DejaVu40);
      g.setTextColor(COL_FG);
      g.drawString(buf, 8, 34);

      g.setFont(&fonts::DejaVu18);
      g.setTextColor(COL_DIM);
      g.setCursor(8, 84);
      g.printf("Bearing %.0f %s", b, cardinal(b));
      g.setCursor(8, 108);
      if (isMoving()) {
        double secs = d / (gps.speed.kmph() / 3.6);
        if (secs < 3600) g.printf("ETA %d min", (int)(secs / 60 + 0.5));
        else g.printf("ETA %.1f h", secs / 3600.0);
      } else {
        g.print("ETA --");
      }

      g.drawCircle(acx, acy, arrowR + 3, COL_DIM);
      if (isMoving()) {
        // up = direction you are travelling
        drawArrow(g, acx, acy, arrowR, b - gps.course.deg(), COL_OK);
        g.setFont(&fonts::DejaVu12);
        g.setTextColor(COL_DIM);
        g.setTextDatum(textdatum_t::top_center);
        g.drawString("up = your direction", acx, acy + arrowR + 6);
      } else {
        // not moving: GPS has no heading, so draw north-up
        drawArrow(g, acx, acy, arrowR, b, COL_WARN);
        g.setFont(&fonts::DejaVu12);
        g.setTextColor(COL_WARN);
        g.setTextDatum(textdatum_t::top_center);
        g.drawString("north-up (walk to align)", acx, acy + arrowR + 6);
        g.setTextColor(COL_DIM);
        g.drawString("N", acx, acy - arrowR - 2 - 12);
      }
      g.setTextDatum(textdatum_t::top_left);
    } else {
      g.setFont(&fonts::DejaVu18);
      g.setTextColor(COL_WARN);
      g.drawString("Waiting for GPS fix...", 8, 40);
    }
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(COL_DIM);
    g.setCursor(8, 134);
    g.printf("%.5f, %.5f", wp.lat, wp.lon);
  }

  drawButton(g, btnPrev, "<");
  drawButton(g, btnNext, ">");
  drawButton(g, btnSave, "Save", haveFix ? COL_BTN : 0x18C3);
  bool armed = millis() < deleteArmedUntil;
  drawButton(g, btnDel, armed ? "Sure?" : "Del", armed ? COL_BAD : COL_BTN);
}

// ---------------------------------------------------------------- input
static void onTap(int x, int y) {
  if (y >= CH) {
    int t = x * SCR_COUNT / W;
    if (t >= 0 && t < SCR_COUNT && t != screen) {
      screen = (Screen)t;
      drawTabs();
    }
    return;
  }
  if (screen == SCR_MAP) {
    if (btnZoomIn.hit(x, y) && zoom < MAX_ZOOM) zoom++;
    else if (btnZoomOut.hit(x, y) && zoom > MIN_ZOOM) zoom--;
    else return;
    prefs.putInt("zoom", zoom);
  } else if (screen == SCR_NAV) {
    if (btnPrev.hit(x, y) && wpCount) wpSel = (wpSel + wpCount - 1) % wpCount;
    else if (btnNext.hit(x, y) && wpCount) wpSel = (wpSel + 1) % wpCount;
    else if (btnSave.hit(x, y) && haveFix && wpCount < MAX_WAYPOINTS) {
      wps[wpCount++] = {curLat, curLon};
      wpSel = wpCount - 1;
      saveWaypoints();
    } else if (btnDel.hit(x, y) && wpCount) {
      if (millis() < deleteArmedUntil) {
        for (int i = wpSel; i < wpCount - 1; i++) wps[i] = wps[i + 1];
        wpCount--;
        if (wpSel >= wpCount) wpSel = wpCount ? wpCount - 1 : 0;
        saveWaypoints();
        deleteArmedUntil = 0;
      } else {
        deleteArmedUntil = millis() + 3000;
      }
    }
  }
}

static void handleTouch() {
  static bool wasDown = false;
  int32_t x, y;
  bool down = lcd.getTouch(&x, &y);
  if (down && !wasDown) onTap(x, y);
  wasDown = down;
}

static void layoutButtons() {
  btnZoomIn = {W - 50, 8, 42, 42};
  btnZoomOut = {W - 50, 56, 42, 42};
  int by = CH - 46, bw = (W - 5 * 6) / 4;
  btnPrev = {6, by, bw, 40};
  btnNext = {6 * 2 + bw, by, bw, 40};
  btnSave = {6 * 3 + bw * 2, by, bw, 40};
  btnDel = {6 * 4 + bw * 3, by, bw, 40};
}

// ---------------------------------------------------------------- setup / loop
static void fatal(const char* msg) {
  lcd.fillScreen(COL_BAD);
  lcd.setTextColor(COL_FG);
  lcd.setFont(&fonts::DejaVu18);
  lcd.drawString(msg, 6, 6);
  Serial.println(msg);
  while (true) delay(1000);
}

void setup() {
  Serial.begin(115200);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
  setupGsv();

  lcd.init();
  lcd.setRotation(SCREEN_ROTATION);
  lcd.setBrightness(200);
  W = lcd.width();
  H = lcd.height();
  CH = H - TAB_H;

  canvas.setPsram(true);
  canvas.setColorDepth(16);
  mapCache.setPsram(true);
  mapCache.setColorDepth(16);
  if (!canvas.createSprite(W, CH) || !mapCache.createSprite(W, CH))
    fatal("Out of memory: needs a board with PSRAM");

  sdSPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  sdOk = SD.begin(PIN_SD_CS, sdSPI, 20000000);
  Serial.printf("SD card: %s\n", sdOk ? "OK" : "not found");

  prefs.begin("gps", false);
  loadSettings();

  // Hold a finger on the screen during the first 1.5 s to redo touch calibration.
  lcd.fillScreen(COL_BG);
  lcd.setFont(&fonts::DejaVu18);
  lcd.setTextColor(COL_FG);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.drawString("ESP32 GPS", W / 2, H / 2 - 14);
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

  layoutButtons();
  lcd.fillScreen(COL_BG);
  drawTabs();
}

void loop() {
  while (gpsSerial.available()) gps.encode(gpsSerial.read());
  updateGsv();

  haveFix = gps.location.isValid() && gps.location.age() < 3000;
  if (haveFix) {
    curLat = gps.location.lat();
    curLon = gps.location.lng();
    // remember the position (for the map at next boot) after moving 200 m, to spare the flash
    if (distanceM(curLat, curLon, savedLat, savedLon) > 200) {
      savedLat = curLat;
      savedLon = curLon;
      prefs.putDouble("lat", savedLat);
      prefs.putDouble("lon", savedLon);
    }
  }

  handleTouch();

  static uint32_t lastFrame = 0;
  if (millis() - lastFrame >= 200) {
    lastFrame = millis();
    switch (screen) {
      case SCR_INFO: drawInfo(); break;
      case SCR_MAP: drawMap(); break;
      case SCR_NAV: drawNav(); break;
      default: break;
    }
    canvas.pushSprite(0, 0);
  }
  delay(5);
}
