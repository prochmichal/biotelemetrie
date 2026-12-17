// =====================================================================
//  app_fun.cpp – světelná show, hudba (Průlet je v Hrách, reakci měří Pistolník)
// =====================================================================
#include "apps.h"

// ================================================================= SVĚTELNÁ SHOW
class LightsApp : public App {
  float slide = 0;
public:
  const char *name() const override { return "Světla"; }
  const char *desc1() const override { return "5x RGB LED"; }
  const char *desc2() const override { return "policie, duha"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_LEDS; }
  uint32_t accent() const override { return 0xFF00FF; }
  bool allowSaver() const override { return true; }
  void enter() override { ledsSetOwner(LO_SHOW); uiHint(KD " efekt   " KB " rychlost   " KO " jas"); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) {
      cfg.ledEffect = (cfg.ledEffect + 1) % LED_EFFECT_COUNT; slide = 1; settingsSaveLater(); sfxClick(); return true;
    }
    if (e.key == K_ACT && e.type == EV_SHORT) { cfg.ledSpeed = (cfg.ledSpeed + 1) % 5; settingsSaveLater(); sfxClick(); return true; }
    if (e.key == K_ACT && e.type == EV_LONG) {
      // změna barvy pro efekty "Barva" a "Dýchání"
      static float h = 0.55f;
      h += 1.0f / 12;
      cfg.ledColor = hsv(h);
      settingsSaveLater();
      uiToast("Nová barva");
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) {
      static const uint8_t LV[] = {15, 30, 45, 70, 100};
      uint8_t i = 0;
      while (i < 5 && LV[i] <= cfg.ledBright) i++;
      cfg.ledBright = LV[i % 5];
      settingsSaveLater();
      char b[20];
      snprintf(b, sizeof(b), "Jas %u %%", cfg.ledBright);
      uiToast(b, 800);
      return true;
    }
    return false;
  }
  void update() override { slide = approach(slide, 0, 0.08f); }
  void draw() override {
    char b[16];
    snprintf(b, sizeof(b), "%u/%u", cfg.ledEffect + 1, LED_EFFECT_COUNT);
    uiHeader("Světelná show", b);
    int dx = lroundf(slide * 60);
    u8g2.setFont(FONT_TITLE);
    textC(64 + dx, 27, LED_EFFECT_NAMES[cfg.ledEffect]);
    // živý náhled 5 LED – velikost kotouče = jas, pod ním barva jako odstín
    for (int i = 0; i < LED_COUNT; i++) {
      int cx = 20 + i * 22, cy = 42;
      float lv = ledLevel(ledOut[i]);
      u8g2.drawCircle(cx, cy, 8);
      int r = lroundf(lv * 7);
      if (r > 0) u8g2.drawDisc(cx, cy, r);
      if (lv > 0.85f) for (int k = 0; k < 8; k++) {
        float a = k * PI / 4;
        u8g2.drawLine(cx + lroundf(10 * cosf(a)), cy + lroundf(10 * sinf(a)), cx + lroundf(12 * cosf(a)), cy + lroundf(12 * sinf(a)));
      }
    }
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 63, "rychlost");
    for (int i = 0; i < 5; i++) { if (i <= cfg.ledSpeed) u8g2.drawBox(34 + i * 5, 59, 4, 4); else u8g2.drawFrame(34 + i * 5, 59, 4, 4); }
    snprintf(b, sizeof(b), "jas %u%%", cfg.ledBright);
    textR(127, 63, b);
  }
};
static LightsApp lightsInst;
App &A_LIGHTS = lightsInst;

// ================================================================= HUDBA
#define NC5 523
#define NCs5 554
#define ND5 587
#define NDs5 622
#define NE5 659
#define NF5 698
#define NFs5 740
#define NG5 784
#define NGs5 831
#define NA5 880
#define NB5 932
#define NH5 988
#define NC6 1047
#define ND6 1175
#define NE6 1319
#define NF6 1397
#define NG6 1568
#define NA6 1760
#define NGs6 1661
#define NH6 1976
#define NA4 440
#define NH4 494

static const Note M_BDAY[] = {  // z původního FW (o oktávu výš – piezo je hlasitější)
  {NC5,200},{NC5,200},{ND5,400},{NC5,400},{NF5,400},{NE5,800},{NC5,200},{NC5,200},{ND5,400},{NC5,400},{NG5,400},{NF5,800},
  {NC5,200},{NC5,200},{NC6,400},{NA5,400},{NF5,400},{NE5,400},{ND5,800},{NB5,200},{NB5,200},{NA5,400},{NF5,400},{NG5,400},{NF5,800}};
static const Note M_ODA[] = {
  {NE5,300},{NE5,300},{NF5,300},{NG5,300},{NG5,300},{NF5,300},{NE5,300},{ND5,300},{NC5,300},{NC5,300},{ND5,300},{NE5,300},{NE5,450},{ND5,150},{ND5,600},
  {NE5,300},{NE5,300},{NF5,300},{NG5,300},{NG5,300},{NF5,300},{NE5,300},{ND5,300},{NC5,300},{NC5,300},{ND5,300},{NE5,300},{ND5,450},{NC5,150},{NC5,600}};
static const Note M_JINGLE[] = {
  {NE5,220},{NE5,220},{NE5,440},{NE5,220},{NE5,220},{NE5,440},{NE5,220},{NG5,220},{NC5,330},{ND5,110},{NE5,880},
  {NF5,220},{NF5,220},{NF5,330},{NF5,110},{NF5,220},{NE5,220},{NE5,220},{NE5,110},{NE5,110},{NE5,220},{ND5,220},{ND5,220},{NE5,220},{ND5,440},{NG5,440}};
static const Note M_KOROB[] = {
  {NE6,400},{NH5,200},{NC6,200},{ND6,400},{NC6,200},{NH5,200},{NA5,400},{NA5,200},{NC6,200},{NE6,400},{ND6,200},{NC6,200},
  {NH5,600},{NC6,200},{ND6,400},{NE6,400},{NC6,400},{NA5,400},{NA5,800},
  {ND6,600},{NF6,200},{NA6,400},{NG6,200},{NF6,200},{NE6,600},{NC6,200},{NE6,400},{ND6,200},{NC6,200},
  {NH5,400},{NH5,200},{NC6,200},{ND6,400},{NE6,400},{NC6,400},{NA5,400},{NA5,800}};
static const Note M_ELISE[] = {
  {NE6,150},{NDs5*2,150},{NE6,150},{NDs5*2,150},{NE6,150},{NH5,150},{ND6,150},{NC6,150},{NA5,450},
  {NC5,150},{NE5,150},{NA5,150},{NH5,450},{NE5,150},{NGs5,150},{NH5,150},{NC6,450},
  {NE5,150},{NE6,150},{NDs5*2,150},{NE6,150},{NDs5*2,150},{NE6,150},{NH5,150},{ND6,150},{NC6,150},{NA5,450},
  {NC5,150},{NE5,150},{NA5,150},{NH5,450},{NE5,150},{NC6,150},{NH5,150},{NA5,600}};
static const Note M_TWINKLE[] = {
  {NC5,350},{NC5,350},{NG5,350},{NG5,350},{NA5,350},{NA5,350},{NG5,700},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,350},{ND5,350},{NC5,700},
  {NG5,350},{NG5,350},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,700},{NG5,350},{NG5,350},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,700},
  {NC5,350},{NC5,350},{NG5,350},{NG5,350},{NA5,350},{NA5,350},{NG5,700},{NF5,350},{NF5,350},{NE5,350},{NE5,350},{ND5,350},{ND5,350},{NC5,700}};

struct Song { const char *name; const Note *n; uint16_t len; };
#define SONG(nm, arr) {nm, arr, sizeof(arr) / sizeof(arr[0])}
static const Song SONGS[] = {
  SONG("Všechno nejlepší", M_BDAY), SONG("Óda na radost", M_ODA), SONG("Rolničky", M_JINGLE),
  SONG("Korobejniki", M_KOROB), SONG("Pro Elišku", M_ELISE), SONG("Blikej, hvězdičko", M_TWINKLE),
};
static const uint8_t SONG_N = sizeof(SONGS) / sizeof(SONGS[0]);

uint8_t musicSongCount() { return SONG_N; }
const char *musicSongName(uint8_t i) { return i < SONG_N ? SONGS[i].name : ""; }
void musicPlay(int i) {
  if (i < 0 || i >= SONG_N) { melodyStop(); return; }
  melodyStart(SONGS[i].n, SONGS[i].len, false, 75);
}

static const char *const NOTE_CZ[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "B", "H"};

class MusicApp : public App {
  uint8_t sel = 0;          // SONG_N = theremin
  uint16_t lastFreq = 0;
  uint32_t noteMs = 0;
  float thF = 0;
public:
  const char *name() const override { return "Hudba"; }
  const char *desc1() const override { return "melodie piezem"; }
  const char *desc2() const override { return "a theremin"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_MUSIC; }
  uint32_t accent() const override { return 0xFF6000; }
  void enter() override { ledsSetOwner(LO_APP); uiHint(KD " další   " KO "/" KB " hraj / stop"); }
  void exit() override { melodyStop(); toneHold(0); }
  bool onEvent(const Event &e) override {
    if (e.key == K_DOWN && e.type == EV_PRESS) {
      melodyStop(); toneHold(0);
      sel = (sel + 1) % (SONG_N + 1);
      uiTransition(3);
      return true;
    }
    if (sel < SONG_N && (e.key == K_OK || e.key == K_ACT) && e.type == EV_PRESS) {
      if (melodyActive()) melodyStop(); else melodyStart(SONGS[sel].n, SONGS[sel].len, false, 75);
      return true;
    }
    return sel == SONG_N && e.key == K_OK;
  }
  static int midiOf(float f) { return f > 20 ? (int)lroundf(12 * log2f(f / 440.0f)) + 69 : -1; }
  void update() override {
    uint16_t f = soundFreq();
    if (sel == SONG_N) {
      // theremin: výška tónu z náklonu (MPU6050) nebo z blízkosti prstu
      bool play = touch.touched || touch.forced || (imu.present && keyHeld(K_ACT));
      float target = imu.present ? 523 * powf(2, clampf((imuTilt().y + 40) / 80.0f, 0, 1) * 2) : 400 + touch.strength * 1600;
      thF = approach(thF < 1 ? target : thF, target, 0.05f);
      float vib = 1 + 0.008f * sinf(millis() * 0.035f);
      toneHold(play ? (uint16_t)(thF * vib) : 0, 70);
      f = play ? thF : 0;
    }
    if (f != lastFreq && f) { noteMs = millis(); }
    lastFreq = f;
    int md = midiOf(f);
    float k = expf(-(millis() - noteMs) / 250.0f);
    for (int i = 0; i < LED_COUNT; i++) {
      if (md < 0) { ledBase[i] = rgbScale(hsv(millis() / 4000.0f + i * 0.1f), 0.06f); continue; }
      uint32_t c = hsv((md % 12) / 12.0f);
      int center = (md % 12) * (LED_COUNT - 1) / 11;
      float d = fabsf(i - center);
      ledBase[i] = rgbScale(c, clampf(0.15f + k * (1 - d * 0.3f), 0.05f, 1));
    }
  }
  void drawKeyboard(int md) {
    // 2 oktávy (C5..H6) – 14 bílých kláves
    static const int8_t WHITE[7] = {0, 2, 4, 5, 7, 9, 11};
    const int X = 1, Y = 44, KW = 9, KH = 19;
    for (int o = 0; o < 2; o++)
      for (int w = 0; w < 7; w++) {
        int x = X + (o * 7 + w) * KW;
        int note = 72 + o * 12 + WHITE[w];
        if (note == md) u8g2.drawBox(x, Y, KW - 1, KH);
        else u8g2.drawFrame(x, Y, KW, KH);
      }
    static const int8_t BLK[5] = {1, 3, 6, 8, 10};
    static const int8_t BPOS[5] = {1, 2, 4, 5, 6};
    for (int o = 0; o < 2; o++)
      for (int b = 0; b < 5; b++) {
        int x = X + (o * 7 + BPOS[b]) * KW - 3;
        int note = 72 + o * 12 + BLK[b];
        u8g2.setDrawColor(note == md ? 0 : 1);
        u8g2.drawBox(x, Y, 6, 11);
        u8g2.setDrawColor(note == md ? 1 : 0);
        u8g2.drawFrame(x, Y, 6, 11);
        u8g2.setDrawColor(1);
        if (note == md) u8g2.drawFrame(x, Y, 6, 11);
      }
  }
  void draw() override {
    char b[24];
    bool th = sel == SONG_N;
    snprintf(b, sizeof(b), "%u/%u", sel + 1, SONG_N + 1);
    uiHeader(th ? "Theremin" : "Hudba", b);
    u8g2.setFont(FONT_BOLD);
    if (th) u8g2.drawUTF8(0, 22, imu.present ? "nakloň desku + dotyk" : "přibližuj prst k senzoru");
    else u8g2.drawUTF8(0, 22, SONGS[sel].name);
    uint16_t f = th ? (lastFreq) : soundFreq();
    int md = midiOf(f);
    if (md >= 0) {
      snprintf(b, sizeof(b), "%s%d", NOTE_CZ[md % 12], md / 12 - 1);
      u8g2.setFont(FONT_BIG);
      u8g2.drawUTF8(0, 40, b);
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "%u Hz", f);
      u8g2.drawUTF8(34, 40, b);
    } else {
      u8g2.setFont(FONT_TINY);
      u8g2.drawUTF8(0, 36, th ? "ticho" : (melodyActive() ? "" : "dotkni se = hraj"));
    }
    if (!th && melodyActive()) {
      float pr = (float)melodyPos() / SONGS[sel].len;
      drawBar(70, 31, 57, 6, pr);
    }
    if (th && f) {   // vlna s délkou podle výšky tónu
      int prev = 0;
      for (int x = 0; x < 56; x++) {
        int v = lroundf(5 * sinf(x * f / 2200.0f * 2 * PI / 4 + millis() * 0.02f));
        if (x) u8g2.drawLine(70 + x - 1, 34 + prev, 70 + x, 34 + v);
        prev = v;
      }
    }
    drawKeyboard(md);
  }
};
static MusicApp musicInst;
App &A_MUSIC = musicInst;

// ================================================================= HAPTIKA
// Vibrační motor (IO2 -> BSS138) řízený PWM 20 kHz: intenzita = střída.
static const HapSeg H_TIK[] = {{255, 255, 50}};
static const HapSeg H_DVOJ[] = {{255, 255, 60}, {0, 0, 90}, {255, 255, 60}};
static const HapSeg H_NOTIF[] = {{110, 110, 140}, {0, 0, 90}, {170, 170, 140}, {0, 0, 90}, {255, 255, 220}};
static const HapSeg H_TEP[] = {{255, 255, 120}, {0, 0, 80}, {160, 160, 100}, {0, 0, 557}};   // 857 ms = 70 tepů/min
static const HapSeg H_NABEH[] = {{0, 255, 1300}, {0, 0, 400}};
static const HapSeg H_DOBEH[] = {{255, 0, 1300}, {0, 0, 400}};
static const HapSeg H_VLNA[] = {{30, 255, 700}, {255, 30, 700}};
static const HapSeg H_STUPNE[] = {{64, 64, 500}, {0, 0, 200}, {128, 128, 500}, {0, 0, 200}, {192, 192, 500}, {0, 0, 200}, {255, 255, 500}, {0, 0, 600}};
static const HapSeg H_SOS[] = {
  {255, 255, 240}, {0, 0, 240}, {255, 255, 240}, {0, 0, 240}, {255, 255, 240}, {0, 0, 720},
  {255, 255, 720}, {0, 0, 240}, {255, 255, 720}, {0, 0, 240}, {255, 255, 720}, {0, 0, 720},
  {255, 255, 240}, {0, 0, 240}, {255, 255, 240}, {0, 0, 240}, {255, 255, 240}, {0, 0, 1200}};
static const HapSeg H_ALARM[] = {{255, 255, 140}, {0, 0, 60}};
static const HapSeg H_METRO[] = {{255, 255, 60}, {0, 0, 440}};
static const HapSeg H_MOTOR[] = {{255, 255, 300}, {200, 200, 300}, {0, 0, 900}};

struct HapFx { const char *name; const char *info; const HapSeg *s; uint8_t n; bool loop; };
static const HapFx HFX[] = {
  {"Tik", "krátký impulz 50 ms", H_TIK, 1, false},
  {"Dvojklik", "2 impulzy, mezera 90 ms", H_DVOJ, 3, false},
  {"Notifikace", "3 rostoucí impulzy", H_NOTIF, 5, false},
  {"Srdeční tep", "lub-dub 70 tepů/min", H_TEP, 4, true},
  {"Náběh", "PWM 0 -> 100 %", H_NABEH, 2, true},
  {"Doběh", "PWM 100 -> 0 %", H_DOBEH, 2, true},
  {"Vlna", "plynulé dýchání", H_VLNA, 2, true},
  {"Stupně", "25/50/75/100 % střídy", H_STUPNE, 8, true},
  {"SOS", "Morseova abeceda", H_SOS, 18, true},
  {"Alarm", "rychlé pulzy", H_ALARM, 2, true},
  {"Metronom", "120 úderů/min", H_METRO, 2, true},
  {"Tep z PPG", "vibruje s tvým tepem", nullptr, 0, true},
  {"Můj rytmus", "nahraj ťukáním na dotyk", nullptr, 0, true},
};
static const uint8_t HFX_N = sizeof(HFX) / sizeof(HFX[0]);

class HapticApp : public App {
  uint8_t sel = 0;
  bool playing = false;
  uint8_t rec = 0;              // 0 nic, 1 nahrávám
  uint32_t recT0 = 0, lastEdge = 0;
  bool recDown = false;
  HapSeg recSeg[24];
  uint8_t recN = 0;
  uint32_t lastBeat = 0;
  float spin = 0;
  float strength() const { return cfg.hapStrength / 100.0f; }
  void play() {
    const HapFx &f = HFX[sel];
    if (sel == HFX_N - 1) { if (recN) hapticPlay(recSeg, recN, true, strength()); else { uiToast("Nejdřív nahraj rytmus"); return; } }
    else if (f.s) hapticPlay(f.s, f.n, f.loop, strength());
    playing = f.loop || sel >= HFX_N - 2;
  }
  void stop() { hapticStop(); playing = false; }
  void recEdge(bool down, uint32_t t) {
    if (recN >= 23) return;
    uint32_t d = t - lastEdge;
    if (d > 0) recSeg[recN++] = {(uint8_t)(recDown ? 255 : 0), (uint8_t)(recDown ? 255 : 0), (uint16_t)min<uint32_t>(d, 3000)};
    lastEdge = t;
    recDown = down;
  }
public:
  const char *name() const override { return "Haptika"; }
  const char *desc1() const override { return "vibrační motor"; }
  const char *desc2() const override { return "PWM efekty"; }
  const char *category() const override { return "VÝSTUPY"; }
  uint8_t icon() const override { return IC_HAPTIC; }
  uint32_t accent() const override { return 0xB040FF; }
  void enter() override {
    playing = false; rec = 0;
    ledsSetOwner(LO_APP);
    uiHint(KD " efekt   " KO " hraj/stop   " KB " síla");
  }
  void exit() override { hapticStop(); if (sel == HFX_N - 2) signalsSetPpgLed(0); }
  bool onEvent(const Event &e) override {
    if (rec) {
      if (e.key == K_OK && e.type == EV_PRESS) { recEdge(true, e.t); vibrate(2000); return true; }
      if (e.key == K_OK && e.type == EV_RELEASE) { recEdge(false, e.t); hapticStop(); return true; }
      return e.key != K_UP;
    }
    if (e.key == K_DOWN && (e.type == EV_PRESS || e.type == EV_REPEAT)) {
      stop();
      sel = (sel + 1) % HFX_N;
      signalsSetPpgLed(sel == HFX_N - 2 ? 1 : 0);
      sfxClick();
      return true;
    }
    if (e.key == K_ACT && e.type == EV_SHORT) {
      static const uint8_t ST[4] = {25, 50, 75, 100};
      uint8_t i = 0;
      while (i < 4 && ST[i] <= cfg.hapStrength) i++;
      cfg.hapStrength = ST[i % 4];
      settingsSaveLater();
      char b[20];
      snprintf(b, sizeof(b), "Síla %u %%", cfg.hapStrength);
      uiToast(b, 800);
      if (playing) play();
      return true;
    }
    if (e.key == K_ACT && e.type == EV_LONG && sel == HFX_N - 1) {
      stop(); rec = 1; recT0 = millis(); lastEdge = recT0; recDown = false; recN = 0;
      uiToast("Ťukej na senzor 5 s", 1200);
      return true;
    }
    if (e.key == K_OK && e.type == EV_PRESS) {
      if (playing) stop();
      else if (sel == HFX_N - 1 && !recN) { rec = 1; recT0 = millis(); lastEdge = recT0; recDown = false; recN = 0; uiToast("Ťukej na senzor 5 s", 1200); }
      else play();
      return true;
    }
    return false;
  }
  void update() override {
    uint32_t now = millis();
    if (rec && now - recT0 > 5000) {
      if (recDown) recEdge(false, now);
      recEdge(false, now + 400);   // pauza na konci smyčky
      rec = 0;
      hapticStop();
      if (recN > 1) { uiToast("Nahráno - přehrávám"); play(); }
      else uiToast("Nic nenahráno");
    }
    // "Tep z PPG": vibrace synchronní s detekovaným tepem
    if (playing && sel == HFX_N - 2 && ppgBeat.count != lastBeat) {
      lastBeat = ppgBeat.count;
      static const HapSeg B[] = {{255, 255, 120}, {0, 0, 80}, {150, 150, 90}};
      hapticPlay(B, 3, false, strength());
    }
    float lv = hapticLevel();
    spin += lv * dtS * 40;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(0xB040FF, clampf(lv * LED_COUNT - i, 0, 1) * 0.8f + 0.02f);
  }
  void drawEnvelope(const HapSeg *sg, uint8_t n, int x, int y, int w, int h) {
    uint32_t tot = 0;
    for (uint8_t i = 0; i < n; i++) tot += sg[i].ms;
    if (!tot) return;
    uint32_t acc = 0;
    int px0 = x;
    for (uint8_t i = 0; i < n; i++) {
      int px1 = x + (int)((acc + sg[i].ms) * (uint32_t)w / tot);
      int ya = y + h - 1 - sg[i].a * (h - 1) / 255, yb = y + h - 1 - sg[i].b * (h - 1) / 255;
      u8g2.drawLine(px0, ya, max(px0, px1 - 1), yb);
      if (i + 1 < n) { int yn = y + h - 1 - sg[i + 1].a * (h - 1) / 255; u8g2.drawVLine(px1, min(yb, yn), abs(yb - yn) + 1); }
      acc += sg[i].ms;
      px0 = px1;
    }
  }
  void draw() override {
    char b[16];
    snprintf(b, sizeof(b), "%u/%u", sel + 1, HFX_N);
    uiHeader("Haptika", b);
    const HapFx &f = HFX[sel];
    u8g2.setFont(FONT_TITLE);
    u8g2.drawUTF8(0, 25, f.name);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(0, 33, rec ? "nahrávám... ťukej na senzor" : f.info);
    // motorek s excentrem – točí se podle výkonu
    float lv = hapticLevel();
    int mx = 112, my = 22;
    u8g2.drawCircle(mx, my, 9);
    int ex = mx + lroundf(5 * cosf(spin)), ey = my + lroundf(5 * sinf(spin));
    u8g2.drawDisc(ex, ey, 3);
    if (lv > 0.05f) for (int k = 0; k < 3; k++) {
      int o = 12 + k * 3 + ((millis() / 60) % 2);
      u8g2.drawVLine(mx - o, my - 3 + k, 6 - 2 * k);
      u8g2.drawVLine(mx + o, my - 3 + k, 6 - 2 * k);
    }
    // průběh intenzity (obálka PWM)
    const int GX = 0, GY = 38, GW = 128, GH = 17;
    drawDottedH(GX, GX + GW - 1, GY + GH - 1);
    const HapSeg *sg = f.s;
    uint8_t n = f.n;
    if (sel == HFX_N - 1) { sg = recSeg; n = recN; }
    if (sel == HFX_N - 2) { static const HapSeg B[] = {{255, 255, 60}, {0, 0, 120}, {150, 150, 45}, {0, 0, 600}}; sg = B; n = 4; }
    if (sg && n && !f.loop && sel < HFX_N - 2) {   // jednorázový efekt: dokresli klid za ním
      static HapSeg tmp[8];
      uint8_t k = 0;
      for (; k < n && k < 7; k++) tmp[k] = sg[k];
      tmp[k++] = {0, 0, 300};
      drawEnvelope(tmp, k, GX, GY, GW, GH);
    } else if (sg && n) drawEnvelope(sg, n, GX, GY, GW, GH);
    if (rec) {
      float pr = (millis() - recT0) / 5000.0f;
      drawBar(0, GY + 2, 128, 8, pr);
    }
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "PWM %d %%", (int)lroundf(lv * 100));
    u8g2.drawUTF8(0, 63, b);
    snprintf(b, sizeof(b), "síla %u %%", cfg.hapStrength);
    textR(127, 63, b);
    if (playing) chip(50, 56, "HRAJE", true);
  }
};
static HapticApp hapticInst;
App &A_HAPTIC = hapticInst;
