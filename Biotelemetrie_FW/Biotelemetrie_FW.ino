// =====================================================================
//   BIOTELEMETRIE – výuková deska pro ESP32 DevKit V1 (30 pin)
//   Firmware v2: moderní animované GUI, ukázka všech funkcí desky
//
//   Ovládání:  BTN1 (horní)  = nahoru / zpět
//              BTN2 (dolní)  = dolů / další pohled
//              dotyk senzoru = vybrat / akce (plôška kolem PPG senzoru)
//              BOOT          = akce v aplikaci (kalibrace, přepnutí…)
//
//              BOOT 10 s     = obnova dema (stáhne nejnovější verzi z GitHubu)
//
//   Knihovny: Biotelemetrie (libraries/ v repozitáři), U8g2 (olikraus),
//   Adafruit NeoPixel. Jádro ESP32 3.x.
//   Tabulku oddílů dává partitions.csv v této složce (demo až 2,5 MB, obnova
//   na 0x290000 zůstane). Arduino IDE: Partition Scheme "Huge APP" kvůli
//   kontrole velikosti; arduino-cli to bere ze sketch.yaml.
// =====================================================================
#include <Biotelemetrie.h>  // hlídač BOOT 10 s -> záchranný firmware stáhne demo
#include "core.h"
#include <driver/ledc.h>
#include "apps.h"
#include <Wire.h>

App *const APPS[] = {
  &A_PPG, &A_EKG, &A_EMG, &A_MOTION, &A_TOUCH, &A_SCOPE, &A_LOGIC,
  &A_GAMES, &A_GAME, &A_REACT, &A_LIGHTS, &A_MUSIC, &A_HAPTIC, &A_TELE, &A_SETTINGS, &A_ABOUT,
};
const uint8_t APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);

void splashRun(bool imuOk, uint16_t touchBase);
void screensDraw();
void screensUpdate();
void screensEvent(const Event &e);
bool saverCheck();

static uint32_t fpsT0 = 0, fpsN = 0;
static float fps = 0;

// ------------------------------------------------------------ ladicí konzole
#if DEBUG_CONSOLE
static int appIndexOf(App *a) { for (int i = 0; i < APP_COUNT; i++) if (APPS[i] == a) return i; return 0; }
static void injectTap(Key k, bool longPress = false) {
  inputInject(k, EV_PRESS);
  inputInject(k, longPress ? EV_LONG : EV_SHORT);
  inputInject(k, EV_RELEASE);
}
static void consoleStep() {
  static int gotoDigits = -1, gotoVal = 0;
  static bool gotoGame = false;
  static char line[192];
  static int lineLen = -1;            // '!' zahájí příkaz jako /cmd, ukončený '\n'
  while (Serial.available()) {
    char c = Serial.read();
    if (lineLen >= 0) {
      if (c == '\n' || c == '\r') {
        line[lineLen] = 0; lineLen = -1;
        telemetryCmd(line);
        Serial.printf("#cmd ok spo2K=%.3f ppgLed=%u\n", cfg.spo2K, signalsPpgLedMode());
      } else if (lineLen < (int)sizeof(line) - 1) line[lineLen++] = c;
      continue;
    }
    if (c == '!') { lineLen = 0; continue; }
    if (gotoDigits >= 0) {
      if (c >= '0' && c <= '9') {
        gotoVal = gotoVal * 10 + (c - '0');
        if (++gotoDigits == 2) {
          gotoDigits = -1;
          if (gotoGame) { if (gotoVal >= 1 && gotoVal <= 16) { appOpenIndex(appIndexOf(&A_GAMES)); gamesDebugStart(gotoVal - 1); } }
          else if (gotoVal >= 1 && gotoVal <= APP_COUNT) appOpenIndex(gotoVal - 1);
        }
      } else gotoDigits = -1;
      continue;
    }
    switch (c) {
      case 'w': injectTap(K_UP); break;
      case 'W': injectTap(K_UP, true); break;
      case 's': injectTap(K_DOWN); break;
      case 'S': injectTap(K_DOWN, true); break;
      case 'o': injectTap(K_OK); break;
      case 'b': injectTap(K_ACT); break;
      case 'B': injectTap(K_ACT, true); break;
      case 'O': touch.forced = !touch.forced; Serial.printf("#touch forced=%d\n", touch.forced); break;
      case 'p': uiScreenshot(); break;
      case 'm': appBack(); break;
      case 'g': gotoDigits = 0; gotoVal = 0; gotoGame = false; break;
      case 'h': gotoDigits = 0; gotoVal = 0; gotoGame = true; break;   // hNN = spustit hru NN
      case 'r': ESP.restart(); break;
      case 'i':
        Serial.printf("#app=%s fps=%.1f heap=%u touch=%u/%.1f on<%u off>%u t=%d imu=%d(0x%02X) int=%.0fHz roll=%.1f pitch=%.1f wifi=%d\n",
                      appCurrent()->name(), fps, ESP.getFreeHeap(), touch.raw, touch.baseline, touch.thrOn, touch.thrOff,
                      touch.touched, imu.present, imu.whoami, imu.intRate, imu.roll, imu.pitch, telemetryOn());
        break;
      case 'z': {
        uint32_t w = rPpg.w;
        Serial.printf("#ppg=%d bio=%d ecg=%d emg=%d ppgMin=%.0f ppgMax=%.0f set=%d fing=%d bpm=%.1f ecgBpm=%.1f lead=%d dac=%.0f bioInt=%d ax=%.2f ay=%.2f az=%.2f\n",
                      rPpg.at(w - 1), rBio.at(w - 1), rEcg.at(w - 1), rEmg.at(w - 1), sig.ppgMin, sig.ppgMax,
                      sig.ppgSettling, sig.ppgFinger, ppgBeat.bpm, ecgBeat.bpm, sig.leadOff, sig.dacThrMv, sig.bioInt,
                      imu.ax, imu.ay, imu.az);
        Serial.printf("#sp led=%d ir=%d ph=%d beats=%d spo2=%.1f R=%.3f msg=%d cl=%u K=%.3f\n",
                      signalsPpgLedMode(), sig.ppgLedIr, sig.spo2Phase, sig.spo2Beats, sig.spo2, sig.spo2R,
                      sig.spo2Msg, telemetryClients(), cfg.spo2K);
      } break;
      default: break;
    }
  }
}
#endif

// ------------------------------------------------------------ Arduino Serial Plotter
// Data aktuální aplikace 50x za sekundu ve formátu "nazev:hodnota,..."
static uint32_t plotIdx = 0;
static void plotterStep() {
  uint32_t w = sampleIndex();
  if (!cfg.serialPlot) { plotIdx = w; return; }
  if (w - plotIdx > 250) plotIdx = w - 250;
  App *a = appCurrent();
  for (; plotIdx + 5 <= w; plotIdx += 5) {
    uint32_t i = plotIdx;
    if (a == &A_PPG) Serial.printf("PPG:%d,prah:%d\n", rPpg.at(i), (int)min((float)sig.dacThrMv, 3300.0f));
    else if (a == &A_EKG) Serial.printf("EKG:%d\n", (cfg.ecgFilter ? rEcg : rBio).at(i));
    else if (a == &A_EMG) Serial.printf("EMG:%d,obalka:%d\n", rBio.at(i), rEmg.at(i));
    else if (a == &A_SCOPE) Serial.printf("vstup:%d\n", rAna.at(i));
    else if (a == &A_TOUCH) Serial.printf("dotyk:%u,mez:%u\n", touch.raw, touch.thrOn);
    else if (a == &A_TELE && sig.ppgFinger) Serial.printf("PPG:%d,IR:%d\n", rPpg.at(i), sig.ppgLedIr ? 3000 : 0);
    else if (a == &A_MOTION && imu.present) Serial.printf("ax:%.2f,ay:%.2f,az:%.2f\n", imu.ax, imu.ay, imu.az);
    else { plotIdx = w; break; }
  }
}

// ------------------------------------------------------------ setup / loop
void setup() {
  Serial.begin(115200);
  settingsLoad();
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  uiBegin();
  ledsBegin();
  fxBegin();
  signalsBegin();
  bool imuOk = imuBegin();
  Serial.printf("\n#Biotelemetrie FW %s (%s) touch=%.0f imu=%d\n", FW_VERSION, FW_DATE, touch.baseline, imuOk);
  Serial.printf("#ledc timer0(vibro)=%u Hz timer1(buzzer)=%u Hz\n", (unsigned)ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0),
                (unsigned)ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_1));
  // důvod posledního restartu: neočekávaný (pád, watchdog, podpětí) ukáže i na displeji
  esp_reset_reason_t rr = esp_reset_reason();
  static const char *const RRN[] = {"?", "zapnutí/EN", "externí", "software", "pád (panic)", "watchdog", "watchdog",
                                    "watchdog", "deep sleep", "podpětí", "SDIO"};
  const char *rrn = rr < 11 ? RRN[rr] : "?";
  Serial.printf("#reset=%d (%s)\n", (int)rr, rrn);
  splashRun(imuOk, (uint16_t)touch.baseline);
  appCurrent()->enter();
  if (rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT || rr == ESP_RST_BROWNOUT) {
    static char msg[40];
    snprintf(msg, sizeof(msg), "Restart: %s", rrn);
    uiToast(msg, 4000);
  }
  nowMs = millis();
}

void loop() {
  uint32_t m = millis();
  dtS = clampf((m - nowMs) / 1000.0f, 0.001f, 0.1f);
  nowMs = m;
#if DEBUG_CONSOLE
  consoleStep();
  for (Spo2Dbg d; signalsSpo2Dbg(d);)
    Serial.printf("#spo2 %c ph=%u cnt=%u clip=%u f=%u v=%.3f v2=%.3f\n", d.type, d.phase, d.cnt, d.clip, d.flag, d.v, d.v2);
#endif
  Event e;
  while (inputPoll(e)) screensEvent(e);
  saverCheck();
  imuUpdate();
  signalsUpdate();
  screensUpdate();
  telemetryLoop();
  ledsUpdate();
  settingsTick();
  plotterStep();

  u8g2.clearBuffer();
  screensDraw();
  uiDrawOverlays();
  uiCompose();
  uiFrameDone();
  u8g2.sendBuffer();

  fpsN++;
  if (m - fpsT0 >= 1000) { fps = fpsN * 1000.0f / (m - fpsT0); fpsN = 0; fpsT0 = m; }
}
