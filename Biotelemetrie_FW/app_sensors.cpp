// =====================================================================
//  app_sensors.cpp – Pohyb (MPU6050), Dotyk, Osciloskop (+ Logika)
// =====================================================================
#include "apps.h"

class ViewApp2 : public App {
protected:
  uint8_t view = 0;
  virtual uint8_t views() const = 0;
  void nextView() { view = (view + 1) % views(); uiTransition(3); sfxClick(); }
};

// ================================================================= POHYB
class MotionApp : public ViewApp2 {
  uint8_t views() const override { return 6; }
  bool wasLevel = false;
  uint32_t fallSeen = 0, alarmMs = 0;
  float bx = 0, by = 0;
  uint8_t wiz = 0;           // průvodce orientací modulu: 1 = rovně, 2 = nakloň doprava
  float wizM1[3];
public:
  const char *name() const override { return "Pohyb"; }
  const char *desc1() const override { return "akcelerometr"; }
  const char *desc2() const override { return "a gyroskop"; }
  const char *category() const override { return "SENZORY"; }
  uint8_t icon() const override { return IC_IMU; }
  uint32_t accent() const override { return 0x00FF60; }
  void enter() override {
    view = 0;
    ledsSetOwner(LO_APP);
    fallSeen = imu.fallEvents;
    alarmMs = 0;
    if (!imu.present) imuBegin();
    wiz = 0;
    uiHint(KD " pohled   " KB " nulovat   " KB " dlouze: orientace");
  }
  bool onEvent(const Event &e) override {
    if (wiz) {
      if (e.key == K_UP && e.type == EV_PRESS) { wiz = 0; uiToast("Zrušeno"); return true; }
      if ((e.key == K_ACT && e.type == EV_SHORT) || (e.key == K_OK && e.type == EV_PRESS)) {
        if (wiz == 1) { memcpy(wizM1, imu.amLp, sizeof(wizM1)); wiz = 2; sfxClick(); }
        else if (imuSetOrientation(wizM1, imu.amLp)) { wiz = 0; uiToast("Orientace uložena"); sfxSuccess(); }
        else { uiToast("Nakloň víc (~30°)"); sfxError(); }
      }
      return true;
    }
    if (e.key == K_ACT && e.type == EV_LONG && imu.present) { wiz = 1; sfxOk(); return true; }
    if (alarmMs && (e.type == EV_PRESS) && e.key != K_UP) { alarmMs = 0; ledsClear(); uiToast("V pořádku"); return true; }
    if (e.key == K_DOWN && e.type == EV_PRESS) { nextView(); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      if (!imu.present) { if (imuBegin()) { uiToast("MPU6050 nalezen"); sfxSuccess(); } else { uiToast("Nenalezen"); sfxError(); } return true; }
      if (view == 4) { imuResetSteps(); uiToast("Kroky vynulovány"); }
      else if (view == 5) { imu.peakG = 0; imu.freeFalls = 0; imu.fallEvents = 0; fallSeen = 0; uiToast("Vynulováno"); }
      else if (view == 1) { imu.yaw = 0; uiToast("Natočení vynulováno"); }
      else { imuZero(); uiToast("Polož desku rovně...", 1600); }
      return true;
    }
    return false;
  }
  void update() override {
    if (!imu.present) { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = 0; return; }
    if (view == 5 && imu.fallEvents != fallSeen) {
      fallSeen = imu.fallEvents;
      alarmMs = millis();
      vibratePattern(4, 250, 150);
      sfxError();
    }
    if (alarmMs) {
      bool ph = (millis() / 120) % 2;
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = (i < 2) == ph ? 0xFF0000 : (i > 2 ? 0x0030FF : 0);
      if ((millis() - alarmMs) % 900 < 30) tonePlay(2600, 120, 80);
      return;
    }
    // LED: kulička vodováhy podle náklonu doleva/doprava – jde na nižší stranu jako ve hrách
    Tilt t = imuTilt();
    float pos = clampf(2 + t.x / 10.0f, 0, 4);
    bool level = fabsf(t.x) < 1.0f && fabsf(t.y) < 1.0f;
    for (int i = 0; i < LED_COUNT; i++) {
      float k = clampf(1 - fabsf(i - pos), 0, 1);
      ledBase[i] = rgbScale(level ? 0x00FF20 : 0xFFA000, k * 0.8f);
    }
    if (level && !wasLevel && view == 0) { hapticTick(); tonePlay(2400, 25, 25); }
    wasLevel = level;
  }

  void drawMissing() {
    u8g2.setFont(FONT_BOLD);
    textC(64, 24, "MPU6050 nenalezen");
    u8g2.setFont(FONT_TINY);
    textC(64, 35, "zasuň modul GY-521 do konektoru");
    textC(64, 43, "I2C (SV12), INT dosedne na IO34");
    // náčrt modulu: 8 pinů
    int x0 = 36;
    u8g2.drawRFrame(x0, 47, 56, 10, 2);
    for (int i = 0; i < 8; i++) u8g2.drawBox(x0 + 4 + i * 7, 57, 2, 3);
    u8g2.drawUTF8(x0 + 2, 54, "VCC..SDA");
    u8g2.drawUTF8(x0 + 40, 54, "INT");
    textC(64, 64, "BOOT = hledat znovu");
  }

  void drawLevel() {
    const int CX = 30, CY = 38, R = 23;
    u8g2.drawCircle(CX, CY, R);
    u8g2.drawCircle(CX, CY, 5);
    drawDottedH(CX - R, CX + R, CY);
    for (int y = CY - R; y <= CY + R; y += 2) u8g2.drawPixel(CX, y);
    // kulička se kutálí na NIŽŠÍ stranu – stejně jako ve hrách (společná orientace imuTilt)
    Tilt t = imuTilt();
    float tx = clampf(t.x / 20.0f, -1, 1) * (R - 6), ty = clampf(t.y / 20.0f, -1, 1) * (R - 6);
    float d = sqrtf(tx * tx + ty * ty);
    if (d > R - 6) { tx *= (R - 6) / d; ty *= (R - 6) / d; }
    bx = approach(bx, tx, 0.08f);
    by = approach(by, ty, 0.08f);
    u8g2.drawDisc(CX + lroundf(bx), CY + lroundf(by), 4);
    // popisek slovy, který okraj je níž – podle něj jde ověřit Nastavení -> IMU horizontální / IMU vertikální
    char b[16];
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(62, 20, fabsf(t.x) < 1.0f ? "vlevo-vpravo rovně" : t.x > 0 ? "pravý okraj níž" : "levý okraj níž");
    u8g2.drawUTF8(62, 39, fabsf(t.y) < 1.0f ? "nahoru-dolů rovně" : t.y > 0 ? "spodní okraj níž" : "horní okraj níž");
    u8g2.setFont(FONT_BOLD);
    snprintf(b, sizeof(b), "%.1f°", fabsf(t.x));
    u8g2.drawUTF8(62, 30, b);
    snprintf(b, sizeof(b), "%.1f°", fabsf(t.y));
    u8g2.drawUTF8(62, 49, b);
    bool level = fabsf(t.x) < 1.0f && fabsf(t.y) < 1.0f;
    if (level) chip(62, 54, "ROVNĚ", true);
    if (imu.calib) chip(62, 54, "nuluji...", false);
  }

  void drawCube3d() {
    // kostka se naklání jako deska (pohled shora): nižší okraj se vzdaluje, tečka přední stěny
    // jde na nižší stranu – stejný směr jako kulička. drawCube kreslí s osou y dolů, proto -t.y.
    Tilt t = imuTilt();
    drawCube(40, 38, 15, -t.y * DEG_TO_RAD, t.x * DEG_TO_RAD, imu.yaw * DEG_TO_RAD);
    char b[20];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "X %+4.0f°", imu.pitch); u8g2.drawUTF8(84, 24, b);
    snprintf(b, sizeof(b), "Y %+4.0f°", imu.roll); u8g2.drawUTF8(84, 34, b);
    snprintf(b, sizeof(b), "Z %+4.0f°", imu.yaw); u8g2.drawUTF8(84, 44, b);
    u8g2.drawUTF8(84, 58, "BOOT: Z=0");
  }

  void drawGraphs() {
    const int16_t *H[3] = {imu.hx, imu.hy, imu.hz};
    static const char *const N[3] = {"X", "Y", "Z"};
    float v[3] = {imu.ax, imu.ay, imu.az};
    for (int a = 0; a < 3; a++) {
      int y0 = 12 + a * 17, h = 16;
      drawDottedH(10, 98, y0 + h / 2);      // průběh končí před číslem vpravo, nepřekrývají se
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(0, y0 + 10, N[a]);
      // průběh kolem průměru okna (osa Z má trvale ~1 g gravitace a jinak by se lepila k okraji pásu);
      // absolutní hodnota je číslo vpravo
      float mean = 0;
      for (int x = 0; x < 89; x++) mean += H[a][(imu.hw - 178 + x * 2) & (IMU_HIST - 1)];
      mean /= 89;
      int prev = -1;
      for (int x = 0; x < 89; x++) {
        int16_t s = H[a][(imu.hw - 178 + x * 2) & (IMU_HIST - 1)];
        int y = y0 + h / 2 - (int)clampf((s - mean) / 1000.0f * 10, -h / 2 + 1, h / 2 - 1);
        if (prev >= 0) u8g2.drawLine(9 + x, prev, 10 + x, y);
        prev = y;
      }
      char b[10];
      snprintf(b, sizeof(b), "%+.2f", v[a]);
      textR(127, y0 + 10, b);
    }
  }

  void drawValues() {
    char b[32];
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 18, "zrychlení [g]");
    snprintf(b, sizeof(b), "%+.2f %+.2f %+.2f", imu.ax, imu.ay, imu.az); u8g2.drawUTF8(0, 26, b);
    u8g2.drawUTF8(0, 35, "úhlová rychlost [°/s]");
    snprintf(b, sizeof(b), "%+.0f %+.0f %+.0f", imu.gx, imu.gy, imu.gz); u8g2.drawUTF8(0, 43, b);
    snprintf(b, sizeof(b), "|a| %.2f g   T %.1f °C", imu.amag, imu.temp); u8g2.drawUTF8(0, 52, b);
    snprintf(b, sizeof(b), "INT IO34: %.0f Hz  ID 0x%02X", imu.intRate, imu.whoami); u8g2.drawUTF8(0, 61, b);
  }

  void drawSteps() {
    char b[12];
    snprintf(b, sizeof(b), "%lu", (unsigned long)imu.steps);
    u8g2.setFont(FONT_NUM24);
    textC(44, 44, b);
    u8g2.setFont(FONT_TINY);
    textC(44, 54, "kroků");
    snprintf(b, sizeof(b), "%.0f /min", imu.cadence);
    textC(44, 62, b);
    // panáček – kráčí, když přicházejí kroky
    bool walking = millis() - imu.lastStepMs < 1500;
    float ph = walking ? (millis() / 1000.0f) * 2 * PI * max(1.0f, imu.cadence / 60.0f) / 2 : 0;
    int hx = 104, hy = 22;
    u8g2.drawCircle(hx, hy, 3);
    u8g2.drawLine(hx, hy + 3, hx, hy + 16);
    int l = lroundf(6 * sinf(ph));
    u8g2.drawLine(hx, hy + 16, hx + l, hy + 27);
    u8g2.drawLine(hx, hy + 16, hx - l, hy + 27);
    u8g2.drawLine(hx, hy + 7, hx - l, hy + 13);
    u8g2.drawLine(hx, hy + 7, hx + l, hy + 13);
    drawDottedH(88, 122, hy + 28);
  }

  void drawFall() {
    if (alarmMs) {
      bool inv = (millis() / 250) % 2;
      if (inv) { u8g2.drawBox(0, 11, 128, 53); u8g2.setDrawColor(0); }
      u8g2.setFont(FONT_BIG);
      textC(64, 34, "PÁD!");
      u8g2.setFont(FONT_SMALL);
      textC(64, 48, "detekován náraz");
      u8g2.setFont(FONT_TINY);
      textC(64, 60, "dotkni se = jsem OK");
      u8g2.setDrawColor(1);
      return;
    }
    // |a| v čase s prahy 0,45 g (volný pád) a 2,2 g (náraz)
    const int GX = 0, GY = 13, GW = 84, GH = 42;
    auto yOf = [&](float g) { return GY + GH - 1 - (int)clampf(g / 3.0f * (GH - 1), 0, GH - 1); };
    drawDashedH(GX, GX + GW - 1, yOf(0.45f), 1, 2);
    drawDashedH(GX, GX + GW - 1, yOf(2.2f), 3, 2);
    int prev = -1;
    for (int x = 0; x < GW; x++) {
      int16_t s = imu.hm[(imu.hw - GW * 2 + x * 2) & (IMU_HIST - 1)];
      int y = yOf(s / 1000.0f);
      if (prev >= 0) u8g2.drawLine(GX + x - 1, prev, GX + x, y);
      prev = y;
    }
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(GX + 1, yOf(2.2f) - 2, "náraz");
    u8g2.drawUTF8(GX + 1, yOf(0.45f) + 7, "pád");
    char b[20];
    float sh = wave01(1.2f);
    int sx = 106, sy = 30;   // štít "hlídám"
    u8g2.drawRFrame(sx - 8 - lroundf(sh), sy - 9 - lroundf(sh), 16 + 2 * lroundf(sh), 18 + 2 * lroundf(sh), 4);
    drawCheck(sx - 3, sy - 3);
    textC(106, 50, "hlídám");
    snprintf(b, sizeof(b), "pády %lu", (unsigned long)imu.fallEvents); u8g2.drawUTF8(88, 58, b);
    snprintf(b, sizeof(b), "max %.1f g", imu.peakG); u8g2.drawUTF8(0, 63, b);
    textR(84, 63, "pusť do dlaně!");
  }

  void drawWizard() {
    u8g2.setFont(FONT_BOLD);
    u8g2.drawUTF8(0, 22, wiz == 1 ? "1/2 Polož rovně" : "2/2 Nakloň doprava");
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 32, wiz == 1 ? "deska leží na stole," : "pravý okraj dolů ~30°,");
    u8g2.drawUTF8(0, 40, "pak stiskni BOOT");
    u8g2.drawUTF8(0, 50, "osy modulu [g]:");
    char b[32];
    snprintf(b, sizeof(b), "%+.2f %+.2f %+.2f", imu.amLp[0], imu.amLp[1], imu.amLp[2]);
    u8g2.drawUTF8(0, 58, b);
    // náčrt desky (při kroku 2 nakloněná)
    float a = wiz == 1 ? 0 : (0.5f * wave01(2.0f) + 0.2f);
    int cx = 100, cy = 40;
    float c = cosf(a), sn = sinf(a);
    int x0 = cx + lroundf(-20 * c), y0 = cy + lroundf(-20 * sn), x1 = cx + lroundf(20 * c), y1 = cy + lroundf(20 * sn);
    drawThickLine(x0, y0, x1, y1);
    drawThickLine(x0, y0 - 1, x1, y1 - 1);
    drawDottedH(76, 124, 50);
    if (wiz == 2) u8g2.drawTriangle(x1 + 2, y1 + 6, x1 + 7, y1 + 1, x1 - 1, y1 + 1);
  }

  void draw() override {
    static const char *const VN[] = {"Vodováha", "3D orientace", "Zrychlení", "Hodnoty", "Krokoměr", "Detekce pádu"};
    uiHeader(wiz ? "Orientace modulu" : VN[view]);
    if (!imu.present) { drawMissing(); return; }
    if (wiz) { drawWizard(); return; }
    switch (view) {
      case 0: drawLevel(); break;
      case 1: drawCube3d(); break;
      case 2: drawGraphs(); break;
      case 3: drawValues(); break;
      case 4: drawSteps(); break;
      case 5: drawFall(); break;
    }
  }
};
static MotionApp motionInst;
App &A_MOTION = motionInst;

// ================================================================= DOTYK
class TouchApp : public ViewApp2 {
  uint8_t views() const override { return 2; }
  float lo = 0, hi = 0;
  bool last = false;
  uint32_t pressT = 0;
public:
  const char *name() const override { return "Dotyk"; }
  const char *desc1() const override { return "kapacitní"; }
  const char *desc2() const override { return "senzor prstu"; }
  const char *category() const override { return "SENZORY"; }
  uint8_t icon() const override { return IC_TOUCH; }
  uint32_t accent() const override { return 0x0060FF; }
  void enter() override { view = 0; ledsSetOwner(LO_APP); uiHint(KD " pohled   " KB " kalibrace"); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) { nextView(); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) { touchRecalibrate(); uiToast("Kalibrace - nedotýkej se"); return true; }
    if (e.key == K_OK && e.type == EV_PRESS) { pressT = millis(); return true; }
    return false;
  }
  void update() override {
    // LED ukazují "blízkost" prstu – čím blíž, tím víc jich svítí
    float s = touch.strength * LED_COUNT * 1.4f;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(touch.touched ? 0x00FFFF : 0x0040FF, clampf(s - i, 0, 1) * 0.9f);
  }
  void draw() override {
    uiHeader(view == 0 ? "Dotyk" : "Dotyk - průběh", touch.touched ? "DOTYK" : nullptr);
    char b[24];
    if (view == 0) {
      snprintf(b, sizeof(b), "%u", touch.raw);
      u8g2.setFont(FONT_NUM24);
      u8g2.drawStr(0, 40, b);
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(0, 48, "touchRead(IO4)");
      // stupnice: hodnota, mez dotyku, mez uvolnění, klid
      const int X = 0, Y = 52, W = 128;
      float mx = touch.baseline * 1.08f, mn = touch.baseline * 0.35f;
      auto px = [&](float v) { return X + (int)clampf((v - mn) / (mx - mn) * (W - 1), 0, W - 1); };
      u8g2.drawFrame(X, Y, W, 7);
      int xv = px(touch.raw);
      u8g2.drawBox(X, Y, xv - X + 1, 7);
      u8g2.drawVLine(px(touch.thrOn), Y - 3, 3);
      u8g2.drawVLine(px(touch.thrOff), Y - 2, 2);
      u8g2.drawVLine(px(touch.baseline), Y - 3, 3);
      // dotyková animace vpravo
      int cx = 100, cy = 30;
      float r = 6 + touch.strength * 10;
      if (touch.touched) {
        u8g2.drawDisc(cx, cy, 6);
        int rr = ((millis() - pressT) / 25) % 20;
        u8g2.drawCircle(cx, cy, 8 + rr / 2);
      } else u8g2.drawCircle(cx, cy, lroundf(r));
      snprintf(b, sizeof(b), "klid %.0f  mez %u", touch.baseline, touch.thrOn);
      u8g2.setFont(FONT_TINY);
      textR(127, 48, b);
      return;
    }
    uint32_t end = rTouch.w;
    lo = touch.baseline * 0.4f; hi = touch.baseline * 1.06f;
    drawTrace(rTouch, end, 200, 0, 13, 128, 44, lo, hi, 10, false);
    drawDashedH(0, 127, traceY(touch.thrOn, 13, 44, lo, hi), 3, 2);
    drawDottedH(0, 127, traceY(touch.baseline, 13, 44, lo, hi));
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "mez %u (citlivost %s)", touch.thrOn, cfg.touchSens == 0 ? "nízká" : cfg.touchSens == 1 ? "střední" : "vysoká");
    u8g2.drawUTF8(0, 63, b);
  }
};
static TouchApp touchInst;
App &A_TOUCH = touchInst;

// ================================================================= OSCILOSKOP (+ LOGIKA)
// Pohledy (BTN2): osciloskop IO33 -> osciloskop IO34 -> logika IO33. Generátor (průběhy i PWM) jen na IO26.
// Časová základna (dotyk): 0,5 s a 0,1 s na dílek z průběžného vzorkování 250 Hz (běží jako zapisovač),
// 20 / 5 / 1 ms na dílek z rychlého záznamu (scopeCapture) se spouštěním na náběžné hraně.
static const char *const TB_NAME[] = {"0,5 s/d", "0,1 s/d", "20 ms/d", "5 ms/d", "1 ms/d"};
static const uint32_t TB_US[] = {500000, 100000, 20000, 5000, 1000};   // délka dílku [µs]
static const uint8_t TB_N = 5, TB_FAST = 2;   // od TB_FAST rychlý záznam
static const int DIVS = 4;                    // dílků přes šířku displeje

class ScopeApp : public App {
  enum : uint8_t { V_IO33 = 0, V_IO34, V_LOGIC, V_N };
  uint8_t view = V_IO33, tb = 0, gen = 0, pwmIdx = 0;
  bool hold = false, autoY = false, intReleased = false;
  float lo = 0, hi = 3300;
  int16_t disp[512];            // zobrazený úsek (při STOP zůstává)
  int dispN = 0;
  float dispUs = 4000;          // perioda vzorků v disp [µs]
  float freq = 0;               // naměřená frekvence [Hz], 0 = nelze
  uint32_t lastSeq = 0;
  ScopeCap cap;
  static constexpr uint16_t GEN[6] = {0, 1, 5, 10, 100, 1000};

  uint8_t pin() const { return view == V_IO34 ? PIN_IN_B : PIN_IN_A; }
  bool fast() const { return tb >= TB_FAST; }
  void releaseInt(bool r) { if (r != intReleased) { imuReleaseIntPin(r); intReleased = r; } }
  // přepnutí vstupu / časové základny; pořadí hlídá, aby IO34 nečetly ADC a MPU zároveň
  void apply() {
    uint8_t ap = view == V_LOGIC ? 0 : pin();
    if (view != V_LOGIC) signalsSetDigital(false);
    if (view == V_IO34) releaseInt(true);
    scopeCapture(ap && fast() ? ap : 0, ap && fast() ? TB_US[tb] * DIVS / 128 : 0);
    signalsSetAnalogPin(ap);
    if (view != V_IO34) releaseInt(false);
    if (view == V_LOGIC) signalsSetDigital(true);
    hold = false; lastSeq = 0; dispN = 0; freq = 0;
  }
  void hint() {
    if (view == V_LOGIC) uiHint(KD " pohled   " KB " PWM na IO26   " KO " vynulovat");
    else uiHint(KD " pohled   " KO " čas   " KO " dlouze stop   " KB " generátor");
  }
  // frekvence z náběžných hran (hystereze 10 % rozkmitu); jen u pravidelného signálu –
  // šum na nezapojeném vstupu má periody mezi hranami nahodilé, tam se frekvence neukáže
  static float measureFreq(const int16_t *v, int n, float periodUs) {
    int mn = 32767, mx = -32768;
    for (int i = 0; i < n; i++) { mn = min(mn, (int)v[i]); mx = max(mx, (int)v[i]); }
    if (mx - mn < 60) return 0;
    int mid = (mn + mx) / 2, hy = (mx - mn) / 10;
    bool armed = false;
    int pos[64], cnt = 0;
    for (int i = 0; i < n && cnt < 64; i++) {
      if (v[i] < mid - hy) armed = true;
      else if (armed && v[i] >= mid + hy) { armed = false; pos[cnt++] = i; }
    }
    if (cnt < 2) return 0;
    float mean = (pos[cnt - 1] - pos[0]) / (float)(cnt - 1);
    for (int i = 1; i < cnt; i++) if (fabsf((pos[i] - pos[i - 1]) - mean) > 0.2f * mean + 1) return 0;
    return 1e6f / (mean * periodUs);
  }
  // z rychlého záznamu vybrat úsek na šířku displeje, začátek podle náběžné hrany
  void takeCapture() {
    const int16_t *v = cap.mv;
    float P = cap.periodUs > 1 ? cap.periodUs : 1;
    int win = min(SCOPE_N, max(8, (int)lroundf(TB_US[tb] * DIVS / P)));
    int pre = win / 8, start = 0;
    int mn = 32767, mx = -32768;
    for (int i = 0; i < SCOPE_N; i++) { mn = min(mn, (int)v[i]); mx = max(mx, (int)v[i]); }
    if (mx - mn >= 60) {
      int mid = (mn + mx) / 2, hy = (mx - mn) / 10;
      bool armed = false;
      for (int i = 1; i <= SCOPE_N - win + pre; i++) {
        if (v[i] < mid - hy) armed = true;
        else if (armed && v[i] >= mid && i >= pre) { start = i - pre; break; }
      }
    }
    memcpy(disp, v + start, win * sizeof(int16_t));
    dispN = win; dispUs = P;
    freq = measureFreq(v, SCOPE_N, P);
  }
  void takeRing() {
    int n = TB_US[tb] * DIVS / 4000;          // 250 Hz = 4 ms na vzorek
    uint32_t end = rAna.w;
    for (int i = 0; i < n; i++) disp[i] = rAna.at(end - n + i);
    dispN = n; dispUs = 4000;
    freq = measureFreq(disp, n, dispUs);
  }

public:
  const char *name() const override { return "Osciloskop"; }
  const char *desc1() const override { return "IO33, IO34, logika"; }
  const char *desc2() const override { return "+ generátory"; }
  const char *category() const override { return "SENZORY"; }
  uint8_t icon() const override { return IC_SCOPE; }
  uint32_t accent() const override { return 0xFFFF00; }
  void enter() override {
    view = V_IO33;
    apply();
    signalsSetDacGen(gen);
    signalsSetPwmGen(GEN[pwmIdx]);
    ledsSetOwner(LO_APP);
    hint();
  }
  void exit() override {
    scopeCapture(0, 0);
    signalsSetAnalogPin(0);
    releaseInt(false);
    signalsSetDigital(false);
  }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) {
      view = (view + 1) % V_N;
      apply();
      uiTransition(3); sfxClick(); hint();
      if (view == V_IO34 && imu.present) uiToast("IO34: INT z MPU6050 dočasně vypnut", 1600);
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) return true;      // dotyk zpracováváme (haptika), akce až po puštění
    if (view == V_LOGIC) {
      if (e.key == K_OK && e.type == EV_SHORT) { dig.edges = 0; uiToast("Čítač vynulován"); return true; }
      if (e.key == K_ACT && e.type == EV_SHORT) {
        pwmIdx = (pwmIdx + 1) % 6;
        if (GEN[pwmIdx]) gen = 0;                 // IO26: PWM vypne generátor průběhů (řeší signalsSetPwmGen)
        signalsSetPwmGen(GEN[pwmIdx]);
        char b[40];
        if (GEN[pwmIdx]) snprintf(b, sizeof(b), "IO26: PWM %u Hz", GEN[pwmIdx]); else strcpy(b, "IO26: PWM vypnuto");
        uiToast(b);
        return true;
      }
      return false;
    }
    if (e.key == K_OK && e.type == EV_SHORT) { tb = (tb + 1) % TB_N; apply(); sfxClick(); return true; }
    if (e.key == K_OK && e.type == EV_LONG) { hold = !hold; uiToast(hold ? "STOP" : "Běží"); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      gen = (gen + 1) % DACGEN_COUNT;
      if (gen) pwmIdx = 0;                        // IO26: generátor průběhů vypne PWM (řeší signalsSetDacGen)
      signalsSetDacGen(gen);
      char b[32];
      snprintf(b, sizeof(b), "IO26: %s", DACGEN_NAMES[gen]);
      uiToast(b);
      return true;
    }
    if (e.key == K_ACT && e.type == EV_LONG) { autoY = !autoY; uiToast(autoY ? "Osa Y: automaticky" : "Osa Y: 0-3,3 V"); return true; }
    return false;
  }
  void update() override {
    if (view == V_LOGIC) {
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = dig.level ? rgbScale(0xA000FF, 0.6f) : 0;
      return;
    }
    if (!hold) {
      if (fast()) { if (scopeGet(cap) && cap.seq != lastSeq) { lastSeq = cap.seq; takeCapture(); } }
      else takeRing();
    }
    float k = clampf(sig.anaMv / 3300.0f, 0, 1) * LED_COUNT;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0xFFC000, clampf(k - i, 0, 1) * 0.6f);
  }

  void drawScope() {
    char b[24];
    long sum = 0;
    int mn = 32767, mx = -32768;
    for (int i = 0; i < dispN; i++) { sum += disp[i]; mn = min(mn, (int)disp[i]); mx = max(mx, (int)disp[i]); }
    if (dispN) snprintf(b, sizeof(b), "%.2f V", sum / (float)dispN / 1000.0f); else strcpy(b, "-- V");
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    uiHeader(view == V_IO33 ? "Osc. IO33" : "Osc. IO34", b);
    const int X = 0, Y = 12, W = 128, H = 44;
    for (int gx = 0; gx <= DIVS; gx++) for (int y = Y; y < Y + H; y += 3) u8g2.drawPixel(X + gx * (W - 1) / DIVS, y);
    for (int gy = 0; gy <= 3; gy++) drawDottedH(X, X + W - 1, Y + gy * (H - 1) / 3);
    if (!dispN) {
      u8g2.setFont(FONT_TINY);
      textC(64, Y + H / 2 + 2, "měřím...");
    } else {
      // osa Y: pevně 0-3,3 V, nebo podle rozkmitu (min. 0,1 V)
      if (autoY) {
        float span = max(100, mx - mn), mid = (mx + mn) / 2.0f;
        float tlo = mid - span * 0.58f, thi = mid + span * 0.58f;
        if (hi - lo < 1 || lo > mx || hi < mn) { lo = tlo; hi = thi; }
        else { lo = approach(lo, tlo, 0.35f); hi = approach(hi, thi, 0.35f); }
      } else { lo = 0; hi = 3300; }
      auto yOf = [&](int v) { return traceY(v, Y, H, lo, hi); };
      if (dispN >= W) {                       // víc vzorků než bodů: svislice min-max na sloupec
        int pTop = -1, pBot = -1;
        for (int x = 0; x < W; x++) {
          int i0 = x * dispN / W, i1 = max(i0 + 1, (x + 1) * dispN / W);
          int a = 32767, c = -32768;
          for (int i = i0; i < i1; i++) { a = min(a, (int)disp[i]); c = max(c, (int)disp[i]); }
          int top = yOf(c), bot = yOf(a), t0 = top, b0 = bot;
          if (pTop >= 0) { if (top > pBot) top = pBot; if (bot < pTop) bot = pTop; }   // navázat na předchozí sloupec
          u8g2.drawVLine(X + x, top, bot - top + 1);
          pTop = t0; pBot = b0;
        }
      } else {                                // málo vzorků: spojnice bodů
        for (int i = 1; i < dispN; i++) {
          int x0 = X + (i - 1) * (W - 1) / (dispN - 1), x1 = X + i * (W - 1) / (dispN - 1);
          u8g2.drawLine(x0, yOf(disp[i - 1]), x1, yOf(disp[i]));
        }
      }
    }
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "Vpp %.2f", dispN ? (mx - mn) / 1000.0f : 0.0f);
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    u8g2.drawUTF8(0, 63, b);
    u8g2.drawUTF8(42, 63, TB_NAME[tb]);
    if (freq > 0) {
      if (freq >= 100) snprintf(b, sizeof(b), "%.0f Hz", freq); else snprintf(b, sizeof(b), "%.1f Hz", freq);
      for (char *c = b; *c; c++) if (*c == '.') *c = ',';
      textR(127, 63, b);
    } else if (gen) { snprintf(b, sizeof(b), "gen %s", DACGEN_NAMES[gen]); textR(127, 63, b); }
    else if (GEN[pwmIdx]) { snprintf(b, sizeof(b), "PWM %u Hz", GEN[pwmIdx]); textR(127, 63, b); }
    if (hold) chip(100, 13, "STOP", true);
  }

  void drawLogic() {
    uiHeader("Logika IO33", dig.level ? "H" : "L");
    // průběh úrovně (posledních 2 s)
    const int X = 8, Y = 14, W = 120, H = 18;
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, Y + 5, "1");
    u8g2.drawUTF8(0, Y + H, "0");
    uint32_t end = rDig.w;
    const int N = FS_HZ * 2;
    int prev = -1;
    for (int x = 0; x < W; x++) {
      uint32_t i0 = end - N + (uint32_t)x * N / W, i1 = end - N + (uint32_t)(x + 1) * N / W;
      bool any1 = false, any0 = false;
      for (uint32_t i = i0; i < i1; i++) { if (rDig.at(i)) any1 = true; else any0 = true; }
      int lv = any1 ? 1 : 0;
      if (any1 && any0) u8g2.drawVLine(X + x, Y, H);
      else u8g2.drawPixel(X + x, lv ? Y : Y + H - 1);
      if (prev >= 0 && prev != lv) u8g2.drawVLine(X + x, Y, H);
      prev = lv;
    }
    char b[32];
    u8g2.setFont(FONT_BOLD);
    if (dig.freq >= 1000) snprintf(b, sizeof(b), "%.2f kHz", dig.freq / 1000);
    else if (dig.freq > 0) snprintf(b, sizeof(b), "%.2f Hz", dig.freq);
    else strcpy(b, "-- Hz");
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    u8g2.drawUTF8(0, 46, b);
    snprintf(b, sizeof(b), "střída %d %%", (int)lroundf(dig.duty * 100));
    textR(127, 46, b);
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "hran: %lu", (unsigned long)dig.edges);
    u8g2.drawUTF8(0, 55, b);
    if (GEN[pwmIdx]) snprintf(b, sizeof(b), "PWM: %u Hz", GEN[pwmIdx]); else strcpy(b, "PWM: vyp");
    textR(127, 55, b);
    if (dig.noisy) { if ((millis() / 400) % 2) textC(64, 63, "analogový signál - zapni PWM"); }
    else textC(64, 63, "propoj IO26 -> IO33 na SV13/SV11");
  }

  void draw() override { if (view == V_LOGIC) drawLogic(); else drawScope(); }
};
constexpr uint16_t ScopeApp::GEN[6];
static ScopeApp scopeInst;
App &A_SCOPE = scopeInst;
