// =====================================================================
//  game_balon.cpp – Balón: dechový biofeedback z tepu (PPG)
//
//  Při nádechu se tep zrychlí, při výdechu zpomalí (respirační sinusová
//  arytmie, RSA). Balón letí ve výšce podle okamžitého tepu (z RR intervalu)
//  vůči průměru. Hráč dýchá podle vodítka (6 dechů/min, LED se rozjasňují při
//  nádechu) a snaží se, aby balón kopíroval tečkovanou dráhu.
//  Body: každý úder, kdy se tep pohne správným směrem (vážené fází dechu).
// =====================================================================
#include "games.h"

class GBalon : public Game {
  enum : uint8_t { ST_FINGER = 0, ST_PLAY };
  static constexpr float BREATH = 10.0f;     // s na jeden dech (6/min)
  static constexpr float SESSION = 100.0f;   // 10 dechů
  static constexpr float LAG = 1.2f;         // zpoždění tepu za dechem [s]
  static constexpr float PX_PER_BPM = 2.3f;
  static constexpr float SPEED = 10.0f;      // posun krajiny [px/s]
  static const int BX = 40;                  // x balónu
  static const int MIDY = 31;

  uint8_t st = ST_FINGER;
  uint32_t lastCount = 0;
  int beatsOk = 0;
  float t = 0;                 // čas relace [s] (stojí, když chybí prst)
  float hr = 0, hrPrev = 0, hrMean = 0;
  float score = 0;
  float y = MIDY, yTarget = MIDY;
  float scroll = 0;
  float noFinger = 0;
  float trail[48];             // výška balónu v minulosti (každých 0,25 s)
  uint8_t trailHead = 0;
  float trailAcc = 0;
  // amplituda tepu v jednotlivých dechech
  float bMin = 999, bMax = 0, ampSum = 0;
  int ampN = 0, breathIdx = -1;
  float lastAmp = 0;
  uint32_t beatMs = 0;
  int lastPhaseHalf = -1;

  float guide(float tt) const { return -cosf(2 * PI * (tt - LAG) / BREATH); }   // -1..1 očekávaný tvar tepu
  float pacer(float tt) const { return 0.5f - 0.5f * cosf(2 * PI * tt / BREATH); } // 0 výdech dole, 1 konec nádechu

  void onBeat() {
    uint8_t n = ppgBeat.rrN;
    if (n < 2) return;
    float rr = ppgBeat.rr[(ppgBeat.rrHead - 1) & 31];
    float rrp = ppgBeat.rr[(ppgBeat.rrHead - 2) & 31];
    if (rr < 333 || rr > 1500 || fabsf(rr - rrp) > 0.3f * rrp) return;   // artefakt
    float h = 60000.0f / rr;
    beatMs = millis();
    beatsOk++;
    if (hrMean <= 0) hrMean = h;
    hrPrev = hr > 0 ? hr : h;
    hr = h;
    if (st == ST_PLAY) {
      // správný směr změny tepu = derivace vodítka
      float w = sinf(2 * PI * (t - LAG) / BREATH);
      score += (hr - hrPrev) * w;
      if (score < 0) score = 0;
      hrMean += (hr - hrMean) * 0.08f;
      bMin = min(bMin, hr); bMax = max(bMax, hr);
    }
  }

  void drawBalloon(int x, int yy, bool flame) {
    u8g2.drawFilledEllipse(x, yy, 7, 8);
    u8g2.setDrawColor(0);
    u8g2.drawVLine(x - 3, yy - 6, 13);
    u8g2.drawVLine(x + 3, yy - 6, 13);
    u8g2.drawEllipse(x, yy, 4, 8, U8G2_DRAW_ALL);
    u8g2.setDrawColor(1);
    u8g2.drawEllipse(x, yy, 7, 8);
    u8g2.drawLine(x - 6, yy + 4, x - 2, yy + 12);
    u8g2.drawLine(x + 6, yy + 4, x + 2, yy + 12);
    u8g2.drawBox(x - 2, yy + 12, 5, 3);
    if (flame) { u8g2.drawPixel(x, yy + 10); u8g2.drawPixel(x, yy + 9 - (int)((millis() / 80) % 2)); }
  }

public:
  const char *name() const override { return "Balón"; }
  const char *tagline() const override { return "dýchej a řiď tep srdce"; }
  const char *ctl1() const override { return "prst na senzoru " KO ", dýchej"; }
  const char *ctl2() const override { return "nádech 5 s nahoru, výdech 5 s"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0x00A0FF; }
  uint8_t needs() const override { return NEED_PPG; }

  void icon(int x, int y0, uint32_t tm) override {
    float ph = tm / 1000.0f;
    for (int i = 0; i < 32; i += 2) {
      int yy = y0 + 18 - lroundf(7 * sinf((i / 32.0f + ph * 0.25f) * 2 * PI));
      u8g2.drawPixel(x + i, yy);
    }
    int by = y0 + 13 - lroundf(5 * sinf(ph * 0.25f * 2 * PI + 1.2f));
    u8g2.drawFilledEllipse(x + 12, by, 5, 6);
    u8g2.setDrawColor(0); u8g2.drawVLine(x + 12, by - 4, 9); u8g2.setDrawColor(1);
    u8g2.drawLine(x + 8, by + 3, x + 11, by + 8); u8g2.drawLine(x + 16, by + 3, x + 13, by + 8);
    u8g2.drawBox(x + 11, by + 8, 3, 2);
    u8g2.drawLine(x, y0 + 31, x + 10, y0 + 27); u8g2.drawLine(x + 10, y0 + 27, x + 20, y0 + 30); u8g2.drawLine(x + 20, y0 + 30, x + 31, y0 + 26);
  }

  void start() override {
    signalsSetPpgLed(1);
    st = ST_FINGER;
    lastCount = ppgBeat.count;
    beatsOk = 0; t = 0; hr = 0; hrPrev = 0; hrMean = 0; score = 0;
    y = yTarget = MIDY; scroll = 0; noFinger = 0;
    for (auto &v : trail) v = MIDY;
    trailHead = 0; trailAcc = 0;
    bMin = 999; bMax = 0; ampSum = 0; ampN = 0; breathIdx = -1; lastAmp = 0;
    lastPhaseHalf = -1;
  }
  void stop() override { signalsSetPpgLed(0); }

  void update(float dt) override {
    if (ppgBeat.count != lastCount) { lastCount = ppgBeat.count; onBeat(); }
    bool finger = sig.ppgFinger && !sig.ppgSettling;
    if (gameIsOver()) { gLedsFill(rgbScale(0x00A0FF, 0.05f)); return; }
    scroll += SPEED * dt * (st == ST_PLAY && finger ? 1.0f : 0.3f);

    if (st == ST_FINGER) {
      y = approach(y, MIDY + 3 * sinf(millis() / 700.0f), 0.2f);
      gLedsFill(rgbScale(0x00A0FF, 0.03f + 0.05f * wave01(1.2f)));
      if (finger && beatsOk >= 4) { st = ST_PLAY; t = 0; gSfxLevel(); }
      if (!finger) beatsOk = 0;
      return;
    }
    // ST_PLAY
    if (!finger) {
      noFinger += dt;
      gLedsFill((millis() / 300) % 2 ? rgbScale(0xFF4000, 0.2f) : 0);
      return;                                  // čas stojí, dokud prst není zpět
    }
    noFinger = 0;
    t += dt;
    // vodítko dechu: LED a krátký tón na začátku nádechu / výdechu
    float p = pacer(t);
    gLedsFill(rgbScale(0x00A0FF, 0.03f + 0.4f * p));
    int half = (int)floorf(t / (BREATH / 2));
    if (half != lastPhaseHalf) {
      lastPhaseHalf = half;
      if (half % 2 == 0) gTone(523, 60, 20); else gTone(392, 60, 20);
    }
    // amplituda tepu za každý dech
    int bi = (int)floorf((t - LAG) / BREATH);
    if (bi != breathIdx) {
      if (breathIdx >= 0 && bMax > bMin && bMax - bMin < 40) { lastAmp = bMax - bMin; ampSum += lastAmp; ampN++; }
      breathIdx = bi; bMin = 999; bMax = 0;
    }
    // balón: výška podle odchylky tepu od průměru
    if (hr > 0) yTarget = clampf(MIDY - (hr - hrMean) * PX_PER_BPM, 10, 50);
    y = approach(y, yTarget, 0.35f);
    trailAcc += dt;
    while (trailAcc >= 0.25f) { trailAcc -= 0.25f; trail[trailHead] = y; trailHead = (trailHead + 1) % 48; }
    if (t >= SESSION) {
      float avg = ampN ? ampSum / ampN : 0;
      const char *title = avg >= 8 ? "Výborná souhra!" : avg >= 5 ? "Pěkná vlna tepu" : avg >= 2.5f ? "Dobrý začátek" : "Dýchej hlouběji";
      gameOver((uint32_t)lroundf(score * 2), title);
    }
  }

  void draw() override {
    // mraky a kopce (paralaxa)
    for (int c = 0; c < 3; c++) {
      int cx = 140 - (int)fmodf(scroll * 0.4f + c * 53, 170), cy = 9 + c * 5;
      for (int k = -7; k <= 7; k += 2) u8g2.drawPixel(cx + k, cy + (abs(k) > 4 ? 1 : 0));
      for (int k = -4; k <= 4; k += 2) u8g2.drawPixel(cx + k, cy - 1);
    }
    for (int x = 0; x < 128; x++) {
      float wx = x + scroll;
      int hy = 58 + lroundf(2.5f * sinf(wx / 17.0f) + 1.5f * sinf(wx / 7.0f));
      u8g2.drawPixel(x, hy);
      if ((x + (int)wx) % 3 == 0) u8g2.drawVLine(x, hy + 2, 64 - hy);
    }
    if (st == ST_PLAY && noFinger <= 0) {
      // vodítko dopředu (tečky) a stopa balónu za ním
      for (int x = BX + 10; x < 128; x += 3) {
        float tt = t + (x - BX) / SPEED;
        int gy = MIDY - lroundf(guide(tt) * 14);
        u8g2.drawPixel(x, gy);
        if (x % 9 == 0) u8g2.drawPixel(x, gy + 1);
      }
      for (int i = 1; i < 32; i++) {
        int x = BX - 2 - i * 2;
        if (x < 0) break;
        float v = trail[(trailHead + 48 - i) % 48];
        if (i % 2 == 0) u8g2.drawBox(x, lroundf(v), 2, 1);
      }
    }
    int iy = lroundf(y) - 4;
    drawBalloon(BX, iy, yTarget < y - 1);

    char b[24];
    u8g2.setFont(FONT_TINY);
    if (st == ST_FINGER) {
      gPanel(60, 14, 66, 34);
      u8g2.setFont(FONT_BOLD);
      textC(93, 25, sig.ppgFinger ? "Měřím tep" : "Polož prst");
      u8g2.setFont(FONT_TINY);
      if (!sig.ppgFinger) { textC(93, 34, "na senzor"); textC(93, 41, "vpravo dole"); }
      else if (sig.ppgSettling) textC(93, 36, "ustaluji signál...");
      else { snprintf(b, sizeof(b), "úder %d / 4", min(beatsOk, 4)); textC(93, 36, b); }
      float age = (millis() - beatMs) / 1000.0f;
      if (sig.ppgFinger) drawHeart(93, 44, 0.22f + 0.06f * expf(-age * 8));
      return;
    }
    // HUD
    float p = pacer(t);
    bool inh = fmodf(t, BREATH) < BREATH / 2;
    u8g2.setFont(FONT_BOLD);
    u8g2.drawUTF8(1, 10, inh ? "nádech" : "výdech");
    int ax = 46, ay = 6;
    if (inh) u8g2.drawTriangle(ax - 3, ay + 2, ax + 3, ay + 2, ax, ay - 3);
    else u8g2.drawTriangle(ax - 3, ay - 2, ax + 3, ay - 2, ax, ay + 3);
    drawBar(1, 12, 44, 3, inh ? p : 1 - p);
    // tep vpravo nahoře
    float age = (millis() - beatMs) / 1000.0f;
    drawHeart(122, 5, 0.18f + 0.06f * expf(-age * 8));
    snprintf(b, sizeof(b), "%d", hr > 0 ? (int)lroundf(hr) : 0);
    u8g2.setFont(FONT_SMALL);
    textR(115, 9, b);
    // body a zbývající čas
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d b.", (int)lroundf(score * 2));
    textC(82, 6, b);
    int left = (int)ceilf(max(0.0f, SESSION - t));
    snprintf(b, sizeof(b), "%d:%02d", left / 60, left % 60);
    u8g2.setDrawColor(0); u8g2.drawBox(0, 57, 20, 7); u8g2.setDrawColor(1);
    u8g2.drawUTF8(1, 63, b);
    if (lastAmp > 0) {
      snprintf(b, sizeof(b), "vlna %d", (int)lroundf(lastAmp));
      int w = textW(b);
      u8g2.setDrawColor(0); u8g2.drawBox(126 - w, 57, w + 2, 7); u8g2.setDrawColor(1);
      textR(127, 63, b);
    }
    if (noFinger > 0) {
      gPanel(24, 20, 80, 22);
      u8g2.setFont(FONT_BOLD);
      textC(64, 31, "Prst zpět!");
      u8g2.setFont(FONT_TINY);
      textC(64, 38, "čas stojí");
    }
  }
};
static GBalon inst;
Game &G_BALON = inst;
