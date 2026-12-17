// =====================================================================
//  game_pistolnik.cpp – Pistolník: souboj na prérii, kdo vystřelí dřív
//  Reakce se měří z času události (přesnost ~1 ms): dotyk, tlačítko nebo EMG sval.
//  Soupeři jsou kolo od kola rychlejší (~560 ms -> ~200 ms).
// =====================================================================
#include "games.h"

static const char *const OPP[] = {"Líný Lojza", "Kulhavý Vilda", "Rychlá Róza", "Bledý Hynek",
                                  "Černý Kamil", "Duch prérie", "Tichý Blesk", "Mistr Zlomek"};
static const uint8_t OPP_N = sizeof(OPP) / sizeof(OPP[0]);
static const char *const OPT[] = {"střelba: dotyk", "střelba: tlačítko", "střelba: sval (EMG)"};

struct Pt { float x, y; };

class GPistolnik : public Game {
  enum : uint8_t { ST_INTRO = 0, ST_READY, ST_WAIT, ST_GO, ST_RESULT };
  uint8_t opt = 0;
  uint8_t st = ST_INTRO;
  uint32_t stT = 0, goMs = 0, waitMs = 0, tickMs = 0;
  int round = 0, wins = 0;
  int cpuMs = 500, playerMs = -1;
  uint8_t winner = 0;          // 1 hráč, 2 soupeř
  bool foul = false, emgArm = false;
  float weedX = -20;
  struct Smoke { float x, y, r, life; } smoke[10];

  void setSt(uint8_t s) { st = s; stT = millis(); }
  float stAge() const { return (millis() - stT) / 1000.0f; }

  void newRound() {
    cpuMs = (int)max(195.0f, 560.0f * powf(0.88f, (float)round)) + (int)gRand(61) - 30;
    playerMs = -1; winner = 0; foul = false;
    for (auto &s : smoke) s.life = 0;
    setSt(ST_INTRO);
  }
  void puff(float x, float y) {
    for (auto &s : smoke) if (s.life <= 0) {
      s.x = x + gRandf(-1, 1); s.y = y + gRandf(-1, 1); s.r = gRandf(1, 2); s.life = gRandf(0.6f, 1.1f);
      if (gRand(3) == 0) break;
    }
  }
  void shotSound() {
    static const Note SHOT[] = {{1800, 15}, {900, 20}, {450, 30}, {220, 50}};
    if (cfg.sound) sfxPlay(SHOT, 4, 70);
  }
  void playerShoot(uint32_t t) {
    if (st == ST_READY || st == ST_WAIT) {          // předčasně
      foul = true; winner = 2; playerMs = -1;
      shotSound(); gVibe(250); gShake(300, 2);
      setSt(ST_RESULT);
      return;
    }
    if (st != ST_GO || playerMs >= 0) return;
    playerMs = (int)(t - goMs);
    if (playerMs < 0) playerMs = 0;
    winner = playerMs < cpuMs ? 1 : 2;
    shotSound();
    gVibe(winner == 1 ? 60 : 250);
    if (winner == 2) gShake(300, 2);
    setSt(ST_RESULT);
  }

  // --------------------------------------------- kreslení postavy
  // lokální body (y nahoru záporné) se otáčejí kolem nohou -> pád
  void drawCowboy(int fx, int fy, int dir, float drawK, float fall, bool flash) {
    float ang = -dir * fall * 1.45f;                 // padá dozadu (od soupeře)
    float ca = cosf(ang), sa = sinf(ang);
    auto P = [&](float lx, float ly) -> Pt { return {fx + lx * ca - ly * sa, fy + lx * sa + ly * ca}; };
    auto L = [&](Pt a, Pt b) { u8g2.drawLine(lroundf(a.x), lroundf(a.y), lroundf(b.x), lroundf(b.y)); };
    auto Q = [&](Pt a, Pt b, Pt c, Pt d) {
      u8g2.drawTriangle(lroundf(a.x), lroundf(a.y), lroundf(b.x), lroundf(b.y), lroundf(c.x), lroundf(c.y));
      u8g2.drawTriangle(lroundf(a.x), lroundf(a.y), lroundf(c.x), lroundf(c.y), lroundf(d.x), lroundf(d.y));
    };
    // nohy
    L(P(-3, 0), P(-1, -9)); L(P(-4, 0), P(-2, -9));
    L(P(3, 0), P(1, -9)); L(P(4, 0), P(2, -9));
    // trup (vesta) + opasek
    Q(P(-3, -9), P(3, -9), P(3, -17), P(-3, -17));
    u8g2.setDrawColor(0); L(P(-3, -10), P(3, -10)); u8g2.setDrawColor(1);
    // hlava
    Pt h = P(0, -20);
    u8g2.drawDisc(lroundf(h.x), lroundf(h.y), 2);
    // klobouk (při pádu odlétá zvlášť)
    if (fall < 0.05f) {
      L(P(-5, -23), P(5, -23));
      Q(P(-2, -23), P(3, -23), P(3, -26), P(-2, -26));
    }
    // volná ruka
    L(P(-dir * 3, -16), P(-dir * 4, -10));
    // ruka s revolverem: z pouzdra (u boku) do výstřelu
    float hx = lerpf(dir * 4, dir * 11, drawK), hy = lerpf(-9, -15, drawK);
    L(P(dir * 3, -16), P(hx, hy));
    Pt g0 = P(hx, hy), g1 = P(hx + dir * 3 * drawK + dir * 0.5f, hy - 1 + drawK);
    L(g0, g1);
    u8g2.drawPixel(lroundf(g0.x), lroundf(g0.y) + 1);
    if (flash) {
      int cx = lroundf(g1.x) + dir * 3, cy = lroundf(g1.y);
      for (int k = 0; k < 6; k++) {
        float a = k * PI / 3 + millis() * 0.02f;
        u8g2.drawLine(cx, cy, cx + lroundf(cosf(a) * 4), cy + lroundf(sinf(a) * 3));
      }
      u8g2.drawDisc(cx, cy, 1);
    }
  }
  void drawHatFlying(int fx, int fy, int dir, float k) {
    float x = fx - dir * k * 16, y = fy - 24 - 10 * sinf(k * PI) + k * 20;
    if (y > fy - 2) y = fy - 2;
    int ix = lroundf(x), iy = lroundf(y);
    u8g2.drawHLine(ix - 5, iy, 11);
    u8g2.drawBox(ix - 2, iy - 3, 5, 3);
  }

  void drawScene(int ox, int oy) {
    // slunce při západu se stínovacími pruhy
    u8g2.drawDisc(64 + ox, 44 + oy, 15, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    u8g2.setDrawColor(0);
    for (int y = 34; y < 44; y += 3) u8g2.drawHLine(46 + ox, y + oy, 36);
    u8g2.setDrawColor(1);
    // stolové hory na obzoru
    u8g2.drawBox(2 + ox, 38 + oy, 16, 6); u8g2.drawTriangle(0 + ox, 44 + oy, 2 + ox, 38 + oy, 2 + ox, 44 + oy);
    u8g2.drawTriangle(18 + ox, 38 + oy, 22 + ox, 44 + oy, 18 + ox, 44 + oy);
    u8g2.drawBox(100 + ox, 40 + oy, 22, 4); u8g2.drawTriangle(97 + ox, 44 + oy, 100 + ox, 40 + oy, 100 + ox, 44 + oy);
    u8g2.drawTriangle(122 + ox, 40 + oy, 126 + ox, 44 + oy, 122 + ox, 44 + oy);
    u8g2.drawHLine(0, 44 + oy, 128);
    // písek (řídké tečky, perspektiva)
    for (int y = 46; y < 64; y += 2)
      for (int x = (y * 7) % 9; x < 128; x += 9 - (y - 46) / 4) u8g2.drawPixel(x + ox, y + oy);
    // kaktusy
    auto cactus = [&](int x, int y, int h) {
      u8g2.drawBox(x + ox, y - h + oy, 3, h);
      u8g2.drawBox(x - 3 + ox, y - h + 5 + oy, 2, 4); u8g2.drawHLine(x - 3 + ox, y - h + 9 + oy, 3);
      u8g2.drawBox(x + 4 + ox, y - h + 3 + oy, 2, 5); u8g2.drawHLine(x + 3 + ox, y - h + 8 + oy, 3);
    };
    cactus(7, 50, 9);       // kaktusy daleko u obzoru, padající postava je nepřekryje
    cactus(119, 49, 8);
  }

public:
  const char *name() const override { return "Pistolník"; }
  const char *tagline() const override { return "kdo vystřelí dřív?"; }
  const char *ctl1() const override {
    return opt == 0 ? "na PAL! se dotkni senzoru " KO : opt == 1 ? "na PAL! stiskni " KU " nebo " KD : "na PAL! zatni sval (EMG)";
  }
  const char *ctl2() const override { return opt == 2 && !gEmgCalibrated() ? "tip: kalibruj EMG (app EMG)" : "dřív než PAL! = prohra"; }
  const char *unit() const override { return "výher"; }
  uint32_t accent() const override { return 0xFF6000; }
  const char *option() const override { return OPT[opt]; }
  void nextOption() override { opt = (opt + 1) % 3; }

  void icon(int x, int y, uint32_t t) override {
    u8g2.drawDisc(x + 16, y + 22, 8, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    u8g2.setDrawColor(0);
    for (int yy = y + 16; yy < y + 22; yy += 3) u8g2.drawHLine(x + 7, yy, 18);
    u8g2.setDrawColor(1);
    u8g2.drawHLine(x, y + 22, 32);
    bool fl = t && (t % 1600) < 120;
    // malí pistolníci (zjednodušení)
    for (int s = 0; s < 2; s++) {
      int fx = s ? x + 26 : x + 5, dir = s ? -1 : 1;
      u8g2.drawVLine(fx - 1, y + 25, 5); u8g2.drawVLine(fx + 1, y + 25, 5);
      u8g2.drawBox(fx - 1, y + 19, 3, 6);
      u8g2.drawPixel(fx, y + 17);
      u8g2.drawHLine(fx - 2, y + 16, 5);
      u8g2.drawBox(fx - 1, y + 14, 3, 2);
      u8g2.drawHLine(fx + dir * 2 - (dir < 0 ? 3 : 0), y + 20, 4);
    }
    if (fl) { u8g2.drawLine(x + 11, y + 20, x + 22, y + 20); u8g2.drawDisc(x + 11, y + 20, 1); }
  }

  void start() override {
    round = 0; wins = 0; weedX = -20;
    emgArm = false;
    newRound();
  }
  void stop() override {}

  void onEvent(const Event &e) override {
    if (gameIsOver() || e.type != EV_PRESS) return;
    bool fire = (opt == 0 && e.key == K_OK) || (opt == 1 && (e.key == K_UP || e.key == K_DOWN));
    if (fire && (st == ST_READY || st == ST_WAIT || st == ST_GO)) playerShoot(e.t);
  }

  void update(float dt) override {
    uint32_t now = millis();
    for (auto &s : smoke) if (s.life > 0) { s.y -= 6 * dt; s.x += 2 * dt; s.r += 2.5f * dt; s.life -= dt; }
    if (gameIsOver()) return;
    // EMG: výstřel při zatnutí (s hysterezí)
    if (opt == 2) {
      float v = gEmg();
      if (!emgArm && v < 0.25f) emgArm = true;
      if (emgArm && v > 0.5f && (st == ST_READY || st == ST_WAIT || st == ST_GO)) { emgArm = false; playerShoot(now); }
    }
    switch (st) {
      case ST_INTRO:
        gLedsFill(rgbScale(0xFF6000, 0.08f));
        if (stAge() > 2.0f) { setSt(ST_READY); gTone(660, 60, 30); }
        break;
      case ST_READY:
        if (stAge() > 1.1f) {
          setSt(ST_WAIT);
          waitMs = 1400 + gRand(3400);
          tickMs = now;
          weedX = -16;
        }
        break;
      case ST_WAIT: {
        weedX += 22 * dt;
        if (now - tickMs > 650) { tickMs = now; gTone(196, 25, 25); }     // napjaté tikání
        float br = 0.03f + 0.07f * wave01(0.65f);
        gLedsFill(rgbScale(0xFF2000, br));
        if (now - stT >= waitMs) {
          st = ST_GO; stT = now; goMs = now;
          gTone(2093, 140, 70);
          ledsFlash(0xFFFFFF, 160);
          gVibe(40);
        }
      } break;
      case ST_GO:
        gLedsFill(0x404040);
        if ((int)(now - goMs) >= cpuMs && playerMs < 0) {   // soupeř byl rychlejší
          winner = 2; shotSound(); gVibe(300); gShake(350, 2);
          setSt(ST_RESULT);
        }
        break;
      case ST_RESULT: {
        float a = stAge();
        if (a < 0.05f) puff(winner == 1 ? 42 : 86, 41);
        gLedsFill(winner == 1 ? rgbScale(0x00FF30, 0.3f) : rgbScale(0xFF0000, 0.3f));
        if (a > 0.9f && a - dt <= 0.9f) { if (winner == 1) gSfxLevel(); else gSfxHit(); }
        if (a > 2.8f) {
          if (winner == 1) { wins++; round++; newRound(); }
          else gameOver(wins, foul ? "Předčasný výstřel!" : "Zastřelen!");
        }
      } break;
    }
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    drawScene(ox, oy);
    const int PX = 30, CX = 98, FY = 58;
    float a = stAge();
    bool res = st == ST_RESULT || gameIsOver();
    float pDraw = 0, cDraw = 0, pFall = 0, cFall = 0;
    bool pFlash = false, cFlash = false;
    bool pTrail = false, cTrail = false;
    if (res) {
      if (winner == 1) {
        pDraw = 1; cDraw = clampf(a * 4, 0, 0.5f); pFlash = a < 0.12f; pTrail = a < 0.1f;
        cFall = easeOutCubic(clampf((a - 0.08f) / 0.6f, 0, 1));
      } else if (foul) {               // hráč vystřelil do vzduchu, soupeř pak v klidu trefí
        pDraw = 1; pFlash = a < 0.12f;
        cDraw = clampf((a - 0.25f) * 5, 0, 1); cFlash = a > 0.3f && a < 0.42f; cTrail = a > 0.3f && a < 0.4f;
        pFall = easeOutCubic(clampf((a - 0.33f) / 0.6f, 0, 1));
      } else {
        cDraw = 1; cFlash = a < 0.12f; cTrail = a < 0.1f;
        pDraw = clampf(a * 4, 0, 0.5f);
        pFall = easeOutCubic(clampf((a - 0.08f) / 0.6f, 0, 1));
      }
    }
    // výstřel: stopa kulky
    if (pTrail) u8g2.drawLine(PX + 15 + ox, FY - 15 + oy, CX - 2 + ox, FY - 14 + oy);
    if (cTrail) u8g2.drawLine(CX - 15 + ox, FY - 15 + oy, PX + 2 + ox, FY - 14 + oy);
    drawCowboy(PX + ox, FY + oy, 1, pDraw, pFall, pFlash);
    drawCowboy(CX + ox, FY + oy, -1, cDraw, cFall, cFlash);
    if (pFall > 0.05f) drawHatFlying(PX + ox, FY + oy, 1, clampf(pFall * 1.2f, 0, 1));
    if (cFall > 0.05f) drawHatFlying(CX + ox, FY + oy, -1, clampf(cFall * 1.2f, 0, 1));
    for (auto &s : smoke) if (s.life > 0) u8g2.drawCircle(lroundf(s.x) + ox, lroundf(s.y) + oy, lroundf(s.r));
    // valící se suchá tráva během čekání
    if (st == ST_WAIT) {
      int wx = lroundf(weedX), wy = 54 - abs((int)(sinf(weedX * 0.25f) * 4));
      u8g2.drawCircle(wx, wy, 3);
      float r = weedX * 0.3f;
      u8g2.drawLine(wx + lroundf(3 * cosf(r)), wy + lroundf(3 * sinf(r)), wx - lroundf(3 * cosf(r)), wy - lroundf(3 * sinf(r)));
    }

    // HUD a nápisy
    char b[40];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "kolo %d", round + 1);
    u8g2.drawUTF8(1, 6, b);
    textR(127, 6, OPP[round % OPP_N]);
    if (wins) { snprintf(b, sizeof(b), "výher %d", wins); textC(64, 6, b); }

    switch (st) {
      case ST_INTRO: {
        float k = easeOutBack(clampf(a / 0.5f, 0, 1));
        int y = lroundf(lerpf(-10, 20, k));
        u8g2.setFont(FONT_BOLD);
        snprintf(b, sizeof(b), "%d. kolo", round + 1);
        textC(64, y, b);
        u8g2.setFont(FONT_TINY);
        snprintf(b, sizeof(b), "soupeř: %s", OPP[round % OPP_N]);
        if (a > 0.5f) textC(64, y + 9, b);
      } break;
      case ST_READY:
        u8g2.setFont(FONT_BOLD);
        textC(64, 22, "Připravit...");
        break;
      case ST_WAIT:
        u8g2.setFont(FONT_BOLD);
        textC(64, 22, "Pozor...");
        break;
      case ST_GO: {
        bool inv = millis() - goMs < 140;
        if (inv) { u8g2.setDrawColor(2); u8g2.drawBox(0, 0, 128, 64); u8g2.setDrawColor(1); }
        u8g2.setFont(u8g2_font_helvB18_te);
        u8g2.setDrawColor(inv ? 0 : 1);
        textC(64, 28, "PAL!");
        u8g2.setDrawColor(1);
      } break;
      case ST_RESULT:
        if (a > 0.8f) {
          gPanel(18, 11, 92, 25);
          u8g2.setFont(FONT_BOLD);
          textC(64, 21, foul ? "Předčasně!" : winner == 1 ? "Byl jsi rychlejší!" : "Pozdě...");
          u8g2.setFont(FONT_TINY);
          if (foul) textC(64, 31, "střílel jsi před PAL!");
          else {
            if (playerMs >= 0) snprintf(b, sizeof(b), "ty %d ms  \xC2\xB7  soupeř %d ms", playerMs, cpuMs);
            else snprintf(b, sizeof(b), "soupeř vystřelil za %d ms", cpuMs);
            textC(64, 31, b);
          }
        }
        break;
    }
  }
};
static GPistolnik inst;
Game &G_PISTOLNIK = inst;
