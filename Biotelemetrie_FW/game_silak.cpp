// =====================================================================
//  game_silak.cpp – Silák: pouťový siloměr (kladivo -> jezdec -> zvon)
//  Síla ze svalu (EMG obálka vůči kalibraci) nebo z rychlosti mačkání.
//  3 pokusy, skóre = nejlepší pokus v %.
// =====================================================================
#include "games.h"

static const char *const SOPT[] = {"síla: sval (EMG)", "síla: mačkání"};

class GSilak : public Game {
  enum : uint8_t { ST_PREP = 0, ST_MEASURE, ST_SWING, ST_FLY, ST_SHOW };
  uint8_t opt = 0, st = ST_PREP;
  uint32_t stT = 0;
  int attempt = 0;
  int res[3] = {0, 0, 0};
  float peak = 0, live = 0;     // síla 0..1.5
  int taps = 0;
  float puckY = 0, puckV = 0, puckMax = 0;   // výška jezdce nad základnou [px]
  bool bell = false, flew = false;
  uint32_t bellMs = 0;
  // geometrie
  static const int TX = 58, TW = 9, TTOP = 10, TBASE = 54;   // věž
  static const int H100 = TBASE - TTOP - 6;                   // výška pro 100 %
  static const int PVX = 38, PVY = 37;                        // čep kladiva (ramena)

  void setSt(uint8_t s) { st = s; stT = millis(); }
  float age() const { return (millis() - stT) / 1000.0f; }
  float measureLen() const { return opt == 0 ? 2.5f : 4.0f; }
  static const char *tier(int pct) {
    if (pct >= 100) return "HRDINA!";
    if (pct >= 75) return "obr";
    if (pct >= 50) return "silák";
    if (pct >= 25) return "dobrý";
    return "rozcvička";
  }
  int best() const { return max(res[0], max(res[1], res[2])); }

  void drawHammer(float ang, float tremble) {
    float ca = cosf(ang), sa = sinf(ang);
    float px = PVX + tremble, py = PVY;
    // ruce na násadě
    u8g2.drawLine(35, 35, lroundf(px + ca * 3), lroundf(py + sa * 3));
    u8g2.drawLine(41, 35, lroundf(px + ca * 6), lroundf(py + sa * 6));
    // násada
    int x1 = lroundf(px + ca * 19), y1 = lroundf(py + sa * 19);
    u8g2.drawLine(lroundf(px - ca * 2), lroundf(py - sa * 2), x1, y1);
    // hlava kladiva (otočený obdélník 8x6 kolmo na násadu)
    float hx = px + ca * 19, hy = py + sa * 19;
    float nx = -sa, ny = ca;
    auto P = [&](float u, float v, int &X, int &Y) { X = lroundf(hx + ca * u + nx * v); Y = lroundf(hy + sa * u + ny * v); };
    int ax, ay, bx, by, cx, cy, dx, dy;
    P(-2, -4, ax, ay); P(3, -4, bx, by); P(3, 4, cx, cy); P(-2, 4, dx, dy);
    u8g2.drawTriangle(ax, ay, bx, by, cx, cy);
    u8g2.drawTriangle(ax, ay, cx, cy, dx, dy);
  }
  void drawStrongman(float ang, float tremble, float flex) {
    // nohy rozkročené
    u8g2.drawLine(36, 46, 32, 60); u8g2.drawLine(37, 46, 33, 60);
    u8g2.drawLine(40, 46, 44, 60); u8g2.drawLine(41, 46, 45, 60);
    u8g2.drawHLine(30, 60, 4); u8g2.drawHLine(44, 60, 4);
    // trup do V + pruhované tričko
    u8g2.drawTriangle(32, 33, 46, 33, 41, 47);
    u8g2.drawTriangle(32, 33, 41, 47, 36, 47);
    u8g2.setDrawColor(0);
    u8g2.drawHLine(34, 38, 10); u8g2.drawHLine(35, 42, 7);
    u8g2.setDrawColor(1);
    // hlava s knírem
    u8g2.drawDisc(39, 28, 4);
    u8g2.setDrawColor(0);
    u8g2.drawHLine(39, 29, 4);
    u8g2.drawPixel(41, 27);
    u8g2.setDrawColor(1);
    // zatnutí: "páry" námahy u hlavy
    if (flex > 0.3f) for (int k = 0; k < 3; k++) {
      int r = 6 + k * 2 + (int)((millis() / 90) % 2);
      if (flex > 0.3f + k * 0.25f) u8g2.drawCircle(39, 28, r, U8G2_DRAW_UPPER_LEFT);
    }
    drawHammer(ang, tremble);
  }
  void drawTower(int ox, int oy) {
    // zvon
    int bx = TX + TW / 2 + ox, by = TTOP - 4 + oy;
    int ring = (bell && millis() - bellMs < 1500) ? ((millis() / 50) % 2 ? 1 : -1) : 0;
    u8g2.drawDisc(bx + ring, by, 4, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    u8g2.drawBox(bx - 4 + ring, by, 9, 2);
    u8g2.drawPixel(bx + ring, by + 3);
    if (ring) for (int k = 0; k < 3; k++) {
      u8g2.drawLine(bx - 7 - k * 2, by - 3 + k * 2, bx - 9 - k * 2, by - 4 + k * 2);
      u8g2.drawLine(bx + 7 + k * 2, by - 3 + k * 2, bx + 9 + k * 2, by - 4 + k * 2);
    }
    // sloup se stupnicí
    u8g2.drawFrame(TX + ox, TTOP + oy, TW, TBASE - TTOP);
    u8g2.drawVLine(TX + TW / 2 + ox, TTOP + 2 + oy, TBASE - TTOP - 4);
    u8g2.setFont(FONT_TINY);
    for (int p = 25; p <= 100; p += 25) {
      int y = TBASE - 3 - H100 * p / 100 + oy;
      u8g2.drawHLine(TX + TW + ox, y, 3);
      char b[5]; snprintf(b, sizeof(b), "%d", p);
      u8g2.drawUTF8(TX + TW + 4 + ox, y + 3, b);
    }
    for (int p = 5; p < 100; p += 5) if (p % 25) u8g2.drawPixel(TX + TW + ox, TBASE - 3 - H100 * p / 100 + oy);
    // jezdec
    int py = TBASE - 4 - lroundf(puckY) + oy;
    u8g2.drawRBox(TX + 1 + ox, py - 2, TW - 2, 5, 1);
    // podstavec s pákou
    u8g2.drawBox(TX - 6 + ox, TBASE + oy, TW + 12, 3);
    u8g2.drawHLine(TX - 4 + ox, TBASE - 1 + oy, 6);
    u8g2.drawHLine(0, 61 + oy, 128);
  }

public:
  const char *name() const override { return "Silák"; }
  const char *tagline() const override { return "jak silný je tvůj sval?"; }
  const char *ctl1() const override { return opt == 0 ? "na ZATNI! zatni sval co nejvíc" : "na MAČKEJ! rychle mačkej " KU KD KO; }
  const char *ctl2() const override {
    return opt == 0 ? (gEmgCalibrated() ? "elektrody na sval, 3 pokusy" : "tip: nejdřív kalibruj EMG") : "4 s co nejrychleji, 3 pokusy";
  }
  const char *unit() const override { return "%"; }
  uint32_t accent() const override { return 0xFF2040; }
  const char *option() const override { return SOPT[opt]; }
  void nextOption() override { opt = (opt + 1) % 2; }

  void icon(int x, int y, uint32_t t) override {
    // mini siloměr: jezdec vyletí a cinkne zvon
    float ph = t ? fmodf(t / 1000.0f, 2.2f) : 1.0f;
    float h = ph < 1.0f ? 20 * sinf(ph * PI / 2) : 20 - 20 * clampf((ph - 1.2f) / 0.8f, 0, 1);
    u8g2.drawFrame(x + 20, y + 6, 7, 24);
    u8g2.drawDisc(x + 23, y + 4, 3, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    u8g2.drawHLine(x + 20, y + 4, 7);
    u8g2.drawBox(x + 21, y + 26 - lroundf(h), 5, 3);
    if (ph > 0.95f && ph < 1.3f) { u8g2.drawLine(x + 16, y + 1, x + 14, y); u8g2.drawLine(x + 30, y + 1, x + 31, y); }
    // kladivo
    float a = ph < 0.2f ? -2.2f + ph * 13 : 0.4f;
    int px = x + 8, py = y + 18;
    int hx = px + lroundf(cosf(a) * 11), hy = py + lroundf(sinf(a) * 11);
    u8g2.drawLine(px, py, hx, hy);
    u8g2.drawBox(hx - 2, hy - 2, 5, 5);
    u8g2.drawDisc(x + 5, y + 14, 2);
    u8g2.drawLine(x + 5, y + 16, x + 5, y + 24);
    u8g2.drawLine(x + 5, y + 24, x + 3, y + 30); u8g2.drawLine(x + 5, y + 24, x + 8, y + 30);
    u8g2.drawHLine(x, y + 30, 32);
  }

  void start() override {
    attempt = 0;
    res[0] = res[1] = res[2] = 0;
    puckY = 0; puckV = 0; bell = false;
    setSt(ST_PREP);
  }

  void onEvent(const Event &e) override {
    if (gameIsOver() || opt != 1 || e.type != EV_PRESS) return;
    if (st == ST_MEASURE && (e.key == K_UP || e.key == K_DOWN || e.key == K_OK)) {
      taps++;
      gTone(600 + taps * 25, 12, 25);
      if (cfg.haptic && taps % 2 == 0) vibrate(10);
    }
  }

  void update(float dt) override {
    if (gameIsOver()) { if (bell) gLedsFill(hsv(millis() / 700.0f, 1, 0.5f)); return; }
    switch (st) {
      case ST_PREP:
        peak = 0; live = 0; taps = 0; flew = false; bell = false;
        puckY = approach(puckY, 0, 0.05f);
        gLedsFill(rgbScale(0xFF2040, 0.04f + 0.04f * wave01(0.8f)));
        if (age() > 1.8f) { setSt(ST_MEASURE); gTone(1568, 80, 55); gVibe(30); }
        break;
      case ST_MEASURE: {
        float a = age();
        if (opt == 0) {
          live = gEmg();
          if (a > 0.15f) peak = max(peak, live);     // první snímky ignoruj (doznívá klid)
        } else {
          live = taps / 28.0f;                       // 28 stisků za 4 s = 100 %
          peak = live;
        }
        float c = clampf(live, 0, 1.2f) / 1.2f;
        gLedsBar(c, rgbLerp(0x00FF00, 0xFF0000, c), 0.02f);
        if (a > measureLen()) { setSt(ST_SWING); }
      } break;
      case ST_SWING:
        if (age() > 0.22f) {
          int pct = (int)lroundf(clampf(peak, 0, 1.5f) * 100);
          res[attempt] = pct;
          // výstřel jezdce: v0 = sqrt(2 g h), h podle síly (nad 100 % narazí do zvonu)
          float h = H100 * clampf(peak, 0, 1.5f);
          puckV = sqrtf(2 * 320.0f * max(1.0f, h));
          puckY = 0; puckMax = 0;
          gShake(220, 2);
          gVibe(60 + (uint16_t)(clampf(peak, 0, 1.2f) * 120));
          gSfxHit();
          setSt(ST_FLY);
        }
        break;
      case ST_FLY:
        puckY += puckV * dt;
        puckV -= 320.0f * dt;
        if (puckY >= H100 && !bell) {          // zvon!
          puckY = H100; puckV = -40; bell = true; bellMs = millis();
          static const Note DING[] = {{2637, 140}, {3136, 140}, {2637, 140}, {3520, 380}};
          gMelody(DING, 4, 70);
          vibratePattern(3, 80, 70);
          ledsFlash(0xFFFFFF, 200);
        }
        puckMax = max(puckMax, puckY);
        if (bell) gLedsFill(hsv(millis() / 600.0f, 1, 0.6f));
        else gLedsBar(clampf(puckY / H100, 0, 1), 0xFF8000, 0.02f);
        if (puckY <= 0 && puckV < 0) {
          puckY = 0;
          if (!bell) gTone(330, 40, 30);
          setSt(ST_SHOW);
          if (!bell && res[attempt] >= 50) gSfxCoin();
        }
        break;
      case ST_SHOW:
        if (age() > 2.0f) {
          attempt++;
          if (attempt >= 3) { int b = best(); gameOver(b, tier(b)); }
          else setSt(ST_PREP);
        }
        break;
    }
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    drawTower(ox, oy);
    // kladivo: nahoře připravené, při měření se chvěje podle síly, pak úder
    float ang = -2.45f, trem = 0, flex = 0;
    if (st == ST_MEASURE) {
      flex = clampf(live, 0, 1.2f);
      trem = (opt == 0 ? flex * 1.5f : ((millis() / 60) % 2) * min(1.0f, taps / 10.0f)) * ((millis() / 45) % 2 ? 1 : -1);
      ang = -2.45f - 0.25f * clampf(live, 0, 1);
    } else if (st == ST_SWING) {
      float k = clampf(age() / 0.22f, 0, 1);
      ang = lerpf(-2.6f, 0.72f, k * k);
    } else if (st == ST_FLY || st == ST_SHOW) ang = 0.72f;
    drawStrongman(ang, trem, flex);

    // horní nápis
    u8g2.setFont(FONT_BOLD);
    char b[32];
    if (!gameIsOver()) switch (st) {
      case ST_PREP:
        snprintf(b, sizeof(b), "%d. pokus", attempt + 1);
        textC(26, 11, b);
        u8g2.setFont(FONT_TINY);
        textC(26, 18, opt == 0 ? "uvolni sval..." : "připrav prsty...");
        break;
      case ST_MEASURE: {
        bool blink = (millis() / 150) % 2;
        if (blink || age() > 0.6f) textC(26, 11, opt == 0 ? "ZATNI!" : "MAČKEJ!");
        float left = measureLen() - age();
        drawBar(4, 14, 44, 4, clampf(left / measureLen(), 0, 1));
      } break;
      case ST_FLY:
      case ST_SHOW: {
        int pct = res[min(attempt, 2)];
        snprintf(b, sizeof(b), "%d %%", pct);
        u8g2.setFont(FONT_BIG);
        if (st == ST_SHOW || puckY >= puckMax - 0.5f) textC(26, 15, b);
        if (st == ST_SHOW) { u8g2.setFont(FONT_BOLD); textC(26, 23, tier(pct)); }
      } break;
      default: break;
    }

    // pravý panel: živý ukazatel a výsledky pokusů
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(98, 6, "pokusy");
    for (int i = 0; i < 3; i++) {
      int y = 15 + i * 8;
      snprintf(b, sizeof(b), "%d.", i + 1);
      u8g2.drawUTF8(98, y, b);
      if (i < attempt || (i == attempt && (st == ST_SHOW || gameIsOver()))) { snprintf(b, sizeof(b), "%d%%", res[i]); textR(125, y, b); }
      else if (i == attempt) textR(125, y, (millis() / 400) % 2 ? "..." : "");
    }
    // svislý ukazatel aktuální síly
    float c = st == ST_MEASURE ? clampf(live, 0, 1.5f) / 1.5f : 0;
    u8g2.drawFrame(116, 38, 9, 22);
    int fh = lroundf(c * 20);
    if (fh > 0) u8g2.drawBox(118, 59 - fh, 5, fh);
    int y100 = 59 - lroundf(20 / 1.5f);
    u8g2.drawHLine(113, y100, 3);
    u8g2.drawUTF8(98, 50, "síla");
  }
};
static GSilak inst;
Game &G_SILAK = inst;
