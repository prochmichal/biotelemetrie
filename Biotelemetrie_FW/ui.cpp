// =====================================================================
//  ui.cpp – grafické prvky: hlavička, nápovědy, toasty, přechody,
//  grafy, animované vektorové ikony, screenshot přes sériovou linku
// =====================================================================
#include "core.h"

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);

static uint8_t lastFrame[1024];
static uint8_t snap[1024];
static uint8_t trKind = 0;
static uint32_t trT0 = 0;
static bool shotReq = false;

void uiBegin() {
  u8g2.setBusClock(400000);
  u8g2.begin();
  u8g2.setContrast(cfg.contrast);
  u8g2.setFontMode(1);
  u8g2.setBitmapMode(1);
  memset(lastFrame, 0, sizeof(lastFrame));
}

// ------------------------------------------------------------ ořez
static int clipSt[6][4];
static int clipDepth = 0;
static int cX0 = 0, cY0 = 0, cX1 = 128, cY1 = 64;
static void applyClip() {
  if (cX0 <= 0 && cY0 <= 0 && cX1 >= 128 && cY1 >= 64) u8g2.setMaxClipWindow();
  else if (cX1 <= cX0 || cY1 <= cY0) u8g2.setClipWindow(0, 0, 0, 0);
  else u8g2.setClipWindow(cX0, cY0, cX1, cY1);
}
void pushClip(int x0, int y0, int x1, int y1) {
  if (clipDepth < 6) { clipSt[clipDepth][0] = cX0; clipSt[clipDepth][1] = cY0; clipSt[clipDepth][2] = cX1; clipSt[clipDepth][3] = cY1; clipDepth++; }
  cX0 = max(cX0, x0); cY0 = max(cY0, y0); cX1 = min(cX1, x1); cY1 = min(cY1, y1);
  applyClip();
}
void popClip() {
  if (clipDepth > 0) { clipDepth--; cX0 = clipSt[clipDepth][0]; cY0 = clipSt[clipDepth][1]; cX1 = clipSt[clipDepth][2]; cY1 = clipSt[clipDepth][3]; }
  else { cX0 = 0; cY0 = 0; cX1 = 128; cY1 = 64; }
  applyClip();
}

// ------------------------------------------------------------ bezpečné kreslení (záporné souřadnice)
void fillRectS(int x, int y, int w, int h) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > 128) w = 128 - x;
  if (y + h > 64) h = 64 - y;
  if (w > 0 && h > 0) u8g2.drawBox(x, y, w, h);
}
void frameRectS(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  for (int i = x; i < x + w; i++) {
    if (i < 0 || i > 127) continue;
    if (y >= 0 && y < 64) u8g2.drawPixel(i, y);
    if (y + h - 1 >= 0 && y + h - 1 < 64) u8g2.drawPixel(i, y + h - 1);
  }
  for (int j = y; j < y + h; j++) {
    if (j < 0 || j > 63) continue;
    if (x >= 0 && x < 128) u8g2.drawPixel(x, j);
    if (x + w - 1 >= 0 && x + w - 1 < 128) u8g2.drawPixel(x + w - 1, j);
  }
}
static int rclamp(int w, int h, int r) {
  int m = min(w, h) / 2 - 1;
  if (r > m) r = m;
  return r < 0 ? 0 : r;
}
void rboxS(int x, int y, int w, int h, int r) {
  if (w <= 0 || h <= 0) return;
  r = rclamp(w, h, r);
  if (x >= 0 && y >= 0 && x + w <= 128 && y + h <= 64 && r > 0) { u8g2.drawRBox(x, y, w, h, r); return; }
  fillRectS(x, y, w, h);
}
void rframeS(int x, int y, int w, int h, int r) {
  if (w <= 0 || h <= 0) return;
  r = rclamp(w, h, r);
  if (x >= 0 && y >= 0 && x + w <= 128 && y + h <= 64 && r > 0) { u8g2.drawRFrame(x, y, w, h, r); return; }
  frameRectS(x, y, w, h);
}
void drawDashedH(int x0, int x1, int y, int on, int off) {
  if (y < 0 || y > 63) return;
  for (int x = x0; x <= x1; x += on + off)
    for (int k = 0; k < on && x + k <= x1; k++)
      if (x + k >= 0 && x + k < 128) u8g2.drawPixel(x + k, y);
}
void drawDottedH(int x0, int x1, int y) { drawDashedH(x0, x1, y, 1, 1); }

void drawThickLine(int x0, int y0, int x1, int y1) {
  u8g2.drawLine(x0, y0, x1, y1);
  if (abs(x1 - x0) > abs(y1 - y0)) u8g2.drawLine(x0, y0 + 1, x1, y1 + 1);
  else u8g2.drawLine(x0 + 1, y0, x1 + 1, y1);
}

void drawRing(int cx, int cy, int r, float frac, int thick) {
  for (int a = 0; a < 360; a += 12) {   // tečkovaná dráha
    float rad = a * DEG_TO_RAD;
    int px = cx + lroundf(r * sinf(rad)), py = cy - lroundf(r * cosf(rad));
    if (px >= 0 && px < 128 && py >= 0 && py < 64) u8g2.drawPixel(px, py);
  }
  frac = clampf(frac, 0, 1);
  float end = frac * 2 * PI, step = 0.7f / r;
  for (float a = 0; a <= end; a += step)
    for (int t = 0; t < thick; t++) {
      int px = cx + lroundf((r - t) * sinf(a)), py = cy - lroundf((r - t) * cosf(a));
      if (px >= 0 && px < 128 && py >= 0 && py < 64) u8g2.drawPixel(px, py);
    }
}

// ------------------------------------------------------------ text
int textW(const char *s) { return u8g2.getUTF8Width(s); }
void textC(int cx, int y, const char *s) { u8g2.drawUTF8(cx - textW(s) / 2, y, s); }
void textR(int xr, int y, const char *s) { u8g2.drawUTF8(xr - textW(s), y, s); }

void drawKeyGlyph(int x, int y, Key k) {
  // 7x7 symbol tlačítka, (x,y) = levý horní roh
  uint8_t col = u8g2.getDrawColor();
  switch (k) {
    case K_UP:
      u8g2.drawRBox(x, y, 7, 7, 1);
      u8g2.setDrawColor(col == 1 ? 0 : 1);
      u8g2.drawTriangle(x + 1, y + 5, x + 6, y + 5, x + 3, y + 1);
      break;
    case K_DOWN:
      u8g2.drawRBox(x, y, 7, 7, 1);
      u8g2.setDrawColor(col == 1 ? 0 : 1);
      u8g2.drawTriangle(x + 1, y + 2, x + 6, y + 2, x + 3, y + 6);
      break;
    case K_OK:
      u8g2.drawCircle(x + 3, y + 3, 3);
      u8g2.drawDisc(x + 3, y + 3, 1);
      break;
    case K_ACT: {
      u8g2.drawRBox(x, y, 7, 7, 1);
      u8g2.setDrawColor(col == 1 ? 0 : 1);
      static const uint8_t Bm[5] = {0b110, 0b101, 0b110, 0b101, 0b110};
      for (int j = 0; j < 5; j++)
        for (int i = 0; i < 3; i++)
          if (Bm[j] & (4 >> i)) u8g2.drawPixel(x + 2 + i, y + 1 + j);
    } break;
    default: break;
  }
  u8g2.setDrawColor(col);
}

int hintText(int x, int y, const char *s) {
  char buf[48];
  int n = 0;
  while (true) {
    char c = *s;
    if (c == 0 || (c >= 1 && c <= 4)) {
      if (n) { buf[n] = 0; u8g2.drawUTF8(x, y, buf); x += textW(buf); n = 0; }
      if (c == 0) break;
      drawKeyGlyph(x, y - 6, (Key)(c - 1));
      x += 9;
      s++;
      continue;
    }
    if (n < 46) buf[n++] = c;
    s++;
  }
  return x;
}

int chip(int x, int y, const char *s, bool inv) {
  u8g2.setFont(FONT_TINY);
  int w = textW(s) + 6;
  if (inv) {
    u8g2.drawRBox(x, y, w, 9, 3);
    u8g2.setDrawColor(0);
    u8g2.drawUTF8(x + 3, y + 7, s);
    u8g2.setDrawColor(1);
  } else {
    u8g2.drawRFrame(x, y, w, 9, 3);
    u8g2.drawUTF8(x + 3, y + 7, s);
  }
  return w;
}

void drawBar(int x, int y, int w, int h, float frac) {
  u8g2.drawFrame(x, y, w, h);
  int fw = (int)((w - 4) * clampf(frac, 0, 1));
  if (fw > 0) u8g2.drawBox(x + 2, y + 2, fw, h - 4);
}

void drawProgressDots(int cx, int y, int n, int active) {
  int x0 = cx - (n * 6) / 2;
  for (int i = 0; i < n; i++) {
    if (i == active) u8g2.drawRBox(x0 + i * 6 - 1, y - 1, 5, 3, 1);
    else u8g2.drawPixel(x0 + i * 6 + 1, y);
  }
}

// ------------------------------------------------------------ symboly
void drawCheck(int x, int y) {
  u8g2.drawLine(x, y + 2, x + 2, y + 4);
  u8g2.drawLine(x + 2, y + 4, x + 6, y);
  u8g2.drawLine(x, y + 3, x + 2, y + 5);
  u8g2.drawLine(x + 2, y + 5, x + 6, y + 1);
}
void drawCross(int x, int y) {
  u8g2.drawLine(x, y, x + 5, y + 5);
  u8g2.drawLine(x + 5, y, x, y + 5);
}
void drawWifiIcon(int x, int y) {   // 9x7
  u8g2.drawCircle(x + 4, y + 7, 6, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  u8g2.drawCircle(x + 4, y + 7, 3, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  u8g2.drawBox(x + 4, y + 6, 1, 1);
}
static void drawSpeakerOff(int x, int y) {   // 9x7
  u8g2.drawBox(x, y + 2, 2, 3);
  u8g2.drawTriangle(x + 1, y + 3, x + 4, y, x + 4, y + 6);
  u8g2.drawLine(x + 6, y + 1, x + 8, y + 5);
  u8g2.drawLine(x + 8, y + 1, x + 6, y + 5);
}

void drawHeart(int cx, int cy, float s) {
  int r = max(1, (int)lroundf(6.6f * s));
  u8g2.drawDisc(cx - lroundf(6 * s), cy - lroundf(4 * s), r);
  u8g2.drawDisc(cx + lroundf(6 * s), cy - lroundf(4 * s), r);
  u8g2.drawTriangle(cx - lroundf(12.4f * s), cy - lroundf(1.5f * s), cx + lroundf(12.4f * s), cy - lroundf(1.5f * s),
                    cx, cy + lroundf(12 * s));
  u8g2.drawTriangle(cx - lroundf(12.6f * s), cy - lroundf(3.5f * s), cx + lroundf(12.6f * s), cy - lroundf(3.5f * s),
                    cx, cy + lroundf(10 * s));
}

void drawSprite(const char *const *rows, int h, int x, int y, bool flipX) {
  uint8_t col = u8g2.getDrawColor();
  for (int j = 0; j < h; j++) {
    const char *r = rows[j];
    int w = strlen(r);
    for (int i = 0; i < w; i++) {
      char c = r[i];
      if (c == ' ') continue;
      int px = flipX ? x + w - 1 - i : x + i, py = y + j;
      if (px < 0 || px > 127 || py < 0 || py > 63) continue;
      u8g2.setDrawColor(c == '#' ? col : (col ? 0 : 1));
      u8g2.drawPixel(px, py);
    }
  }
  u8g2.setDrawColor(col);
}

void drawCube(int cx, int cy, float size, float rx, float ry, float rz) {
  static const int8_t V[8][3] = {{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
  static const uint8_t E[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
  float sx = sinf(rx), cxr = cosf(rx), sy = sinf(ry), cyr = cosf(ry), sz = sinf(rz), czr = cosf(rz);
  int px[8], py[8];
  for (int i = 0; i < 8; i++) {
    float x = V[i][0], y = V[i][1], z = V[i][2];
    float y1 = y * cxr - z * sx, z1 = y * sx + z * cxr;          // kolem X
    float x2 = x * cyr + z1 * sy, z2 = -x * sy + z1 * cyr;       // kolem Y
    float x3 = x2 * czr - y1 * sz, y3 = x2 * sz + y1 * czr;      // kolem Z
    float p = 3.2f / (4.2f - z2);                                // perspektiva
    px[i] = cx + lroundf(x3 * size * p);
    py[i] = cy + lroundf(y3 * size * p);
  }
  for (int e = 0; e < 12; e++) {
    int a = E[e][0], b = E[e][1];
    if (px[a] < 0 || px[b] < 0 || py[a] < 0 || py[b] < 0 || px[a] > 127 || px[b] > 127 || py[a] > 63 || py[b] > 63) continue;
    u8g2.drawLine(px[a], py[a], px[b], py[b]);
  }
  // přední stěna zvýrazněná tečkou ve středu
  int fx = (px[4] + px[5] + px[6] + px[7]) / 4, fy = (py[4] + py[5] + py[6] + py[7]) / 4;
  if (fx > 1 && fx < 126 && fy > 1 && fy < 62) u8g2.drawDisc(fx, fy, 1);
}

// ------------------------------------------------------------ graf
int traceY(float v, int y, int h, float lo, float hi) {
  float k = (v - lo) / (hi - lo);
  int yy = y + h - 1 - lroundf(k * (h - 1));
  return yy < y ? y : (yy > y + h - 1 ? y + h - 1 : yy);
}

void drawTrace(const Ring16 &r, uint32_t end, int n, int x, int y, int w, int h,
               float &lo, float &hi, float minSpan, bool autoscale) {
  if (n < w) n = w;
  uint32_t start = end - n;
  if (autoscale) {
    int mn = 32767, mx = -32768;
    for (int i = 0; i < n; i += 2) { int v = r.at(start + i); if (v < mn) mn = v; if (v > mx) mx = v; }
    float span = mx - mn;
    float mid = (mx + mn) / 2.0f;
    if (span < minSpan) span = minSpan;
    float tlo = mid - span * 0.58f, thi = mid + span * 0.58f;
    if (hi - lo < 1 || lo > mx || hi < mn) { lo = tlo; hi = thi; }    // první zobrazení / velký skok
    else { lo = approach(lo, tlo, 0.35f); hi = approach(hi, thi, 0.35f); }
  }
  if (hi - lo < 1) hi = lo + 1;
  int prevY = -1;
  for (int px = 0; px < w; px++) {
    uint32_t i0 = start + (uint32_t)px * n / w, i1 = start + (uint32_t)(px + 1) * n / w;
    if (i1 <= i0) i1 = i0 + 1;
    int mn = 32767, mx = -32768;
    for (uint32_t i = i0; i < i1; i++) { int v = r.at(i); if (v < mn) mn = v; if (v > mx) mx = v; }
    int y0 = traceY(mx, y, h, lo, hi), y1 = traceY(mn, y, h, lo, hi);
    if (prevY >= 0) { if (prevY < y0) y0 = prevY; if (prevY > y1) y1 = prevY; }
    u8g2.drawVLine(x + px, y0, y1 - y0 + 1);
    prevY = traceY(r.at(i1 - 1), y, h, lo, hi);
  }
}

// ------------------------------------------------------------ hlavička, nápovědy, toasty
void uiStatusIcons(int xr) {
  (void)xr;
}

void uiHeader(const char *title, const char *right) {
  int xr = 127;
  if (telemetryOn()) { drawWifiIcon(xr - 8, 1); xr -= 12; }
  if (!cfg.sound) { drawSpeakerOff(xr - 8, 1); xr -= 12; }
  if (right) { u8g2.setFont(FONT_SMALL); textR(xr, 8, right); xr -= textW(right) + 3; }
  // titulek se ořízne před ikonami / pravým textem, nikdy je nepřekryje
  u8g2.setFont(FONT_BOLD);
  u8g2.drawTriangle(0, 4, 3, 1, 3, 7);           // šipka "zpět" (horní tlačítko)
  pushClip(0, 0, xr, 10);
  u8g2.drawUTF8(6, 8, title);
  popClip();
  drawDottedH(0, 127, 10);
}

static char hintBuf[64];
static uint32_t hintT0 = 0;
static uint16_t hintMs = 0;
static int hintWidth(const char *s) {
  u8g2.setFont(FONT_TINY);
  int w = 0; char b[48]; int n = 0;
  while (true) {
    char c = *s;
    if (c == 0 || (c >= 1 && c <= 4)) { if (n) { b[n] = 0; w += textW(b); n = 0; } if (!c) break; w += 9; s++; continue; }
    if (n < 46) b[n++] = c;
    s++;
  }
  return w;
}
static int hintW = 0;
void uiHint(const char *text, uint16_t ms) {
  strncpy(hintBuf, text, sizeof(hintBuf) - 1);
  hintBuf[sizeof(hintBuf) - 1] = 0;
  hintW = hintWidth(hintBuf);
  if (hintW > 124) ms += (hintW - 124) * 40 + 600;   // dlouhá nápověda běží -> zobraz déle
  hintT0 = millis();
  hintMs = ms;
}

void uiHintClear() { hintMs = 0; }

static char toastBuf[96];
static uint32_t toastT0 = 0;
static uint16_t toastMs = 0;
void uiToast(const char *text, uint16_t ms) {
  strncpy(toastBuf, text, sizeof(toastBuf) - 1);
  toastBuf[sizeof(toastBuf) - 1] = 0;
  toastT0 = millis();
  toastMs = ms;
}

void uiDrawOverlays() {
  uint32_t now = millis();
  // spodní nápověda – vyjede zdola a po chvíli zase zajede
  if (hintMs) {
    uint32_t age = now - hintT0;
    if (age > hintMs + 250u) hintMs = 0;
    else {
      float k = age < 250 ? easeOutCubic(age / 250.0f) : (age > hintMs ? 1 - easeInOutCubic((age - hintMs) / 250.0f) : 1);
      int y = 64 - lroundf(11 * k);
      u8g2.setDrawColor(0);
      fillRectS(0, y, 128, 64 - y);
      u8g2.setDrawColor(1);
      u8g2.drawHLine(0, y, 128);
      u8g2.setFont(FONT_TINY);
      if (hintW <= 124) hintText(64 - hintW / 2, y + 9, hintBuf);
      else {   // běžící text: po chvíli odjede doleva, aby šel přečíst celý
        int over = hintW - 124;
        int off = (int)clampf(((int)age - 700) / 40.0f, 0, over);
        hintText(2 - off, y + 9, hintBuf);
      }
    }
  }
  // toast uprostřed
  if (remoteMsgUntil && (int32_t)(now - remoteMsgUntil) < 0 && !toastMs) uiToast(remoteMsg, remoteMsgUntil - now);
  if (toastMs) {
    uint32_t age = now - toastT0;
    if (age > toastMs) toastMs = 0;
    else {
      float kin = easeOutBack(age / 220.0f), kout = easeOutCubic((toastMs - age) / 180.0f);
      float k = min(kin, kout);
      u8g2.setFont(FONT_BOLD);
      int tw = textW(toastBuf);
      if (tw > 118) { u8g2.setFont(FONT_SMALL); tw = textW(toastBuf); }
      // dlouhý text (např. zpráva z mobilu): do 1. řádku co nejvíc slov, zbytek na 2. řádek
      char l1[96], l2[96];
      strcpy(l1, toastBuf); l2[0] = 0;
      if (tw > 118) {
        int len = strlen(toastBuf), cut = -1;
        for (int i = 1; i < len; i++) {
          if (toastBuf[i] != ' ') continue;
          memcpy(l1, toastBuf, i); l1[i] = 0;
          if (textW(l1) <= 118) cut = i; else break;
        }
        if (cut > 0) {
          memcpy(l1, toastBuf, cut); l1[cut] = 0;
          strcpy(l2, toastBuf + cut + 1);
          // ani druhý řádek se nevejde -> zkrátit (po celých znacích UTF-8) a přidat ".."
          int n = strlen(l2);
          while (n > 0 && textW(l2) > 118) {
            do { n--; } while (n > 0 && ((uint8_t)l2[n] & 0xC0) == 0x80);
            l2[n] = 0;
            if (n > 0) { strcpy(l2 + n, ".."); if (textW(l2) <= 118) break; l2[n] = 0; }
          }
        } else strcpy(l1, toastBuf);
        tw = max(textW(l1), textW(l2));
      }
      bool two = l2[0] != 0;
      int w = (int)((tw + 16) * k), h = two ? 27 : 17;
      if (w > 126) w = 126;
      if (w > 6) {
        int x = 64 - w / 2, y = 32 - h / 2;
        u8g2.setDrawColor(0);
        rboxS(x - 2, y - 2, w + 4, h + 4, 6);
        u8g2.setDrawColor(1);
        rboxS(x, y, w, h, 5);
        if (k > 0.85f) {
          u8g2.setDrawColor(0);
          pushClip(x + 2, y, x + w - 2, y + h);
          textC(64, y + 12, l1);
          if (two) textC(64, y + 23, l2);
          popClip();
          u8g2.setDrawColor(1);
        }
      }
    }
  }
}

// ------------------------------------------------------------ přechody mezi obrazovkami
void uiTransition(uint8_t kind) {
  memcpy(snap, lastFrame, sizeof(snap));
  trKind = kind;
  trT0 = millis();
}

static inline uint64_t colGet(const uint8_t *b, int x) {
  uint64_t v = 0;
  for (int p = 0; p < 8; p++) v |= (uint64_t)b[p * 128 + x] << (8 * p);
  return v;
}
static inline void colPut(uint8_t *b, int x, uint64_t v) {
  for (int p = 0; p < 8; p++) b[p * 128 + x] = (uint8_t)(v >> (8 * p));
}
static inline uint64_t rowMask(int y0, int y1) {   // bity y0..y1-1
  if (y0 < 0) y0 = 0;
  if (y1 > 64) y1 = 64;
  if (y1 <= y0) return 0;
  uint64_t m = (y1 - y0 >= 64) ? ~0ULL : (((1ULL << (y1 - y0)) - 1) << y0);
  return m;
}

void uiCompose() {
  if (!trKind) return;
  const float DUR = trKind == 3 ? 220.0f : 280.0f;
  float t = (millis() - trT0) / DUR;
  if (t >= 1) { trKind = 0; return; }
  uint8_t *buf = u8g2.getBufferPtr();
  if (trKind == 1 || trKind == 2) {
    float e = trKind == 1 ? easeOutCubic(t) : 1 - easeInOutCubic(t);
    int rx0 = lroundf(lerpf(CARD_ICON_X, 0, e)), ry0 = lroundf(lerpf(CARD_ICON_Y, 0, e));
    int rx1 = lroundf(lerpf(CARD_ICON_X + CARD_ICON_S, 128, e)), ry1 = lroundf(lerpf(CARD_ICON_Y + CARD_ICON_S, 64, e));
    uint64_t m = rowMask(ry0, ry1);
    for (int x = 0; x < 128; x++) {
      uint64_t nw = colGet(buf, x), od = colGet(snap, x);
      uint64_t mm = (x >= rx0 && x < rx1) ? m : 0;
      uint64_t res = trKind == 1 ? ((nw & mm) | (od & ~mm)) : ((od & mm) | (nw & ~mm));
      colPut(buf, x, res);
    }
    u8g2.setDrawColor(1);
    int r = lroundf(lerpf(7, 2, e));
    if (rx1 - rx0 > 4 && ry1 - ry0 > 4) {
      u8g2.setDrawColor(0);
      frameRectS(rx0 - 1, ry0 - 1, rx1 - rx0 + 2, ry1 - ry0 + 2);
      u8g2.setDrawColor(1);
      rframeS(rx0, ry0, rx1 - rx0, ry1 - ry0, r);
    }
  } else if (trKind == 3 || trKind == 4) {   // posun doleva / doprava
    float e = easeOutCubic(t);
    int off = lroundf((1 - e) * 128);
    static uint8_t tmp[1024];
    memcpy(tmp, buf, 1024);
    for (int x = 0; x < 128; x++) {
      uint64_t v;
      if (trKind == 3) v = (x >= off) ? colGet(tmp, x - off) : colGet(snap, x + (128 - off));        // nová zprava
      else v = (x < 128 - off) ? colGet(tmp, x + off) : colGet(snap, x - (128 - off));               // nová zleva
      colPut(buf, x, v);
    }
  }
}

void uiScreenshot() { shotReq = true; }

void uiFrameDone() {
  memcpy(lastFrame, u8g2.getBufferPtr(), sizeof(lastFrame));
  if (shotReq) {
    shotReq = false;
    static const char HEX_[] = "0123456789ABCDEF";
    char line[129];
    Serial.print("#FB:");
    for (int i = 0; i < 1024; i += 64) {
      for (int j = 0; j < 64; j++) { uint8_t b = lastFrame[i + j]; line[j * 2] = HEX_[b >> 4]; line[j * 2 + 1] = HEX_[b & 15]; }
      line[128] = 0;
      Serial.print(line);
    }
    Serial.println();
  }
}

// ------------------------------------------------------------ animované ikony 32x32
static const char *const SPR_FLY_UP[] = {
  "#  ## ##   #",
  "##########  ",
  " ######### #",
  "  ########  ",
  "   ######   ",
  "    ####    ",
  "     ##     ",
};
static const char *const SPR_FLY_DN[] = {
  "   ## ##    ",
  " #########  ",
  "##########  ",
  "# ######## #",
  "   ######   ",
  "    ####    ",
  "     ##     ",
};

void drawIcon(uint8_t id, int x, int y, uint32_t t) {
  int cx = x + 16, cy = y + 16;
  pushClip(x, y, x + 32, y + 32);
  switch (id) {
    case IC_HEART: {
      float ph = fmodf(t / 1000.0f, 0.88f) / 0.88f;
      float s = 0.88f + 0.12f * (expf(-ph * 18) + 0.6f * expf(-fabsf(ph - 0.25f) * 22));
      drawHeart(cx, cy - 1, s);
      u8g2.setDrawColor(0);   // PPG vlna přes srdce
      int bx = cx - 11, by = cy - 2;
      static const int8_t W[] = {0, 0, 0, 0, -1, -3, -6, -5, -2, 0, 1, 0, -1, -2, -1, 0, 0, 0, 0, 0, 0, 0, 0};
      for (int i = 0; i < 22; i++) u8g2.drawLine(bx + i, by + W[i], bx + i + 1, by + W[i + 1]);
      u8g2.setDrawColor(1);
    } break;
    case IC_ECG: {
      u8g2.drawRFrame(x + 1, y + 4, 30, 21, 3);
      u8g2.drawBox(x + 12, y + 26, 8, 2);
      u8g2.drawVLine(x + 16, y + 24, 2);
      static const int8_t P[] = {0,0,0,-1,-2,-1,0,0,0,1,-9,4,1,0,0,0,-1,-2,-2,-1,0,0,0,0};
      int off = (t / 45) % 24;
      pushClip(x + 3, y + 6, x + 29, y + 23);
      int prev = 0;
      for (int i = 0; i < 28; i++) {
        int v = P[(i + off) % 24];
        if (i) u8g2.drawLine(x + 2 + i, y + 16 + prev, x + 3 + i, y + 16 + v);
        prev = v;
      }
      popClip();
    } break;
    case IC_EMG: {
      float ph = sinf(t / 1000.0f * 2 * PI / 1.6f);
      int lift = lroundf(ph * 4);
      int by = cy - 3 - lift;
      u8g2.drawBox(x + 4, by - 1, 24, 3);
      u8g2.drawRBox(x + 1, by - 7, 4, 15, 1);
      u8g2.drawRBox(x + 27, by - 7, 4, 15, 1);
      u8g2.drawRBox(x + 5, by - 5, 2, 11, 0);
      u8g2.drawRBox(x + 25, by - 5, 2, 11, 0);
      // EMG záblesk – amplituda roste se zvedáním
      float amp = 1 + 4 * clampf(ph, 0, 1);
      int prev = 0;
      for (int i = 0; i < 28; i++) {
        float n = sinf(i * 2.7f + t * 0.05f) * sinf(i * 1.3f + t * 0.031f);
        int v = lroundf(n * amp);
        if (i) u8g2.drawLine(x + 2 + i, y + 27 + prev, x + 3 + i, y + 27 + v);
        prev = v;
      }
    } break;
    case IC_IMU:
      drawCube(cx, cy, 9.5f, t * 0.0011f, t * 0.0017f, t * 0.0007f);
      break;
    case IC_TOUCH: {
      for (int k = 0; k < 2; k++) {
        int r = ((t / 40) + k * 9) % 18;
        if (r > 3) u8g2.drawCircle(cx, y + 26, r, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
      }
      u8g2.drawHLine(x + 2, y + 27, 28);
      u8g2.drawHLine(x + 4, y + 29, 24);
      int press = lroundf(2 * (0.5f + 0.5f * sinf(t / 1000.0f * 2 * PI / 1.4f)));
      u8g2.setDrawColor(0);
      u8g2.drawRBox(x + 9, y - 1 + press, 14, 28 - press, 6);
      u8g2.setDrawColor(1);
      u8g2.drawRFrame(x + 10, y + press, 12, 27 - press, 5);
      u8g2.drawRFrame(x + 13, y + 3 + press, 6, 5, 2);   // nehet
    } break;
    case IC_SCOPE: {
      u8g2.drawRFrame(x, y + 3, 32, 25, 3);
      for (int gx = x + 4; gx < x + 30; gx += 4) u8g2.drawPixel(gx, y + 15);
      for (int gy = y + 6; gy < y + 26; gy += 4) u8g2.drawPixel(x + 16, gy);
      float sh = t / 700.0f;
      int prev = 0;
      for (int i = 0; i < 26; i++) {
        int v = lroundf(8 * sinf((i / 13.0f + sh) * 2 * PI));
        if (i) u8g2.drawLine(x + 2 + i, y + 15 - prev, x + 3 + i, y + 15 - v);
        prev = v;
      }
    } break;
    case IC_LOGIC: {
      u8g2.setFont(FONT_TINY);
      u8g2.drawStr(x + 1, y + 10, "1");
      u8g2.drawStr(x + 1, y + 26, "0");
      int off = (t / 60) % 12;
      int prevLvl = -1;
      for (int i = 0; i < 25; i++) {
        int lvl = ((i + off) / 6) % 2;
        int yy = lvl ? y + 6 : y + 22;
        u8g2.drawPixel(x + 7 + i, yy);
        if (prevLvl >= 0 && prevLvl != lvl) u8g2.drawVLine(x + 7 + i, y + 6, 17);
        prevLvl = lvl;
      }
      drawDottedH(x + 7, x + 31, y + 29);
    } break;
    case IC_GAME: {
      int gx = 30 - (int)((t / 35) % 44);
      for (int k = 0; k < 2; k++) {
        int px = x + gx + k * 22;
        u8g2.drawBox(px, y, 5, 9);
        u8g2.drawBox(px - 1, y + 8, 7, 2);
        u8g2.drawBox(px, y + 21, 5, 11);
        u8g2.drawBox(px - 1, y + 20, 7, 2);
      }
      int bob = lroundf(3 * sinf(t / 1000.0f * 2 * PI / 0.9f));
      bool up = (t / 160) % 2;
      u8g2.setDrawColor(0);
      u8g2.drawBox(x + 3, y + 11 + bob, 14, 9);
      u8g2.setDrawColor(1);
      drawSprite(up ? SPR_FLY_UP : SPR_FLY_DN, 7, x + 4, y + 12 + bob);
    } break;
    case IC_REACT: {
      u8g2.drawCircle(cx, cy + 3, 12);
      u8g2.drawCircle(cx, cy + 3, 11);
      u8g2.drawBox(cx - 3, y + 1, 7, 3);
      u8g2.drawBox(cx - 1, y + 3, 3, 3);
      for (int k = 0; k < 12; k++) {
        float a = k * PI / 6;
        u8g2.drawPixel(cx + lroundf(9 * sinf(a)), cy + 3 - lroundf(9 * cosf(a)));
      }
      float a = t * 0.004f;
      u8g2.drawLine(cx, cy + 3, cx + lroundf(8 * sinf(a)), cy + 3 - lroundf(8 * cosf(a)));
      u8g2.drawDisc(cx, cy + 3, 1);
    } break;
    case IC_LEDS: {
      int lit = (t / 160) % 8;
      if (lit > 4) lit = 8 - lit;
      for (int i = 0; i < 5; i++) {
        int lx = x + 4 + i * 6, ly = cy + 2;
        if (i == lit) {
          u8g2.drawDisc(lx, ly, 3);
          for (int r = 0; r < 8; r++) {
            float a = r * PI / 4 + t * 0.002f;
            u8g2.drawLine(lx + lroundf(5 * cosf(a)), ly + lroundf(5 * sinf(a)), lx + lroundf(7 * cosf(a)), ly + lroundf(7 * sinf(a)));
          }
        } else if (abs(i - lit) == 1) u8g2.drawDisc(lx, ly, 2);
        else u8g2.drawCircle(lx, ly, 2);
      }
      u8g2.drawHLine(x + 1, cy + 10, 30);
    } break;
    case IC_MUSIC: {
      int b1 = lroundf(2 * sinf(t / 1000.0f * 2 * PI / 0.8f));
      int b2 = lroundf(2 * sinf(t / 1000.0f * 2 * PI / 0.8f + 1.6f));
      u8g2.drawFilledEllipse(x + 8, y + 24 + b1, 4, 3);
      u8g2.drawFilledEllipse(x + 23, y + 21 + b2, 4, 3);
      u8g2.drawVLine(x + 11, y + 6 + b1, 18);
      u8g2.drawVLine(x + 26, y + 3 + b2, 18);
      for (int k = 0; k < 3; k++) u8g2.drawLine(x + 11, y + 6 + b1 + k, x + 26, y + 3 + b2 + k);
    } break;
    case IC_WIFI: {
      int lvl = (t / 280) % 5;
      u8g2.drawDisc(cx, y + 27, 2);
      for (int k = 0; k < 3; k++) {
        if (lvl > k) {
          int r = 7 + k * 6;
          u8g2.drawCircle(cx, y + 27, r, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
          u8g2.drawCircle(cx, y + 27, r + 1, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
        }
      }
    } break;
    case IC_SETTINGS: {
      float rot = t * 0.0012f;
      u8g2.drawDisc(cx, cy, 9);
      for (int k = 0; k < 8; k++) {
        float a = rot + k * PI / 4, ca = cosf(a), sa = sinf(a);
        float w = 2.6f;
        int x0 = cx + lroundf(8 * ca - w * sa), y0 = cy + lroundf(8 * sa + w * ca);
        int x1 = cx + lroundf(8 * ca + w * sa), y1 = cy + lroundf(8 * sa - w * ca);
        int x2 = cx + lroundf(13 * ca + w * sa), y2 = cy + lroundf(13 * sa - w * ca);
        int x3 = cx + lroundf(13 * ca - w * sa), y3 = cy + lroundf(13 * sa + w * ca);
        u8g2.drawTriangle(x0, y0, x1, y1, x2, y2);
        u8g2.drawTriangle(x0, y0, x2, y2, x3, y3);
      }
      u8g2.setDrawColor(0);
      u8g2.drawDisc(cx, cy, 4);
      u8g2.setDrawColor(1);
    } break;
    case IC_HAPTIC: {
      // telefon/motorek, který vibruje (dvojitý pulz)
      float ph = fmodf(t / 1000.0f, 1.2f);
      bool on = ph < 0.15f || (ph > 0.3f && ph < 0.45f);
      int jx = on ? ((t / 30) % 2 ? 1 : -1) : 0;
      u8g2.drawRFrame(x + 9 + jx, y + 3, 14, 26, 3);
      u8g2.drawHLine(x + 13 + jx, y + 6, 6);
      u8g2.drawDisc(x + 16 + jx, y + 24, 1);
      u8g2.drawBox(x + 12 + jx, y + 9, 8, 11);
      if (on) for (int k = 0; k < 2; k++) {
        u8g2.drawVLine(x + 4 - k * 3, y + 11 + k, 10 - 2 * k);
        u8g2.drawVLine(x + 27 + k * 3, y + 11 + k, 10 - 2 * k);
      }
    } break;
    case IC_GAMES: {
      // herní ovladač: kříž vlevo, tlačítka vpravo se střídavě "mačkají", nad ním jiskry
      int bob = lroundf(sinf(t / 1000.0f * 2 * PI / 1.4f));
      int gy = y + 10 + bob;
      u8g2.drawRFrame(x + 1, gy, 30, 14, 5);
      u8g2.drawCircle(x + 7, gy + 11, 5, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
      u8g2.drawCircle(x + 24, gy + 11, 5, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
      u8g2.drawBox(x + 4, gy + 6, 7, 2);
      u8g2.drawBox(x + 6, gy + 4, 3, 6);
      bool ph = (t / 300) % 2;
      if (ph) { u8g2.drawDisc(x + 22, gy + 8, 2); u8g2.drawCircle(x + 26, gy + 4, 2); }
      else { u8g2.drawCircle(x + 22, gy + 8, 2); u8g2.drawDisc(x + 26, gy + 4, 2); }
      u8g2.drawHLine(x + 13, gy + 4, 2);
      u8g2.drawHLine(x + 17, gy + 4, 2);
      for (int k = 0; k < 3; k++) {
        float a = t / 1000.0f * 2.1f + k * 2.1f;
        int sx = x + 16 + lroundf(11 * cosf(a)), sy = y + 5 + lroundf(3 * sinf(a * 1.3f));
        if (((t / 120) + k) % 3) { u8g2.drawPixel(sx, sy); u8g2.drawPixel(sx - 1, sy); u8g2.drawPixel(sx + 1, sy); u8g2.drawPixel(sx, sy - 1); u8g2.drawPixel(sx, sy + 1); }
      }
    } break;
    case IC_INFO: {
      u8g2.drawCircle(cx, cy, 13);
      u8g2.drawCircle(cx, cy, 12);
      int b = lroundf(1.5f * sinf(t / 1000.0f * 2 * PI / 1.2f));
      u8g2.drawDisc(cx, cy - 7 + b, 2);
      u8g2.drawBox(cx - 1, cy - 2, 3, 10);
      u8g2.drawHLine(cx - 3, cy + 7, 7);
      u8g2.drawHLine(cx - 3, cy - 2, 3);
    } break;
  }
  popClip();
}
