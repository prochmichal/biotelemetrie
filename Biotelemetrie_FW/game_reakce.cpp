// =====================================================================
//  game_reakce.cpp – Reakce: 5 pokusů, jak rychle zareaguješ na „TEĎ!“
//  Čas se bere z času události (přesnost ~1 ms): dotyk, tlačítko nebo EMG sval.
//  Výsledek = průměr 5 pokusů [ms], rekord = NEJNIŽŠÍ průměr (lowerBetter).
//  Dřív samostatná aplikace v hlavním menu, od 12/2026 v aplikaci Hry
//  (BOOT je tu pauza, proto reakce tlačítkem = BTN1/BTN2).
// =====================================================================
#include "games.h"

// pořadí = hodnota cfg.reactCtl (uložené nastavení z dřívější aplikace: dotyk, tlačítko, EMG)
enum : uint8_t { RC_TOUCH = 0, RC_BTN, RC_EMG, RC_N };
static const char *const OPT[RC_N] = {"reakce: dotyk", "reakce: tlačítko", "reakce: sval (EMG)"};
static const uint8_t TRIES = 5;

class GReakce : public Game {
  enum : uint8_t { ST_WAIT = 0, ST_GO, ST_RESULT, ST_EARLY, ST_DONE };
  uint8_t st = ST_WAIT, n = 0;
  uint32_t stMs = 0, goAt = 0, goMs = 0;
  uint16_t res[TRIES] = {0};
  bool emgArm = false;

  uint8_t mode() const { return cfg.reactCtl % RC_N; }
  void setSt(uint8_t s) { st = s; stMs = millis(); }
  void arm() { setSt(ST_WAIT); goAt = millis() + 1500 + gRand(3000); emgArm = gEmg() < 0.2f; }
  uint32_t avg() const { uint32_t s = 0; for (uint8_t i = 0; i < n; i++) s += res[i]; return n ? (s + n / 2) / n : 0; }
  static const char *rating(uint32_t ms) { return ms < 180 ? "Blesk!" : ms < 230 ? "Výborně" : ms < 300 ? "Dobře" : "Zkus rychleji"; }
  void react(uint32_t t) {
    if (st == ST_WAIT) { setSt(ST_EARLY); gSfxHit(); gVibe(200); return; }   // předčasně: pokus se opakuje
    if (st != ST_GO) return;
    uint32_t ms = t > goMs ? t - goMs : 0;
    res[n++] = (uint16_t)min<uint32_t>(ms, 9999);
    gTone(ms < 230 ? 2093 : 1568, 60, 35);
    setSt(ST_RESULT);
  }

public:
  const char *name() const override { return "Reakce"; }
  const char *tagline() const override { return "jak rychle zareaguješ?"; }
  const char *ctl1() const override {
    switch (mode()) {
      case RC_BTN: return KU " nebo " KD " hned, jak uvidíš TEĎ!";
      case RC_EMG: return "zatni sval, jak uvidíš TEĎ!";
      default:     return KO " hned, jak uvidíš TEĎ!";
    }
  }
  const char *ctl2() const override {
    if (mode() == RC_EMG && !gEmgCalibrated()) return "tip: kalibruj EMG (app EMG)";
    return "5 pokusů, předčasně = znovu";
  }
  const char *unit() const override { return "ms"; }
  bool lowerBetter() const override { return true; }
  uint32_t accent() const override { return 0x00FFC0; }
  uint8_t needs() const override { return mode() == RC_EMG ? NEED_EMG : 0; }
  const char *option() const override { return OPT[mode()]; }
  void nextOption() override { cfg.reactCtl = (mode() + 1) % RC_N; settingsSaveLater(); }

  void icon(int x, int y, uint32_t t) override {
    // stopky s běžící ručičkou
    int cx = x + 16, cy = y + 18;
    u8g2.drawCircle(cx, cy, 12);
    u8g2.drawBox(cx - 2, y + 1, 5, 3);
    u8g2.drawVLine(cx, y + 4, 2);
    for (int k = 0; k < 12; k += 3) {
      float a = k * PI / 6;
      u8g2.drawPixel(cx + lroundf(sinf(a) * 10), cy - lroundf(cosf(a) * 10));
    }
    float a = t ? fmodf(t / 1000.0f, 1.0f) * 2 * PI : 0.7f;
    u8g2.drawLine(cx, cy, cx + lroundf(sinf(a) * 9), cy - lroundf(cosf(a) * 9));
    u8g2.drawDisc(cx, cy, 1);
  }

  void start() override { n = 0; arm(); }

  void onEvent(const Event &e) override {
    if (e.type != EV_PRESS || st == ST_DONE) return;
    uint8_t m = mode();
    if ((m == RC_TOUCH && e.key == K_OK) || (m == RC_BTN && (e.key == K_UP || e.key == K_DOWN))) react(e.t);
  }

  void update(float dt) override {
    uint32_t now = millis();
    if (st == ST_WAIT && (int32_t)(now - goAt) >= 0) { setSt(ST_GO); goMs = now; gTone(2093, 120, 70); }
    if (mode() == RC_EMG && (st == ST_WAIT || st == ST_GO)) {
      if (!emgArm && gEmg() < 0.2f) emgArm = true;
      if (emgArm && gEmg() > 0.4f) { emgArm = false; react(now); }
    }
    if (st == ST_RESULT && now - stMs > 1300) {
      if (n >= TRIES) { setSt(ST_DONE); gameOver(avg(), "Hotovo"); }
      else arm();
    }
    if (st == ST_EARLY && now - stMs > 1300) arm();
    // LED: červená = čekej, zelená = TEĎ, pak ukazatel rychlosti
    for (int i = 0; i < LED_COUNT; i++) {
      uint32_t c = 0;
      if (st == ST_WAIT) c = rgbScale(0xFF0000, 0.15f + 0.1f * wave01(0.8f, i * 0.2f));
      else if (st == ST_GO) c = 0x00FF00;
      else if (st == ST_RESULT && n) c = rgbScale(0x00FFC0, i < 5 - (int)min<uint32_t>(res[n - 1] / 80, 5) ? 0.6f : 0.03f);
      else if (st == ST_EARLY) c = (now / 150) % 2 ? 0xFF4000 : 0;
      ledBase[i] = c;
    }
  }

  void draw() override {
    char b[24];
    if (st == ST_GO) {
      u8g2.drawBox(0, 0, 128, 64);
      u8g2.setDrawColor(0);
      u8g2.setFont(u8g2_font_helvB24_te);
      textC(64, 44, "TEĎ!");
      u8g2.setDrawColor(1);
      return;
    }
    // vlevo stav pokusu, vpravo dosavadní časy
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "pokus %u/%u", (unsigned)min<int>(n + (st == ST_WAIT || st == ST_EARLY), TRIES), TRIES);
    u8g2.drawUTF8(2, 7, b);
    if (st == ST_WAIT) {
      u8g2.setFont(FONT_BIG);
      textC(46, 34, "Připrav se");
      u8g2.setFont(FONT_TINY);
      textC(46, 46, "až bude TEĎ, reaguj!");
      int k = (millis() / 300) % 4;
      for (int i = 0; i < 3; i++) if (i < k) u8g2.drawDisc(38 + i * 8, 56, 2); else u8g2.drawCircle(38 + i * 8, 56, 2);
    } else if (st == ST_EARLY) {
      u8g2.setFont(FONT_BIG);
      textC(46, 32, "Moc brzy!");
      u8g2.setFont(FONT_TINY);
      textC(46, 44, "počkej na TEĎ");
      textC(46, 52, "pokus se opakuje");
    } else {
      uint32_t v = st == ST_DONE ? avg() : (n ? res[n - 1] : 0);
      snprintf(b, sizeof(b), "%lu", (unsigned long)v);
      u8g2.setFont(v < 1000 ? FONT_NUM32 : FONT_NUM24);   // 4 číslice by vlezly do sloupce časů vpravo
      int w = textW(b);
      u8g2.drawStr(4, 48, b);
      u8g2.setFont(FONT_BOLD);
      u8g2.drawStr(8 + w, 48, "ms");
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(4, 59, st == ST_DONE ? "průměr" : rating(v));
    }
    u8g2.setFont(FONT_TINY);
    u8g2.drawVLine(92, 2, 61);
    for (uint8_t i = 0; i < n; i++) {
      snprintf(b, sizeof(b), "%u", res[i]);
      int bw = (int)clampf(res[i] / 600.0f * 28, 1, 28);
      u8g2.drawBox(96, 3 + i * 12, bw, 2);
      u8g2.drawUTF8(96, 12 + i * 12, b);
    }
  }
};
static GReakce inst;
Game &G_REAKCE = inst;
