// =====================================================================
//  signals.cpp – vzorkování biosignálů 250 Hz a zpracování (DSP)
//   * PPG: detekce tepu adaptivním prahem na náběžné hraně
//   * EKG: pásmová propust + 50 Hz notch, detekce R vln (zjednodušený
//          Pan–Tompkins: derivace -> kvadrát -> klouzavé okno -> práh)
//   * EMG: usměrnění + vyhlazení = obálka, kalibrace klid/maximum
//   * DAC prah pro hardwarový komparátor IC4, generátory, digitální vstup
// =====================================================================
#include "core.h"
#include <esp_timer.h>
#include <soc/gpio_reg.h>
#include <driver/gpio.h>
#include <hal/gpio_ll.h>

Ring16 rPpg, rBio, rEcg, rEmg, rAna, rDig, rTouch;
BeatInfo ppgBeat, ecgBeat;
SigStatus sig;
DigInfo dig;

static TaskHandle_t sampTaskH = nullptr;
static volatile uint8_t ppgLedMode = 0;
static volatile uint8_t cmpSrc = CMP_OFF;
static volatile uint8_t anaPin = 0;
// ADC1 smí v jednu chvíli číst jen jedna úloha (jinak adc_oneshot_read vrátí chybu a hodnotu 0):
// vzorkování 250 Hz i rychlý záznam osciloskopu proto čtou pod tímto zámkem
static SemaphoreHandle_t adcMux = nullptr;
#define ADC_LOCK()   xSemaphoreTake(adcMux, portMAX_DELAY)
#define ADC_UNLOCK() xSemaphoreGive(adcMux)
static volatile uint8_t dacGen = 0;
static volatile uint16_t pwmHz = 0;
static volatile bool digOn = false;
static uint32_t sampleN = 0;

const char *const DACGEN_NAMES[] = {"vyp", "sinus 1 Hz", "sinus 5 Hz", "trojúh. 2 Hz", "obdél. 1 Hz", "umělé EKG"};
const uint8_t DACGEN_COUNT = 6;

// ------------------------------------------------------------ filtry
struct Biquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  inline float step(float x) {
    float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
  void reset(float x, float y) { z1 = y - b0 * x; z2 = b2 * x - a2 * y; }
};
static void designLP(Biquad &q, float fc, float Q = 0.7071f) {
  float w = 2 * PI * fc / FS_HZ, cw = cosf(w), a = sinf(w) / (2 * Q), a0 = 1 + a;
  q.b0 = (1 - cw) / 2 / a0; q.b1 = (1 - cw) / a0; q.b2 = q.b0; q.a1 = -2 * cw / a0; q.a2 = (1 - a) / a0;
}
static void designHP(Biquad &q, float fc, float Q = 0.7071f) {
  float w = 2 * PI * fc / FS_HZ, cw = cosf(w), a = sinf(w) / (2 * Q), a0 = 1 + a;
  q.b0 = (1 + cw) / 2 / a0; q.b1 = -(1 + cw) / a0; q.b2 = q.b0; q.a1 = -2 * cw / a0; q.a2 = (1 - a) / a0;
}
static void designNotch(Biquad &q, float f0, float Q) {
  float w = 2 * PI * f0 / FS_HZ, cw = cosf(w), a = sinf(w) / (2 * Q), a0 = 1 + a;
  q.b0 = 1 / a0; q.b1 = -2 * cw / a0; q.b2 = q.b0; q.a1 = -2 * cw / a0; q.a2 = (1 - a) / a0;
}

static Biquad ppgDetLp, ppgDispLp, ppgDispHp;
static Biquad ecgHp, ecgNotch, ecgLp, ptHp, ptLp;
static bool filtInit = false;

// ------------------------------------------------------------ pomocné
static void beatPush(BeatInfo &b, uint32_t idx, uint32_t rrMs) {
  b.count++;
  b.lastIdx = idx;
  b.lastMs = millis();
  b.markIdx[b.markHead & 7] = idx;
  b.markHead++;
  if (rrMs >= 280 && rrMs <= 2200) {
    b.rr[b.rrHead & 31] = rrMs;
    b.rrHead++;
    if (b.rrN < 32) b.rrN++;
    // medián posledních (max) 5 intervalů – odolný proti jednotlivým chybám
    uint8_t n = b.rrN < 5 ? b.rrN : 5;
    uint16_t v[5];
    for (uint8_t i = 0; i < n; i++) v[i] = b.rr[(b.rrHead - 1 - i) & 31];
    for (uint8_t i = 0; i < n; i++)
      for (uint8_t j = i + 1; j < n; j++) if (v[j] < v[i]) { uint16_t t = v[i]; v[i] = v[j]; v[j] = t; }
    if (n >= 2) b.bpm = 60000.0f / v[n / 2];
  }
}
void signalsResetBeats() {
  memset((void *)&ppgBeat, 0, sizeof(ppgBeat));
  memset((void *)&ecgBeat, 0, sizeof(ecgBeat));
}
uint32_t sampleIndex() { return rPpg.w; }

// ------------------------------------------------------------ PPG
static float pMax = 2000, pMin = 1000, satEma = 0;
static bool pArmed = true;
static uint32_t pLastBeatN = 0, fingerStartN = 0;
static bool lastFinger = false, lastIR = false;

// ---- SpO2 ----
// Fotodioda BPW34 pracuje naprázdno (fotovoltaicky, anoda jen přes C2), takže
// napětí je logaritmické: dU = n*Vt*(dI/I). Střídavá složka na výstupu je tedy
// úměrná AC/DC fotoproudu – normalizaci dělá dioda sama. Poměr amplitud pulzu
// při červené a IR LED je proto přímo "ratio of ratios" R:
//   R = (AC/DC)_red / (AC/DC)_IR,   SpO2 ~ 110 - 25*R  (empirický vztah)
// Kvůli horním propustem (ustálení ~3 s) se barvy měří postupně, ne střídavě.
static uint8_t spPhase = 0;
static uint32_t spPhaseN = 0, spBeatsAtPhase = 0;
static float spVals[8];
static uint8_t spCnt = 0, spClip = 0;
static float spAcR = 0;
static float cycMax = -1e9f, cycMin = 1e9f;
static bool cycClip = false;
// Amplituda tepu = největší strmost systolického vzestupu [mV / 16 ms]. Na rozdíl od
// špička-špička funguje i když vrchol pulzu naráží na strop zesilovače (~2,65 V):
// strmost se bere jen z neořezaných vzorků a obě barvy mají stejný tvar pulzu.
static float rawH[6];
static uint8_t rawOk = 0;
static float dRing[64];              // NAN = vzorek v saturaci
static uint8_t dRingW = 0;
static bool spPend = false;
static uint32_t spPendN = 0;
static float spPendP2p = 0;
static bool spPendClip = false;
// R z jednotlivých cyklů kolísá (prokrvení, tlak prstu) ~ +-9 %, zobrazuje se medián posledních 5
static float spRh[5];
static uint8_t spRn = 0, spRi = 0, spSkip = 0;
static float rMedian() {
  float t[5];
  for (uint8_t i = 0; i < spRn; i++) t[i] = spRh[i];
  for (uint8_t i = 0; i < spRn; i++) for (uint8_t j = i + 1; j < spRn; j++) if (t[j] < t[i]) { float x = t[i]; t[i] = t[j]; t[j] = x; }
  return spRn % 2 ? t[spRn / 2] : 0.5f * (t[spRn / 2 - 1] + t[spRn / 2]);
}

// SPSC fronta ladicích událostí (zapisuje vzorkovací úloha, čte loop)
static Spo2Dbg spDbg[16];
static volatile uint8_t spDbgW = 0, spDbgR = 0;
static void spDbgPush(char t, float v, float v2 = 0, uint8_t f = 0) {
  uint8_t w = spDbgW;
  if ((uint8_t)(w - spDbgR) >= 16) return;
  spDbg[w & 15] = {t, spPhase, spCnt, spClip, f, v, v2};
  spDbgW = w + 1;
}
bool signalsSpo2Dbg(Spo2Dbg &e) {
  if (spDbgR == spDbgW) return false;
  e = spDbg[spDbgR & 15];
  spDbgR = spDbgR + 1;
  return true;
}

float spo2FromR(float R) { return clampf(110.0f - cfg.spo2K * R, 50, 100); }
bool spo2Calibrate(int refPct) {
  if (!(sig.spo2R > 0.05f) || refPct < 80 || refPct > 100) return false;
  cfg.spo2K = (110.0f - refPct) / sig.spo2R;
  sig.spo2 = spo2FromR(sig.spo2R);
  settingsSaveLater();
  return true;
}
static uint32_t spLastActiveN = 0;

static void spo2Reset(uint32_t n) {
  spPhase = 0; spPhaseN = n; spCnt = 0; spClip = 0; spBeatsAtPhase = ppgBeat.count;
  sig.spo2Phase = 0; sig.spo2Beats = 0; spPend = false; spSkip = 0;
  // krátké zvednutí prstu (< 30 s) historii R nemaže a hodnota zůstane zobrazená
  if (n - spLastActiveN > FS_HZ * 30) { spRn = 0; spRi = 0; sig.spo2 = 0; sig.spo2R = 0; }
}
static float median(float *v, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) for (uint8_t j = i + 1; j < n; j++) if (v[j] < v[i]) { float t = v[i]; v[i] = v[j]; v[j] = t; }
  return n ? v[n / 2] : 0;
}
static void spo2Beat() {          // voláno při detekci úderu (náběžná hrana na 62 %)
  spPendP2p = cycMax - cycMin;
  spPendClip = cycClip;
  cycMax = -1e9f; cycMin = 1e9f; cycClip = false;
  spPend = true;
  spPendN = sampleN + 25;          // vyhodnotit 100 ms po detekci, ať je celý vzestup v okně
}
static void spo2BeatFinal() {     // okno 64 vzorků = 156 ms před a 100 ms po detekci
  float best = 0, prevD = NAN;
  bool edgeClip = false, any = false;
  for (uint8_t k = 0; k < 64; k++) {
    float d = dRing[(uint8_t)(dRingW + k) & 63];
    float nx = dRing[(uint8_t)(dRingW + k + 1) & 63];
    if (!isnan(d)) {
      any = true;
      if (d > best) {
        best = d;
        // maximum těsně před vstupem do saturace a hrana ještě zrychlovala -> skutečné maximum je uříznuté
        edgeClip = (k < 63) && isnan(nx) && !isnan(prevD) && d > prevD;
      }
    }
    prevD = d;
  }
  if (spPhase == 1 || spPhase == 3) {
    if (spSkip) {                  // první tep po ustálení je zkreslený doznívající horní propustí
      spSkip = 0;
      spDbgPush('b', best, spPendP2p, 2);
      return;
    }
    if (!any || edgeClip) spClip++;
    else if (best > 3 && spCnt < 8) spVals[spCnt++] = best;
    sig.spo2Beats = spCnt;
    spDbgPush('b', best, spPendP2p, edgeClip || !any);
  }
}
static void spo2Step(uint32_t n, bool settling) {
  uint32_t el = n - spPhaseN;
  if (spPhase == 0 || spPhase == 2) {
    if (el > FS_HZ * 3 && !settling && ppgBeat.count > spBeatsAtPhase) {
      spPhase++; spPhaseN = n; spCnt = 0; spClip = 0; spSkip = 1;
      spDbgPush('p', 0);
    }
  } else {
    bool done = spCnt >= 5;
    bool timeout = el > FS_HZ * 12;
    if (done || timeout) {
      if (spCnt >= 3) {
        float ac = median(spVals, spCnt);
        if (spPhase == 1) { spAcR = ac; spDbgPush('a', ac); spPhase = 2; }
        else {
          spDbgPush('a', ac);
          float R = spAcR / max(ac, 0.1f);
          spRh[spRi] = R; spRi = (spRi + 1) % 5; if (spRn < 5) spRn++;
          float Rm = rMedian();
          sig.spo2R = Rm;
          float v = spo2FromR(Rm);
          // hystereze 1 % proti přeskakování 97/98/99
          if (sig.spo2 <= 0 || fabsf(v - sig.spo2) > 1.0f) sig.spo2 = v;
          sig.spo2Msg = 0;
          spDbgPush('r', R, Rm);
          spPhase = 0;
        }
      } else {
        sig.spo2Msg = spClip >= 2 ? 1 : 2;
        spDbgPush('f', sig.spo2Msg);
        spPhase = 0;
      }
      spPhaseN = n; spCnt = 0; spClip = 0; spBeatsAtPhase = ppgBeat.count;
    }
  }
  sig.spo2Phase = spPhase;
}

static void ppgProcess(float raw, uint32_t n) {
  bool finger = touch.touched || touch.forced;
  bool ledOn = ppgLedMode == 2 || ((ppgLedMode == 1 || ppgLedMode == 3) && finger);
  bool ir = ppgLedMode == 3 ? (spPhase >= 2) : (bool)cfg.ppgIR;
  digitalWrite(PIN_PPG_R, ledOn && !ir);
  digitalWrite(PIN_PPG_IR, ledOn && ir);
  sig.ppgLedIr = ir;
  bool active = ledOn && (finger || ppgLedMode == 2);
  if (active && (!lastFinger || lastIR != ir)) { fingerStartN = n; pArmed = true; }
  if (ppgLedMode == 3 && active && !lastFinger) spo2Reset(n);
  if (ppgLedMode == 3 && active) spLastActiveN = n;
  lastFinger = active;
  lastIR = ir;

  float x = ppgDetLp.step(raw);
  // zobrazení podle zvoleného SW filtru
  float disp = raw;
  if (cfg.ppgSwFilt == 1) disp = ppgDispLp.step(raw);
  else if (cfg.ppgSwFilt == 2) disp = ppgDispHp.step(ppgDispLp.step(raw)) + 1500;
  else ppgDispLp.step(raw);
  rPpg.push((int16_t)clampf(disp, -30000, 30000));

  // obálka (max/min se pomalu vrací k sobě, τ ~ 1,5 s)
  float range = pMax - pMin;
  float rel = range / (1.5f * FS_HZ);
  if (x > pMax) pMax = x; else pMax -= rel;
  if (x < pMin) pMin = x; else pMin += rel;
  if (pMax < pMin + 1) pMax = pMin + 1;
  range = pMax - pMin;
  sig.ppgMin = pMin;
  sig.ppgMax = pMax;

  // meze změřené na desce: ADC pod ~140 mV čte 0, výstup zesilovače končí na ~2645 mV
  bool sat = raw < 200 || raw > 2600;
  satEma += ((sat ? 1.0f : 0.0f) - satEma) * 0.01f;
  bool settling = active && ((n - fingerStartN) < FS_HZ * 1.2f || satEma > 0.7f);
  sig.ppgFinger = active;
  sig.ppgSettling = settling;
  if (x > cycMax) cycMax = x;
  if (x < cycMin) cycMin = x;
  if (sat) cycClip = true;
  memmove(rawH + 1, rawH, 5 * sizeof(float));
  rawH[0] = raw;
  rawOk = sat ? 0 : (rawOk < 6 ? rawOk + 1 : 6);
  dRing[dRingW++ & 63] = rawOk >= 6 ? 0.5f * (rawH[0] + rawH[1] - rawH[4] - rawH[5]) : NAN;
  if (spPend && (int32_t)(n - spPendN) >= 0) { spPend = false; spo2BeatFinal(); }
  if (ppgLedMode == 3 && active) spo2Step(n, settling);

  float thrHi = pMin + 0.62f * range, thrLo = pMin + 0.38f * range;
  if (!active || settling || range < 60) { pArmed = x < thrLo; return; }
  if (pArmed && x > thrHi && (n - pLastBeatN) > FS_HZ * 0.30f) {
    uint32_t rr = (n - pLastBeatN) * 1000 / FS_HZ;
    if (pLastBeatN == 0 || rr > 2500) rr = 0;
    pLastBeatN = n;
    beatPush(ppgBeat, n, rr);
    spo2Beat();
    pArmed = false;
  } else if (!pArmed && x < thrLo) pArmed = true;
}

// ------------------------------------------------------------ EKG
#define MWI_LEN 38            // 150 ms
static float mwiBuf[MWI_LEN];
static float mwiSum = 0;
static uint8_t mwiPos = 0;
static float ptHist[5];
static float m0 = 0, m1 = 0;   // předchozí hodnoty MWI
static float spk = 0, npk = 0, thrI = 0;
static uint32_t lastRN = 0, learnN = 0;
static float learnMax = 0, learnSum = 0;
static float bMax = 2000, bMin = 1000, leadEma = 0;

static void ecgProcess(float bio, uint32_t n) {
  float e = ecgLp.step(ecgNotch.step(ecgHp.step(bio)));
  rEcg.push((int16_t)clampf(e, -30000, 30000));

  // obálka surového signálu (pro DAC práh) + detekce odpojených elektrod
  float range = bMax - bMin, rel = range / (1.5f * FS_HZ);
  if (bio > bMax) bMax = bio; else bMax -= rel;
  if (bio < bMin) bMin = bio; else bMin += rel;
  sig.bioMin = bMin; sig.bioMax = bMax;
  bool sat = bio < 110 || bio > 2500;
  leadEma += ((sat ? 1.0f : 0.0f) - leadEma) * 0.008f;
  bool off = leadEma > 0.5f;
  if (off && !sig.leadOff) { learnN = 0; ecgBeat.bpm = 0; }
  sig.leadOff = off;

  // Pan–Tompkins
  float b = ptLp.step(ptHp.step(e));
  for (int i = 4; i > 0; i--) ptHist[i] = ptHist[i - 1];
  ptHist[0] = b;
  float d = (2 * ptHist[0] + ptHist[1] - ptHist[3] - 2 * ptHist[4]) / 8.0f;
  float sq = d * d;
  mwiSum += sq - mwiBuf[mwiPos];
  mwiBuf[mwiPos] = sq;
  mwiPos = (mwiPos + 1) % MWI_LEN;
  float m = mwiSum / MWI_LEN;
  if (m < 0) m = 0;

  if (off) { m0 = m1; m1 = m; return; }
  if (learnN < FS_HZ * 2) {      // 2 s učení prahů
    learnN++;
    if (m > learnMax) learnMax = m;
    learnSum += m;
    if (learnN == FS_HZ * 2) {
      spk = learnMax * 0.5f;
      npk = learnSum / learnN * 0.5f;
      thrI = npk + 0.25f * (spk - npk);
      learnMax = 0; learnSum = 0;
    }
    m0 = m1; m1 = m;
    return;
  }
  // lokální maximum MWI v předchozím vzorku
  if (m1 > m0 && m1 >= m) {
    uint32_t pk = n - 1;
    if (m1 > thrI && (pk - lastRN) > FS_HZ * 0.25f) {
      // skutečná R vlna: maximum filtrovaného EKG v okně před vrcholem MWI
      uint32_t best = pk; float bv = -1e9;
      for (uint32_t k = pk - 45; k <= pk - 3; k++) {
        float v = fabsf((float)rEcg.at(k));
        if (v > bv) { bv = v; best = k; }
      }
      uint32_t rr = lastRN ? (best - lastRN) * 1000 / FS_HZ : 0;
      if (rr > 2500) rr = 0;
      lastRN = best;
      beatPush(ecgBeat, best, rr);
      spk = 0.125f * m1 + 0.875f * spk;
    } else {
      npk = 0.125f * m1 + 0.875f * npk;
    }
    thrI = npk + 0.25f * (spk - npk);
  }
  m0 = m1; m1 = m;
}

// ------------------------------------------------------------ EMG
static float emgBaseEma = 1500, env1 = 0, env2 = 0;
static volatile uint8_t calPhase = 0;
static uint32_t calStartN = 0, calN = 0;
static double calBase = 0, calEnv = 0;
static float calMax = 0;

void emgCalibStart() { calPhase = 1; calStartN = sampleN; calN = 0; calBase = 0; calEnv = 0; calMax = 0; }
uint8_t emgCalibPhase() { return calPhase; }
float emgCalibProgress() {
  if (calPhase == 1) return (sampleN - calStartN) / (2.0f * FS_HZ);
  if (calPhase == 2) return (sampleN - calStartN) / (3.0f * FS_HZ);
  return 1;
}

static void emgProcess(float bio, uint32_t n) {
  bool calibrated = cfg.emgMax > cfg.emgRest + 1.0f;
  emgBaseEma += (bio - emgBaseEma) * (1.0f / (3.0f * FS_HZ));
  float base = (calibrated && calPhase == 0) ? cfg.emgBase : emgBaseEma;
  if (calPhase == 2) base = cfg.emgBase;
  float rect = fabsf(bio - base);
  const float k = 1.0f / (0.04f * FS_HZ);
  env1 += (rect - env1) * k;
  env2 += (env1 - env2) * k;
  sig.emgEnv = env2;
  rEmg.push((int16_t)clampf(env2, 0, 30000));
  if (calibrated) sig.emgPct = (env2 - cfg.emgRest) / (cfg.emgMax - cfg.emgRest);
  else sig.emgPct = env2 / 400.0f;
  if (sig.emgPct < 0) sig.emgPct = 0;

  if (calPhase == 1) {             // 2 s klid
    calBase += bio; calEnv += env2; calN++;
    if (n - calStartN >= FS_HZ * 2) {
      cfg.emgBase = calBase / calN;
      cfg.emgRest = calEnv / calN;
      calPhase = 2; calStartN = n; calMax = 0;
    }
  } else if (calPhase == 2) {      // 3 s maximální stah
    if (env2 > calMax) calMax = env2;
    if (n - calStartN >= FS_HZ * 3) {
      cfg.emgMax = cfg.emgRest + (calMax - cfg.emgRest) * 0.8f;
      if (cfg.emgMax < cfg.emgRest * 1.3f + 5) cfg.emgMax = cfg.emgRest * 1.3f + 5;
      calPhase = 3;
      settingsSaveLater();
    }
  }
}

// ------------------------------------------------------------ generátory
static float genPhase = 0;
static uint32_t pwmSoftHalf = 0, pwmSoftCnt = 0;
static bool pwmSoftLevel = false;

static float ecgSynth(float ph) {   // jednoduchý tvar P-QRS-T
  auto g = [](float x, float m, float s) { return expf(-(x - m) * (x - m) / (2 * s * s)); };
  return 0.12f * g(ph, 0.18f, 0.025f) - 0.10f * g(ph, 0.37f, 0.008f) + 1.0f * g(ph, 0.40f, 0.010f)
       - 0.22f * g(ph, 0.43f, 0.010f) + 0.28f * g(ph, 0.65f, 0.045f);
}

static void genStep() {
  if (dacGen) {
    static const float FREQ[] = {0, 1, 5, 2, 1, 1.2f};
    genPhase += FREQ[dacGen] / FS_HZ;
    if (genPhase >= 1) genPhase -= 1;
    float v = 0;
    switch (dacGen) {
      case 1: case 2: v = sinf(genPhase * 2 * PI); break;
      case 3: v = genPhase < 0.5f ? genPhase * 4 - 1 : 3 - genPhase * 4; break;
      case 4: v = genPhase < 0.5f ? 1 : -1; break;
      case 5: v = ecgSynth(genPhase) * 1.6f - 0.4f; break;
    }
    dacWrite(PIN_DAC_GEN, (uint8_t)clampf(128 + v * 90, 0, 255));
  }
  if (pwmSoftHalf) {
    if (++pwmSoftCnt >= pwmSoftHalf) {
      pwmSoftCnt = 0; pwmSoftLevel = !pwmSoftLevel;
      digitalWrite(PIN_DAC_GEN, pwmSoftLevel);
    }
  }
}

// ------------------------------------------------------------ vzorkovací úloha
static void sampleOnce() {
  uint32_t n = sampleN++;
  if (!filtInit) {
    designLP(ppgDetLp, 5.0f); designLP(ppgDispLp, 5.0f); designHP(ppgDispHp, 0.5f);
    designHP(ecgHp, 0.5f); designNotch(ecgNotch, 50.0f, 8.0f); designLP(ecgLp, 40.0f);
    designHP(ptHp, 5.0f); designLP(ptLp, 15.0f);
    ADC_LOCK();
    float p0 = analogReadMilliVolts(PIN_PPG), b0 = analogReadMilliVolts(PIN_BIO);
    ADC_UNLOCK();
    ppgDetLp.reset(p0, p0); ppgDispLp.reset(p0, p0); ppgDispHp.reset(p0, 0);
    ecgHp.reset(b0, 0); ecgNotch.reset(0, 0); ecgLp.reset(0, 0);
    emgBaseEma = b0;
    filtInit = true;
  }
  ADC_LOCK();
  float ppg = analogReadMilliVolts(PIN_PPG);
  float bio = analogReadMilliVolts(PIN_BIO);
  uint8_t ap = anaPin;
  float ana = ap ? analogReadMilliVolts(ap) : 0;
  ADC_UNLOCK();
  rBio.push((int16_t)bio);
  ppgProcess(ppg, n);
  ecgProcess(bio, n);
  emgProcess(bio, n);

  if (ap) {
    rAna.push((int16_t)ana);
    sig.anaMv += (ana - sig.anaMv) * 0.05f;
  }
  if (digOn) {
    bool lvl = (REG_READ(GPIO_IN1_REG) >> (PIN_IN_A - 32)) & 1;
    rDig.push(lvl ? 1 : 0);
    dig.level = lvl;
  }
  genStep();

  // práh hardwarového komparátoru (25 Hz)
  if (n % 10 == 0) {
    float thr = 3300;
    if (cmpSrc == CMP_PPG && sig.ppgFinger && !sig.ppgSettling && (sig.ppgMax - sig.ppgMin) > 80 &&
        (n - fingerStartN) > FS_HZ * 3) {
      thr = sig.ppgMin + 0.85f * (sig.ppgMax - sig.ppgMin);
    } else if (cmpSrc == CMP_BIO && !sig.leadOff && (sig.bioMax - sig.bioMin) > 80) {
      thr = sig.bioMin + 0.90f * (sig.bioMax - sig.bioMin);
    }
    sig.dacThrMv = thr;
    dacWrite(PIN_DAC_THR, (uint8_t)clampf(thr * 255.0f / 3300.0f, 0, 255));
    sig.bioInt = digitalRead(PIN_BIO_INT) == LOW;
  }
}

static void sampTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    sampleOnce();
  }
}
static void timerCb(void *) { if (sampTaskH) xTaskNotifyGive(sampTaskH); }

// ------------------------------------------------------------ digitální vstup
static volatile uint32_t dLastRise = 0, dPeriod = 0, dHigh = 0, dLastEdge = 0;
// Pojistka: pomalý analogový signál (sinus, umělé EKG z IO26) se na rozhodovací úrovni „třese“
// a dělá statisíce hran za sekundu – přerušení by zahltilo procesor a program by zamrzl.
// Víc než STORM_EDGES hran za 1 ms -> přerušení vypnout, signalsUpdate ho za chvíli zkusí znovu.
static const uint32_t STORM_EDGES = 100;     // = do 50 kHz obdélníku v pořádku
static volatile uint32_t stormT0 = 0, stormN = 0, stormAt = 0;
static volatile bool stormOff = false;
static void IRAM_ATTR digIsr() {
  uint32_t t = micros();
  if (t - stormT0 > 1000) { stormT0 = t; stormN = 0; }
  if (++stormN > STORM_EDGES) {
    gpio_ll_intr_disable(&GPIO, PIN_IN_A);   // inline HAL – bezpečné i v přerušení
    stormOff = true; stormAt = t;
    dig.noisy = true;
    return;
  }
  bool lvl = (REG_READ(GPIO_IN1_REG) >> (PIN_IN_A - 32)) & 1;
  if (lvl) { if (dLastRise) dPeriod = t - dLastRise; dLastRise = t; }
  else if (dLastRise) dHigh = t - dLastRise;
  dLastEdge = t;
  dig.edges++;
}

void signalsSetDigital(bool on) {
  if (on == digOn) return;
  if (on) {
    pinMode(PIN_IN_A, INPUT_PULLDOWN);
    dLastRise = 0; dPeriod = 0; dHigh = 0; dig.edges = 0;
    stormOff = false; stormN = 0; dig.noisy = false;
    attachInterrupt(PIN_IN_A, digIsr, CHANGE);
  } else {
    detachInterrupt(PIN_IN_A);
    gpio_pulldown_dis((gpio_num_t)PIN_IN_A);   // jinak by ~45 kΩ stahovalo napětí měřené osciloskopem
  }
  digOn = on;
}

void signalsUpdate() {
  if (digOn) {
    uint32_t t = micros();
    if (stormOff && t - stormAt > 200000UL) {          // po 0,2 s zkusit přerušení znovu
      stormOff = false; stormN = 0; stormT0 = t;
      dLastRise = 0; dPeriod = 0;
      gpio_intr_enable((gpio_num_t)PIN_IN_A);
    }
    if (dig.noisy && !stormOff && t - stormAt > 1500000UL) dig.noisy = false;
    if (dig.noisy) { dig.freq = 0; dig.duty = dig.level ? 1 : 0; }
    else if (dPeriod && (t - dLastEdge) < 2500000UL && (t - dLastEdge) < dPeriod * 3) {
      dig.freq = 1e6f / dPeriod;
      dig.duty = clampf((float)dHigh / dPeriod, 0, 1);
    } else {
      dig.freq = 0;
      dig.duty = dig.level ? 1 : 0;
    }
  }
  if (ppgBeat.bpm > 0 && millis() - ppgBeat.lastMs > 3500) ppgBeat.bpm = 0;
  if (ecgBeat.bpm > 0 && millis() - ecgBeat.lastMs > 3500) ecgBeat.bpm = 0;
}
void emgCalibClear() { calPhase = 0; }

// ------------------------------------------------------------ nastavení
uint8_t signalsPpgLedMode() { return ppgLedMode; }
void signalsSetPpgLed(uint8_t mode) {
  if (mode == 3 && ppgLedMode != 3) spo2Reset(sampleN);
  ppgLedMode = mode;
  if (!mode) { digitalWrite(PIN_PPG_R, LOW); digitalWrite(PIN_PPG_IR, LOW); }
}
void signalsSetComparator(CompSrc s) { cmpSrc = s; }
void signalsSetAnalogPin(uint8_t pin) {
  ADC_LOCK();                       // po návratu už vzorkování starý pin nečte
  if (pin) {
    if (pin < 34) { gpio_pullup_dis((gpio_num_t)pin); gpio_pulldown_dis((gpio_num_t)pin); }   // 34-39 odpory nemají
    analogRead(pin);
    sig.anaMv = analogReadMilliVolts(pin);
  }
  anaPin = pin;
  ADC_UNLOCK();
}

// ------------------------------------------------------------ rychlý záznam pro osciloskop
// Vlastní úloha na jádře 0 nabírá SCOPE_N vzorků s periodou scPeriod [µs] (časová základna
// osciloskopu rychlejší než 250 Hz vzorkování). Hotový záznam se přehodí do přední vyrovnávací
// paměti; UI si ho zkopíruje přes scopeGet(). Skutečná perioda se měří (čtení ADC trvá desítky µs).
static volatile uint8_t scPin = 0, scBusyPin = 0;
static volatile uint32_t scPeriod = 0, scGen = 0, scSeq = 0;
static ScopeCap scBuf[2];
static volatile uint8_t scFront = 0;
static volatile bool scValid = false;
static portMUX_TYPE scMux = portMUX_INITIALIZER_UNLOCKED;

void scopeCapture(uint8_t pin, uint32_t periodUs) {
  portENTER_CRITICAL(&scMux);
  scPin = periodUs ? pin : 0; scPeriod = periodUs; scValid = false; scGen++;
  portEXIT_CRITICAL(&scMux);
  // počkat, až úloha přestane číst předchozí pin (rozpracovaný záznam se při změně přeruší)
  for (int i = 0; i < 50 && scBusyPin && scBusyPin != scPin; i++) vTaskDelay(1);
}
float scopePeriodUs() { return scValid ? scBuf[scFront].periodUs : 0; }   // ladicí výpis
bool scopeGet(ScopeCap &out) {
  portENTER_CRITICAL(&scMux);
  bool ok = scValid;
  if (ok) out = scBuf[scFront];
  portEXIT_CRITICAL(&scMux);
  return ok;
}
static void scopeTask(void *) {
  for (;;) {
    uint8_t pin = scPin;
    uint32_t P = scPeriod, gen = scGen;
    if (!pin || !P) { scBusyPin = 0; vTaskDelay(pdMS_TO_TICKS(20)); continue; }
    scBusyPin = pin;
    ScopeCap &b = scBuf[scFront ^ 1];
    // krátký záznam (≤ 10 ms) drží ADC celý – bez trhání vzorkováním; delší si ADC půjčuje po vzorcích
    bool whole = P * SCOPE_N <= 10000;
    bool ok = true;
    if (whole) ADC_LOCK();
    int64_t t0 = esp_timer_get_time(), tn = t0, tFirst = 0, tLast = 0;
    for (int i = 0; i < SCOPE_N; i++) {
      while (esp_timer_get_time() < tn) {}
      if (scGen != gen) { ok = false; break; }
      if (!whole) ADC_LOCK();
      int64_t t = esp_timer_get_time();
      b.mv[i] = (int16_t)analogReadMilliVolts(pin);
      if (!whole) ADC_UNLOCK();
      if (i == 0) tFirst = t;
      tLast = t;
      tn += P;
    }
    if (whole) ADC_UNLOCK();
    if (ok) {
      b.periodUs = (float)(tLast - tFirst) / (SCOPE_N - 1);
      portENTER_CRITICAL(&scMux);
      if (scGen == gen) { b.seq = ++scSeq; scFront ^= 1; scValid = true; }
      portEXIT_CRITICAL(&scMux);
    }
    scBusyPin = 0;
    vTaskDelay(pdMS_TO_TICKS(15));   // nechat dýchat ostatní úlohy na jádře 0
  }
}
// IO26 sdílí generátor průběhů (DAC) a PWM: zapnutí jednoho vypne druhý
void signalsSetDacGen(uint8_t mode) {
  mode %= DACGEN_COUNT;
  if (mode && pwmHz) signalsSetPwmGen(0);
  bool was = dacGen;
  dacGen = mode;
  if (!dacGen && was) { dacDisable(PIN_DAC_GEN); pinMode(PIN_DAC_GEN, INPUT); }
}
void signalsSetPwmGen(uint16_t hz) {
  // PWM jde na IO26 – stejný výstup jako generátor průběhů, osciloskop i logika tak používají
  // jen IO26 (propojka IO26 -> IO33). Nízké frekvence přepíná vzorkovací úloha, vyšší LEDC.
  pwmSoftHalf = 0;
  if (pwmHz >= 100) ledcDetach(PIN_DAC_GEN);
  if (hz && dacGen) { dacGen = 0; dacDisable(PIN_DAC_GEN); }
  vTaskDelay(pdMS_TO_TICKS(5));      // vzorkovací úloha (250 Hz) dokončí rozpracovaný zápis do IO26
  pwmHz = hz;
  if (hz == 0) {
    if (!dacGen) pinMode(PIN_DAC_GEN, INPUT);          // IO26 nebudit, ať neruší propojený vstup
    return;
  }
  if (hz < 100) {
    pinMode(PIN_DAC_GEN, OUTPUT); digitalWrite(PIN_DAC_GEN, LOW);
    pwmSoftCnt = 0;
    pwmSoftHalf = FS_HZ / (2 * hz);
  } else {
    ledcAttachChannel(PIN_DAC_GEN, hz, 10, 4);   // časovač 2 (0 = vibrátor, 1 = bzučák)
    ledcWrite(PIN_DAC_GEN, 512);
  }
}

void signalsBegin() {
  pinMode(PIN_PPG_R, OUTPUT);
  pinMode(PIN_PPG_IR, OUTPUT);
  digitalWrite(PIN_PPG_R, LOW);
  digitalWrite(PIN_PPG_IR, LOW);
  pinMode(PIN_BIO_INT, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  dacWrite(PIN_DAC_THR, 255);
  adcMux = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(sampTask, "samp", 4096, nullptr, 10, &sampTaskH, 1);
  xTaskCreatePinnedToCore(scopeTask, "scope", 3072, nullptr, 2, nullptr, 0);
  esp_timer_create_args_t a = {};
  a.callback = timerCb;
  a.name = "samp";
  a.dispatch_method = ESP_TIMER_TASK;
  esp_timer_handle_t h;
  esp_timer_create(&a, &h);
  esp_timer_start_periodic(h, 1000000 / FS_HZ);
}
