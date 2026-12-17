// =====================================================================
//  hw.cpp – nastavení (NVS), tlačítka, dotyk, piezo, vibrace
//  Vstupy, zvuk a vibrace běží ve vlastní RTOS úloze s periodou 10 ms,
//  takže melodie i odezva tlačítek jsou rovnoměrné nezávisle na rychlosti
//  vykreslování displeje.
// =====================================================================
#include "core.h"
#include <Preferences.h>

// ---------------------------------------------------------------- math
uint32_t nowMs = 0;
float dtS = 0.03f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float approach(float cur, float target, float tauS) {
  if (tauS <= 0) return target;
  float k = 1.0f - expf(-dtS / tauS);
  return cur + (target - cur) * k;
}
float easeOutCubic(float t) { t = clampf(t, 0, 1); float u = 1 - t; return 1 - u * u * u; }
float easeInOutCubic(float t) {
  t = clampf(t, 0, 1);
  return t < 0.5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2;
}
float easeOutBack(float t) {
  t = clampf(t, 0, 1);
  const float c1 = 1.70158f, c3 = c1 + 1;
  return 1 + c3 * powf(t - 1, 3) + c1 * powf(t - 1, 2);
}
float wave01(float periodS, float phase) {
  return 0.5f + 0.5f * sinf((nowMs / 1000.0f / periodS + phase) * 2 * PI);
}

// ---------------------------------------------------------------- settings
Settings cfg;
static Preferences prefs;
static uint32_t saveDue = 0;
static const uint32_t CFG_MAGIC = 0xB10E2005;

void settingsDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic = CFG_MAGIC;
  cfg.ledBright = 45;
  cfg.contrast = 200;
  cfg.sound = 1;
  cfg.haptic = 1;
  cfg.beatBeep = 0;
  cfg.touchSens = 1;
  cfg.saverMin = 3;
  cfg.menuLed = 0;
  cfg.ledEffect = 1;
  cfg.ledSpeed = 2;
  cfg.ledColor = 0x00B4FF;
  cfg.ppgSwFilt = 1;
  // výchozí osazení jumperů PPG: HP1 1M5, A1 5k62, HP2 1M5, A2 5k62, DP 100n
  cfg.jmp[0] = 0b010; cfg.jmp[1] = 0b010; cfg.jmp[2] = 0b010; cfg.jmp[3] = 0b010; cfg.jmp[4] = 0b010;
  cfg.ecgFilter = 1;
  cfg.serialPlot = 1;
  cfg.hapStrength = 100;
  // výchozí kalibrace SpO2 z měření na této desce (R ~ 0,9 u zdravého prstu -> ~97 %)
  cfg.spo2A = 120;
  // jednobodová kalibrace změnou měřítka R (kotva 110 % při R = 0): mediány tří přiložení prstu
  // 0,88 / 1,08 / 0,97 -> střed R0 = 0,976 odpovídá 98 % (rozptyl přiložení +-1 %)
  cfg.spo2K = 12.0f / 0.976f;
  cfg.ledCount = LED_COUNT;
  imuDefaultRotation();             // modul GY-521 stojí v SV12 kolmo k desce (viz imu.cpp)
  cfg.imuCfgVer = IMU_CFG_VER;
}

void settingsLoad() {
  prefs.begin("biotel", false);
  // starší (kratší) uložená nastavení se načtou a nové položky na konci zůstanou výchozí
  settingsDefaults();
  Settings tmp = cfg;
  size_t len = prefs.getBytesLength("cfg");
  bool loaded = false;
  if (len >= sizeof(uint32_t) && len <= sizeof(Settings) &&
      prefs.getBytes("cfg", &tmp, len) == len && tmp.magic == CFG_MAGIC) {
    cfg = tmp;
    loaded = true;
    // FW do 2.3 položku imuCfgVer neměl (uložená byla nulová výplň, nebo vůbec nic)
    if (len < offsetof(Settings, imuCfgVer) + 1) cfg.imuCfgVer = 0;
  }
  if (!(cfg.spo2K > 3 && cfg.spo2K < 40)) cfg.spo2K = 12.0f / 0.976f;
  if (cfg.ledCount != 1 && cfg.ledCount != LED_COUNT) cfg.ledCount = LED_COUNT;   // starší uložení: 0 z výplně
  if (cfg.tiltInvert == 1) cfg.tiltInvert = 2 | 4;   // dřívější jeden přepínač otáčel obě osy
  if (loaded && cfg.imuCfgVer != IMU_CFG_VER) {      // osy MPU uložené starším FW
    imuMigrateSettings();
    cfg.imuCfgVer = IMU_CFG_VER;
    settingsSave();
  }
}
void settingsSave() { prefs.putBytes("cfg", &cfg, sizeof(cfg)); saveDue = 0; }
void settingsSaveLater() { saveDue = millis() + 1500; if (!saveDue) saveDue = 1; }
void settingsTick() {
  if (saveDue && (int32_t)(millis() - saveDue) >= 0) settingsSave();
}

// ---------------------------------------------------------------- touch
TouchInfo touch;
static const float SENS_RATIO[3] = {0.80f, 0.88f, 0.93f};   // nízká / střední / vysoká
static volatile bool recalReq = false;
static uint8_t onCnt = 0, offCnt = 0;

static void computeThresholds() {
  float r = SENS_RATIO[cfg.touchSens % 3];
  float b = touch.baseline;
  touch.thrOn = (uint16_t)(b * r);
  float off = b * (r + 0.05f);
  if (off > b - 1.5f) off = b - 1.5f;
  touch.thrOff = (uint16_t)off;
}
void touchApplySensitivity() { computeThresholds(); }
void touchRecalibrate() { recalReq = true; }

static void touchInit() {
  touchSetCycles(TOUCH_MEAS_CYCLES, TOUCH_SLEEP_CYCLES);
  touchRead(PIN_TOUCH);
  delay(80);
  float s = 0;
  for (int i = 0; i < 12; i++) { s += touchRead(PIN_TOUCH); delay(12); }
  touch.baseline = s / 12;
  touch.raw = (uint16_t)touch.baseline;
  computeThresholds();
}

static void touchStep() {
  static uint8_t recalN = 0;
  static float recalSum = 0;
  uint16_t v = touchRead(PIN_TOUCH);
  touch.raw = v;
  if (recalReq) {
    recalSum += v;
    if (++recalN >= 10) {
      touch.baseline = recalSum / recalN;
      recalN = 0; recalSum = 0; recalReq = false;
      touch.touched = false; onCnt = offCnt = 0;
      computeThresholds();
    }
    return;
  }
  if (!touch.touched) {
    if (v < touch.thrOn) {
      if (++onCnt >= 2) { touch.touched = true; offCnt = 0; touch.touchedSince = millis(); }
    } else onCnt = 0;
    // klidová hodnota se pomalu dorovnává jen bez prstu
    if (v >= touch.thrOff) {
      float k = (v > touch.baseline) ? 0.05f : 0.0015f;
      touch.baseline += (v - touch.baseline) * k;
      computeThresholds();
    }
  } else {
    if (v > touch.thrOff) {
      if (++offCnt >= 6) { touch.touched = false; onCnt = 0; }   // 120 ms časová hystereze
    } else offCnt = 0;
  }
  float s = (touch.baseline - v) / (touch.baseline * 0.45f);
  touch.strength = clampf(s, 0, 1);
}

// ---------------------------------------------------------------- buttons / events
static QueueHandle_t evq = nullptr;
static volatile bool suppressReq = false;
static volatile uint32_t lastActivity = 0;

struct BtnState {
  bool stable = false;
  bool longSent = false;
  bool suppressed = false;
  uint8_t cnt = 0;
  uint32_t t0 = 0, lastRep = 0;
};
static BtnState btn[K_COUNT];

static void pushEv(Key k, EvType t) {
  Event e{k, t, millis()};
  if (evq) xQueueSend(evq, &e, 0);
}
bool inputPoll(Event &e) { return evq && xQueueReceive(evq, &e, 0) == pdTRUE; }
void inputInject(Key k, EvType t) {
  if (t == EV_PRESS) lastActivity = millis();
  pushEv(k, t);
}
void inputSuppressHeld() { suppressReq = true; }
bool keyHeld(Key k) { return btn[k].stable && !btn[k].suppressed; }
uint32_t inputIdleMs() { return millis() - lastActivity; }

static void scanKeys(uint32_t now) {
  bool raw[K_COUNT];
  raw[K_UP] = digitalRead(PIN_BTN1) == LOW;
  raw[K_DOWN] = digitalRead(PIN_BTN2) == LOW;
  raw[K_OK] = touch.touched || touch.forced;
  raw[K_ACT] = digitalRead(PIN_BOOT) == LOW;
  if (suppressReq) {
    for (int k = 0; k < K_COUNT; k++) if (btn[k].stable) btn[k].suppressed = true;
    suppressReq = false;
  }
  for (int k = 0; k < K_COUNT; k++) {
    BtnState &b = btn[k];
    uint8_t need = (k == K_OK) ? 1 : 2;   // tlačítka mají RC filtr, stačí 2 vzorky
    if (raw[k] != b.stable) {
      if (++b.cnt >= need) {
        b.cnt = 0;
        b.stable = raw[k];
        if (b.stable) {
          b.t0 = now; b.lastRep = now; b.longSent = false; b.suppressed = false;
          lastActivity = now;
          pushEv((Key)k, EV_PRESS);
        } else {
          if (!b.suppressed) {
            if (!b.longSent) pushEv((Key)k, EV_SHORT);
            pushEv((Key)k, EV_RELEASE);
          }
          b.suppressed = false;
        }
      }
    } else b.cnt = 0;
    if (b.stable && !b.suppressed) {
      uint32_t held = now - b.t0;
      if (!b.longSent && held >= 600) { b.longSent = true; pushEv((Key)k, EV_LONG); }
      if (held >= 450 && now - b.lastRep >= 120) { b.lastRep = now; pushEv((Key)k, EV_REPEAT); }
    }
  }
}

// ---------------------------------------------------------------- sound
static portMUX_TYPE sndMux = portMUX_INITIALIZER_UNLOCKED;
static const Note *mel = nullptr;
static uint16_t melLen = 0, melPos = 0;
static bool melLoop = false, melIsSfx = false;
static uint8_t melVol = 70;
static uint32_t melNext = 0, noteOff = 0, toneEnd = 0;
static volatile uint16_t curFreq = 0;
static uint16_t holdFreq = 0;
static uint8_t holdVol = 60;

static void hwTone(uint16_t f, uint8_t vol) {
  curFreq = f;
  if (f == 0 || vol == 0) { ledcWrite(PIN_BUZZER, 0); return; }
  ledcChangeFrequency(PIN_BUZZER, f, 10);
  ledcWrite(PIN_BUZZER, (uint32_t)vol * 512 / 100);   // 50 % střída = nejhlasitější
}

void tonePlay(uint16_t f, uint16_t ms, uint8_t vol) {
  portENTER_CRITICAL(&sndMux);
  bool busy = (mel && !melIsSfx) || holdFreq;
  portEXIT_CRITICAL(&sndMux);
  if (busy) return;
  hwTone(f, vol);
  toneEnd = millis() + ms;
}
void toneHold(uint16_t f, uint8_t vol) {
  holdFreq = f; holdVol = vol;
  hwTone(f, vol);
}
static void startSeq(const Note *n, uint16_t count, bool loop, uint8_t vol, bool sfx) {
  portENTER_CRITICAL(&sndMux);
  if (sfx && ((mel && !melIsSfx) || holdFreq)) { portEXIT_CRITICAL(&sndMux); return; }
  mel = n; melLen = count; melPos = 0; melLoop = loop; melVol = vol; melIsSfx = sfx;
  melNext = millis(); noteOff = 0; toneEnd = 0;
  portEXIT_CRITICAL(&sndMux);
}
void melodyStart(const Note *n, uint16_t count, bool loop, uint8_t vol) { startSeq(n, count, loop, vol, false); }
void sfxPlay(const Note *n, uint16_t count, uint8_t vol) { startSeq(n, count, false, vol, true); }
void melodyStop() {
  portENTER_CRITICAL(&sndMux);
  mel = nullptr; noteOff = 0;
  portEXIT_CRITICAL(&sndMux);
  hwTone(0, 0);
}
bool melodyActive() { return mel != nullptr && !melIsSfx; }
uint16_t melodyPos() { return melPos; }
uint16_t soundFreq() { return curFreq; }

static void soundStep(uint32_t now) {
  if (holdFreq) return;
  portENTER_CRITICAL(&sndMux);
  const Note *m = mel;
  portEXIT_CRITICAL(&sndMux);
  if (m) {
    if (noteOff && (int32_t)(now - noteOff) >= 0) { hwTone(0, 0); noteOff = 0; }
    if ((int32_t)(now - melNext) >= 0) {
      if (melPos >= melLen) {
        if (melLoop) melPos = 0;
        else { portENTER_CRITICAL(&sndMux); mel = nullptr; portEXIT_CRITICAL(&sndMux); hwTone(0, 0); return; }
      }
      const Note &nt = m[melPos++];
      uint16_t gap = melIsSfx ? 0 : (nt.ms > 120 ? 35 : 15);
      hwTone(nt.f, melVol);
      noteOff = now + (nt.ms > gap ? nt.ms - gap : nt.ms);
      melNext = now + nt.ms;
    }
  } else if (toneEnd && (int32_t)(now - toneEnd) >= 0) {
    hwTone(0, 0);
    toneEnd = 0;
  }
}

static const Note SFX_CLICK[] = {{3200, 6}};
static const Note SFX_OK[] = {{1568, 40}, {2093, 60}};
static const Note SFX_BACK[] = {{1760, 35}, {1175, 50}};
static const Note SFX_ERR[] = {{330, 90}, {0, 30}, {262, 160}};
static const Note SFX_SUCCESS[] = {{1047, 70}, {1319, 70}, {1568, 70}, {2093, 160}};
static const Note SFX_BEAT[] = {{1760, 45}};

void sfxClick()   { if (cfg.sound) startSeq(SFX_CLICK, 1, false, 18, true); }
void sfxOk()      { if (cfg.sound) startSeq(SFX_OK, 2, false, 35, true); }
void sfxBack()    { if (cfg.sound) startSeq(SFX_BACK, 2, false, 30, true); }
void sfxError()   { if (cfg.sound) startSeq(SFX_ERR, 3, false, 60, true); }
void sfxSuccess() { if (cfg.sound) startSeq(SFX_SUCCESS, 4, false, 55, true); }
void sfxBeat()    { startSeq(SFX_BEAT, 1, false, 45, true); }

// ---------------------------------------------------------------- haptika (vibrační motor přes PWM)
// Motor spíná BSS138 z IO2. PWM 20 kHz mění výkon motoru. Při rozjezdu z klidu
// na nízký výkon se motor na 18 ms "nakopne" plným výkonem – jinak by se kvůli
// statickému tření nerozběhl (stejný trik používají ovladače haptiky v mobilech).
static portMUX_TYPE hapMux = portMUX_INITIALIZER_UNLOCKED;
static HapSeg hapBuf[24];
static const HapSeg *hapSeq = nullptr;
static uint8_t hapN = 0, hapI = 0;
static bool hapLoop = false;
static float hapStr = 1;
static uint32_t hapSegT0 = 0, hapKickEnd = 0;
static volatile float hapLvl = 0;
static bool hapWasOff = true;

void hapticPlay(const HapSeg *s, uint8_t n, bool loop, float strength) {
  portENTER_CRITICAL(&hapMux);
  hapSeq = n ? s : nullptr; hapN = n; hapI = 0; hapLoop = loop; hapStr = clampf(strength, 0, 1); hapSegT0 = millis();
  portEXIT_CRITICAL(&hapMux);
}
void hapticStop() {
  portENTER_CRITICAL(&hapMux);
  hapSeq = nullptr;
  portEXIT_CRITICAL(&hapMux);
}
bool hapticActive() { return hapSeq != nullptr; }
float hapticLevel() { return hapLvl; }
uint8_t hapticSegment() { return hapI; }

static uint16_t hapMs(uint16_t ms) { return ms >= 1000 ? ms : ms * HAPTIC_TIME_SCALE; }   // viz config.h
void vibrate(uint16_t ms) {
  hapBuf[0] = {255, 255, hapMs(ms)};
  hapticPlay(hapBuf, 1);
}
void vibratePattern(uint8_t pulses, uint16_t onMs, uint16_t offMs) {
  if (pulses > 12) pulses = 12;
  for (uint8_t i = 0; i < pulses; i++) { hapBuf[i * 2] = {255, 255, hapMs(onMs)}; hapBuf[i * 2 + 1] = {0, 0, offMs}; }
  hapticPlay(hapBuf, pulses * 2);
}
void hapticTick() { if (cfg.haptic && !hapticActive()) vibrate(28); }   // nepřeruší delší běžící vibraci

static void vibroStep(uint32_t now) {
  float lvl = 0;
  portENTER_CRITICAL(&hapMux);
  if (hapSeq) {
    uint32_t el = now - hapSegT0;
    uint8_t guard = 0;
    while (hapSeq && guard++ < 64) {
      uint16_t d = hapSeq[hapI].ms ? hapSeq[hapI].ms : 1;
      if (el < d) break;
      el -= d; hapSegT0 += d;
      if (++hapI >= hapN) { if (hapLoop) hapI = 0; else hapSeq = nullptr; }
    }
    if (hapSeq) {
      const HapSeg &g = hapSeq[hapI];
      float t = g.ms ? (float)el / g.ms : 1;
      lvl = (g.a + (g.b - g.a) * t) / 255.0f * hapStr;
    }
  }
  portEXIT_CRITICAL(&hapMux);
  hapLvl = lvl;
  uint32_t duty = (uint32_t)(lvl * 255);
  if (duty > 0 && hapWasOff && duty < 170) hapKickEnd = now + 18;
  hapWasOff = duty == 0;
  if (duty > 0 && (int32_t)(hapKickEnd - now) > 0) duty = 255;
  ledcWrite(PIN_VIBRO, duty);
}

// ---------------------------------------------------------------- fx task
static void fxTask(void *) {
  TickType_t last = xTaskGetTickCount();
  uint8_t div = 0;
  for (;;) {
    uint32_t now = millis();
    if (++div >= 2) {           // dotyk 50 Hz
      div = 0;
      touchStep();
      rTouch.push((int16_t)touch.raw);
    }
    scanKeys(now);
    soundStep(now);
    vibroStep(now);
    vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
  }
}

void fxBegin() {
  pinMode(PIN_BTN1, INPUT);
  pinMode(PIN_BTN2, INPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  // Pevné kanály LEDC: kanály 2k a 2k+1 sdílejí časovač, takže automatické přidělení
  // (0 a 1) by nechalo bzučák přeladit i PWM vibrátoru (motor pak dostal max. 25 % na 2 kHz).
  ledcAttachChannel(PIN_VIBRO, 20000, 8, 0);    // časovač 0
  ledcWrite(PIN_VIBRO, 0);
  ledcAttachChannel(PIN_BUZZER, 2000, 10, 2);   // časovač 1
  ledcWrite(PIN_BUZZER, 0);
  touchInit();
  evq = xQueueCreate(24, sizeof(Event));
  lastActivity = millis();
  xTaskCreatePinnedToCore(fxTask, "fx", 4096, nullptr, 4, nullptr, 1);
}
