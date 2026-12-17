// =====================================================================
//  app_bio.cpp – Srdeční tep (PPG), EKG, EMG
// =====================================================================
#include "apps.h"
#include <complex>

typedef std::complex<float> cpx;

// ---------------------------------------------------------------- společné
static void drawBeatMarks(const BeatInfo &b, uint32_t end, int n, int x, int y, int w) {
  uint32_t cnt = b.count;
  for (int k = 0; k < 8 && k < (int)cnt; k++) {
    uint32_t idx = b.markIdx[(b.markHead - 1 - k) & 7];
    int32_t rel = (int32_t)(idx - (end - n));
    if (rel < 0 || rel >= n) continue;
    int px = x + rel * w / n;
    u8g2.drawTriangle(px - 2, y, px + 3, y, px, y + 3);
  }
}

static void drawBpmPanel(int x, int y, float bpm, uint32_t beatMs) {
  // srdíčko, které "bouchne" při každém úderu + číslo
  float age = (millis() - beatMs) / 1000.0f;
  float s = 0.42f + 0.10f * expf(-age * 9);
  // rozložení končí na y + 39, pod ním zůstává místo pro indikaci D5 (řádek y + 44..49)
  drawHeart(x + 16, y + 8, s);
  char b[8];
  if (bpm > 0) snprintf(b, sizeof(b), "%d", (int)lroundf(bpm)); else strcpy(b, "--");
  u8g2.setFont(FONT_NUM16);
  textC(x + 16, y + 32, b);
  u8g2.setFont(FONT_TINY);
  textC(x + 16, y + 39, "BPM");
}

class ViewApp : public App {
protected:
  uint8_t view = 0;
  virtual uint8_t views() const = 0;
  void nextView() { view = (view + 1) % views(); uiTransition(3); sfxClick(); }
};

// ================================================================= PPG
static const float JMP_HP[3] = {320e3f, 1.5e6f, 3.3e6f};      // HP1/HP2: R13/R24, R8/R23, R7/R20 (C = 1 µF)
static const float JMP_A1[3] = {3.92e3f, 5.62e3f, 8.66e3f};   // A1: R12, R11, R10 (R14 = 330k || C4 22n)
static const float JMP_A2[3] = {8.66e3f, 5.62e3f, 3.92e3f};   // A2: R34, R35, R36 (R38 = 330k || C11 22n)
static const float JMP_DP[3] = {82e-9f, 100e-9f, 150e-9f};    // DP: C18, C17, C15 (R41 = 100k)
static const char *const JMP_NAME[5] = {"HP1", "A1", "HP2", "A2", "DP"};
static const char *const JMP_VAL[5][3] = {
  {"320k", "1M5", "3M3"}, {"3k92", "5k62", "8k66"}, {"320k", "1M5", "3M3"}, {"8k66", "5k62", "3k92"}, {"82n", "100n", "150n"}};

static float parR(const float *v, uint8_t mask) {   // paralelní kombinace osazených rezistorů
  float g = 0;
  for (int i = 0; i < 3; i++) if (mask & (1 << i)) g += 1.0f / v[i];
  return g > 0 ? 1.0f / g : 0;
}
static cpx ampResponse(float f) {
  const float w = 2 * PI * f;
  const cpx j(0, 1);
  cpx H(1, 0);
  for (int s = 0; s < 2; s++) {
    float R = parR(JMP_HP, cfg.jmp[s * 2]);
    if (R <= 0) R = 1e10f;
    H *= (j * w * R * 1e-6f) / (cpx(1, 0) + j * w * R * 1e-6f);   // horní propust C = 1 µF
    float Rg = parR(s == 0 ? JMP_A1 : JMP_A2, cfg.jmp[s * 2 + 1]);
    cpx Zf = cpx(330e3f, 0) / (cpx(1, 0) + j * w * 330e3f * 22e-9f);
    H *= (Rg > 0) ? cpx(1, 0) + Zf / Rg : cpx(1, 0);               // neinvertující zesilovač
  }
  float C = 0;
  for (int i = 0; i < 3; i++) if (cfg.jmp[4] & (1 << i)) C += JMP_DP[i];
  if (C > 0) H /= cpx(1, 0) + j * w * 100e3f * C;                   // dolní propust R41 + C
  return H;
}

class PpgApp : public ViewApp {
  uint32_t lastCount = 0, beatMs = 0;
  float lo = 0, hi = 0;
  uint8_t cursor = 0;            // pohled Zesilovač: 0..14
  float bodeDb[80];
  bool bodeDirty = true;
  float gainMid = 0, fLo = 0, fHi = 0;
  bool cal = false;              // kalibrace SpO2 podle referenčního oxymetru
  int calVal = 98;
  uint8_t views() const override { return 6; }

  void computeBode() {
    float mx = -1000;
    for (int i = 0; i < 80; i++) {
      float f = powf(10, -2 + i * 4.0f / 79);
      bodeDb[i] = 20 * log10f(std::abs(ampResponse(f)) + 1e-9f);
      if (bodeDb[i] > mx) mx = bodeDb[i];
    }
    gainMid = std::abs(ampResponse(1.2f));
    fLo = 0; fHi = 0;
    // -3 dB body (jemné hledání v logaritmické mřížce)
    float prev = -1000;
    for (int i = 0; i <= 400; i++) {
      float f = powf(10, -2.5f + i * 5.0f / 400);
      float d = 20 * log10f(std::abs(ampResponse(f)) + 1e-9f);
      if (fLo == 0 && d >= mx - 3 && prev < mx - 3) fLo = f;
      if (fLo > 0 && fHi == 0 && d < mx - 3 && prev >= mx - 3) fHi = f;
      prev = d;
    }
    bodeDirty = false;
  }

public:
  const char *name() const override { return "Tep srdce"; }
  const char *desc1() const override { return "tep z prstu"; }
  const char *desc2() const override { return "pomocí světla"; }
  const char *category() const override { return "BIOSIGNÁLY"; }
  uint8_t icon() const override { return IC_HEART; }
  uint32_t accent() const override { return 0xFF0020; }

  void enter() override {
    view = 0;
    signalsSetPpgLed(1);
    signalsSetComparator(CMP_PPG);
    ledsSetOwner(LO_APP);
    lastCount = ppgBeat.count;
    lo = hi = 0;
    bodeDirty = true;
    uiHint(KD " pohled   " KB " R/IR   " KB " dlouze: SW filtr");
  }
  void exit() override { signalsSetPpgLed(0); cal = false; }

  bool onEvent(const Event &e) override {
    if (cal) {                   // kalibrace: BTN1 +1, BTN2 -1, BOOT uložit, BOOT dlouze zrušit
      bool step = e.type == EV_PRESS || e.type == EV_REPEAT;
      if (e.key == K_UP && step && calVal < 100) { calVal++; sfxClick(); }
      else if (e.key == K_DOWN && step && calVal > 80) { calVal--; sfxClick(); }
      else if (e.key == K_ACT && e.type == EV_SHORT) {
        spo2Calibrate(calVal); cal = false; sfxOk(); uiToast("SpO2 zkalibrováno");
      } else if (e.key == K_ACT && e.type == EV_LONG) { cal = false; uiToast("Kalibrace zrušena"); }
      return true;
    }
    if (view == 2 && e.key == K_ACT && e.type == EV_LONG) {
      if (sig.spo2R > 0) {
        cal = true; calVal = constrain((int)lroundf(sig.spo2), 80, 100);
        uiHint(KU " +1   " KD " -1   " KB " uložit", 4000);
      } else uiToast("Nejdřív dokonči měření", 1500);
      return true;
    }
    if (e.key == K_DOWN && e.type == EV_PRESS) {
      nextView();
      signalsSetPpgLed(view == 2 ? 3 : 1);
      if (view == 2) uiHint("střídá červenou a IR, ~20 s   " KB " dlouze: kalibrace", 3500);
      if (view == 4) uiHint(KB " další jumper   " KO " osadit/vyjmout", 3500);
      return true;
    }
    if (view == 4) {   // kalkulačka zesilovače
      if (e.key == K_ACT && e.type == EV_SHORT) { cursor = (cursor + 1) % 15; sfxClick(); return true; }
      if (e.key == K_OK && e.type == EV_PRESS) {
        cfg.jmp[cursor / 3] ^= 1 << (cursor % 3);
        bodeDirty = true; hapticTick(); sfxClick(); settingsSaveLater();
        return true;
      }
      return false;
    }
    if (e.key == K_ACT && e.type == EV_SHORT && view != 2) {
      cfg.ppgIR = !cfg.ppgIR;
      settingsSaveLater();
      uiToast(cfg.ppgIR ? "IR LED (940 nm)" : "Červená LED");
      signalsResetBeats();
      lastCount = 0;
      return true;
    }
    if (e.key == K_ACT && e.type == EV_LONG) {
      cfg.ppgSwFilt = (cfg.ppgSwFilt + 1) % 3;
      static const char *const N[] = {"SW filtr: vypnuto", "SW filtr: DP 5 Hz", "SW filtr: PP 0,5-5 Hz"};
      uiToast(N[cfg.ppgSwFilt], 1500);
      lo = hi = 0;
      settingsSaveLater();
      return true;
    }
    return false;
  }

  void update() override {
    if (ppgBeat.count != lastCount) {
      lastCount = ppgBeat.count;
      beatMs = millis();
      ledsFlash(sig.ppgLedIr ? 0xA000FF : 0xFF0000, 260);
      if (cfg.beatBeep) sfxBeat();
    }
    // LED "dýchají" s pulzní vlnou; bez prstu ukazují k senzoru (vpravo)
    if (sig.ppgFinger && !sig.ppgSettling) {
      float x = rPpg.at(rPpg.w - 1);
      float k = clampf((x - sig.ppgMin) / max(1.0f, sig.ppgMax - sig.ppgMin), 0, 1);
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(sig.ppgLedIr ? 0x8000FF : 0xFF0000, 0.04f + 0.25f * k);
    } else {
      float t = millis() / 1000.0f;
      for (int i = 0; i < LED_COUNT; i++) {
        float ph = fmodf(t * 1.2f - i * 0.15f, 1.0f);
        ledBase[i] = rgbScale(0xFF0000, 0.02f + 0.3f * expf(-ph * 6) * (i + 1) / 5.0f);
      }
    }
  }

  void drawNoFinger() {
    u8g2.setFont(FONT_BOLD);
    textC(53, 26, "Přilož prst");
    u8g2.setFont(FONT_SMALL);
    textC(53, 37, "na senzor vpravo dole");
    u8g2.setFont(FONT_TINY);
    textC(53, 50, "ploška kolem senzoru");
    textC(53, 57, "pozná prst a zapne LED");
    // animovaná šipka k senzoru (začíná až za textem)
    float b = wave01(0.9f);
    int ax = 118 + lroundf(b * 3), ay = 41 + lroundf(b * 5);
    u8g2.drawLine(ax - 8, ay - 10, ax, ay);
    u8g2.drawLine(ax - 7, ay - 10, ax + 1, ay);
    u8g2.drawTriangle(ax + 3, ay + 3, ax - 5, ay + 1, ax + 1, ay - 5);
  }

  void drawWave() {
    uint32_t end = rPpg.w;
    const int N = FS_HZ * 3;
    drawTrace(rPpg, end, N, 0, 13, 94, 50, lo, hi, 80);
    drawBeatMarks(ppgBeat, end, N, 0, 13, 94);
    if (cfg.ppgSwFilt != 2 && sig.dacThrMv < 3200 && sig.dacThrMv > lo && sig.dacThrMv < hi)
      drawDashedH(0, 93, traceY(sig.dacThrMv, 13, 50, lo, hi), 1, 3);
    u8g2.drawVLine(95, 13, 50);
    drawBpmPanel(96, 14, ppgBeat.bpm, beatMs);
    if (sig.ppgSettling) {
      u8g2.setDrawColor(0);
      u8g2.drawRBox(5, 26, 84, 22, 4);
      u8g2.setDrawColor(1);
      u8g2.drawRFrame(5, 26, 84, 22, 4);
      drawRing(17, 37, 6, fmodf(millis() / 900.0f, 1.0f), 2);
      u8g2.setFont(FONT_BOLD);
      u8g2.drawUTF8(27, 36, "Ustaluji");
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(27, 44, "drž prst v klidu");
    }
  }

  void drawBig() {
    float age = (millis() - beatMs) / 1000.0f;
    float s = 0.95f + 0.22f * expf(-age * 8);
    drawHeart(100, 32, s);
    char b[8];
    if (ppgBeat.bpm > 0) snprintf(b, sizeof(b), "%d", (int)lroundf(ppgBeat.bpm)); else strcpy(b, "--");
    u8g2.setFont(FONT_NUM32);
    textC(38, 48, b);
    u8g2.setFont(FONT_TINY);
    textC(38, 57, "tepů za minutu");
    // tachogram (posledních až 32 intervalů jako sloupečky)
    uint8_t n = ppgBeat.rrN;
    for (int i = 0; i < n && i < 32; i++) {
      uint16_t rr = ppgBeat.rr[(ppgBeat.rrHead - 1 - i) & 31];
      int h = (int)clampf((60000.0f / rr - 40) / 120 * 10, 1, 10);
      u8g2.drawVLine(127 - i * 2, 63 - h, h);
    }
    if (!sig.ppgFinger) { u8g2.setFont(FONT_TINY); textC(38, 20, "přilož prst"); }
  }

  void drawHrv() {
    // Poincarého graf: RR(n) proti RR(n+1)
    const int X0 = 3, Y0 = 13, S = 48;
    u8g2.drawFrame(X0, Y0, S, S);
    for (int i = 0; i < S; i += 3) u8g2.drawPixel(X0 + i, Y0 + S - 1 - i);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(X0 + 2, Y0 + 7, "RR+1");
    textR(X0 + S - 2, Y0 + S - 3, "RR");
    uint8_t n = ppgBeat.rrN;
    float sum = 0, sum2 = 0, sd = 0;
    int cntD = 0;
    for (int i = 0; i + 1 < n; i++) {
      float a = ppgBeat.rr[(ppgBeat.rrHead - 2 - i) & 31], b2 = ppgBeat.rr[(ppgBeat.rrHead - 1 - i) & 31];
      int px = X0 + (int)clampf((a - 400) / 1000 * S, 1, S - 2), py = Y0 + S - 1 - (int)clampf((b2 - 400) / 1000 * S, 1, S - 2);
      u8g2.drawBox(px - 1, py - 1, 2, 2);
      sd += (b2 - a) * (b2 - a); cntD++;
    }
    for (int i = 0; i < n; i++) { float v = ppgBeat.rr[(ppgBeat.rrHead - 1 - i) & 31]; sum += v; sum2 += v * v; }
    char b[24];
    u8g2.setFont(FONT_BOLD);
    u8g2.drawUTF8(56, 22, "Variabilita");
    u8g2.setFont(FONT_SMALL);
    if (cntD >= 3) {
      snprintf(b, sizeof(b), "RMSSD %d ms", (int)lroundf(sqrtf(sd / cntD)));
      u8g2.drawUTF8(56, 34, b);
      float mean = sum / n;
      snprintf(b, sizeof(b), "SDNN %d ms", (int)lroundf(sqrtf(max(0.0f, sum2 / n - mean * mean))));
      u8g2.drawUTF8(56, 44, b);
    } else u8g2.drawUTF8(56, 38, "sbírám údery...");
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d intervalů", n);
    u8g2.drawUTF8(56, 56, b);
  }

  void drawAmp() {
    if (bodeDirty) computeBode();
    // jumpery jako na desce: řádek = header, 3 pozice (piny 1-2, 3-4, 5-6)
    u8g2.setFont(FONT_TINY);
    for (int r = 0; r < 5; r++) {
      int y = 13 + r * 9;
      u8g2.drawUTF8(0, y + 6, JMP_NAME[r]);
      for (int p = 0; p < 3; p++) {
        int x = 15 + p * 9;
        bool on = cfg.jmp[r] & (1 << p);
        if (on) u8g2.drawRBox(x, y, 7, 7, 1);
        else { u8g2.drawPixel(x + 1, y + 3); u8g2.drawPixel(x + 5, y + 3); }
        if (cursor == r * 3 + p && (millis() / 300) % 3) u8g2.drawRFrame(x - 2, y - 2, 11, 11, 2);
      }
    }
    char b[32];
    int r = cursor / 3, p = cursor % 3;
    snprintf(b, sizeof(b), "%s %s", JMP_NAME[r], JMP_VAL[r][p]);
    u8g2.drawUTF8(0, 63, b);
    // výsledek
    u8g2.drawVLine(44, 12, 52);
    u8g2.setFont(FONT_TINY);
    if (gainMid >= 1000) snprintf(b, sizeof(b), "Zisk %d %03dx", (int)gainMid / 1000, (int)gainMid % 1000);
    else snprintf(b, sizeof(b), "Zisk %dx", (int)gainMid);
    u8g2.drawUTF8(47, 18, b);
    snprintf(b, sizeof(b), "%.0f dB", 20 * log10f(gainMid + 1e-6f));
    textR(127, 18, b);
    if (fLo > 0 && fHi > 0) snprintf(b, sizeof(b), "%.2f-%.1f Hz", fLo, fHi);
    else if (fLo > 0) snprintf(b, sizeof(b), "od %.2f Hz", fLo);
    else strcpy(b, "pásmo ?");
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    u8g2.drawUTF8(47, 26, b);
    // Bodeho graf (modul), 0,01–100 Hz
    const int GX = 47, GY = 30, GW = 80, GH = 33;
    float mx = -1000;
    for (int i = 0; i < 80; i++) if (bodeDb[i] > mx) mx = bodeDb[i];
    int x05 = GX + lroundf((log10f(0.5f) + 2) / 4 * (GW - 1)), x4 = GX + lroundf((log10f(4.0f) + 2) / 4 * (GW - 1));
    for (int x = x05; x <= x4; x++) for (int y = GY; y < GY + GH; y += 2) if ((x + y) % 4 == 0) u8g2.drawPixel(x, y);
    for (int dcd = 0; dcd <= 4; dcd++) { int x = GX + dcd * (GW - 1) / 4; u8g2.drawVLine(x, GY + GH - 2, 2); }
    int prev = -1;
    for (int i = 0; i < 80; i++) {
      float d = bodeDb[i];
      int y = GY + (int)clampf((mx - d) / 40.0f * (GH - 1), 0, GH - 1);
      if (prev >= 0) u8g2.drawLine(GX + i - 1, prev, GX + i, y);
      prev = y;
    }
    drawDottedH(GX, GX + GW - 1, GY + lroundf(3 / 40.0f * (GH - 1)));
  }

  void drawSpo2Cal() {
    char b[24];
    u8g2.setFont(FONT_BOLD);
    textC(64, 23, "Kalibrace SpO2");
    u8g2.setFont(FONT_TINY);
    textC(64, 31, "zadej hodnotu z oxymetru");
    u8g2.setFont(FONT_NUM24);
    snprintf(b, sizeof(b), "%d", calVal);
    int w = textW(b);
    u8g2.drawStr(64 - w / 2 - 6, 58, b);
    u8g2.setFont(FONT_BOLD);
    u8g2.drawStr(64 + w / 2 - 3, 44, "%");
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "R = %.2f", sig.spo2R);
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    textR(127, 63, b);
    hintText(0, 63, KB " uložit");
  }

  void drawSpo2() {
    if (cal) { drawSpo2Cal(); return; }
    if (!sig.ppgFinger) { drawNoFinger(); return; }
    char b[24];
    u8g2.setFont(FONT_NUM32);
    if (sig.spo2 > 0) snprintf(b, sizeof(b), "%d", (int)lroundf(sig.spo2)); else strcpy(b, "--");
    int w = textW(b);
    u8g2.drawStr(1, 48, b);
    u8g2.setFont(FONT_BOLD);
    u8g2.drawStr(5 + w, 26, "%");
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(1, 57, "SpO2 orientačně");
    if (sig.spo2R > 0) {
      snprintf(b, sizeof(b), "R = %.2f", sig.spo2R);
      for (char *c = b; *c; c++) if (*c == '.') *c = ',';
      u8g2.drawUTF8(1, 64, b);
    }
    // fáze měření: červená -> IR
    u8g2.drawVLine(70, 13, 51);
    uint8_t ph = sig.spo2Phase;
    bool blink = (millis() / 250) % 2;
    for (int k = 0; k < 2; k++) {
      int cx = 86 + k * 28, cy = 22;
      bool act = (ph / 2) == k;
      if (act && (blink || ph % 2)) u8g2.drawDisc(cx, cy, 6); else u8g2.drawCircle(cx, cy, 6);
      u8g2.setDrawColor(act && (blink || ph % 2) ? 0 : 1);
      textC(cx + 1, cy + 3, k ? "IR" : "R");
      u8g2.setDrawColor(1);
    }
    static const char *const PH[4] = {"ustaluji R", "měřím R", "ustaluji IR", "měřím IR"};
    textC(100, 38, PH[ph & 3]);
    if (ph % 2) for (int i = 0; i < 5; i++) { if (i < sig.spo2Beats) u8g2.drawDisc(88 + i * 6, 45, 2); else u8g2.drawCircle(88 + i * 6, 45, 2); }
    else drawRing(100, 46, 4, fmodf(millis() / 800.0f, 1), 1);
    if (sig.spo2Msg == 1) { textC(100, 56, "saturuje!"); textC(100, 63, "A1+A2: 8k66"); }
    else if (sig.spo2Msg == 2) textC(100, 60, "slabý signál");
    else textC(100, 60, "drž prst v klidu");
  }

  void drawInfo() {
    u8g2.setFont(FONT_SMALL);
    static const char *const L[] = {
      "LED prosvítí prst a fotodioda",
      "BPW34 snímá změny objemu",
      "krve. Dva stupně TLC274",
      "zesílí puls; jumpery mění",
      "zisk a filtry, DAC dává práh.",
    };
    for (int i = 0; i < 5; i++) u8g2.drawUTF8(1, 21 + i * 10, L[i]);
  }

  void draw() override {
    static const char *const VN[] = {"Srdeční tep", "Tep", "Saturace O2", "HRV", "Zesilovač", "Jak to funguje"};
    char right[12];
    snprintf(right, sizeof(right), "%s", view == 4 ? "" : (sig.ppgLedIr ? "IR" : "R"));
    uiHeader(VN[view], right);
    switch (view) {
      case 0: if (!sig.ppgFinger) drawNoFinger(); else drawWave(); break;
      case 1: drawBig(); break;
      case 2: drawSpo2(); break;
      case 3: drawHrv(); break;
      case 4: drawAmp(); break;
      case 5: drawInfo(); break;
    }
    if (view != 5 && view != 2) drawProgressDots(64, 63, 6, view);
  }
};
static PpgApp ppgInst;
App &A_PPG = ppgInst;

// ================================================================= EKG
class EkgApp : public ViewApp {
  uint32_t lastCount = 0, beatMs = 0;
  float lo = 0, hi = 0;
  uint8_t views() const override { return 3; }
public:
  const char *name() const override { return "EKG"; }
  const char *desc1() const override { return "elektrická"; }
  const char *desc2() const override { return "aktivita srdce"; }
  const char *category() const override { return "BIOSIGNÁLY"; }
  uint8_t icon() const override { return IC_ECG; }
  uint32_t accent() const override { return 0xFF3000; }
  void enter() override {
    view = 0;
    signalsSetComparator(CMP_BIO);
    ledsSetOwner(LO_APP);
    lastCount = ecgBeat.count;
    lo = hi = 0;
    uiHint(KD " pohled   " KB " filtr   " KO " pípání");
  }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) { nextView(); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      cfg.ecgFilter = !cfg.ecgFilter; lo = hi = 0; settingsSaveLater();
      uiToast(cfg.ecgFilter ? "Filtr 0,5-40 Hz + 50 Hz" : "Surový signál");
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) {
      cfg.beatBeep = !cfg.beatBeep; settingsSaveLater();
      uiToast(cfg.beatBeep ? "Pípání zapnuto" : "Pípání vypnuto");
      return true;
    }
    return false;
  }
  void update() override {
    if (ecgBeat.count != lastCount) {
      lastCount = ecgBeat.count;
      beatMs = millis();
      ledsFlash(0xFF1000, 200);
      if (cfg.beatBeep) sfxBeat();
    }
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = sig.leadOff ? rgbScale(0xFF8000, 0.05f + 0.1f * wave01(1.5f, i * 0.1f)) : 0;
  }
  void drawLeadOff() {
    u8g2.setFont(FONT_BOLD);
    textC(64, 24, "Připoj elektrody");
    // tři elektrody R, L, F (blikají postupně)
    static const char *const LB[3] = {"R", "L", "F"};
    int act = (millis() / 400) % 3;
    for (int i = 0; i < 3; i++) {
      int x = 34 + i * 30, y = 38;
      if (i == act) u8g2.drawDisc(x, y, 5); else u8g2.drawCircle(x, y, 5);
      u8g2.setFont(FONT_TINY);
      if (i == act) u8g2.setDrawColor(0);
      textC(x + 1, y + 3, LB[i]);
      u8g2.setDrawColor(1);
    }
    u8g2.setFont(FONT_TINY);
    textC(64, 55, "jack 3,5 mm \xC2\xB7 SV2 jumpery na EKG");
    textC(64, 62, "SV9: surový signál");
  }
  void draw() override {
    static const char *const VN[] = {"EKG", "Tep z EKG", "Jak to funguje"};
    uiHeader(VN[view], view == 0 ? (cfg.ecgFilter ? "filtr" : "surový") : nullptr);
    if (view == 2) {
      u8g2.setFont(FONT_SMALL);
      static const char *const L[] = {
        "Srdce při stahu vytváří napětí", "~1 mV. Přístrojový zesilovač", "ho zesílí, filtry odstraní",
        "brum 50 Hz. R vlnu hledá", "algoritmus Pan-Tompkins."};
      for (int i = 0; i < 5; i++) u8g2.drawUTF8(1, 21 + i * 10, L[i]);
      return;
    }
    if (sig.leadOff) { drawLeadOff(); return; }
    if (view == 1) {
      float age = (millis() - beatMs) / 1000.0f;
      drawHeart(100, 32, 0.95f + 0.22f * expf(-age * 8));
      char b[8];
      if (ecgBeat.bpm > 0) snprintf(b, sizeof(b), "%d", (int)lroundf(ecgBeat.bpm)); else strcpy(b, "--");
      u8g2.setFont(FONT_NUM32);
      textC(38, 48, b);
      u8g2.setFont(FONT_TINY);
      textC(38, 57, "tepů za minutu");
      drawProgressDots(64, 63, 3, view);
      return;
    }
    uint32_t end = rEcg.w;
    const int N = FS_HZ * 3;
    const Ring16 &r = cfg.ecgFilter ? rEcg : rBio;
    drawTrace(r, end, N, 0, 15, 128, 38, lo, hi, 60);
    drawBeatMarks(ecgBeat, end, N, 0, 12, 128);
    drawDottedH(0, 127, 54);
    float age = (millis() - beatMs) / 1000.0f;
    drawHeart(6, 60, 0.22f + 0.06f * expf(-age * 9));
    char b[24];
    u8g2.setFont(FONT_BOLD);
    if (ecgBeat.bpm > 0) snprintf(b, sizeof(b), "%d BPM", (int)lroundf(ecgBeat.bpm)); else strcpy(b, "-- BPM");
    u8g2.drawUTF8(14, 63, b);
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%.1f s/obr.", N / (float)FS_HZ);
    textR(127, 63, b);
    if (cfg.beatBeep) u8g2.drawUTF8(66, 63, "píp");
  }
};
static EkgApp ekgInst;
App &A_EKG = ekgInst;

// ================================================================= EMG
class EmgApp : public ViewApp {
  float lo = 0, hi = 0, loR = 0, hiR = 0;
  float peak = 0, shown = 0;
  bool above = false;
  uint32_t doneMs = 0;
  uint8_t views() const override { return 3; }
public:
  const char *name() const override { return "EMG svaly"; }
  const char *desc1() const override { return "jak silně"; }
  const char *desc2() const override { return "zatínáš sval?"; }
  const char *category() const override { return "BIOSIGNÁLY"; }
  uint8_t icon() const override { return IC_EMG; }
  uint32_t accent() const override { return 0xFFA000; }
  void enter() override {
    view = 0;
    signalsSetComparator(CMP_BIO);
    ledsSetOwner(LO_APP);
    peak = 0;
    uiHint(KD " pohled   " KB " kalibrace   " KO " vynulovat");
  }
  bool onEvent(const Event &e) override {
    if (emgCalibPhase() == 1 || emgCalibPhase() == 2) return e.key != K_UP;   // během kalibrace jen "zpět"
    if (e.key == K_DOWN && e.type == EV_PRESS) { nextView(); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) { emgCalibStart(); sfxOk(); return true; }
    if (e.key == K_OK && e.type == EV_PRESS) { peak = 0; uiToast("Maximum vynulováno"); return true; }
    return false;
  }
  void exit() override { if (emgCalibPhase()) emgCalibClear(); }
  void update() override {
    float p = sig.leadOff ? 0 : clampf(sig.emgPct, 0, 1.5f);
    shown = approach(shown, p, 0.06f);
    if (p > peak) peak = p; else peak = approach(peak, p, 2.5f);
    if (!above && p > 0.8f) { above = true; hapticTick(); }
    if (above && p < 0.6f) above = false;
    // LED jako VU-metr: zelená -> žlutá -> červená
    static const uint32_t C[LED_COUNT] = {0x00FF00, 0x60FF00, 0xFFD000, 0xFF6000, 0xFF0000};
    float lv = clampf(shown, 0, 1.05f) * LED_COUNT;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(C[i], clampf(lv - i, 0, 1) * 0.9f + 0.02f);
    uint8_t ph = emgCalibPhase();
    if (ph == 1) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0x0080FF, 0.25f);
    if (ph == 2) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0xFF0000, 0.3f + 0.7f * wave01(0.3f));
    if (ph == 3) {
      if (!doneMs) { doneMs = millis(); sfxSuccess(); }
      if (millis() - doneMs > 1600) { emgCalibClear(); doneMs = 0; }
    }
  }
  void drawCalib() {
    uint8_t ph = emgCalibPhase();
    float pr = emgCalibProgress();
    if (ph == 3) {
      u8g2.setFont(FONT_BIG);
      textC(64, 34, "Hotovo");
      drawCheck(60, 42);
      u8g2.setFont(FONT_TINY);
      char b[32];
      snprintf(b, sizeof(b), "klid %.0f mV  max %.0f mV", cfg.emgRest, cfg.emgMax);
      textC(64, 60, b);
      return;
    }
    drawRing(24, 37, 16, pr, 3);
    char b[8];
    snprintf(b, sizeof(b), "%d", (int)ceilf((1 - pr) * (ph == 1 ? 2 : 3)));
    u8g2.setFont(FONT_NUM16);
    textC(24, 45, b);
    u8g2.setFont(FONT_BIG);
    if (ph == 1) { u8g2.drawUTF8(46, 34, "Uvolni"); u8g2.setFont(FONT_SMALL); u8g2.drawUTF8(46, 47, "sval, nehýbej se"); }
    else {
      float s = 1 + 0.05f * sinf(millis() * 0.03f);
      (void)s;
      u8g2.drawUTF8(46, 34, "ZATNI!"); u8g2.setFont(FONT_SMALL); u8g2.drawUTF8(46, 47, "naplno, 3 sekundy");
    }
  }
  void draw() override {
    static const char *const VN[] = {"EMG - síla", "EMG - obálka", "Jak to funguje"};
    uiHeader(VN[view]);
    if (emgCalibPhase()) { drawCalib(); return; }
    if (sig.leadOff && view < 2) {
      u8g2.setFont(FONT_BOLD);
      textC(64, 26, "Připoj elektrody");
      u8g2.setFont(FONT_TINY);
      textC(64, 37, "2 elektrody na sval, 1 referenční");
      textC(64, 46, "SV2: jumpery do polohy EMG (1-6)");
      textC(64, 55, "vstup je teď v saturaci");
      float s2 = wave01(1.0f);
      u8g2.drawRFrame(30 - lroundf(s2 * 2), 58, 68 + lroundf(s2 * 4), 5, 2);
      return;
    }
    bool cal = cfg.emgMax > cfg.emgRest + 1;
    if (view == 0) {
      uint32_t end = rBio.w;
      drawTrace(rBio, end, FS_HZ, 0, 13, 128, 18, loR, hiR, 40);
      char b[12];
      int pct = (int)lroundf(shown * 100);
      snprintf(b, sizeof(b), "%d%%", pct);
      u8g2.setFont(FONT_BIG);
      textR(127, 51, b);
      // velký ukazatel s držením maxima a značkou 50 %
      const int BX = 0, BY = 37, BW = 86, BH = 14;
      u8g2.drawRFrame(BX, BY, BW, BH, 3);
      int fw = (int)((BW - 4) * clampf(shown, 0, 1));
      if (fw > 0) u8g2.drawRBox(BX + 2, BY + 2, fw, BH - 4, 1);
      int px = BX + 2 + (int)((BW - 4) * clampf(peak, 0, 1));
      u8g2.drawVLine(px, BY - 2, BH + 4);
      int tx = BX + 2 + (BW - 4) / 2;
      for (int y = BY + BH + 1; y < BY + BH + 4; y++) u8g2.drawPixel(tx, y);
      u8g2.setFont(FONT_TINY);
      if (!cal) u8g2.drawUTF8(0, 63, "nekalibrováno \xC2\xB7 stiskni BOOT");
      else { snprintf(b, sizeof(b), "%.0f mV", sig.emgEnv); u8g2.drawUTF8(0, 63, b); textR(127, 63, "SV9: surový"); }
      return;
    }
    if (view == 1) {
      uint32_t end = rEmg.w;
      if (cal) { lo = cfg.emgRest * 0.6f; hi = cfg.emgMax * 1.25f; }
      drawTrace(rEmg, end, FS_HZ * 4, 0, 13, 128, 46, lo, hi, 30, !cal);
      if (cal) drawDashedH(0, 127, traceY(cfg.emgRest + (cfg.emgMax - cfg.emgRest) * 0.5f, 13, 46, lo, hi), 3, 3);
      drawProgressDots(64, 63, 3, view);
      return;
    }
    u8g2.setFont(FONT_SMALL);
    static const char *const L[] = {
      "Svaly při stahu vysílají", "elektrické impulzy (EMG).", "Usměrnění + vyhlazení dá",
      "obálku = sílu stahu. Ovládej", "s ní hru Průlet!"};
    for (int i = 0; i < 5; i++) u8g2.drawUTF8(1, 21 + i * 10, L[i]);
  }
};
static EmgApp emgInst;
App &A_EMG = emgInst;
