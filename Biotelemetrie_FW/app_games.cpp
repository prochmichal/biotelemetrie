// =====================================================================
//  app_games.cpp – aplikace "Hry": seznam her, úvodní karta s ovládáním,
//  pauza (BOOT), konec hry, rekordy a společné služby pro hry (games.h)
// =====================================================================
#include "apps.h"
#include "games.h"

// id hry = index v GAMES (rekordy cfg.gameBest[id], konzole hNN); ORDER = pořadí v seznamu
static Game *const GAMES[GAME_COUNT] = {
  &G_SKOKAN, &G_RING, &G_RALLYE, &G_MESTO, &G_VESMIR,
  &G_BLUDISTE, &G_KOSTKY, &G_PISTOLNIK, &G_SILAK, &G_BALON,
  &G_TRPELIVKA, &G_CISNIK, &G_PRISTANI, &G_BOURAC, &G_HAD, &G_STEHOVAK, &G_PRULET, &G_REAKCE, &G_LODE,
};
static const uint8_t ORDER[GAME_COUNT] = {
  0, 16, 1, 2, 3, 4, 18,    // akční: Skokan, Průlet, Ring, Rallye, Velkoměsto, Vesmír, Hvězdné lodě
  5, 10, 11, 12, 13, 14,    // náklon (MPU6050): Bludiště, Trpělivka, Číšník, Přistání, Bourač, Had
  15, 6,                    // logické: Stěhovák, Kostky
  7, 17, 8, 9,              // biosignály: Pistolník, Reakce, Silák, Balón
};
static inline uint8_t gidAt(int pos) { return ORDER[((pos % GAME_COUNT) + GAME_COUNT) % GAME_COUNT]; }

enum : uint8_t { GS_LIST = 0, GS_INTRO, GS_PLAY, GS_PAUSE, GS_OVER };

static uint8_t gs = GS_LIST;
static int gsel = 0;
static float gpos = 0;
static Game *gcur = nullptr;
static float playTime = 0;
static bool overFlag = false, overRecord = false, fanfare = false;
static uint32_t overMs = 0, overScore = 0, stateMs = 0;
static const char *overTitle = nullptr;
static Tilt tilt0 = {0, 0};          // nulová poloha náklonu (imuTilt) při startu hry
static uint32_t shakeUntil = 0;
static uint8_t shakeAmp = 2;

// ------------------------------------------------------------ služby pro hry
// nový rekord? (rekord 0 = zatím žádný; u lowerBetter se počítá nejnižší skóre)
static bool isBetter(uint32_t v, uint32_t best) {
  if (gcur && gcur->lowerBetter()) return v > 0 && (best == 0 || v < best);
  return v > best;
}
void gameOver(uint32_t score, const char *title) {
  if (overFlag || !gcur) return;
  overFlag = true;
  overScore = score;
  overTitle = title;
  overMs = millis();
  overRecord = isBetter(score, cfg.gameBest[gidAt(gsel)]);
  if (overRecord) { cfg.gameBest[gidAt(gsel)] = score; settingsSaveLater(); }
  fanfare = false;
  gs = GS_OVER;
}
bool gameIsOver() { return overFlag; }
void gameSaveProgress(uint32_t v) {
  uint8_t id = gidAt(gsel);
  if (isBetter(v, cfg.gameBest[id])) { cfg.gameBest[id] = v; settingsSaveLater(); }
}
uint32_t gameBest() { return cfg.gameBest[gidAt(gsel)]; }
float gameTime() { return playTime; }

bool gHasImu() { return imu.present; }
static float tiltNorm(float d, float maxDeg) {
  float a = fabsf(d) - 2.0f;
  if (a <= 0) return 0;
  return clampf(copysignf(a, d) / maxDeg, -1, 1);
}
float gTiltX(float maxDeg) { return imu.present ? tiltNorm(imuTilt().x - tilt0.x, maxDeg) : 0; }
float gTiltY(float maxDeg) { return imu.present ? tiltNorm(imuTilt().y - tilt0.y, maxDeg) : 0; }
void gTiltZero() { tilt0 = imuTilt(); }

float gEmg() { return sig.emgPct; }
bool gEmgCalibrated() { return cfg.emgMax > cfg.emgRest + 1.0f; }
bool gHeld(Key k) { return keyHeld(k); }

void gTone(uint16_t f, uint16_t ms, uint8_t vol) { if (cfg.sound) tonePlay(f, ms, vol); }
void gMelody(const Note *n, uint16_t count, uint8_t vol) { if (cfg.sound) melodyStart(n, count, false, vol); }
void gVibe(uint16_t ms) { if (cfg.haptic) vibrate(ms); }
static const Note S_COIN[] = {{1976, 45}, {2637, 90}};
static const Note S_JUMP[] = {{587, 25}, {880, 25}, {1175, 35}};
static const Note S_HIT[] = {{220, 40}, {147, 70}};
static const Note S_BOOM[] = {{196, 35}, {147, 35}, {110, 50}, {82, 90}};
static const Note S_LEVEL[] = {{1047, 70}, {1319, 70}, {1568, 70}, {2093, 160}};
void gSfxCoin()  { if (cfg.sound) sfxPlay(S_COIN, 2, 35); }
void gSfxJump()  { if (cfg.sound) sfxPlay(S_JUMP, 3, 25); }
void gSfxHit()   { if (cfg.sound) sfxPlay(S_HIT, 2, 60); }
void gSfxBoom()  { if (cfg.sound) sfxPlay(S_BOOM, 4, 60); }
void gSfxLevel() { if (cfg.sound) sfxPlay(S_LEVEL, 4, 45); }

void gLedsFill(uint32_t c) { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = c; }
void gLedsBar(float frac, uint32_t c, float dim) {
  for (int i = 0; i < LED_COUNT; i++) {
    float lvl = clampf(frac * LED_COUNT - i, 0, 1);
    ledBase[i] = rgbScale(c, max(dim, lvl));
  }
}

void gShake(uint16_t ms, uint8_t amp) { shakeUntil = millis() + ms; shakeAmp = amp; }
void gShakeOff(int &ox, int &oy) {
  if ((int32_t)(shakeUntil - millis()) > 0) {
    ox = (int)(esp_random() % (2 * shakeAmp + 1)) - shakeAmp;
    oy = (int)(esp_random() % (2 * shakeAmp + 1)) - shakeAmp;
  } else ox = oy = 0;
}

uint32_t gRand(uint32_t n) { return n ? esp_random() % n : 0; }
float gRandf(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFFFF) / 16777216.0f; }

bool gDither(int x, int y, float level) {
  static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  return level * 16.0f > B[y & 3][x & 3] + 0.5f;
}
void gHudNum(int x, int y, int32_t v, bool alignRight) {
  char b[14];
  snprintf(b, sizeof(b), "%ld", (long)v);
  u8g2.setFont(FONT_TINY);
  if (alignRight) textR(x, y, b); else u8g2.drawUTF8(x, y, b);
}
void gPanel(int x, int y, int w, int h) {
  u8g2.setDrawColor(0);
  u8g2.drawRBox(x - 1, y - 1, w + 2, h + 2, 5);
  u8g2.setDrawColor(1);
  u8g2.drawRFrame(x, y, w, h, 4);
}

// ------------------------------------------------------------ aplikace Hry
static void scoreText(char *b, size_t n, uint32_t v, const char *unit) {
  if (unit && unit[0]) snprintf(b, n, "%lu %s", (unsigned long)v, unit);
  else snprintf(b, n, "%lu", (unsigned long)v);
}

class GamesApp : public App {
  void startGame() {
    gcur = GAMES[gidAt(gsel)];
    if ((gcur->needs() & NEED_IMU) && !imu.present) { uiToast("Chybí MPU6050"); sfxError(); return; }
    gTiltZero();
    playTime = 0;
    overFlag = overRecord = false;
    overTitle = nullptr;
    melodyStop();
    gLedsFill(0);
    gcur->start();
    gs = GS_PLAY;
    stateMs = millis();
    uiHintClear();
    inputSuppressHeld();
    uiTransition(3);
  }
  void quitGame() {
    if (gcur) gcur->stop();
    toneHold(0);
    melodyStop();
    signalsSetPpgLed(0);
    gs = GS_INTRO;
    stateMs = millis();
    uiTransition(2);
  }
  void move(int d) {
    int old = gsel;
    gsel = (gsel + d + GAME_COUNT) % GAME_COUNT;
    if (d > 0 && gsel < old) gpos -= GAME_COUNT;
    if (d < 0 && gsel > old) gpos += GAME_COUNT;
    sfxClick();
  }

public:
  const char *name() const override { return "Hry"; }
  const char *desc1() const override { return "auta, box, vesmír,"; }
  const char *desc2() const override { return "3D město a další"; }
  const char *category() const override { return "ZÁBAVA"; }
  uint8_t icon() const override { return IC_GAMES; }
  uint32_t accent() const override { return 0xFF8000; }
  bool allowSaver() const override { return gs == GS_LIST; }
  bool touchHaptic() const override { return gs != GS_PLAY; }   // při hraní řídí vibrace hra sama

  void enter() override {
    gs = GS_LIST;
    gpos = gsel;
    ledsSetOwner(LO_APP);
    uiHint(KD " další   " KB " předchozí   " KO " vybrat");
  }
  void exit() override {
    if (gcur && (gs == GS_PLAY || gs == GS_PAUSE || gs == GS_OVER)) gcur->stop();
    gs = GS_LIST;
  }

  bool onEvent(const Event &e) override {
    switch (gs) {
      case GS_LIST:
        if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) { move(1); return true; }
        if (e.key == K_ACT && e.type == EV_SHORT) { move(-1); return true; }
        if (e.key == K_OK && e.type == EV_PRESS) {
          gs = GS_INTRO; stateMs = millis(); uiTransition(1); sfxOk(); return true;
        }
        return e.key != K_UP;    // BTN1 = zpět do hlavního menu
      case GS_INTRO: {
        Game *g = GAMES[gidAt(gsel)];
        if (e.key == K_UP && e.type == EV_PRESS) { gs = GS_LIST; uiTransition(2); sfxBack(); return true; }
        if (e.key == K_DOWN && e.type == EV_PRESS && g->option()) { g->nextOption(); sfxClick(); return true; }
        if (((e.key == K_OK && e.type == EV_PRESS) || (e.key == K_ACT && e.type == EV_SHORT)) && millis() - stateMs > 250) {
          startGame(); return true;
        }
        return true;
      }
      case GS_PLAY:
        if (e.key == K_ACT) {
          if (e.type == EV_PRESS) { gs = GS_PAUSE; stateMs = millis(); toneHold(0); sfxClick(); }
          return true;
        }
        gcur->onEvent(e);
        return true;
      case GS_PAUSE:
        if (e.type != EV_PRESS || millis() - stateMs < 200) return true;
        if (e.key == K_OK || e.key == K_ACT) { gs = GS_PLAY; inputSuppressHeld(); sfxClick(); }
        else if (e.key == K_DOWN) { gcur->stop(); startGame(); }
        else if (e.key == K_UP) quitGame();
        return true;
      case GS_OVER:
        if (e.key == K_ACT && e.type != EV_PRESS) return true;
        if (millis() - overMs < 900) { if (gcur) gcur->onEvent(e); return true; }
        if (e.type != EV_PRESS) return true;
        if (e.key == K_OK || e.key == K_ACT) { gcur->stop(); startGame(); }
        else if (e.key == K_UP || e.key == K_DOWN) quitGame();
        return true;
    }
    return false;
  }

  void update() override {
    float dt = min(dtS, 0.05f);
    gpos = approach(gpos, gsel, 0.07f);
    if (fabsf(gpos - gsel) < 0.002f) gpos = gsel;
    switch (gs) {
      case GS_LIST:
      case GS_INTRO: {
        uint32_t a = GAMES[gidAt(gsel)]->accent();
        for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(a, 0.03f + 0.12f * wave01(1.6f, i * 0.15f));
      } break;
      case GS_PLAY:
        playTime += dt;
        gcur->update(dt);
        break;
      case GS_PAUSE:
        for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(ledBase[i], 0.92f);
        break;
      case GS_OVER:
        gcur->update(dt);
        if (overRecord) {
          if (!fanfare && millis() - overMs > 700) {
            fanfare = true;
            static const Note FAN[] = {{1047, 90}, {1319, 90}, {1568, 90}, {2093, 120}, {1568, 90}, {2093, 260}};
            gMelody(FAN, 6, 55);
          }
          if (millis() - overMs > 700)
            for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 900.0f + i * 0.2f, 1, 0.7f);
        }
        break;
    }
  }

  // ---------------------------------------------------------- seznam her
  void drawList() {
    char b[12];
    snprintf(b, sizeof(b), "%d/%d", gsel + 1, GAME_COUNT);
    uiHeader("Hry", b);
    const int STEP = 44, CX = 47, TY = 13;
    int base = (int)floorf(gpos);
    for (int k = -2; k <= 3; k++) {
      int i = base + k;
      float off = (i - gpos) * STEP;
      int x = CX + lroundf(off);
      if (x < -36 || x > 128) continue;
      int idx = ((i % GAME_COUNT) + GAME_COUNT) % GAME_COUNT;
      bool center = fabsf(off) < 1.0f;
      pushClip(max(0, x), TY, min(128, x + 34), TY + 34);
      if (center) {
        rframeS(x, TY, 34, 34, 7);
        GAMES[gidAt(idx)]->icon(x + 1, TY + 1, millis());
      } else {
        GAMES[gidAt(idx)]->icon(x + 1, TY + 1, 0);
        // vedlejší karty ztlumené síťkou
        u8g2.setDrawColor(0);
        for (int yy = TY; yy < TY + 34; yy++)
          for (int xx = max(0, x) + (yy & 1); xx < min(128, x + 34); xx += 2) u8g2.drawPixel(xx, yy);
        u8g2.setDrawColor(1);
        drawDashedH(x + 3, x + 30, TY, 1, 2);
        drawDashedH(x + 3, x + 30, TY + 33, 1, 2);
      }
      popClip();
    }
    Game *g = GAMES[gidAt(gsel)];
    u8g2.setFont(FONT_BOLD);
    textC(64, 56, g->name());
    u8g2.setFont(FONT_TINY);
    textC(64, 63, g->tagline());
  }

  // ---------------------------------------------------------- úvodní karta hry
  void drawIntro() {
    Game *g = GAMES[gidAt(gsel)];
    uint32_t t = millis();
    rframeS(1, 1, 34, 34, 7);
    g->icon(2, 2, t);
    u8g2.setFont(FONT_TITLE);
    if (textW(g->name()) > 90) u8g2.setFont(FONT_BOLD);
    u8g2.drawUTF8(40, 12, g->name());
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(40, 20, g->tagline());
    char b[32], sc[20];
    scoreText(sc, sizeof(sc), cfg.gameBest[gidAt(gsel)], g->unit());
    snprintf(b, sizeof(b), "rekord: %s", cfg.gameBest[gidAt(gsel)] ? sc : "-");
    u8g2.drawUTF8(40, 28, b);
    if (g->option()) {
      drawKeyGlyph(40, 29, K_DOWN);
      chip(49, 29, g->option(), true);
    }
    drawDottedH(0, 127, 39);
    u8g2.setFont(FONT_TINY);
    const char *warn = nullptr;
    if ((g->needs() & NEED_IMU) && !imu.present) warn = "chybí MPU6050 - hru nelze hrát";
    else if ((g->needs() & NEED_PPG) && !sig.ppgFinger) warn = "polož prst na senzor vpravo dole";
    hintText(1, 47, g->ctl1());
    if (warn && (t / 500) % 2) u8g2.drawUTF8(1, 55, warn);
    else if (!warn) hintText(1, 55, g->ctl2());
    drawDottedH(0, 127, 57);
    hintText(1, 64, KU " zpět");
    if ((t / 500) % 2 || t - stateMs < 1200) {
      u8g2.setFont(FONT_TINY);
      int w = textW("dotyk = start") + 9;
      hintText(127 - w, 64, KO "dotyk = start");
    }
  }

  void drawPause() {
    gcur->draw();
    gPanel(22, 10, 84, 46);
    u8g2.setFont(FONT_BOLD);
    textC(64, 23, "PAUZA");
    u8g2.setFont(FONT_TINY);
    hintText(30, 34, KO " pokračovat");
    hintText(30, 43, KD " znovu od začátku");
    hintText(30, 52, KU " konec hry");
  }

  void drawOver() {
    gcur->draw();
    uint32_t el = millis() - overMs;
    if (el < 600) return;                      // nejdřív dohraje animace hry (výbuch...)
    float k = easeOutBack((el - 600) / 450.0f);
    int py = lroundf(lerpf(-48, 11, k));
    gPanel(16, py, 96, 44);
    if (py < -6) return;
    char b[40], sc[20], bs[20];
    u8g2.setFont(FONT_BOLD);
    textC(64, py + 12, overRecord ? "NOVÝ REKORD!" : (overTitle ? overTitle : "Konec hry"));
    Game *g = GAMES[gidAt(gsel)];
    scoreText(sc, sizeof(sc), overScore, g->unit());
    scoreText(bs, sizeof(bs), cfg.gameBest[gidAt(gsel)], g->unit());
    u8g2.setFont(FONT_SMALL);
    textC(64, py + 24, sc);
    u8g2.setFont(FONT_TINY);
    if (!overRecord) { snprintf(b, sizeof(b), "rekord %s", bs); textC(64, py + 31, b); }
    else if (overTitle) textC(64, py + 31, overTitle);
    if (el > 900) hintText(24, py + 40, KO " znovu    " KU " seznam");
    if (overRecord) for (int i = 0; i < 14; i++) {
      float a = i * 0.45f + millis() / 400.0f;
      int cx = 64 + lroundf(cosf(a) * (50 + 4 * sinf(a * 3))), cy = py + 20 + lroundf(sinf(a) * 25);
      if (cx >= 0 && cx < 127 && cy >= 0 && cy < 63) u8g2.drawBox(cx, cy, 2, 2);
    }
  }

  void draw() override {
    switch (gs) {
      case GS_LIST: drawList(); break;
      case GS_INTRO: drawIntro(); break;
      case GS_PLAY: gcur->draw(); break;
      case GS_PAUSE: drawPause(); break;
      case GS_OVER: drawOver(); break;
    }
  }

  // ladicí konzole: rovnou spustit hru č. i (0..9)
  void debugStart(int i) {
    if (i < 0 || i >= GAME_COUNT) return;
    gsel = 0;
    for (int p = 0; p < GAME_COUNT; p++) if (ORDER[p] == i) gsel = p;
    gpos = gsel;
    startGame();
  }
};
static GamesApp gamesInst;
App &A_GAMES = gamesInst;
void gamesDebugStart(int i) { gamesInst.debugStart(i); }
