// =====================================================================
//  imu.cpp – MPU6050 (modul GY-521 "ITG/MPU") na I2C, INT -> IO34
//  Vlastní registrový ovladač: 100 Hz, ±8 g, ±500 °/s, data přes FIFO
//  (displej sdílí I2C a posílání snímku trvá ~33 ms – FIFO nic neztratí).
//  INT pin hlásí "data připravena" – měříme jeho četnost (ukázka přerušení).
//  Zpracování: komplementární filtr (náklon), krokoměr, detekce pádu.
// =====================================================================
#include "core.h"
#include <Wire.h>

ImuState imu;

static volatile uint32_t intCount = 0;
static void IRAM_ATTR imuIsr() { intCount++; }

static uint8_t errCount = 0;
static uint32_t lastTempMs = 0, lastRateMs = 0, lastIntCount = 0;
static float gravLp = 1, dynLp = 0;
static bool stepAbove = false;
static uint32_t ffStart = 0, ffSeenMs = 0;
static uint16_t calN = 0;
static float calA[3], calG[3];
static bool fusionInit = false;

static bool wr(uint8_t r, uint8_t v) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(r);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}
static bool rd(uint8_t r, uint8_t *b, uint8_t n) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(r);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)IMU_ADDR, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}

bool imuBegin() {
  imu.present = false;
  uint8_t who = 0;
  if (!rd(0x75, &who, 1)) return false;
  imu.whoami = who;
  // MPU6050 = 0x68; tolerujeme i běžné klony (MPU6500/9250 apod.)
  if (!(who == 0x68 || who == 0x70 || who == 0x71 || who == 0x72 || who == 0x73 || who == 0x98 || who == 0x19))
    return false;
  wr(0x6B, 0x80); delay(100);   // reset
  wr(0x6B, 0x01);               // probudit, hodiny z PLL gyroskopu X
  wr(0x6C, 0x00);
  wr(0x1A, 0x03);               // DLPF ~44 Hz
  wr(0x19, 9);                  // 1 kHz / (1 + 9) = 100 Hz
  wr(0x1B, 0x08);               // gyro ±500 °/s  -> 65,5 LSB/(°/s)
  wr(0x1C, 0x10);               // akcel. ±8 g    -> 4096 LSB/g
  wr(0x37, 0x00);               // INT: aktivní H, push-pull, puls 50 µs
  wr(0x38, 0x01);               // povolit přerušení DATA_RDY
  wr(0x6A, 0x04); delay(2);     // reset FIFO
  wr(0x23, 0x78);               // FIFO: akcelerometr + gyroskop (12 B/vzorek)
  wr(0x6A, 0x40);               // zapnout FIFO
  pinMode(PIN_IMU_INT, INPUT);
  attachInterrupt(PIN_IMU_INT, imuIsr, RISING);
  imu.present = true;
  errCount = 0;
  fusionInit = false;
  lastRateMs = millis();
  lastIntCount = intCount;
  return true;
}

// Výchozí orientace modulu GY-521 v SV12 (na všech deskách stejná, ověřeno na třech deskách 12/2026):
// modul stojí kolmo k desce, osa X modulu míří nahoru (ven z desky), osa Y modulu doleva, osa Z
// modulu ke spodnímu okraji. V konektoru je o ~8° opřený, takže při ležení desky ukazuje Z modulu
// -0,14 g – sklon je započtený v matici, aby deska ležící rovně ukazovala 0°.
// Řádky matice = osy desky (X doprava, Y k hornímu okraji, Z nahoru) vyjádřené v osách modulu.
static const float IMU_LEAN_DEG = 8.0f;
static void defaultRotation(float *R) {
  const float c = cosf(IMU_LEAN_DEG * DEG_TO_RAD), s = sinf(IMU_LEAN_DEG * DEG_TO_RAD);
  const float D[9] = {0, -1, 0,   -s, 0, -c,   c, 0, -s};
  memcpy(R, D, sizeof(D));
}
void imuDefaultRotation() { defaultRotation(cfg.imuRot); }

// Nová matice os modulu -> os desky: nula gyroskopu se přepočte do nových os,
// nula akcelerometru se zruší (sklon modulu je teď v matici, stará nula by ho odečetla podruhé).
static void setRotation(const float *Mn) {
  const float *Mo = cfg.imuRot;
  float gm[3];                                       // nula gyroskopu v osách modulu (Mo^T * g)
  for (int j = 0; j < 3; j++) gm[j] = Mo[j] * cfg.gyrOff[0] + Mo[3 + j] * cfg.gyrOff[1] + Mo[6 + j] * cfg.gyrOff[2];
  for (int i = 0; i < 3; i++) cfg.gyrOff[i] = Mn[i * 3] * gm[0] + Mn[i * 3 + 1] * gm[1] + Mn[i * 3 + 2] * gm[2];
  for (int i = 0; i < 3; i++) cfg.accOff[i] = 0;
  memcpy(cfg.imuRot, Mn, 9 * sizeof(float));
  fusionInit = false;
}

// Převod nastavení uloženého FW do verze 2.3 (volá settingsLoad jednou, pak cfg.imuCfgVer = IMU_CFG_VER):
//  1) nula (accOff/gyrOff) se dřív odečítala až PO invertování os -> převést na osy před invertováním,
//  2) stará výchozí matice měla modul otočený o 180° (obě osy obráceně) a bez sklonu 8° -> nová výchozí;
//     "invert" na deskách jen nahrazoval tuhle chybu, proto se vrací na "normal".
void imuMigrateSettings() {
  if (cfg.tiltInvert & 2) { cfg.accOff[0] = -cfg.accOff[0]; cfg.gyrOff[1] = -cfg.gyrOff[1]; }
  if (cfg.tiltInvert & 4) { cfg.accOff[1] = -cfg.accOff[1]; cfg.gyrOff[0] = -cfg.gyrOff[0]; }
  static const float OLD[9] = {0, 1, 0, 0, 0, 1, 1, 0, 0};
  if (memcmp(cfg.imuRot, OLD, sizeof(OLD)) == 0) {
    float R[9];
    defaultRotation(R);
    setRotation(R);
    cfg.tiltInvert = 0;
  }
}

// Průvodce orientací: m1 = deska leží rovně, m2 = deska nakloněná doprava (pravý okraj dolů).
// Z desky = směr "nahoru" při ležení, X desky = opačně k vodorovné složce náklonu, Y = Z x X.
bool imuSetOrientation(const float *m1, const float *m2) {
  float n1 = sqrtf(m1[0] * m1[0] + m1[1] * m1[1] + m1[2] * m1[2]);
  if (n1 < 0.5f) return false;
  float Z[3] = {m1[0] / n1, m1[1] / n1, m1[2] / n1};
  float d = m2[0] * Z[0] + m2[1] * Z[1] + m2[2] * Z[2];
  float P[3] = {m2[0] - d * Z[0], m2[1] - d * Z[1], m2[2] - d * Z[2]};
  float np = sqrtf(P[0] * P[0] + P[1] * P[1] + P[2] * P[2]);
  if (np < 0.25f) return false;              // nakloněno příliš málo
  float X[3] = {-P[0] / np, -P[1] / np, -P[2] / np};
  float Y[3] = {Z[1] * X[2] - Z[2] * X[1], Z[2] * X[0] - Z[0] * X[2], Z[0] * X[1] - Z[1] * X[0]};
  float R[9];
  for (int i = 0; i < 3; i++) { R[i] = X[i]; R[3 + i] = Y[i]; R[6 + i] = Z[i]; }
  setRotation(R);
  cfg.tiltInvert = 0;              // matice z průvodce už orientaci modulu obsahuje
  settingsSaveLater();
  return true;
}

// roll > 0 = pravý okraj dolů, pitch > 0 = horní okraj nahoru -> to je přesně směr kuličky na displeji
Tilt imuTilt() { return {imu.roll, imu.pitch}; }

// Osciloskop na IO34: INT z MPU6050 jinak pin aktivně budí (push-pull). Uvolnění = přerušení
// v MPU vypnuté a INT jako open-drain aktivní v nule -> pin je ve vysoké impedanci.
// Data z MPU dál chodí přes FIFO (INT slouží jen k měření četnosti přerušení).
void imuReleaseIntPin(bool release) {
  if (!imu.present) return;
  if (release) {
    detachInterrupt(PIN_IMU_INT);
    wr(0x38, 0x00);               // žádné přerušení
    wr(0x37, 0xC0);               // INT aktivní v 0, open-drain -> v klidu odpojený
  } else {
    wr(0x37, 0x00);               // zpět: aktivní H, push-pull
    wr(0x38, 0x01);               // DATA_RDY
    pinMode(PIN_IMU_INT, INPUT);
    attachInterrupt(PIN_IMU_INT, imuIsr, RISING);
  }
}

void imuZero() { calN = 0; memset(calA, 0, sizeof(calA)); memset(calG, 0, sizeof(calG)); imu.calib = 1; }
void imuResetSteps() { imu.steps = 0; imu.cadence = 0; }

static void processSample(const uint8_t *p) {
  int16_t raw[6];
  for (int i = 0; i < 6; i++) raw[i] = (int16_t)((p[i * 2] << 8) | p[i * 2 + 1]);
  float a[3] = {raw[0] / 4096.0f, raw[1] / 4096.0f, raw[2] / 4096.0f};
  float g[3] = {raw[3] / 65.5f, raw[4] / 65.5f, raw[5] / 65.5f};
  for (int i = 0; i < 3; i++) { imu.am[i] = a[i]; imu.amLp[i] += (a[i] - imu.amLp[i]) * 0.05f; }
  // přemapování os modulu na osy desky (matice z průvodce orientací)
  float A[3], Gy[3];
  const float *M = cfg.imuRot;
  for (int i = 0; i < 3; i++) {
    A[i] = M[i * 3] * a[0] + M[i * 3 + 1] * a[1] + M[i * 3 + 2] * a[2];
    Gy[i] = M[i * 3] * g[0] + M[i * 3 + 1] * g[1] + M[i * 3 + 2] * g[2];
  }
  if (imu.calib) {                // nulování: deska leží v klidu naplocho
    for (int i = 0; i < 3; i++) { calA[i] += A[i]; calG[i] += Gy[i]; }
    if (++calN >= 150) {
      for (int i = 0; i < 3; i++) { cfg.gyrOff[i] = calG[i] / calN; cfg.accOff[i] = calA[i] / calN; }
      cfg.accOff[2] -= 1.0f;      // na ose Z má zůstat 1 g
      imu.calib = 0;
      imu.yaw = 0;
      settingsSaveLater();
    }
  }
  for (int i = 0; i < 3; i++) { A[i] -= cfg.accOff[i]; Gy[i] -= cfg.gyrOff[i]; }
  // Nastavení -> IMU horizontální / IMU vertikální (výchozí normal sedí na všech deskách).
  // Až PO odečtení nuly: přepnutí os tak nerozbije uloženou nulu.
  static uint8_t lastInv = 0;
  if (cfg.tiltInvert != lastInv) { lastInv = cfg.tiltInvert; fusionInit = false; }
  if (cfg.tiltInvert & 2) { A[0] = -A[0]; Gy[1] = -Gy[1]; }    // osa vlevo-vpravo (roll)
  if (cfg.tiltInvert & 4) { A[1] = -A[1]; Gy[0] = -Gy[0]; }    // osa nahoru-dolů (pitch)
  imu.ax = A[0]; imu.ay = A[1]; imu.az = A[2];
  imu.gx = Gy[0]; imu.gy = Gy[1]; imu.gz = Gy[2];
  imu.amag = sqrtf(A[0] * A[0] + A[1] * A[1] + A[2] * A[2]);
  imu.samples++;

  // komplementární filtr: gyroskop krátkodobě, akcelerometr dlouhodobě
  const float dt = 0.01f;
  // roll > 0 = pravý okraj dolů, pitch > 0 = horní okraj (u displeje) nahoru
  float accRoll = atan2f(-A[0], A[2]) * RAD_TO_DEG;
  float accPitch = atan2f(A[1], sqrtf(A[0] * A[0] + A[2] * A[2])) * RAD_TO_DEG;
  if (!fusionInit) { imu.roll = accRoll; imu.pitch = accPitch; fusionInit = true; }
  float wAcc = (imu.amag > 0.7f && imu.amag < 1.3f) ? 0.02f : 0.0f;
  imu.roll = (1 - wAcc) * (imu.roll + Gy[1] * dt) + wAcc * accRoll;
  imu.pitch = (1 - wAcc) * (imu.pitch + Gy[0] * dt) + wAcc * accPitch;
  imu.yaw += Gy[2] * dt;
  if (imu.yaw > 180) imu.yaw -= 360;
  if (imu.yaw < -180) imu.yaw += 360;

  // historie pro grafy
  uint32_t h = imu.hw & (IMU_HIST - 1);
  imu.hx[h] = (int16_t)clampf(A[0] * 1000, -32000, 32000);
  imu.hy[h] = (int16_t)clampf(A[1] * 1000, -32000, 32000);
  imu.hz[h] = (int16_t)clampf(A[2] * 1000, -32000, 32000);
  imu.hm[h] = (int16_t)clampf(imu.amag * 1000, -32000, 32000);
  imu.hw++;

  // krokoměr: dynamická složka |a| s hysterezí a minimálním odstupem kroků
  uint32_t now = millis();
  gravLp += (imu.amag - gravLp) * 0.005f;
  dynLp += ((imu.amag - gravLp) - dynLp) * 0.25f;
  if (!stepAbove && dynLp > 0.13f && now - imu.lastStepMs > 280) {
    stepAbove = true;
    if (imu.lastStepMs && now - imu.lastStepMs < 2000) imu.cadence = lerpf(imu.cadence, 60000.0f / (now - imu.lastStepMs), 0.3f);
    imu.lastStepMs = now;
    imu.steps++;
  } else if (stepAbove && dynLp < 0.03f) stepAbove = false;
  if (now - imu.lastStepMs > 3000) imu.cadence = 0;

  // detekce pádu: volný pád (|a| < 0,45 g po ≥ 60 ms) a do 1 s náraz > 2,2 g
  if (imu.amag < 0.45f) {
    if (!ffStart) ffStart = now;
    if (now - ffStart >= 60 && ffSeenMs != ffStart) { ffSeenMs = ffStart; imu.freeFalls++; }
  } else ffStart = 0;
  if (imu.amag > imu.peakG) imu.peakG = imu.amag;
  if (ffSeenMs && now - ffSeenMs < 1000 && imu.amag > 2.2f) {
    imu.fallEvents++;
    imu.lastFallMs = now;
    ffSeenMs = 0;
  }
}

void imuUpdate() {
  if (!imu.present) return;
  uint8_t c[2];
  if (!rd(0x72, c, 2)) {
    if (++errCount > 30) { imu.present = false; detachInterrupt(PIN_IMU_INT); }
    return;
  }
  errCount = 0;
  uint16_t cnt = (c[0] << 8) | c[1];
  if (cnt >= 1000) {              // přetečení – začni znovu
    wr(0x6A, 0x04); delay(1); wr(0x6A, 0x40);
    return;
  }
  uint16_t n = cnt / 12;
  uint8_t buf[120];
  while (n) {
    uint8_t m = n > 10 ? 10 : n;
    if (!rd(0x74, buf, m * 12)) break;
    for (uint8_t i = 0; i < m; i++) processSample(buf + i * 12);
    n -= m;
  }
  uint32_t now = millis();
  if (now - lastTempMs > 500) {
    lastTempMs = now;
    uint8_t t[2];
    if (rd(0x41, t, 2)) imu.temp = (int16_t)((t[0] << 8) | t[1]) / 340.0f + 36.53f;
  }
  if (now - lastRateMs >= 1000) {
    uint32_t ic = intCount;
    imu.intRate = (ic - lastIntCount) * 1000.0f / (now - lastRateMs);
    lastIntCount = ic;
    lastRateMs = now;
  }
}
