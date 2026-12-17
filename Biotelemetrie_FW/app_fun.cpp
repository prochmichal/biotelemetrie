// =====================================================================
//  app_fun.cpp – hra Průlet, reakční test, světelná show, hudba
// =====================================================================
#include "apps.h"

static const char *const CTL_NAMES[4] = {"Dotyk", "EMG sval", "Náklon", "Tlačítko"};

// ================================================================= PRŮLET (hra)
static const char *const SP_UP[] = {
  "#  ## ##   #",
  "##########  ",
  " ######### #",
  "  ########  ",
  "   ######   ",
  "    ####    ",
  "     ##     ",
};
static const char *const SP_DN[] = {
  "   ## ##    ",
  " #########  ",
  "##########  ",
  "# ######## #",
  "   ######   ",
  "    ####    ",
  "     ##     ",
};

class GameApp : public App {
  struct Gate { float x; int gap; bool scored; };
  struct Part { float x, y, vx, vy, life; };
  Gate g[3];
  Part p[16];
  uint8_t state = 0;     // 0 start, 1 hra, 2 konec
  float y = 28, vy = 0, scroll = 0;
  uint16_t score = 0;
  uint32_t stateMs = 0, flapMs = 0, shakeMs = 0;
  bool newRecord = false, emgAbove = false;
  int gapH() const { return max(19, 27 - score / 4); }
  float speed() const { return 36 + min<int>(score, 30) * 1.0f; }

  void spawn(Gate &gt, float x) { gt.x = x; gt.gap = 8 + esp_random() % (64 - 16 - gapH()); gt.scored = false; }
  void reset() {
    y = 26; vy = 0; score = 0; scroll = 0;
    for (int i = 0; i < 3; i++) spawn(g[i], 140 + i * 50);
    for (auto &q : p) q.life = 0;
  }
  void puff(float x, float yy, int n, float spread) {
    for (auto &q : p) {
      if (q.life > 0) continue;
      float a = (esp_random() % 628) / 100.0f;
      q.x = x; q.y = yy; q.vx = cosf(a) * spread - 20; q.vy = sinf(a) * spread; q.life = 0.5f;
      if (--n <= 0) break;
    }
  }
  void flap() {
    if (state != 1) return;
    vy = -92;
    flapMs = millis();
    puff(24, y + 5, 4, 25);
    tonePlay(1900, 22, 25);
  }
  void crash() {
    state = 2;
    stateMs = millis();
    shakeMs = millis();
    vibrate(350);
    ledsFlash(0xFF0000, 600);
    static const Note DIE[] = {{784, 90}, {523, 90}, {392, 90}, {262, 250}};
    if (cfg.sound) melodyStart(DIE, 4, false, 60);
    uint8_t m = cfg.gameCtl % 4;
    newRecord = score > cfg.best[m];
    if (newRecord) { cfg.best[m] = score; settingsSaveLater(); }
    puff(28, y + 4, 12, 60);
  }
  void start() {
    reset();
    state = 1;
    stateMs = millis();
    flap();
  }
public:
  const char *name() const override { return "Průlet"; }
  const char *desc1() const override { return "hra: dotyk,"; }
  const char *desc2() const override { return "sval, náklon"; }
  const char *category() const override { return "ZÁBAVA"; }
  uint8_t icon() const override { return IC_GAME; }
  uint32_t accent() const override { return 0x40FF00; }
  void enter() override {
    state = 0;
    reset();
    ledsSetOwner(LO_APP);
    stateMs = millis();
    uiHint(KD " ovládání   " KO "/" KB " start");
  }
  bool onEvent(const Event &e) override {
    uint8_t m = cfg.gameCtl % 4;
    if (state == 0) {
      if (e.key == K_DOWN && e.type == EV_PRESS) { cfg.gameCtl = (m + 1) % 4; settingsSaveLater(); sfxClick(); return true; }
      if ((e.key == K_OK || e.key == K_ACT) && e.type == EV_PRESS) {
        if (cfg.gameCtl == 2 && !imu.present) { uiToast("Chybí MPU6050"); sfxError(); return true; }
        start();
        return true;
      }
      return false;
    }
    if (state == 1) {
      if ((m == 0 && e.key == K_OK && e.type == EV_PRESS) || (e.key == K_ACT && e.type == EV_PRESS)) { flap(); return true; }
      if (e.key == K_DOWN) return true;
      return false;
    }
    if (state == 2 && millis() - stateMs > 700) {
      if ((e.key == K_OK || e.key == K_ACT) && e.type == EV_PRESS) { start(); return true; }
      if (e.key == K_DOWN && e.type == EV_PRESS) { state = 0; reset(); return true; }
    }
    return e.key == K_DOWN;
  }
  void update() override {
    float dt = min(dtS, 0.05f);
    uint8_t m = cfg.gameCtl % 4;
    // EMG: mávnutí při překročení 50 % kalibrovaného maxima
    if (m == 1) {
      if (!emgAbove && sig.emgPct > 0.5f) { emgAbove = true; flap(); }
      if (emgAbove && sig.emgPct < 0.3f) emgAbove = false;
    }
    for (auto &q : p) if (q.life > 0) { q.x += q.vx * dt; q.y += q.vy * dt; q.vy += 60 * dt; q.life -= dt; }
    if (state == 1) {
      scroll += speed() * dt;
      if (m == 2) vy = approach(vy, clampf(-imu.pitch * 5.0f, -95, 95), 0.08f);
      else { vy += 300 * dt; if (vy > 170) vy = 170; }
      y += vy * dt;
      if (y < 0) { y = 0; vy = 0; }
      if (y > 56) { crash(); return; }
      for (auto &gt : g) {
        gt.x -= speed() * dt;
        if (gt.x < -10) { float mx = -100; for (auto &o : g) mx = max(mx, o.x); spawn(gt, mx + 50); }
        if (!gt.scored && gt.x + 7 < 22) {
          gt.scored = true; score++;
          ledsFlash(0x00FF40, 250);
          tonePlay(2637, 40, 35);
        }
        // kolize (obdélník hráče 22..33 x y..y+6)
        if (gt.x < 33 && gt.x + 7 > 23 && (y + 1 < gt.gap || y + 6 > gt.gap + gapH())) { crash(); return; }
      }
    }
    // LED
    if (state == 2 && newRecord) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 900.0f + i * 0.2f, 1, 0.8f);
    else if (state == 1) {
      float k = clampf(1 - y / 56.0f, 0, 1);
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0x20FF40, 0.05f + 0.25f * (i == (int)(k * 4.99f)));
    } else for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 3000.0f + i * 0.1f, 1, 0.12f);
  }

  void drawWorld(int ox, int oy) {
    // vzdálené kopce (paralaxa) a mraky
    float s1 = scroll * 0.25f, s2 = scroll * 0.1f;
    for (int x = 0; x < 128; x += 2) {
      int hy = 50 + lroundf(4 * sinf((x + s1) / 13.0f) + 2 * sinf((x + s1) / 5.0f));
      u8g2.drawPixel(x + ox, hy + oy);
    }
    for (int c = 0; c < 3; c++) {
      int cx = (int)(c * 55 + 140 - fmodf(s2 + c * 17, 180)) - 20, cy = 8 + c * 6;
      for (int k = -6; k <= 6; k += 2) u8g2.drawPixel(cx + k + ox, cy + oy + (abs(k) > 3 ? 1 : 0));
    }
    // brány
    for (auto &gt : g) {
      int x = lroundf(gt.x) + ox, gy = gt.gap + oy, gh = gapH();
      if (x < -9 || x > 128) continue;
      frameRectS(x, oy - 2, 7, gy - oy + 2);
      fillRectS(x - 1, gy - 3, 9, 3);
      frameRectS(x, gy + gh, 7, 64 - gy - gh + 2);
      fillRectS(x - 1, gy + gh, 9, 3);
      for (int yy = 0; yy < 64; yy += 2) {
        if (yy < gy - 3 || yy > gy + gh + 2) if (x + 2 >= 0 && x + 2 < 128) u8g2.drawPixel(x + 2, yy);
      }
    }
    // zem
    u8g2.drawHLine(0, 63, 128);
    for (int x = -(int)fmodf(scroll, 8); x < 128; x += 8) if (x >= 0) u8g2.drawPixel(x, 62);
    // částice
    for (auto &q : p) if (q.life > 0) { int px = lroundf(q.x) + ox, py = lroundf(q.y) + oy; if (px >= 0 && px < 128 && py >= 0 && py < 64) u8g2.drawPixel(px, py); }
    // hráč
    bool up = (millis() - flapMs) < 140 || (state == 0 && (millis() / 180) % 2);
    u8g2.setDrawColor(0);
    fillRectS(21 + ox, lroundf(y) - 1 + oy, 14, 9);
    u8g2.setDrawColor(1);
    drawSprite(up ? SP_UP : SP_DN, 7, 22 + ox, lroundf(y) + oy);
  }

  void draw() override {
    uint8_t m = cfg.gameCtl % 4;
    if (state == 0) {
      y = 30 + 4 * sinf(millis() / 300.0f);
      scroll += 20 * dtS;
      drawWorld(0, 0);
      u8g2.setDrawColor(0);
      u8g2.drawRBox(40, 2, 86, 50, 5);
      u8g2.setDrawColor(1);
      u8g2.drawRFrame(40, 2, 86, 50, 5);
      u8g2.setFont(FONT_BIG);
      textC(83, 18, "PRŮLET");
      u8g2.setFont(FONT_TINY);
      textC(83, 27, "ovládání:");
      int w = textW(CTL_NAMES[m]) + 8;
      chip(83 - w / 2, 29, CTL_NAMES[m], true);
      char b[24];
      snprintf(b, sizeof(b), "rekord %u", cfg.best[m]);
      textC(83, 46, b);
      if (m == 1) {
        drawBar(42, 54, 84, 6, sig.emgPct);
        u8g2.drawVLine(42 + 42, 53, 8);
      } else if ((millis() / 500) % 2) { u8g2.setFont(FONT_TINY); textC(83, 60, "dotkni se = start"); }
      if (m == 1 && cfg.emgMax <= cfg.emgRest + 1) { u8g2.setFont(FONT_TINY); textC(64, 64, "tip: nejdřív kalibruj EMG"); }
      return;
    }
    int ox = 0, oy = 0;
    if (millis() - shakeMs < 300) { ox = (int)(esp_random() % 5) - 2; oy = (int)(esp_random() % 5) - 2; }
    drawWorld(ox, oy);
    char b[24];
    snprintf(b, sizeof(b), "%u", score);
    u8g2.setFont(FONT_NUM16);
    int w = textW(b);
    u8g2.setDrawColor(0);
    u8g2.drawRBox(62 - w / 2, 0, w + 6, 19, 3);
    u8g2.setDrawColor(1);
    textC(65, 17, b);
    if (state == 1 && millis() - stateMs < 1200) { u8g2.setFont(FONT_TINY); textR(126, 6, CTL_NAMES[m]); }
    if (state == 2) {
      if (millis() - shakeMs < 70) { u8g2.setDrawColor(2); u8g2.drawBox(0, 0, 128, 64); u8g2.setDrawColor(1); }
      float k = easeOutBack((millis() - stateMs) / 450.0f);
      int py = lroundf(lerpf(-40, 20, k));
      u8g2.setDrawColor(0);
      rboxS(22, py - 1, 84, 38, 6);
      u8g2.setDrawColor(1);
      rframeS(22, py, 84, 36, 6);
      if (py > 0) {
        u8g2.setFont(FONT_BOLD);
        textC(64, py + 11, newRecord ? "NOVÝ REKORD!" : "Konec hry");
        u8g2.setFont(FONT_SMALL);
        snprintf(b, sizeof(b), "skóre %u  \xC2\xB7  max %u", score, cfg.best[m]);
        textC(64, py + 22, b);
        u8g2.setFont(FONT_TINY);
        hintText(30, py + 31, KO " znovu   " KD " menu");
      }
      if (newRecord) for (int i = 0; i < 14; i++) {
        float a = i * 0.45f + millis() / 400.0f;
        int cx = 64 + lroundf(cosf(a) * (46 + 4 * sinf(a * 3))), cy = py + 18 + lroundf(sinf(a) * 24);
        if (cx >= 0 && cx < 128 && cy >= 0 && cy < 64) u8g2.drawBox(cx, cy, 2, 2);
      }
    }
  }
};
static GameApp gameInst;
App &A_GAME = gameInst;

// ================================================================= REAKČNÍ TEST
class ReactApp : public App {
  uint8_t state = 0;     // 0 klid, 1 čekání, 2 TEĎ, 3 výsledek, 4 předčasně
  uint32_t goAt = 0, goMs = 0, stMs = 0;
  uint16_t last = 0, hist[5] = {0};
  uint8_t histN = 0;
  bool emgArm = false;
  void begin() {
    state = 1; stMs = millis();
    goAt = millis() + 1500 + esp_random() % 3000;
    emgArm = sig.emgPct < 0.2f;
  }
  void react(uint32_t t) {
    if (state == 1) { state = 4; stMs = millis(); sfxError(); vibrate(200); return; }
    if (state != 2) return;
    uint32_t ms = t > goMs ? t - goMs : 0;
    last = ms;
    for (int i = 4; i > 0; i--) hist[i] = hist[i - 1];
    hist[0] = ms;
    if (histN < 5) histN++;
    uint8_t m = cfg.reactCtl % 3;
    if (!cfg.bestReact[m] || ms < cfg.bestReact[m]) { cfg.bestReact[m] = ms; settingsSaveLater(); sfxSuccess(); }
    else sfxOk();
    state = 3; stMs = millis();
  }
public:
  const char *name() const override { return "Reakce"; }
  const char *desc1() const override { return "jak rychle"; }
  const char *desc2() const override { return "zareaguješ?"; }
  const char *category() const override { return "ZÁBAVA"; }
  uint8_t icon() const override { return IC_REACT; }
  uint32_t accent() const override { return 0x00FFC0; }
  void enter() override { state = 0; ledsSetOwner(LO_APP); uiHint(KD " ovládání   " KO "/" KB " start"); }
  bool onEvent(const Event &e) override {
    uint8_t m = cfg.reactCtl % 3;
    if (state == 0 || state == 3 || state == 4) {
      if (e.key == K_DOWN && e.type == EV_PRESS) { cfg.reactCtl = (m + 1) % 3; settingsSaveLater(); state = 0; sfxClick(); return true; }
      if ((e.key == K_OK || e.key == K_ACT) && e.type == EV_PRESS && millis() - stMs > 500) { begin(); return true; }
      return false;
    }
    if (e.type == EV_PRESS && ((m == 0 && e.key == K_OK) || (m == 1 && e.key == K_ACT))) { react(e.t); return true; }
    return e.key != K_UP;
  }
  void update() override {
    uint32_t now = millis();
    if (state == 1 && (int32_t)(now - goAt) >= 0) {
      state = 2; goMs = now;
      tonePlay(2093, 120, 70);
    }
    if ((cfg.reactCtl % 3) == 2 && (state == 1 || state == 2)) {
      if (!emgArm && sig.emgPct < 0.2f) emgArm = true;
      if (emgArm && sig.emgPct > 0.4f) { emgArm = false; react(now); }
    }
    for (int i = 0; i < LED_COUNT; i++) {
      uint32_t c = 0;
      if (state == 1) c = rgbScale(0xFF0000, 0.15f + 0.1f * wave01(0.8f, i * 0.2f));
      else if (state == 2) c = 0x00FF00;
      else if (state == 3) c = rgbScale(0x00FFC0, i < 5 - (int)min<uint32_t>(last / 80, 5) ? 0.6f : 0.03f);
      else if (state == 4) c = (now / 150) % 2 ? 0xFF4000 : 0;
      ledBase[i] = c;
    }
  }
  void draw() override {
    uint8_t m = cfg.reactCtl % 3;
    static const char *const CN[3] = {"dotyk", "BOOT", "EMG"};
    char b[32];
    if (state == 2) {
      u8g2.drawBox(0, 0, 128, 64);
      u8g2.setDrawColor(0);
      u8g2.setFont(u8g2_font_helvB24_te);
      textC(64, 44, "TEĎ!");
      u8g2.setDrawColor(1);
      return;
    }
    uiHeader("Reakční test", CN[m]);
    if (state == 1) {
      u8g2.setFont(FONT_BIG);
      textC(64, 36, "Připrav se...");
      u8g2.setFont(FONT_TINY);
      textC(64, 48, "až LED zezelenají, reaguj!");
      int n = (millis() / 300) % 4;
      for (int i = 0; i < 3; i++) if (i < n) u8g2.drawDisc(56 + i * 8, 56, 2); else u8g2.drawCircle(56 + i * 8, 56, 2);
      return;
    }
    if (state == 4) {
      u8g2.setFont(FONT_BIG);
      textC(64, 34, "Moc brzy!");
      u8g2.setFont(FONT_SMALL);
      textC(64, 48, "počkej na zelenou");
      return;
    }
    if (state == 3) {
      snprintf(b, sizeof(b), "%u", last);
      u8g2.setFont(FONT_NUM32);
      int w = textW(b);
      u8g2.drawStr(4, 48, b);
      u8g2.setFont(FONT_BOLD);
      u8g2.drawStr(8 + w, 48, "ms");
      const char *rate = last < 180 ? "Blesk!" : last < 230 ? "Výborně" : last < 300 ? "Dobře" : "Zkus znovu";
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(4, 59, rate);
    } else {
      u8g2.setFont(FONT_SMALL);
      u8g2.drawUTF8(2, 24, "Rozsviť se zelená -");
      u8g2.drawUTF8(2, 34, m == 0 ? "dotkni se senzoru!" : m == 1 ? "zmáčkni BOOT!" : "zatni sval (EMG)!");
      u8g2.setFont(FONT_TINY);
      hintText(2, 47, KD " mění ovládání");
      if ((millis() / 500) % 2) u8g2.drawUTF8(2, 58, "dotyk/BOOT = start");
    }
    // historie a rekord vpravo
    u8g2.setFont(FONT_TINY);
    u8g2.drawVLine(92, 13, 50);
    snprintf(b, sizeof(b), "max %u", cfg.bestReact[m]);
    u8g2.drawUTF8(96, 19, cfg.bestReact[m] ? b : "max --");
    for (int i = 0; i < histN; i++) {
      snprintf(b, sizeof(b), "%u", hist[i]);
      int bw = (int)clampf(hist[i] / 600.0f * 28, 1, 28);
      u8g2.drawBox(96, 23 + i * 8, bw, 2);
      u8g2.drawUTF8(96, 30 + i * 8 - 1, b);
    }
  }
};
static ReactApp reactInst;
App &A_REACT = reactInst;

// ================================================================= SVĚTELNÁ SHOW
class LightsApp : public App {
  float slide = 0;
public:
  const char *name() const override { return "Světla"; }
  const char *desc1() const override { return "5x RGB LED"; }
  const char *desc2() const override { return "policie, duha"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_LEDS; }
  uint32_t accent() const override { return 0xFF00FF; }
  bool allowSaver() const override { return true; }
  void enter() override { ledsSetOwner(LO_SHOW); uiHint(KD " efekt   " KB " rychlost   " KO " jas"); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) {
      cfg.ledEffect = (cfg.ledEffect + 1) % LED_EFFECT_COUNT; slide = 1; settingsSaveLater(); sfxClick(); return true;
    }
    if (e.key == K_ACT && e.type == EV_SHORT) { cfg.ledSpeed = (cfg.ledSpeed + 1) % 5; settingsSaveLater(); sfxClick(); return true; }
    if (e.key == K_ACT && e.type == EV_LONG) {
      // změna barvy pro efekty "Barva" a "Dýchání"
      static float h = 0.55f;
      h += 1.0f / 12;
      cfg.ledColor = hsv(h);
      settingsSaveLater();
      uiToast("Nová barva");
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) {
      static const uint8_t LV[] = {15, 30, 45, 70, 100};
      uint8_t i = 0;
      while (i < 5 && LV[i] <= cfg.ledBright) i++;
      cfg.ledBright = LV[i % 5];
      settingsSaveLater();
      char b[20];
      snprintf(b, sizeof(b), "Jas %u %%", cfg.ledBright);
      uiToast(b, 800);
      return true;
    }
    return false;
  }
  void update() override { slide = approach(slide, 0, 0.08f); }
  void draw() override {
    char b[16];
    snprintf(b, sizeof(b), "%u/%u", cfg.ledEffect + 1, LED_EFFECT_COUNT);
    uiHeader("Světelná show", b);
    int dx = lroundf(slide * 60);
    u8g2.setFont(FONT_TITLE);
    textC(64 + dx, 27, LED_EFFECT_NAMES[cfg.ledEffect]);
    // živý náhled 5 LED – velikost kotouče = jas, pod ním barva jako odstín
    for (int i = 0; i < LED_COUNT; i++) {
      int cx = 20 + i * 22, cy = 42;
      float lv = ledLevel(ledOut[i]);
      u8g2.drawCircle(cx, cy, 8);
      int r = lroundf(lv * 7);
      if (r > 0) u8g2.drawDisc(cx, cy, r);
      if (lv > 0.85f) for (int k = 0; k < 8; k++) {
        float a = k * PI / 4;
        u8g2.drawLine(cx + lroundf(10 * cosf(a)), cy + lroundf(10 * sinf(a)), cx + lroundf(12 * cosf(a)), cy + lroundf(12 * sinf(a)));
      }
    }
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 63, "rychlost");
    for (int i = 0; i < 5; i++) { if (i <= cfg.ledSpeed) u8g2.drawBox(34 + i * 5, 59, 4, 4); else u8g2.drawFrame(34 + i * 5, 59, 4, 4); }
    snprintf(b, sizeof(b), "jas %u%%", cfg.ledBright);
    textR(127, 63, b);
  }
};
static LightsApp lightsInst;
App &A_LIGHTS = lightsInst;

// ================================================================= HUDBA
#define NC5 523
#define NCs5 554
#define ND5 587
#define NDs5 622
#define NE5 659
#define NF5 698
#define NFs5 740
#define NG5 784
#define NGs5 831
#define NA5 880
#define NB5 932
#define NH5 988
#define NC6 1047
#define ND6 1175
#define NE6 1319
#define NF6 1397
#define NG6 1568
#define NA6 1760
#define NGs6 1661
#define NH6 1976
#define NA4 440
#define NH4 494

static const Note M_BDAY[] = {  // z původního FW (o oktávu výš – piezo je hlasitější)
  {NC5,200},{NC5,200},{ND5,400},{NC5,400},{NF5,400},{NE5,800},{NC5,200},{NC5,200},{ND5,400},{NC5,400},{NG5,400},{NF5,800},
  {NC5,200},{NC5,200},{NC6,400},{NA5,400},{NF5,400},{NE5,400},{ND5,800},{NB5,200},{NB5,200},{NA5,400},{NF5,400},{NG5,400},{NF5,800}};
static const Note M_ODA[] = {
  {NE5,300},{NE5,300},{NF5,300},{NG5,300},{NG5,300},{NF5,300},{NE5,300},{ND5,300},{NC5,300},{NC5,300},{ND5,300},{NE5,300},{NE5,450},{ND5,150},{ND5,600},
  {NE5,300},{NE5,300},{NF5,300},{NG5,300},{NG5,300},{NF5,300},{NE5,300},{ND5,300},{NC5,300},{NC5,300},{ND5,300},{NE5,300},{ND5,450},{NC5,150},{NC5,600}};
static const Note M_JINGLE[] = {
  {NE5,220},{NE5,220},{NE5,440},{NE5,220},{NE5,220},{NE5,440},{NE5,220},{NG5,220},{NC5,330},{ND5,110},{NE5,880},
  {NF5,220},{NF5,220},{NF5,330},{NF5,110},{NF5,220},{NE5,220},{NE5,220},{NE5,110},{NE5,110},{NE5,220},{ND5,220},{ND5,220},{NE5,220},{ND5,440},{NG5,440}};
static const Note M_KOROB[] = {
  {NE6,400},{NH5,200},{NC6,200},{ND6,400},{NC6,200},{NH5,200},{NA5,400},{NA5,200},{NC6,200},{NE6,400},{ND6,200},{NC6,200},
  {NH5,600},{NC6,200},{ND6,400},{NE6,400},{NC6,400},{NA5,400},{NA5,800},
  {ND6,600},{NF6,200},{NA6,400},{NG6,200},{NF6,200},{NE6,600},{NC6,200},{NE6,400},{ND6,200},{NC6,200},
  {NH5,400},{NH5,200},{NC6,200},{ND6,400},{NE6,400},{NC6,400},{NA5,400},{NA5,800}};
static const Note M_ELISE[] = {
  {NE6,150},{NDs5*2,150},{NE6,150},{NDs5*2,150},{NE6,150},{NH5,150},{ND6,150},{NC6,150},{NA5,450},
  {NC5,150},{NE5,150},{NA5,150},{NH5,450},{NE5,150},{NGs5,150},{NH5,150},{NC6,450},
  {NE5,150},{NE6,150},{NDs5*2,150},{NE6,150},{NDs5*2,150},{NE6,150},{NH5,150},{ND6,150},{NC6,150},{NA5,450},
  {NC5,150},{NE5,150},{NA5,150},{NH5,450},{NE5,150},{NC6,150},{NH5,150},{NA5,600}};
static const Note M_TWINKLE[] = {
  {NC5,350},{NC5,350},{NG5,350},{NG5,350},{NA5,350},{NA5,350},{NG5,700},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,350},{ND5,350},{NC5,700},
  {NG5,350},{NG5,350},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,700},{NG5,350},{NG5,350},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,700},
  {NC5,350},{NC5,350},{NG5,350},{NG5,350},{NA5,350},{NA5,350},{NG5,700},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,350},{ND5,350},{NC5,700}};

struct Song { const char *name; const Note *n; uint16_t len; };
#define SONG(nm, arr) {nm, arr, sizeof(arr) / sizeof(arr[0])}
static const Song SONGS[] = {
  SONG("Všechno nejlepší", M_BDAY), SONG("Óda na radost", M_ODA), SONG("Rolničky", M_JINGLE),
  SONG("Korobejniki", M_KOROB), SONG("Pro Elišku", M_ELISE), SONG("Blikej, hvězdičko", M_TWINKLE),
};
static const uint8_t SONG_N = sizeof(SONGS) / sizeof(SONGS[0]);

uint8_t musicSongCount() { return SONG_N; }
const char *musicSongName(uint8_t i) { return i < SONG_N ? SONGS[i].name : ""; }
void musicPlay(int i) {
  if (i < 0 || i >= SONG_N) { melodyStop(); return; }
  melodyStart(SONGS[i].n, SONGS[i].len, false, 75);
}

static const char *const NOTE_CZ[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "B", "H"};

class MusicApp : public App {
  uint8_t sel = 0;          // SONG_N = theremin
  uint16_t lastFreq = 0;
  uint32_t noteMs = 0;
  float thF = 0;
public:
  const char *name() const override { return "Hudba"; }
  const char *desc1() const override { return "melodie piezem"; }
  const char *desc2() const override { return "a theremin"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_MUSIC; }
  uint32_t accent() const override { return 0xFF6000; }
  void enter() override { ledsSetOwner(LO_APP); uiHint(KD " další   " KO "/" KB " hraj / stop"); }
  void exit() override { melodyStop(); toneHold(0); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) {
      melodyStop(); toneHold(0);
      sel = (sel + 1) % (SONG_N + 1);
      uiTransition(3);
      return true;
    }
    if (sel < SONG_N && (e.key == K_OK || e.key == K_ACT) && e.type == EV_PRESS) {
      if (melodyActive()) melodyStop(); else melodyStart(SONGS[sel].n, SONGS[sel].len, false, 75);
      return true;
    }
    return sel == SONG_N && e.key == K_OK;
  }
  static int midiOf(float f) { return f > 20 ? (int)lroundf(12 * log2f(f / 440.0f)) + 69 : -1; }
  void update() override {
    uint16_t f = soundFreq();
    if (sel == SONG_N) {
      // theremin: výška tónu z náklonu (MPU6050) nebo z blízkosti prstu
      bool play = touch.touched || touch.forced || (imu.present && keyHeld(K_ACT));
      float target = imu.present ? 523 * powf(2, clampf((imu.pitch + 40) / 80.0f, 0, 1) * 2) : 400 + touch.strength * 1600;
      thF = approach(thF < 1 ? target : thF, target, 0.05f);
      float vib = 1 + 0.008f * sinf(millis() * 0.035f);
      toneHold(play ? (uint16_t)(thF * vib) : 0, 70);
      f = play ? thF : 0;
    }
    if (f != lastFreq && f) { noteMs = millis(); }
    lastFreq = f;
    int md = midiOf(f);
    float k = expf(-(millis() - noteMs) / 250.0f);
    for (int i = 0; i < LED_COUNT; i++) {
      if (md < 0) { ledBase[i] = rgbScale(hsv(millis() / 4000.0f + i * 0.1f), 0.06f); continue; }
      uint32_t c = hsv((md % 12) / 12.0f);
      int center = (md % 12) * (LED_COUNT - 1) / 11;
      float d = fabsf(i - center);
      ledBase[i] = rgbScale(c, clampf(0.15f + k * (1 - d * 0.3f), 0.05f, 1));
    }
  }
  void drawKeyboard(int md) {
    // 2 oktávy (C5..H6) – 14 bílých kláves
    static const int8_t WHITE[7] = {0, 2, 4, 5, 7, 9, 11};
    const int X = 1, Y = 44, KW = 9, KH = 19;
    for (int o = 0; o < 2; o++)
      for (int w = 0; w < 7; w++) {
        int x = X + (o * 7 + w) * KW;
        int note = 72 + o * 12 + WHITE[w];
        if (note == md) u8g2.drawBox(x, Y, KW - 1, KH);
        else u8g2.drawFrame(x, Y, KW, KH);
      }
    static const int8_t BLK[5] = {1, 3, 6, 8, 10};
    static const int8_t BPOS[5] = {1, 2, 4, 5, 6};
    for (int o = 0; o < 2; o++)
      for (int b = 0; b < 5; b++) {
        int x = X + (o * 7 + BPOS[b]) * KW - 3;
        int note = 72 + o * 12 + BLK[b];
        u8g2.setDrawColor(note == md ? 0 : 1);
        u8g2.drawBox(x, Y, 6, 11);
        u8g2.setDrawColor(note == md ? 1 : 0);
        u8g2.drawFrame(x, Y, 6, 11);
        u8g2.setDrawColor(1);
        if (note == md) u8g2.drawFrame(x, Y, 6, 11);
      }
  }
  void draw() override {
    char b[24];
    bool th = sel == SONG_N;
    snprintf(b, sizeof(b), "%u/%u", sel + 1, SONG_N + 1);
    uiHeader(th ? "Theremin" : "Hudba", b);
    u8g2.setFont(FONT_BOLD);
    if (th) u8g2.drawUTF8(0, 22, imu.present ? "nakloň desku + dotyk" : "přibližuj prst k senzoru");
    else u8g2.drawUTF8(0, 22, SONGS[sel].name);
    uint16_t f = th ? (lastFreq) : soundFreq();
    int md = midiOf(f);
    if (md >= 0) {
      snprintf(b, sizeof(b), "%s%d", NOTE_CZ[md % 12], md / 12 - 1);
      u8g2.setFont(FONT_BIG);
      u8g2.drawUTF8(0, 40, b);
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "%u Hz", f);
      u8g2.drawUTF8(34, 40, b);
    } else {
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(0, 36, th ? "ticho" : (melodyActive() ? "" : "dotkni se = hraj"));
    }
    if (!th && melodyActive()) {
      float pr = (float)melodyPos() / SONGS[sel].len;
      drawBar(70, 31, 57, 6, pr);
    }
    if (th && f) {   // vlna s délkou podle výšky tónu
      int prev = 0;
      for (int x = 0; x < 56; x++) {
        int v = lroundf(5 * sinf(x * f / 2200.0f * 2 * PI / 4 + millis() * 0.02f));
        if (x) u8g2.drawLine(70 + x - 1, 34 + prev, 70 + x, 34 + v);
        prev = v;
      }
    }
    drawKeyboard(md);
  }
};
static MusicApp musicInst;
App &A_MUSIC = musicInst;

// ================================================================= HAPTIKA
// Vibrační motor (IO2 -> BSS138) řízený PWM 20 kHz: intenzita = střída.
static const HapSeg H_TIK[] = {{255, 255, 25}};
static const HapSeg H_DVOJ[] = {{255, 255, 30}, {0, 0, 90}, {255, 255, 30}};
static const HapSeg H_NOTIF[] = {{110, 110, 70}, {0, 0, 90}, {170, 170, 70}, {0, 0, 90}, {255, 255, 110}};
static const HapSeg H_TEP[] = {{255, 255, 60}, {0, 0, 140}, {160, 160, 50}, {0, 0, 607}};
static const HapSeg H_NABEH[] = {{0, 255, 1300}, {0, 0, 400}};
static const HapSeg H_DOBEH[] = {{255, 0, 1300}, {0, 0, 400}};
static const HapSeg H_VLNA[] = {{30, 255, 700}, {255, 30, 700}};
static const HapSeg H_STUPNE[] = {{64, 64, 500}, {0, 0, 200}, {128, 128, 500}, {0, 0, 200}, {192, 192, 500}, {0, 0, 200}, {255, 255, 500}, {0, 0, 600}};
static const HapSeg H_SOS[] = {
  {255, 255, 120}, {0, 0, 120}, {255, 255, 120}, {0, 0, 120}, {255, 255, 120}, {0, 0, 360},
  {255, 255, 360}, {0, 0, 120}, {255, 255, 360}, {0, 0, 120}, {255, 255, 360}, {0, 0, 360},
  {255, 255, 120}, {0, 0, 120}, {255, 255, 120}, {0, 0, 120}, {255, 255, 120}, {0, 0, 1200}};
static const HapSeg H_ALARM[] = {{255, 255, 70}, {0, 0, 60}};
static const HapSeg H_METRO[] = {{255, 255, 30}, {0, 0, 470}};
static const HapSeg H_MOTOR[] = {{255, 255, 300}, {200, 200, 300}, {0, 0, 900}};

struct HapFx { const char *name; const char *info; const HapSeg *s; uint8_t n; bool loop; };
static const HapFx HFX[] = {
  {"Tik", "krátký impulz 25 ms", H_TIK, 1, false},
  {"Dvojklik", "2 impulzy, mezera 90 ms", H_DVOJ, 3, false},
  {"Notifikace", "3 rostoucí impulzy", H_NOTIF, 5, false},
  {"Srdeční tep", "lub-dub 70 tepů/min", H_TEP, 4, true},
  {"Náběh", "PWM 0 -> 100 %", H_NABEH, 2, true},
  {"Doběh", "PWM 100 -> 0 %", H_DOBEH, 2, true},
  {"Vlna", "plynulé dýchání", H_VLNA, 2, true},
  {"Stupně", "25/50/75/100 % střídy", H_STUPNE, 8, true},
  {"SOS", "Morseova abeceda", H_SOS, 18, true},
  {"Alarm", "rychlé pulzy", H_ALARM, 2, true},
  {"Metronom", "120 úderů/min", H_METRO, 2, true},
  {"Tep z PPG", "vibruje s tvým tepem", nullptr, 0, true},
  {"Můj rytmus", "nahraj ťukáním na dotyk", nullptr, 0, true},
};
static const uint8_t HFX_N = sizeof(HFX) / sizeof(HFX[0]);

class HapticApp : public App {
  uint8_t sel = 0;
  bool playing = false;
  uint8_t rec = 0;              // 0 nic, 1 nahrávám
  uint32_t recT0 = 0, lastEdge = 0;
  bool recDown = false;
  HapSeg recSeg[24];
  uint8_t recN = 0;
  uint32_t lastBeat = 0;
  float spin = 0;
  float strength() const { return cfg.hapStrength / 100.0f; }
  void play() {
    const HapFx &f = HFX[sel];
    if (sel == HFX_N - 1) { if (recN) hapticPlay(recSeg, recN, true, strength()); else { uiToast("Nejdřív nahraj rytmus"); return; } }
    else if (f.s) hapticPlay(f.s, f.n, f.loop, strength());
    playing = f.loop || sel >= HFX_N - 2;
  }
  void stop() { hapticStop(); playing = false; }
  void recEdge(bool down, uint32_t t) {
    if (recN >= 23) return;
    uint32_t d = t - lastEdge;
    if (d > 0) recSeg[recN++] = {(uint8_t)(recDown ? 255 : 0), (uint8_t)(recDown ? 255 : 0), (uint16_t)min<uint32_t>(d, 3000)};
    lastEdge = t;
    recDown = down;
  }
public:
  const char *name() const override { return "Haptika"; }
  const char *desc1() const override { return "vibrační motor"; }
  const char *desc2() const override { return "PWM efekty"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_HAPTIC; }
  uint32_t accent() const override { return 0xB040FF; }
  void enter() override {
    playing = false; rec = 0;
    ledsSetOwner(LO_APP);
    uiHint(KD " efekt   " KO " hraj/stop   " KB " síla");
  }
  void exit() override { hapticStop(); if (sel == HFX_N - 2) signalsSetPpgLed(0); }
  bool onEvent(const Event &e) override {
    if (rec) {
      if (e.key == K_OK && e.type == EV_PRESS) { recEdge(true, e.t); vibrate(2000); return true; }
      if (e.key == K_OK && e.type == EV_RELEASE) { recEdge(false, e.t); hapticStop(); return true; }
      return e.key != K_UP;
    }
    if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) {
      stop();
      sel = (sel + 1) % HFX_N;
      signalsSetPpgLed(sel == HFX_N - 2 ? 1 : 0);
      sfxClick();
      return true;
    }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      static const uint8_t ST[4] = {25, 50, 75, 100};
      uint8_t i = 0;
      while (i < 4 && ST[i] <= cfg.hapStrength) i++;
      cfg.hapStrength = ST[i % 4];
      settingsSaveLater();
      char b[20];
      snprintf(b, sizeof(b), "Síla %u %%", cfg.hapStrength);
      uiToast(b, 800);
      if (playing) play();
      return true;
    }
    if (e.key == K_ACT && e.type == EV_LONG && sel == HFX_N - 1) {
      stop(); rec = 1; recT0 = millis(); lastEdge = recT0; recDown = false; recN = 0;
      uiToast("Ťukej na senzor 5 s", 1200);
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) {
      if (playing) stop();
      else if (sel == HFX_N - 1 && !recN) { rec = 1; recT0 = millis(); lastEdge = recT0; recDown = false; recN = 0; uiToast("Ťukej na senzor 5 s", 1200); }
      else play();
      return true;
    }
    return false;
  }
  void update() override {
    uint32_t now = millis();
    if (rec && now - recT0 > 5000) {
      if (recDown) recEdge(false, now);
      recEdge(false, now + 400);   // pauza na konci smyčky
      rec = 0;
      hapticStop();
      if (recN > 1) { uiToast("Nahráno - přehrávám"); play(); }
      else uiToast("Nic nenahráno");
    }
    // "Tep z PPG": vibrace synchronní s detekovaným tepem
    if (playing && sel == HFX_N - 2 && ppgBeat.count != lastBeat) {
      lastBeat = ppgBeat.count;
      static const HapSeg B[] = {{255, 255, 60}, {0, 0, 120}, {150, 150, 45}};
      hapticPlay(B, 3, false, strength());
    }
    float lv = hapticLevel();
    spin += lv * dtS * 40;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0xB040FF, clampf(lv * LED_COUNT - i, 0, 1) * 0.8f + 0.02f);
  }
  void drawEnvelope(const HapSeg *sg, uint8_t n, int x, int y, int w, int h) {
    uint32_t tot = 0;
    for (uint8_t i = 0; i < n; i++) tot += sg[i].ms;
    if (!tot) return;
    uint32_t acc = 0;
    int px0 = x;
    for (uint8_t i = 0; i < n; i++) {
      int px1 = x + (int)((acc + sg[i].ms) * (uint32_t)w / tot);
      int ya = y + h - 1 - sg[i].a * (h - 1) / 255, yb = y + h - 1 - sg[i].b * (h - 1) / 255;
      u8g2.drawLine(px0, ya, max(px0, px1 - 1), yb);
      if (i + 1 < n) { int yn = y + h - 1 - sg[i + 1].a * (h - 1) / 255; u8g2.drawVLine(px1, min(yb, yn), abs(yb - yn) + 1); }
      acc += sg[i].ms;
      px0 = px1;
    }
  }
  void draw() override {
    char b[16];
    snprintf(b, sizeof(b), "%u/%u", sel + 1, HFX_N);
    uiHeader("Haptika", b);
    const HapFx &f = HFX[sel];
    u8g2.setFont(FONT_TITLE);
    u8g2.drawUTF8(0, 25, f.name);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 33, rec ? "nahrávám... ťukej na senzor" : f.info);
    // motorek s excentrem – točí se podle výkonu
    float lv = hapticLevel();
    int mx = 112, my = 22;
    u8g2.drawCircle(mx, my, 9);
    int ex = mx + lroundf(5 * cosf(spin)), ey = my + lroundf(5 * sinf(spin));
    u8g2.drawDisc(ex, ey, 3);
    if (lv > 0.05f) for (int k = 0; k < 3; k++) {
      int o = 12 + k * 3 + ((millis() / 60) % 2);
      u8g2.drawVLine(mx - o, my - 3 + k, 6 - 2 * k);
      u8g2.drawVLine(mx + o, my - 3 + k, 6 - 2 * k);
    }
    // průběh intenzity (obálka PWM)
    const int GX = 0, GY = 38, GW = 128, GH = 17;
    drawDottedH(GX, GX + GW - 1, GY + GH - 1);
    const HapSeg *sg = f.s;
    uint8_t n = f.n;
    if (sel == HFX_N - 1) { sg = recSeg; n = recN; }
    if (sel == HFX_N - 2) { static const HapSeg B[] = {{255, 255, 60}, {0, 0, 120}, {150, 150, 45}, {0, 0, 600}}; sg = B; n = 4; }
    if (sg && n && !f.loop && sel < HFX_N - 2) {   // jednorázový efekt: dokresli klid za ním
      static HapSeg tmp[8];
      uint8_t k = 0;
      for (; k < n && k < 7; k++) tmp[k] = sg[k];
      tmp[k++] = {0, 0, 300};
      drawEnvelope(tmp, k, GX, GY, GW, GH);
    } else if (sg && n) drawEnvelope(sg, n, GX, GY, GW, GH);
    if (rec) {
      float pr = (millis() - recT0) / 5000.0f;
      drawBar(0, GY + 2, 128, 8, pr);
    }
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "PWM %d %%", (int)lroundf(lv * 100));
    u8g2.drawUTF8(0, 63, b);
    snprintf(b, sizeof(b), "síla %u %%", cfg.hapStrength);
    textR(127, 63, b);
    if (playing) chip(50, 56, "HRAJE", true);
  }
};
static HapticApp hapticInst;
App &A_HAPTIC = hapticInst;
