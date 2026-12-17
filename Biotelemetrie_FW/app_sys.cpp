// =====================================================================
//  app_sys.cpp – WiFi telemetrie (QR kódy), Nastavení, O desce
// =====================================================================
#include "apps.h"
#include "qrcode.h"

// ================================================================= QR kód (ESP-IDF komponenta qrcode)
static uint8_t qrSize = 0;
static uint8_t qrBits[45 * 45 / 8 + 1];
static void qrCapture(esp_qrcode_handle_t q) {
  qrSize = esp_qrcode_get_size(q);
  if (qrSize > 45) { qrSize = 0; return; }
  memset(qrBits, 0, sizeof(qrBits));
  for (int y = 0; y < qrSize; y++)
    for (int x = 0; x < qrSize; x++)
      if (esp_qrcode_get_module(q, x, y)) { int i = y * qrSize + x; qrBits[i >> 3] |= 1 << (i & 7); }
}
static bool qrMake(const char *text) {
  esp_qrcode_config_t c = ESP_QRCODE_CONFIG_DEFAULT();
  c.display_func = qrCapture;
  c.max_qrcode_version = 6;
  c.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  qrSize = 0;
  return esp_qrcode_generate(&c, text) == ESP_OK && qrSize;
}
static int qrDraw(int x, int maxPx) {
  if (!qrSize) return 0;
  int sc = max(1, maxPx / (qrSize + 4));    // tichá zóna 2 moduly kolem kódu
  int tot = (qrSize + 4) * sc;
  int y = (64 - tot) / 2;
  u8g2.drawBox(x, y, tot, tot);            // světlé pozadí
  u8g2.setDrawColor(0);
  for (int j = 0; j < qrSize; j++)
    for (int i = 0; i < qrSize; i++) {
      int k = j * qrSize + i;
      if (qrBits[k >> 3] & (1 << (k & 7))) u8g2.drawBox(x + (i + 2) * sc, y + (j + 2) * sc, sc, sc);
    }
  u8g2.setDrawColor(1);
  return tot;
}

// ================================================================= TELEMETRIE
class TeleApp : public App {
  uint8_t view = 0;
  int qrFor = -1;
public:
  const char *name() const override { return "Telemetrie"; }
  const char *desc1() const override { return "živá data přes"; }
  const char *desc2() const override { return "WiFi do mobilu"; }
  const char *category() const override { return "PŘIPOJENÍ"; }
  uint8_t icon() const override { return IC_WIFI; }
  uint32_t accent() const override { return 0x0090FF; }
  void enter() override {
    view = 0; qrFor = -1;
    ledsSetOwner(LO_MENU);
    if (!telemetryOn()) { telemetryStart(); uiToast("WiFi zapnuta"); }
    uiHint(KD " krok   " KB " vypnout WiFi");
  }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) { view = (view + 1) % 3; uiTransition(3); sfxClick(); return true; }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      if (telemetryOn()) { telemetryStop(); uiToast("WiFi vypnuta"); }
      else { telemetryStart(); uiToast("WiFi zapnuta"); qrFor = -1; }
      return true;
    }
    return false;
  }
  void draw() override {
    if (!telemetryOn()) {
      uiHeader("Telemetrie");
      u8g2.setFont(FONT_BOLD);
      textC(64, 32, "WiFi je vypnutá");
      u8g2.setFont(FONT_TINY);
      textC(64, 46, "stiskni BOOT pro zapnutí");
      return;
    }
    if (view < 2 && qrFor != view) {
      char t[80];
      // krátké texty -> malá verze QR (25x25 modulů) -> 2 px na modul + tichá zóna
      if (view == 0) snprintf(t, sizeof(t), "WIFI:S:%s;;", telemetrySsid());
      else snprintf(t, sizeof(t), "HTTP://192.168.4.1/");
      qrMake(t);
      qrFor = view;
    }
    if (view < 2) {
      int w = qrDraw(0, 64);
      int x = w + 4;
      u8g2.setFont(FONT_BOLD);
      u8g2.drawUTF8(x, 10, view == 0 ? "1. WiFi" : "2. Web");
      u8g2.setFont(FONT_TINY);
      if (view == 0) {
        u8g2.drawUTF8(x, 21, "naskenuj QR");
        u8g2.drawUTF8(x, 29, "nebo vyber síť:");
        const char *ss = telemetrySsid();
        const char *dash = strchr(ss, '-');
        char a[24];
        int n = dash ? (int)(dash - ss) : (int)strlen(ss);
        snprintf(a, sizeof(a), "%.*s", n, ss);
        u8g2.drawUTF8(x, 39, a);
        if (dash) u8g2.drawUTF8(x, 46, dash);
        u8g2.drawUTF8(x, 54, "bez hesla");
      } else {
        u8g2.drawUTF8(x, 21, "stránka se otevře");
        u8g2.drawUTF8(x, 29, "sama, jinak zadej");
        u8g2.drawUTF8(x, 39, "192.168.4.1");
      }
      hintText(x, 63, KD " další");
      return;
    }
    uiHeader("Telemetrie");
    char b[40];
    u8g2.setFont(FONT_SMALL);
    snprintf(b, sizeof(b), "%s", telemetrySsid());
    u8g2.drawUTF8(0, 22, b);
    u8g2.drawUTF8(0, 32, "http://192.168.4.1");
    snprintf(b, sizeof(b), "připojeno: %u", telemetryClients());
    u8g2.drawUTF8(0, 42, b);
    snprintf(b, sizeof(b), "odesláno: %lu kB", (unsigned long)(telemetryBytes() / 1024));
    u8g2.drawUTF8(0, 52, b);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 62, "25x/s: PPG EKG EMG IMU dotyk");
    // animace vysílání
    int lv = (millis() / 250) % 4;
    for (int k = 0; k < 3; k++) if (lv > k) u8g2.drawCircle(112, 40, 5 + k * 5, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    u8g2.drawDisc(112, 40, 2);
  }
};
static TeleApp teleInst;
App &A_TELE = teleInst;

// ================================================================= NASTAVENÍ
class SettingsApp : public App {
  int sel = 0;
  float selY = 0, scroll = 0;
  bool confirmReset = false;
  static const int N = 15;
  const char *label(int i) {
    static const char *const L[N] = {"Jas LED", "Kontrast displeje", "Zvuky", "Vibrace", "Pípání tepu", "Citlivost dotyku",
                                     "Kalibrovat dotyk", "LED v menu", "Spořič displeje", "Sériový plotter",
                                     "Vynulovat MPU6050", "IMU horizontální", "IMU vertikální", "LED na desce",
                                     "Obnovit výchozí"};
    return L[i];
  }
  void value(int i, char *b, size_t n) {
    static const uint8_t CON[5] = {40, 90, 140, 200, 255};
    switch (i) {
      case 0: snprintf(b, n, "%u %%", cfg.ledBright); break;
      case 1: { int k = 0; for (int j = 0; j < 5; j++) if (cfg.contrast >= CON[j]) k = j; snprintf(b, n, "%d/5", k + 1); } break;
      case 2: snprintf(b, n, cfg.sound ? "zap" : "vyp"); break;
      case 3: snprintf(b, n, cfg.haptic ? "zap" : "vyp"); break;
      case 4: snprintf(b, n, cfg.beatBeep ? "zap" : "vyp"); break;
      case 5: snprintf(b, n, cfg.touchSens == 0 ? "nízká" : cfg.touchSens == 1 ? "střední" : "vysoká"); break;
      case 6: snprintf(b, n, "%.0f", touch.baseline); break;
      case 7: snprintf(b, n, cfg.menuLed == 0 ? "barva" : cfg.menuLed == 1 ? "show" : "vyp"); break;
      case 8: if (cfg.saverMin) snprintf(b, n, "%u min", cfg.saverMin); else snprintf(b, n, "vyp"); break;
      case 9: snprintf(b, n, cfg.serialPlot ? "zap" : "vyp"); break;
      case 10: snprintf(b, n, imu.present ? "" : "chybí"); break;
      case 11: snprintf(b, n, (cfg.tiltInvert & 2) ? "invert" : "normal"); break;    // vlevo-vpravo (roll)
      case 12: snprintf(b, n, (cfg.tiltInvert & 4) ? "invert" : "normal"); break;    // nahoru-dolů (pitch)
      case 13: snprintf(b, n, "%u", cfg.ledCount); break;
      case 14: snprintf(b, n, confirmReset ? "znovu!" : ""); break;
    }
  }
  void change(int i) {
    static const uint8_t LV[5] = {15, 30, 45, 70, 100};
    static const uint8_t CON[5] = {40, 90, 140, 200, 255};
    static const uint8_t SV[4] = {0, 1, 3, 10};
    switch (i) {
      case 0: { int k = 0; while (k < 5 && LV[k] <= cfg.ledBright) k++; cfg.ledBright = LV[k % 5]; } break;
      case 1: { int k = 0; while (k < 5 && CON[k] <= cfg.contrast) k++; cfg.contrast = CON[k % 5]; u8g2.setContrast(cfg.contrast); } break;
      case 2: cfg.sound = !cfg.sound; break;
      case 3: cfg.haptic = !cfg.haptic; if (cfg.haptic) vibrate(60); break;
      case 4: cfg.beatBeep = !cfg.beatBeep; break;
      case 5: cfg.touchSens = (cfg.touchSens + 1) % 3; touchApplySensitivity(); break;
      case 6: touchRecalibrate(); uiToast("Nedotýkej se senzoru"); break;
      case 7: cfg.menuLed = (cfg.menuLed + 1) % 3; break;
      case 8: { int k = 0; while (k < 4 && SV[k] <= cfg.saverMin) k++; cfg.saverMin = SV[k % 4]; } break;
      case 9: cfg.serialPlot = !cfg.serialPlot; break;
      case 10: if (imu.present) { imuZero(); uiToast("Polož desku rovně...", 1600); } else uiToast("MPU6050 nenalezen"); break;
      case 11:
        cfg.tiltInvert = (cfg.tiltInvert & 6) ^ 2;
        uiToast((cfg.tiltInvert & 2) ? "IMU horizontální: invert" : "IMU horizontální: normal", 1400);
        break;
      case 12:
        cfg.tiltInvert = (cfg.tiltInvert & 6) ^ 4;
        uiToast((cfg.tiltInvert & 4) ? "IMU vertikální: invert" : "IMU vertikální: normal", 1400);
        break;
      case 13:
        cfg.ledCount = cfg.ledCount == 1 ? LED_COUNT : 1;
        uiToast(cfg.ledCount == 1 ? "LED na desce: 1 (starší deska)" : "LED na desce: 5", 1600);
        break;
      case 14: {
        if (!confirmReset) { confirmReset = true; return; }
        uint8_t ledN = cfg.ledCount;   // počet LED je vlastnost desky, výchozí nastavení ho nemění
        settingsDefaults(); cfg.ledCount = ledN;
        settingsSave(); u8g2.setContrast(cfg.contrast); touchApplySensitivity();
        uiToast("Výchozí nastavení");
        confirmReset = false;
        return;
      }
    }
    confirmReset = false;
    settingsSaveLater();
    sfxClick();
  }
public:
  const char *name() const override { return "Nastavení"; }
  const char *desc1() const override { return "jas, zvuk,"; }
  const char *desc2() const override { return "dotyk, spořič"; }
  const char *category() const override { return "SYSTÉM"; }
  uint8_t icon() const override { return IC_SETTINGS; }
  uint32_t accent() const override { return 0xC0C0C0; }
  void enter() override { sel = 0; selY = 0; scroll = 0; confirmReset = false; ledsSetOwner(LO_MENU); uiHint(KD " další   " KO "/" KB " změnit"); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) { sel = (sel + 1) % N; confirmReset = false; sfxClick(); return true; }
    if (e.key == K_ACT && e.type == EV_LONG) { sel = (sel + N - 1) % N; sfxClick(); return true; }
    if ((e.key == K_OK && e.type == EV_PRESS) || (e.key == K_ACT && e.type == EV_SHORT)) { change(sel); return true; }
    return false;
  }
  void update() override {
    float target = sel * 13.0f;
    if (fabsf(target - selY) > 13 * 3) selY = target;   // přeskok z konce na začátek
    selY = approach(selY, target, 0.05f);
    float sc = clampf(sel * 13.0f - 13, 0, (N - 4) * 13.0f);
    scroll = approach(scroll, sc, 0.07f);
  }
  void draw() override {
    uiHeader("Nastavení");
    pushClip(0, 11, 124, 64);
    int y0 = 12 - lroundf(scroll);
    int hy = y0 + lroundf(selY);
    u8g2.drawRBox(0, hy, 123, 13, 3);
    for (int i = 0; i < N; i++) {
      int y = y0 + i * 13;
      if (y < -13 || y > 64) continue;
      bool s = i == sel;
      bool inBox = (y + 6 >= hy && y + 6 < hy + 13);
      u8g2.setDrawColor(inBox ? 0 : 1);
      u8g2.setFont(s ? FONT_BOLD : FONT_SMALL);
      u8g2.drawUTF8(4, y + 10, label(i));
      char b[16];
      value(i, b, sizeof(b));
      u8g2.setFont(FONT_SMALL);
      textR(119, y + 10, b);
      u8g2.setDrawColor(1);
    }
    popClip();
    int th = 52 * 4 / N;
    u8g2.drawBox(126, 12 + lroundf(scroll / ((N - 4) * 13.0f) * (52 - th)), 2, th);
  }
};
static SettingsApp settingsInst;
App &A_SETTINGS = settingsInst;

// ================================================================= O DESCE
class AboutApp : public App {
  uint8_t page = 0;
public:
  const char *name() const override { return "O desce"; }
  const char *desc1() const override { return "piny, jumpery"; }
  const char *desc2() const override { return "verze FW"; }
  const char *category() const override { return "SYSTÉM"; }
  uint8_t icon() const override { return IC_INFO; }
  uint32_t accent() const override { return 0x8080FF; }
  void enter() override { page = 0; ledsSetOwner(LO_MENU); uiHint(KD " další strana"); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) { page = (page + 1) % 4; uiTransition(3); sfxClick(); return true; }
    return false;
  }
  void draw() override {
    static const char *const T[4] = {"O desce", "Piny ESP32", "Jumpery", "Konektory"};
    char b[48];
    snprintf(b, sizeof(b), "%u/4", page + 1);
    uiHeader(T[page], b);
    u8g2.setFont(FONT_TINY);
    if (page == 0) {
      float ph = fmodf(millis() / 1000.0f, 0.9f) / 0.9f;
      drawHeart(16, 30, 0.55f + 0.08f * (expf(-ph * 16) + 0.6f * expf(-fabsf(ph - 0.25f) * 20)));
      u8g2.setFont(FONT_BOLD);
      u8g2.drawUTF8(34, 24, "Biotelemetrie");
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "firmware %s  (%s)", FW_VERSION, FW_DATE);
      u8g2.drawUTF8(34, 32, b);
      uint32_t s = millis() / 1000;
      snprintf(b, sizeof(b), "ESP32 %u MHz \xC2\xB7 běží %lu:%02lu", getCpuFrequencyMhz(), (unsigned long)(s / 60), (unsigned long)(s % 60));
      u8g2.drawUTF8(0, 46, b);
      snprintf(b, sizeof(b), "volná RAM %u kB \xC2\xB7 kroků %lu", ESP.getFreeHeap() / 1024, (unsigned long)imu.steps);
      u8g2.drawUTF8(0, 54, b);
      uint64_t mac = ESP.getEfuseMac();
      snprintf(b, sizeof(b), "MAC %02X:%02X:%02X:%02X:%02X:%02X", (uint8_t)mac, (uint8_t)(mac >> 8), (uint8_t)(mac >> 16),
               (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
      u8g2.drawUTF8(0, 62, b);
    } else if (page == 1) {
      static const char *const P[16] = {
        "IO39 PPG", "IO36 EKG/EMG", "IO35 komparátor", "IO34 ADC / INT", "IO33 vstup", "IO32 volný", "IO27 5x LED", "IO26 gen./PWM",
        "IO25 DAC práh", "IO21 SDA", "IO22 SCL", "IO16/17 BTN", "IO15 LED R", "IO14 LED IR", "IO13 piezo", "IO4 dotyk"};
      for (int i = 0; i < 16; i++) u8g2.drawUTF8((i / 8) * 64, 18 + (i % 8) * 6, P[i]);
    } else if (page == 2) {
      static const char *const J[8] = {
        "SV2   EKG (7-12) / EMG (1-6)", "SV9   IO36: surový / obálka", "SV10  komparátor: PPG / EKG",
        "HP1,HP2  horní propust PPG", "A1,A2  zesílení PPG", "DP    dolní propust PPG", "SJ1   referenční elektroda", "výpočet: Tep > Zesilovač"};
      for (int i = 0; i < 8; i++) u8g2.drawUTF8(0, 18 + i * 6, J[i]);
    } else {
      static const char *const K[7] = {
        "SV11 analog: 3V3 GND IO33 IO34", "SV12 I2C: SDA SCL GND 3V3", "  -> MPU6050 (GY-521), INT=IO34",
        "SV13 SPI, IO12, IO32, DAC IO26", "SV7  OLED SH1106 (I2C 0x3C)", "X1   jack 3,5 mm elektrody", "BOOT  akce v aplikacích"};
      for (int i = 0; i < 7; i++) u8g2.drawUTF8(0, 18 + i * 7, K[i]);
    }
  }
};
static AboutApp aboutInst;
App &A_ABOUT = aboutInst;
