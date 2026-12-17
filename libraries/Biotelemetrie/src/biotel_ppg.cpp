// =====================================================================
//  biotel_ppg.cpp – tep z PPG senzoru, měří se na pozadí (250 vzorků/s)
//  Stejný princip jako demo: dolní propust 5 Hz, obálka min/max, prahy 62 % / 38 %,
//  refrakterní doba 0,3 s, tep = medián posledních 5 intervalů.
// =====================================================================
#include "Biotelemetrie.h"

Biotelemetrie::Ppg ppg;

static volatile int pRaw = 0, pBpm = 0;
static volatile uint32_t pLastBeat = 0, pZmena = 0;
static TaskHandle_t pTask = nullptr;
static uint8_t pSvetlo = PPG_VYP;
static bool pZvoleno = false;

static void ppgTask(void *) {
  const float FS = 250, al = 1 - expf(-2 * PI * 5 / FS);
  float lp1 = 0, lp2 = 0, mx = 0, mn = 0;
  bool armed = false, first = true;
  uint32_t n = 0, lastN = 0;
  uint16_t rr[5] = {0};
  uint8_t rrN = 0, rrH = 0;
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(4));
    n++;
    float raw = analogReadMilliVolts(PIN_PPG);
    pRaw = (int)raw;
    if (first) { lp1 = lp2 = mx = mn = raw; first = false; }
    lp1 += (raw - lp1) * al;
    lp2 += (lp1 - lp2) * al;
    float x = lp2, range = mx - mn, rel = range / (1.5f * FS);
    if (x > mx) mx = x; else mx -= rel;
    if (x < mn) mn = x; else mn += rel;
    if (mx < mn + 1) mx = mn + 1;
    range = mx - mn;
    bool sat = raw < 200 || raw > 2600;              // mez ADC / výstupu zesilovače
    bool settling = millis() - pZmena < 1200;        // po rozsvícení se signál ustaluje
    float hi = mn + 0.62f * range, lo = mn + 0.38f * range;
    if (sat || settling || range < 60) armed = x < lo;
    else if (armed && x > hi && n - lastN > FS * 0.3f) {
      uint32_t ms = (n - lastN) * 4;
      lastN = n; armed = false;
      pLastBeat = millis();
      if (ms >= 280 && ms <= 2200) {
        rr[rrH++ % 5] = ms;
        if (rrN < 5) rrN++;
        uint16_t v[5];
        for (uint8_t i = 0; i < rrN; i++) v[i] = rr[i];
        for (uint8_t i = 0; i < rrN; i++)
          for (uint8_t j = i + 1; j < rrN; j++) if (v[j] < v[i]) { uint16_t t = v[i]; v[i] = v[j]; v[j] = t; }
        pBpm = 60000 / v[rrN / 2];
      }
    } else if (!armed && x < lo) armed = true;
    if (pBpm && millis() - pLastBeat > 3500) { pBpm = 0; rrN = 0; }
  }
}

namespace Biotelemetrie {
void Ppg::svetlo(uint8_t kt) {
  pinMode(PIN_PPG_R, OUTPUT); pinMode(PIN_PPG_IR, OUTPUT);
  digitalWrite(PIN_PPG_R, kt == PPG_CERVENA);
  digitalWrite(PIN_PPG_IR, kt == PPG_INFRA);
  if (kt != pSvetlo) pZmena = millis();
  pSvetlo = kt; pZvoleno = true;
}
int Ppg::tep() {
  if (!pZvoleno) svetlo(PPG_CERVENA);
  if (!pTask) { pZmena = millis(); xTaskCreatePinnedToCore(ppgTask, "biotel_ppg", 3072, nullptr, 5, &pTask, 1); }
  return pBpm;
}
int Ppg::signal() {
  if (!pZvoleno) svetlo(PPG_CERVENA);
  return pTask ? pRaw : analogReadMilliVolts(PIN_PPG);
}
// plôška dotyku obkružuje PPG senzor: klidová hodnota se změří při prvním volání (bez prstu)
bool Ppg::prst() {
  static float base = 0;
  static bool on = false;
  if (base <= 0) {
    touchSetCycles(0x4000, 0x0800);              // delší měření -> jemnější rozlišení (jádro 3.x)
    touchRead(PIN_TOUCH); delay(50);
    float s = 0;
    for (int i = 0; i < 12; i++) { s += touchRead(PIN_TOUCH); delay(10); }
    base = s / 12;
  }
  float v = touchRead(PIN_TOUCH);
  if (!on && v < base * 0.88f) on = true;
  else if (on && v > min(base * 0.93f, base - 1.5f)) on = false;
  if (!on && v > base * 0.88f) base += (v - base) * 0.02f;
  return on;
}
}  // namespace Biotelemetrie
