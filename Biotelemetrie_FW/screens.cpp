// =====================================================================
//  screens.cpp – úvodní animace, hlavní menu (karty), spořič displeje
//  a správa aplikací (otevření / návrat s animovaným přechodem)
// =====================================================================
#include "core.h"

// ============================================================ MENU
class MenuScreen : public App {
public:
  int sel = 0;
  float pos = 0;
  uint32_t changedMs = 0;
  const char *name() const override { return "Menu"; }
  uint8_t icon() const override { return IC_INFO; }
  void enter() override {
    ledsSetOwner(LO_MENU);
    ledsAccent(APPS[sel]->accent());
  }
  void move(int d) {
    int old = sel;
    sel = (sel + d + APP_COUNT) % APP_COUNT;
    // přechod přes okraj seznamu: animuj jen o jednu kartu, ne přes celý seznam
    if (d > 0 && sel < old) pos -= APP_COUNT;
    if (d < 0 && sel > old) pos += APP_COUNT;
    changedMs = millis();
    ledsAccent(APPS[sel]->accent());
    sfxClick();                    // tlačítka nevibrují (haptika jen na dotyk, viz screensEvent)
  }
  bool onEvent(const Event &e) override {
    if ((e.type == EV_PRESS || e.type == EV_REPEAT) && e.key == K_UP) { move(-1); return true; }
    if ((e.type == EV_PRESS || e.type == EV_REPEAT) && e.key == K_DOWN) { move(1); return true; }
    if ((e.key == K_OK && e.type == EV_PRESS) || (e.key == K_ACT && e.type == EV_SHORT)) {
      appOpen(APPS[sel]);
      return true;
    }
    return false;
  }
  void update() override { pos = approach(pos, sel, 0.07f); if (fabsf(pos - sel) < 0.002f) pos = sel; }

  void drawCard(int idx, int dy, bool live) {
    App *a = APPS[idx];
    uint32_t t = live ? millis() : 0;
    int iy = CARD_ICON_Y + dy;
    rframeS(CARD_ICON_X, iy, CARD_ICON_S, CARD_ICON_S, 7);
    drawIcon(a->icon(), CARD_ICON_X + 1, iy + 1, t);
    u8g2.setFont(FONT_TITLE);
    if (textW(a->name()) > 77) u8g2.setFont(FONT_BOLD);   // dlouhý název -> užší písmo
    u8g2.drawUTF8(45, 28 + dy, a->name());
    u8g2.setFont(FONT_SMALL);
    u8g2.drawUTF8(45, 39 + dy, a->desc1());
    u8g2.drawUTF8(45, 48 + dy, a->desc2());
  }

  void draw() override {
    const int CARD_H = 46;
    // horní lišta: kategorie + pořadí
    int shown = ((int)lroundf(pos) % APP_COUNT + APP_COUNT) % APP_COUNT;
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(1, 6, APPS[shown]->category());
    char idx[8];
    snprintf(idx, sizeof(idx), "%d/%d", shown + 1, APP_COUNT);
    textR(121, 6, idx);
    if (telemetryOn()) drawWifiIcon(121 - textW(idx) - 12, 0);   // vlevo od pořadí, ať ho nezakrývá
    drawDottedH(0, 121, 9);

    // karty (svislý posun s plynulou animací)
    pushClip(0, 11, 122, 56);
    int base = (int)floorf(pos);
    for (int k = -1; k <= 2; k++) {
      int i = base + k;
      float dy = (i - pos) * CARD_H;
      if (fabsf(dy) >= CARD_H) continue;
      int idx2 = ((i % APP_COUNT) + APP_COUNT) % APP_COUNT;
      drawCard(idx2, lroundf(dy), fabsf(dy) < 1.0f);
    }
    popClip();

    // posuvník vpravo
    float p = pos;
    while (p < 0) p += APP_COUNT;
    while (p >= APP_COUNT) p -= APP_COUNT;
    int trackY = 12, trackH = 42;
    for (int yy = trackY; yy < trackY + trackH; yy += 2) u8g2.drawPixel(126, yy);
    int th = max(4, trackH / APP_COUNT + 1);
    int ty = trackY + lroundf(p / (APP_COUNT - 1) * (trackH - th));
    u8g2.drawRBox(125, ty, 3, th, 1);

    // spodní nápověda
    u8g2.setFont(FONT_TINY);
    drawDottedH(0, 127, 57);
    bool blink = (millis() / 600) % 2 || (millis() - changedMs) < 1500;
    int x = 2;
    drawKeyGlyph(x, 58, K_UP); x += 8;
    drawKeyGlyph(x, 58, K_DOWN); x += 9;
    u8g2.drawUTF8(x, 64, "výběr");
    x = 72;
    if (blink) drawKeyGlyph(x, 58, K_OK);
    u8g2.drawUTF8(x + 9, 64, "dotyk = start");
  }
};
static MenuScreen menuScr;
static App *cur = &menuScr;

App *appCurrent() { return cur; }
bool appInMenu() { return cur == &menuScr; }
void menuSelect(uint8_t i) { menuScr.sel = i % APP_COUNT; menuScr.pos = menuScr.sel; ledsAccent(APPS[menuScr.sel]->accent()); }

static void resetPeripherals() {
  signalsSetPpgLed(0);
  signalsSetComparator(CMP_OFF);
  signalsSetAnalogPin(0);
  signalsSetDacGen(0);
  signalsSetPwmGen(0);
  signalsSetDigital(false);
  toneHold(0);
}

void appOpen(App *a) {
  cur->exit();
  resetPeripherals();
  uiTransition(1);
  for (uint8_t i = 0; i < APP_COUNT; i++) if (APPS[i] == a) { menuScr.sel = i; menuScr.pos = i; }
  cur = a;
  inputSuppressHeld();
  a->enter();
  sfxOk();
}
void appOpenIndex(uint8_t i) { if (i < APP_COUNT) { if (cur != &menuScr) appBack(); appOpen(APPS[i]); } }

void appBack() {
  if (cur == &menuScr) return;
  cur->exit();
  resetPeripherals();
  melodyStop();
  uiTransition(2);
  cur = &menuScr;
  menuScr.enter();
  inputSuppressHeld();
  sfxBack();
}

// ============================================================ SPOŘIČ
struct Star { float x, y, z; };
static Star stars[36];
static bool saverOn = false;
static uint32_t saverT0 = 0;

static void saverDraw() {
  static uint32_t last = 0;
  uint32_t now = millis();
  float dt = (now - last) / 1000.0f;
  if (dt > 0.2f) dt = 0.03f;
  last = now;
  for (auto &s : stars) {
    s.z -= dt * 0.55f;
    if (s.z < 0.05f) { s.x = (esp_random() % 2000) / 1000.0f - 1; s.y = (esp_random() % 2000) / 1000.0f - 1; s.z = 1; }
    int px = 64 + lroundf(s.x / s.z * 40), py = 32 + lroundf(s.y / s.z * 22);
    if (px < 0 || px > 127 || py < 0 || py > 63) { s.z = 0; continue; }
    if (s.z < 0.3f) u8g2.drawBox(px, py, 2, 2); else u8g2.drawPixel(px, py);
  }
  // logo se pomalu toulá po displeji (ochrana OLED před vypálením)
  float t = (now - saverT0) / 1000.0f;
  int lx = 64 + lroundf(30 * sinf(t * 0.23f)), ly = 34 + lroundf(14 * sinf(t * 0.31f + 1));
  float ph = fmodf(t, 1.0f);
  float s = 0.32f + 0.05f * (expf(-ph * 16) + 0.6f * expf(-fabsf(ph - 0.25f) * 20));
  u8g2.setDrawColor(0);
  u8g2.drawBox(lx - 9, ly - 9, 19, 17);
  u8g2.setDrawColor(1);
  drawHeart(lx, ly - 1, s);
}

bool saverActive() { return saverOn; }
bool saverCheck() {
  bool allow = cfg.saverMin && (appInMenu() || cur->allowSaver());
  if (!saverOn && allow && inputIdleMs() > (uint32_t)cfg.saverMin * 60000UL) {
    saverOn = true;
    saverT0 = millis();
    for (auto &s : stars) { s.x = (esp_random() % 2000) / 1000.0f - 1; s.y = (esp_random() % 2000) / 1000.0f - 1; s.z = (esp_random() % 1000) / 1000.0f + 0.05f; }
  }
  return saverOn;
}
void saverWake() { saverOn = false; uiTransition(3); }

// ============================================================ hlavní kreslení
void screensDraw() {
  if (saverOn) { saverDraw(); return; }
  cur->draw();
}
void screensUpdate() {
  if (!saverOn) cur->update();
}
void screensEvent(const Event &e) {
  if (saverOn) {
    if (e.type == EV_PRESS) { saverWake(); inputSuppressHeld(); }
    return;
  }
  // Haptická odezva JEN na dotyk (plôška nemá mechanický cvak jako tlačítka); tlačítka nevibrují.
  // Jen když dotyk obrazovka opravdu zpracovala (prst položený na PPG senzor kvůli měření necvakne)
  // a obrazovka ji nevypnula (např. během hraní hry – hry mají vlastní vibrace).
  App *a = cur;
  bool hap = e.key == K_OK && e.type == EV_PRESS && a->touchHaptic();
  bool handled = a->onEvent(e);
  if (handled && hap) hapticTick();
  if (!handled) {
    if (cur != &menuScr && e.key == K_UP && e.type == EV_PRESS) appBack();
  }
}

// ============================================================ ÚVODNÍ ANIMACE
struct SelfTest { const char *name; bool ok; char extra[8]; };

void splashRun(bool imuOk, uint16_t touchBase) {
  SelfTest st[6] = {
    {"Displej", true, ""}, {"Dotyk", touchBase > 20, ""}, {"MPU6050", imuOk, ""},
    {"5x LED", true, ""}, {"Piezo", true, ""}, {"Vibrace", true, ""},
  };
  snprintf(st[1].extra, sizeof(st[1].extra), "%u", touchBase);
  static const int8_t ECG[] = {0,0,0,0,-1,-2,-2,-1,0,0,0,0,1,2,-14,-22,6,9,2,0,0,0,0,-1,-2,-3,-4,-4,-3,-2,-1,0,0,0,0,0};
  const int ECG_N = sizeof(ECG);
  uint32_t t0 = millis();
  bool beat1 = false, beat2 = false, chime = false, vib = false;
  while (true) {
    uint32_t t = millis() - t0;
    nowMs = millis();
    if (t > 4300) break;
    Event e;
    bool skip = false;
    while (inputPoll(e)) if (e.type == EV_PRESS) skip = true;
    if (skip && t > 600) break;

    u8g2.clearBuffer();
    // 1) EKG křivka se kreslí zleva doprava
    if (t < 1700) {
      int head = min(127, (int)(t * 128 / 1100));
      int fadeL = t > 1100 ? (int)((t - 1100) * 128 / 500) : 0;
      int prev = 0;
      for (int x = 0; x <= head; x++) {
        int v = 0;
        int rel = x - 46;
        if (rel >= 0 && rel < ECG_N) v = ECG[rel];
        int rel2 = x - 96;
        if (rel2 >= 0 && rel2 < ECG_N) v = ECG[rel2] / 2;
        if (x > 0 && x >= fadeL) u8g2.drawLine(x - 1, 36 + prev, x, 36 + v);
        prev = v;
      }
      if (head < 127) { u8g2.drawDisc(head, 36 + prev, 2); }
      if (!beat1 && head >= 60) { beat1 = true; ledsFlash(0xFF0000, 260); tonePlay(1568, 50, 50); }
      if (!beat2 && head >= 110) { beat2 = true; ledsFlash(0xFF0000, 260); tonePlay(1568, 50, 50); }
    }
    // 2) název
    if (t > 900) {
      float k = easeOutBack((t - 900) / 600.0f);
      int y = lroundf(lerpf(80, 20, k));
      u8g2.setFont(u8g2_font_helvB12_te);
      textC(64, y, "Biotelemetrie");
      if (t > 1300) {
        u8g2.setFont(FONT_TINY);
        int y2 = lroundf(lerpf(70, 29, easeOutCubic((t - 1300) / 500.0f)));
        textC(64, y2, "BME \xC2\xB7 výuková deska ESP32");
      }
      if (!chime) { chime = true; ledsBoot(0); }
    }
    if (chime) ledsBoot(clampf((t - 900) / 1700.0f, 0, 1));
    static const Note CHIME[] = {{1047, 90}, {1319, 90}, {1568, 90}, {2093, 220}};
    if (!vib && t > 1500) { vib = true; vibratePattern(2, 120, 120); if (cfg.sound) melodyStart(CHIME, 4, false, 45); }
    // 3) autotest hardwaru
    if (t > 1900) {
      u8g2.setFont(FONT_TINY);
      for (int i = 0; i < 6; i++) {
        uint32_t ti = 1900 + i * 170;
        if (t < ti) break;
        float k = easeOutCubic((t - ti) / 250.0f);
        int col = i / 3, row = i % 3;
        int x = 4 + col * 64 + lroundf((1 - k) * 20), y = 42 + row * 9;
        if (st[i].ok) drawCheck(x, y - 6); else drawCross(x + 1, y - 6);
        u8g2.drawUTF8(x + 10, y, st[i].name);
        if (st[i].extra[0]) u8g2.drawUTF8(x + 12 + textW(st[i].name), y, st[i].extra);
      }
    }
    uiFrameDone();
    u8g2.sendBuffer();
    ledsUpdate();
  }
  ledsBoot(1);
  inputSuppressHeld();
  uiTransition(3);
}
