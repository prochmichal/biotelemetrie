// =====================================================================
//  game_prulet.cpp – Průlet: ptáček prolétá mezerami v branách
//  Ovládání: dotyk, tlačítka, sval (EMG) nebo náklon (MPU6050).
//  Dřív samostatná aplikace v hlavním menu, od 12/2026 v aplikaci Hry
//  (BOOT je tu pauza, proto mávnutí tlačítkem = BTN1/BTN2).
// =====================================================================
#include "games.h"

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

// pořadí = hodnota cfg.gameCtl (uložené nastavení z dřívější aplikace Průlet)
enum : uint8_t { PC_TOUCH = 0, PC_EMG, PC_TILT, PC_BTN, PC_N };
static const char *const OPT[PC_N] = {"ovládání: dotyk", "ovládání: sval (EMG)", "ovládání: náklon", "ovládání: tlačítka"};
static const char *const CTL_SHORT[PC_N] = {"dotyk", "sval", "náklon", "tlačítka"};

class GPrulet : public Game {
  struct Gate { float x; int gap; bool scored; };
  struct Part { float x, y, vx, vy, life; };
  Gate g[3];
  Part p[16];
  bool alive = false, emgAbove = false;
  float y = 28, vy = 0, scroll = 0;
  uint16_t score = 0;
  uint32_t flapMs = 0;

  uint8_t mode() const { uint8_t m = cfg.gameCtl % PC_N; return (m == PC_TILT && !gHasImu()) ? PC_TOUCH : m; }
  int gapH() const { return max(19, 27 - score / 4); }
  float speed() const { return 36 + min<int>(score, 30) * 1.0f; }
  void spawn(Gate &gt, float x) { gt.x = x; gt.gap = 8 + gRand(64 - 16 - gapH()); gt.scored = false; }
  void puff(float x, float yy, int n, float spread) {
    for (auto &q : p) {
      if (q.life > 0) continue;
      float a = gRandf(0, 2 * PI);
      q.x = x; q.y = yy; q.vx = cosf(a) * spread - 20; q.vy = sinf(a) * spread; q.life = 0.5f;
      if (--n <= 0) break;
    }
  }
  void flap() {
    if (!alive) return;
    vy = -92;
    flapMs = millis();
    puff(24, y + 5, 4, 25);
    gTone(1900, 22, 25);
  }
  void crash() {
    alive = false;
    gVibe(350);
    gShake(300, 2);
    ledsFlash(0xFF0000, 600);
    static const Note DIE[] = {{784, 90}, {523, 90}, {392, 90}, {262, 250}};
    gMelody(DIE, 4, 60);
    puff(28, y + 4, 12, 60);
    gameOver(score);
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
    for (auto &q : p) if (q.life > 0) {
      int px = lroundf(q.x) + ox, py = lroundf(q.y) + oy;
      if (px >= 0 && px < 128 && py >= 0 && py < 64) u8g2.drawPixel(px, py);
    }
    // hráč
    bool up = (millis() - flapMs) < 140;
    u8g2.setDrawColor(0);
    fillRectS(21 + ox, lroundf(y) - 1 + oy, 14, 9);
    u8g2.setDrawColor(1);
    drawSprite(up ? SP_UP : SP_DN, 7, 22 + ox, lroundf(y) + oy);
  }

public:
  const char *name() const override { return "Průlet"; }
  const char *tagline() const override { return "proleť mezerami bran"; }
  const char *ctl1() const override {
    switch (mode()) {
      case PC_EMG:  return "zatni sval = mávnout";
      case PC_TILT: return "zvedni horní okraj = výš";
      case PC_BTN:  return KU " nebo " KD " = mávnout";
      default:      return KO " = mávnout křídly";
    }
  }
  const char *ctl2() const override {
    if (mode() == PC_EMG && !gEmgCalibrated()) return "tip: kalibruj EMG (app EMG)";
    if (mode() == PC_TILT) return "skloň ho = níž";
    return "proleť mezerou v bráně";
  }
  const char *unit() const override { return "bran"; }
  uint32_t accent() const override { return 0x40FF00; }
  uint8_t needs() const override { return mode() == PC_TILT ? NEED_IMU : mode() == PC_EMG ? NEED_EMG : 0; }
  const char *option() const override { return OPT[mode()]; }
  void nextOption() override {
    uint8_t m = (mode() + 1) % PC_N;
    if (m == PC_TILT && !gHasImu()) m = PC_BTN;
    cfg.gameCtl = m;
    settingsSaveLater();
  }

  void icon(int x, int y, uint32_t t) override {
    // brána (horní a dolní sloup s hlavicí) a ptáček, který mává křídly
    u8g2.drawFrame(x + 21, y, 7, 9);
    u8g2.drawBox(x + 20, y + 7, 9, 3);
    u8g2.drawFrame(x + 21, y + 21, 7, 10);
    u8g2.drawBox(x + 20, y + 21, 9, 3);
    u8g2.drawHLine(x, y + 31, 32);
    int by = y + 12 + (t ? lroundf(3 * sinf(t / 1000.0f * 3.0f)) : 0);
    drawSprite(t && (t / 180) % 2 ? SP_UP : SP_DN, 7, x + 3, by);
  }

  void start() override {
    // rekordy dřívější aplikace Průlet (zvlášť pro každé ovládání) -> jeden rekord hry
    uint16_t ob = max(max(cfg.best[0], cfg.best[1]), max(cfg.best[2], cfg.best[3]));
    if (ob) gameSaveProgress(ob);
    y = 26; vy = 0; score = 0; scroll = 0;
    for (int i = 0; i < 3; i++) spawn(g[i], 140 + i * 50);
    for (auto &q : p) q.life = 0;
    emgAbove = gEmg() > 0.3f;          // sval zatnutý už při startu se nepočítá
    alive = true;
    flap();
  }

  void onEvent(const Event &e) override {
    if (!alive || e.type != EV_PRESS) return;
    uint8_t m = mode();
    if ((m == PC_TOUCH && e.key == K_OK) || (m == PC_BTN && (e.key == K_UP || e.key == K_DOWN))) flap();
  }

  void update(float dt) override {
    for (auto &q : p) if (q.life > 0) { q.x += q.vx * dt; q.y += q.vy * dt; q.vy += 60 * dt; q.life -= dt; }
    if (!alive) return;
    uint8_t m = mode();
    // EMG: mávnutí při překročení 50 % kalibrovaného maxima
    if (m == PC_EMG) {
      if (!emgAbove && gEmg() > 0.5f) { emgAbove = true; flap(); }
      if (emgAbove && gEmg() < 0.3f) emgAbove = false;
    }
    scroll += speed() * dt;
    // náklon: horní okraj nahoru (gTiltY > 0) = stoupá, vůči poloze při startu hry
    if (m == PC_TILT) vy = approach(vy, -gTiltY(19) * 95, 0.08f);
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
        gTone(2637, 40, 35);
      }
      // kolize (obdélník hráče 22..33 x y..y+6)
      if (gt.x < 33 && gt.x + 7 > 23 && (y + 1 < gt.gap || y + 6 > gt.gap + gapH())) { crash(); return; }
    }
    // LED: výška letu
    float k = clampf(1 - y / 56.0f, 0, 1);
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0x20FF40, 0.05f + 0.25f * (i == (int)(k * 4.99f)));
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    drawWorld(ox, oy);
    char b[8];
    snprintf(b, sizeof(b), "%u", score);
    u8g2.setFont(FONT_NUM16);
    int w = textW(b);
    u8g2.setDrawColor(0);
    u8g2.drawRBox(62 - w / 2, 0, w + 6, 19, 3);
    u8g2.setDrawColor(1);
    textC(65, 17, b);
    if (alive && gameTime() < 1.2f) { u8g2.setFont(FONT_TINY); textR(126, 6, CTL_SHORT[mode()]); }
  }
};
static GPrulet inst;
Game &G_PRULET = inst;
