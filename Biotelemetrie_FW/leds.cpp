// =====================================================================
//  leds.cpp – 5x WS2812B: vrstvy (menu / aplikace / show), záblesky,
//  efekty světelné show, gama korekce a omezení jasu (napájení z 3V3!)
// =====================================================================
#include "core.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(LED_COUNT, PIN_LED, NEO_GRB + NEO_KHZ800);
uint32_t ledBase[LED_COUNT];
uint32_t ledOut[LED_COUNT];
static LedOwner owner = LO_MENU;
static uint32_t flashCol = 0, flashT0 = 0;
static uint16_t flashMs = 0;
static uint32_t accentFrom = 0, accentTo = 0x00C0FF, accentT0 = 0;
static float bootT = -1;
// ovládání z webu (záložka LED): 0 = LED řídí deska, 1 = vlastní barvy, 2 = efekt
static uint8_t remoteMode = 0;
static uint32_t remotePix[LED_COUNT];

// ------------------------------------------------------------ barvy
uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b; }
static inline uint8_t R(uint32_t c) { return c >> 16; }
static inline uint8_t G(uint32_t c) { return c >> 8; }
static inline uint8_t B(uint32_t c) { return c; }
uint32_t rgbScale(uint32_t c, float k) {
  k = clampf(k, 0, 1);
  return rgb(R(c) * k, G(c) * k, B(c) * k);
}
uint32_t rgbLerp(uint32_t a, uint32_t b, float t) {
  t = clampf(t, 0, 1);
  return rgb(lerpf(R(a), R(b), t), lerpf(G(a), G(b), t), lerpf(B(a), B(b), t));
}
uint32_t rgbMax(uint32_t a, uint32_t b) {
  return rgb(max(R(a), R(b)), max(G(a), G(b)), max(B(a), B(b)));
}
uint32_t hsv(float h, float s, float v) {
  h = h - floorf(h);
  float r, g, b;
  int i = (int)(h * 6);
  float f = h * 6 - i, p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
  return rgb(r * 255, g * 255, b * 255);
}
float ledLevel(uint32_t c) { return max(R(c), max(G(c), B(c))) / 255.0f; }

// ------------------------------------------------------------ efekty
const char *const LED_EFFECT_NAMES[] = {
  "Duha", "Běžící duha", "Pulzující duha", "Policie", "Hasiči", "Maják",
  "Skener", "Oheň", "Dýchání", "Konfety", "Meteor", "Blesky", "Tep srdce",
  "Semafor", "Vlny", "Disco", "Vánoce", "Barva", "Náklon"
};
const uint8_t LED_EFFECT_COUNT = sizeof(LED_EFFECT_NAMES) / sizeof(LED_EFFECT_NAMES[0]);
const float LED_SPEEDS[5] = {0.35f, 0.6f, 1.0f, 1.6f, 2.5f};

static float fx[LED_COUNT];          // stav pro konfety / oheň
static uint32_t fxCol[LED_COUNT];
static uint32_t fxLastMs = 0;

static float frand() { return (esp_random() & 0xFFFF) / 65535.0f; }

void ledEffectRender(uint8_t id, uint32_t tMs, float speed, uint32_t *out) {
  float t = tMs / 1000.0f * speed;
  float dt = (tMs - fxLastMs) / 1000.0f;
  if (dt < 0 || dt > 0.5f) dt = 0.03f;
  fxLastMs = tMs;
  switch (id) {
    case 0:  // Duha – celý pásek mění odstín
      for (int i = 0; i < LED_COUNT; i++) out[i] = hsv(t * 0.15f);
      break;
    case 1:  // Běžící duha
      for (int i = 0; i < LED_COUNT; i++) out[i] = hsv(t * 0.3f - i * 0.12f);
      break;
    case 2: {  // Pulzující duha
      float br = 0.15f + 0.85f * powf(0.5f + 0.5f * sinf(t * 3.0f), 2);
      for (int i = 0; i < LED_COUNT; i++) out[i] = hsv(t * 0.2f - i * 0.1f, 1, br);
    } break;
    case 3: {  // Policie – červená/modrá dvojité záblesky
      float ph = fmodf(t * 1.4f, 1.0f);
      bool leftSide = ph < 0.5f;
      float p = fmodf(ph, 0.5f);
      bool on = (p < 0.08f) || (p > 0.14f && p < 0.22f);
      for (int i = 0; i < LED_COUNT; i++) out[i] = 0;
      if (on) {
        if (leftSide) { out[0] = out[1] = 0xFF0000; }
        else { out[3] = out[4] = 0x0030FF; }
      }
      if (p > 0.30f && p < 0.36f) out[2] = 0xFFFFFF;
    } break;
    case 4: {  // Hasiči – modré majáky (střídání polovin)
      float ph = fmodf(t * 1.6f, 1.0f);
      float p = fmodf(ph, 0.5f);
      bool on = (p < 0.07f) || (p > 0.12f && p < 0.19f) || (p > 0.24f && p < 0.31f);
      for (int i = 0; i < LED_COUNT; i++) out[i] = 0;
      if (on) {
        if (ph < 0.5f) { out[0] = out[1] = out[2] = 0x0020FF; }
        else { out[2] = out[3] = out[4] = 0x0020FF; }
      }
    } break;
    case 5: {  // Maják – rotující oranžové světlo
      float pos = fmodf(t * 1.2f, 1.0f) * (LED_COUNT + 3) - 1.5f;
      for (int i = 0; i < LED_COUNT; i++) {
        float d = fabsf(i - pos);
        float k = clampf(1 - d / 1.6f, 0, 1);
        out[i] = rgbScale(0xFF7000, k * k);
      }
    } break;
    case 6: {  // Skener s dozníváním
      float ph = fmodf(t * 0.9f, 2.0f);
      float pos = (ph < 1 ? ph : 2 - ph) * (LED_COUNT - 1);
      for (int i = 0; i < LED_COUNT; i++) {
        float d = fabsf(i - pos);
        float k = clampf(1 - d / 1.3f, 0, 1);
        fx[i] = max(fx[i] * expf(-dt * 6.0f), k);
        out[i] = rgbScale(0xFF0000, fx[i] * fx[i]);
      }
    } break;
    case 7:  // Oheň
      for (int i = 0; i < LED_COUNT; i++) {
        float target = 0.35f + 0.65f * frand();
        fx[i] = lerpf(fx[i], target, clampf(dt * 10 * speed, 0, 1));
        out[i] = rgbLerp(0xFF2000, 0xFFA020, fx[i] * fx[i]);
        out[i] = rgbScale(out[i], 0.4f + 0.6f * fx[i]);
      }
      break;
    case 8: {  // Dýchání
      float br = powf(0.5f + 0.5f * sinf(t * 1.6f), 2.2f);
      for (int i = 0; i < LED_COUNT; i++) out[i] = rgbScale(cfg.ledColor, 0.05f + 0.95f * br);
    } break;
    case 9:  // Konfety
      for (int i = 0; i < LED_COUNT; i++) {
        fx[i] *= expf(-dt * 3.0f);
        if (frand() < dt * 1.8f * speed) { fx[i] = 1; fxCol[i] = hsv(frand()); }
        out[i] = rgbScale(fxCol[i], fx[i]);
      }
      break;
    case 10: {  // Meteor
      float pos = fmodf(t * 1.1f, 1.6f) * (LED_COUNT + 4) / 1.6f - 1;
      for (int i = 0; i < LED_COUNT; i++) {
        float d = pos - i;
        float k = (d >= 0 && d < 4) ? powf(1 - d / 4, 2) : 0;
        if (d >= -0.5f && d < 0.5f) k = 1;
        out[i] = rgbLerp(0x2040FF, 0xFFFFFF, k) ;
        out[i] = rgbScale(out[i], k);
      }
    } break;
    case 11: {  // Blesky – náhodné dvojité záblesky
      static float next = 0, flashStart = -10;
      if (t > next) { flashStart = t; next = t + 0.8f + frand() * 2.2f; }
      float d = t - flashStart;
      float k = 0;
      if (d < 0.06f) k = 1; else if (d > 0.12f && d < 0.2f) k = 0.7f; else if (d < 0.5f) k = 0.1f * (1 - d / 0.5f);
      for (int i = 0; i < LED_COUNT; i++) out[i] = rgbScale(0xB0C8FF, k * (0.6f + 0.4f * ((i + (int)(flashStart * 7)) % 2)));
    } break;
    case 12: {  // Tep srdce (lub-dub)
      float bpm = ppgBeat.bpm > 30 ? ppgBeat.bpm : (ecgBeat.bpm > 30 ? ecgBeat.bpm : 68);
      float ph = fmodf(tMs / 1000.0f * bpm / 60.0f, 1.0f);
      float k = expf(-ph * 14) + 0.6f * expf(-fabsf(ph - 0.28f) * 18);
      for (int i = 0; i < LED_COUNT; i++) {
        float c = 1 - fabsf(i - 2) * 0.18f;
        out[i] = rgbScale(0xFF0010, clampf(k * c, 0.03f, 1));
      }
    } break;
    case 13: {  // Semafor
      float ph = fmodf(t * 0.25f, 1.0f);
      for (int i = 0; i < LED_COUNT; i++) out[i] = 0;
      if (ph < 0.4f) { out[0] = out[1] = 0xFF0000; }
      else if (ph < 0.5f) { out[0] = out[1] = 0xFF0000; out[2] = 0xFF9000; }
      else if (ph < 0.9f) { out[3] = out[4] = 0x00FF20; }
      else { out[2] = 0xFF9000; }
    } break;
    case 14:  // Vlny – azurová/purpurová
      for (int i = 0; i < LED_COUNT; i++) {
        float k = 0.5f + 0.5f * sinf(t * 2.2f - i * 0.9f);
        out[i] = rgbLerp(0x00D0FF, 0xFF00C0, k);
        out[i] = rgbScale(out[i], 0.25f + 0.75f * k);
      }
      break;
    case 15: {  // Disco – změna barev do rytmu 120 BPM
      static int lastBeat = -1;
      int beat = (int)(t * 2.0f);
      float ph = t * 2.0f - beat;
      if (beat != lastBeat) { lastBeat = beat; for (int i = 0; i < LED_COUNT; i++) fxCol[i] = hsv(frand()); }
      for (int i = 0; i < LED_COUNT; i++) out[i] = rgbScale(fxCol[i], 1 - ph * 0.8f);
    } break;
    case 16:  // Vánoce – červeno-zelené třpytky
      for (int i = 0; i < LED_COUNT; i++) {
        float k = 0.55f + 0.45f * sinf(t * 2.5f + i * 1.7f);
        uint32_t base = ((i + (int)(t * 0.5f)) % 2) ? 0xFF0000 : 0x00C010;
        out[i] = rgbScale(base, k);
        if (frand() < dt * 0.6f) out[i] = 0xFFFFC0;
      }
      break;
    case 17:  // Barva
      for (int i = 0; i < LED_COUNT; i++) out[i] = cfg.ledColor;
      break;
    case 18: {  // Náklon – barva z náklonu desky (MPU6050)
      if (!imu.present) { for (int i = 0; i < LED_COUNT; i++) out[i] = hsv(t * 0.15f); break; }
      Tilt tl = imuTilt();         // světlo jde na nižší stranu jako kulička v Pohybu a ve hrách
      float h = (tl.x + 90) / 180.0f;
      float v = clampf(0.25f + (tl.y + 45) / 90.0f, 0.1f, 1);
      float pos = clampf((tl.x + 30) / 60.0f, 0, 1) * (LED_COUNT - 1);
      for (int i = 0; i < LED_COUNT; i++) {
        float k = clampf(1.2f - fabsf(i - pos) * 0.55f, 0.15f, 1);
        out[i] = hsv(h, 1, v * k);
      }
    } break;
    default:
      for (int i = 0; i < LED_COUNT; i++) out[i] = 0;
  }
}

// ------------------------------------------------------------ engine
void ledsBegin() {
  strip.begin();
  strip.clear();
  strip.show();
  for (int i = 0; i < LED_COUNT; i++) ledBase[i] = 0;
}
void ledsSetOwner(LedOwner o) {
  owner = o;
  if (o == LO_APP) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = 0;
}
LedOwner ledsOwner() { return owner; }
void ledsClear() { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = 0; }
void ledsFlash(uint32_t c, uint16_t ms) { flashCol = c; flashMs = ms; flashT0 = millis(); }
void ledsAccent(uint32_t c) {
  // přechod z aktuální barvy na novou zleva doprava
  accentFrom = accentTo;
  accentTo = c;
  accentT0 = millis();
}
void ledsBoot(float t) { bootT = t; }
void ledsRemote(uint8_t mode) { remoteMode = mode <= 2 ? mode : 0; }
uint8_t ledsRemoteMode() { return remoteMode; }
void ledsRemotePixel(int i, uint32_t c) {
  if (i < 0 || i >= LED_COUNT) return;
  if (remoteMode != 1) for (int k = 0; k < LED_COUNT; k++) remotePix[k] = ledOut[k];   // navázat na to, co svítí
  remotePix[i] = c & 0xFFFFFF;
  remoteMode = 1;
}

void ledsUpdate() {
  uint32_t now = millis();
  uint32_t c[LED_COUNT];
  if (bootT >= 0) {
    // úvodní animace: duhová vlna zleva doprava a doznění
    for (int i = 0; i < LED_COUNT; i++) {
      float k = clampf(bootT * 2.2f - i * 0.18f, 0, 1);
      float fade = bootT > 0.7f ? clampf((1 - bootT) / 0.3f, 0, 1) : 1;
      c[i] = hsv(i * 0.2f + bootT, 1, k * fade);
    }
    if (bootT >= 1) bootT = -1;
  } else if (owner == LO_APP) {
    for (int i = 0; i < LED_COUNT; i++) c[i] = ledBase[i];
  } else if (owner == LO_SHOW || (owner == LO_MENU && cfg.menuLed == 1)) {
    ledEffectRender(cfg.ledEffect, now, LED_SPEEDS[cfg.ledSpeed % 5], c);
  } else if (owner == LO_MENU && cfg.menuLed == 0) {
    // jemné "dýchání" barvou vybrané aplikace, změna se přelije zleva doprava
    float br = 0.10f + 0.22f * (0.5f + 0.5f * sinf(now / 1000.0f * 2 * PI / 3.2f));
    float s = (now - accentT0) / 350.0f;
    for (int i = 0; i < LED_COUNT; i++) {
      float k = clampf(s * 1.6f - i * 0.15f, 0, 1);
      uint32_t col = rgbLerp(accentFrom, accentTo, easeOutCubic(k));
      float pulse = (k > 0 && k < 1) ? 0.6f : 0;   // jiskra na čele přechodu
      c[i] = rgbScale(col, br + pulse);
    }
  } else {
    for (int i = 0; i < LED_COUNT; i++) c[i] = 0;
  }
  if (bootT < 0 && remoteMode == 1) for (int i = 0; i < LED_COUNT; i++) c[i] = remotePix[i];
  else if (bootT < 0 && remoteMode == 2) ledEffectRender(cfg.ledEffect, now, LED_SPEEDS[cfg.ledSpeed % 5], c);
  // záblesk (tep, skóre...)
  if (flashMs && remoteMode != 1) {
    float k = 1 - (float)(now - flashT0) / flashMs;
    if (k <= 0) flashMs = 0;
    else for (int i = 0; i < LED_COUNT; i++) c[i] = rgbMax(c[i], rgbScale(flashCol, k * k));
  }
  // jas: uživatelské nastavení x strop (LED jsou na 3V3; s WiFi ještě nižší kvůli brownoutu)
  float cap = telemetryOn() ? 0.30f : 0.60f;
  float k = cfg.ledBright / 100.0f * cap;
  for (int i = 0; i < LED_COUNT; i++) ledOut[i] = c[i];
  if (cfg.ledCount == 1) {
    // starší deska s jedinou LED: aplikace kreslí na 5 „virtuálních“ LED, ukážeme tu nejjasnější
    // (kulička vodováhy, ukazatel, efekt…) – jinak by svítila jen levá krajní
    int best = 0, bestL = -1;
    for (int i = 0; i < LED_COUNT; i++) {
      int l = (int)((c[i] >> 16) & 255) + ((c[i] >> 8) & 255) + (c[i] & 255);
      if (l > bestL) { bestL = l; best = i; }
    }
    strip.setPixelColor(0, rgbScale(strip.gamma32(c[best]), k));
    for (int i = 1; i < LED_COUNT; i++) strip.setPixelColor(i, 0);
  } else {
    for (int i = 0; i < LED_COUNT; i++)
      strip.setPixelColor(i, rgbScale(strip.gamma32(c[i]), k));   // gama na barvu, jas lineárně
  }
  strip.show();
}
