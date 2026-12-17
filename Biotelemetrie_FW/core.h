// =====================================================================
//  core.h – sdílené rozhraní všech modulů
// =====================================================================
#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include "config.h"

// ============================ Displej ============================
extern U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2;

#define FONT_TINY   u8g2_font_tiny5_te        // 5 px, popisky
#define FONT_SMALL  u8g2_font_helvR08_te      // běžný text
#define FONT_BOLD   u8g2_font_helvB08_te      // hlavičky
#define FONT_TITLE  u8g2_font_helvB10_te      // nadpisy karet
#define FONT_BIG    u8g2_font_helvB14_te      // velké nápisy
#define FONT_NUM16  u8g2_font_logisoso16_tn
#define FONT_NUM24  u8g2_font_logisoso24_tn
#define FONT_NUM32  u8g2_font_logisoso32_tn

// ============================ Čas / matematika ============================
extern uint32_t nowMs;   // millis() na začátku snímku
extern float    dtS;     // délka posledního snímku [s]

float clampf(float v, float lo, float hi);
float lerpf(float a, float b, float t);
float approach(float cur, float target, float tauS);   // plynulé přiblížení nezávislé na fps
float easeOutCubic(float t);
float easeInOutCubic(float t);
float easeOutBack(float t);
float wave01(float periodS, float phase = 0);           // 0..1 sinus podle času

// ============================ Nastavení (NVS) ============================
struct Settings {
  uint32_t magic;
  uint8_t  ledBright;     // jas LED [%]
  uint8_t  contrast;      // kontrast OLED 0..255
  uint8_t  sound;         // zvuky UI
  uint8_t  haptic;        // vibrační odezva
  uint8_t  beatBeep;      // pípání při tepu
  uint8_t  touchSens;     // 0 nízká, 1 střední, 2 vysoká
  uint8_t  saverMin;      // spořič displeje [min], 0 = vyp
  uint8_t  menuLed;       // 0 barva aplikace, 1 efekt show, 2 vypnuto
  uint8_t  ledEffect;     // vybraný efekt světelné show
  uint8_t  ledSpeed;      // 0..4
  uint8_t  ppgIR;         // 0 = červená, 1 = IR
  uint8_t  ppgSwFilt;     // 0 vyp, 1 DP 5 Hz, 2 PP 0,5–5 Hz
  uint8_t  jmp[5];        // osazené jumpery PPG zesilovače (bitová maska 3 pozic)
  uint8_t  ecgFilter;     // 0 surový, 1 filtrovaný
  uint8_t  gameCtl;       // ovládání hry Průlet (v aplikaci Hry)
  uint8_t  reactCtl;      // (nepoužito – Reakční test zrušen, reakci měří Pistolník v Hrách)
  uint32_t ledColor;      // barva efektu "Barva"
  float    emgBase, emgRest, emgMax;   // kalibrace EMG
  float    accOff[3];     // nula akcelerometru [g]
  float    gyrOff[3];     // nula gyroskopu [°/s]
  uint16_t best[4];       // rekordy dřívější aplikace Průlet podle ovládání (převedou se do gameBest)
  uint16_t bestReact[3];  // (nepoužito – dřívější Reakční test)
  uint8_t  serialPlot;    // posílat data do Arduino Serial Plotteru
  float    imuRot[9];     // matice: osy modulu -> osy desky (řádky = X, Y, Z desky)
  uint8_t  hapStrength;   // síla vibrací v aplikaci Haptika [%]
  float    spo2A;         // (nepoužito, starší model kalibrace)
  float    spo2K;         // kalibrace SpO2 = 110 - spo2K*R (nové položky vždy přidávat na konec)
  uint32_t gameBest[20];  // rekordy her v aplikaci Hry (index = id hry v games.h)
  uint8_t  tiltInvert;    // otočení os MPU6050: bit1 = osa vlevo-vpravo (X), bit2 = nahoru-dolů (Y); 1 = starší "obě"
  uint8_t  imuCfgVer;     // verze uložení os MPU (IMU_CFG_VER); starší nastavení převede imuMigrateSettings()
  uint8_t  ledCount;      // LED WS2812 na desce: 5 (nová deska) nebo 1 (starší deska); řetěz LED nejde přečíst
};
#define IMU_CFG_VER 0xA1   // od FW po 2.3: nová výchozí orientace modulu, nula před invertováním os
extern Settings cfg;
void settingsLoad();
void settingsDefaults();
void settingsSave();
void settingsSaveLater();     // uloží se se zpožděním (šetří flash)
void settingsTick();

// ============================ Vstupy ============================
enum Key : uint8_t { K_UP = 0, K_DOWN, K_OK, K_ACT, K_COUNT };  // BTN1, BTN2, dotyk, BOOT
enum EvType : uint8_t { EV_PRESS = 0, EV_SHORT, EV_LONG, EV_REPEAT, EV_RELEASE };
struct Event { Key key; EvType type; uint32_t t; };   // t = millis() vzniku (přesné měření reakce)

struct TouchInfo {
  volatile uint16_t raw;        // poslední hodnota touchRead
  volatile float    baseline;   // klidová hodnota (bez prstu)
  volatile uint16_t thrOn;      // mez pro "dotyk"
  volatile uint16_t thrOff;     // mez pro "uvolnění" (hystereze)
  volatile bool     touched;
  volatile float    strength;   // 0..1 – jak silně / blízko je prst
  volatile bool     forced;     // vynucený dotyk z ladicí konzole
  volatile uint32_t touchedSince;
};
extern TouchInfo touch;

void fxBegin();                  // vstupy + zvuk + vibrace (vlastní RTOS úloha)
bool inputPoll(Event &e);
void inputInject(Key k, EvType t);
void inputSuppressHeld();        // ignoruj právě držené klávesy až do puštění
bool keyHeld(Key k);
uint32_t inputIdleMs();
void touchRecalibrate();
void touchApplySensitivity();

// ============================ Zvuk / vibrace ============================
struct Note { uint16_t f; uint16_t ms; };
void tonePlay(uint16_t f, uint16_t ms, uint8_t vol = 60);
void toneHold(uint16_t f, uint8_t vol = 60);   // trvalý tón (theremin), f = 0 vypne
void melodyStart(const Note *n, uint16_t count, bool loop = false, uint8_t vol = 70);
void sfxPlay(const Note *n, uint16_t count, uint8_t vol = 50);   // krátký efekt (nepřeruší hudbu)
void melodyStop();
bool melodyActive();
uint16_t melodyPos();
uint16_t soundFreq();            // právě hrající frekvence
void sfxClick();
void sfxOk();
void sfxBack();
void sfxError();
void sfxSuccess();
void sfxBeat();
void vibrate(uint16_t ms);
void vibratePattern(uint8_t pulses, uint16_t onMs, uint16_t offMs);
void hapticTick();
// Haptický engine: motor řízený PWM (IO2), sekvence lineárních úseků intenzity
struct HapSeg { uint8_t a, b; uint16_t ms; };     // intenzita a -> b (0..255) během ms
void hapticPlay(const HapSeg *s, uint8_t n, bool loop = false, float strength = 1.0f);
void hapticStop();
bool hapticActive();
float hapticLevel();          // aktuální výkon motoru 0..1
uint8_t hapticSegment();

// ============================ LED ============================
enum LedOwner : uint8_t { LO_MENU = 0, LO_APP, LO_SHOW };
extern uint32_t ledBase[LED_COUNT];      // aplikace zapisují sem (LO_APP)
void ledsBegin();
void ledsUpdate();
void ledsSetOwner(LedOwner o);
LedOwner ledsOwner();
void ledsClear();
void ledsFlash(uint32_t rgb, uint16_t ms);
void ledsAccent(uint32_t rgb);
void ledsBoot(float t);                  // úvodní animace 0..1
extern const char *const LED_EFFECT_NAMES[];
extern const uint8_t LED_EFFECT_COUNT;
extern const float LED_SPEEDS[5];
void ledEffectRender(uint8_t id, uint32_t tMs, float speed, uint32_t *out);
uint32_t rgb(uint8_t r, uint8_t g, uint8_t b);
uint32_t rgbScale(uint32_t c, float k);
uint32_t rgbLerp(uint32_t a, uint32_t b, float t);
uint32_t rgbMax(uint32_t a, uint32_t b);
uint32_t hsv(float h, float s = 1, float v = 1);   // h 0..1
float ledLevel(uint32_t c);                         // 0..1 jas barvy (pro náhled)
void ledsRemote(uint8_t mode);           // web: 0 = LED řídí deska, 1 = vlastní barvy, 2 = efekt
uint8_t ledsRemoteMode();
void ledsRemotePixel(int i, uint32_t c);
extern uint32_t ledOut[LED_COUNT];                  // co právě svítí (pro OLED a web)

// ============================ Biosignály ============================
struct Ring16 {
  int16_t buf[RING_LEN];
  volatile uint32_t w = 0;
  inline void push(int16_t v) { buf[w & (RING_LEN - 1)] = v; __sync_synchronize(); w = w + 1; }
  inline int16_t at(uint32_t i) const { return buf[i & (RING_LEN - 1)]; }
};
extern Ring16 rPpg;    // PPG [mV] (po SW filtru)
extern Ring16 rBio;    // EKG/EMG surový [mV]
extern Ring16 rEcg;    // EKG filtrovaný [mV, kolem 0]
extern Ring16 rEmg;    // obálka EMG [mV]
extern Ring16 rAna;    // analogový vstup [mV]
extern Ring16 rDig;    // digitální vstup 0/1
extern Ring16 rTouch;  // touchRead (50 Hz)

struct BeatInfo {
  volatile uint32_t count;      // počet detekovaných úderů
  volatile uint32_t lastIdx;    // index vzorku posledního úderu
  volatile uint32_t lastMs;
  volatile float    bpm;        // 0 = neplatné
  volatile uint16_t rr[32];     // RR intervaly [ms]
  volatile uint8_t  rrHead, rrN;
  volatile uint32_t markIdx[8]; // indexy posledních úderů pro značky v grafu
  volatile uint8_t  markHead;
};
extern BeatInfo ppgBeat, ecgBeat;

struct SigStatus {
  volatile float ppgMin, ppgMax;  // obálka PPG [mV]
  volatile bool  ppgFinger;       // prst na senzoru (dotyková plôška)
  volatile bool  ppgSettling;     // zesilovač se ustaluje / saturace
  volatile float bioMin, bioMax;
  volatile bool  leadOff;         // elektrody nepřipojené (saturace)
  volatile float emgEnv;          // obálka [mV]
  volatile float emgPct;          // 0..1+ vůči kalibraci
  volatile float dacThrMv;        // práh komparátoru [mV]
  volatile bool  bioInt;          // stav výstupu komparátoru (true = nad prahem)
  volatile float anaMv;
  // SpO2 (postupné měření červená -> IR, poměr AC amplitud = ratio of ratios)
  volatile float spo2;            // [%], 0 = zatím nic
  volatile float spo2R;           // poměr R
  volatile uint8_t spo2Phase;     // 0 ustálení R, 1 měření R, 2 ustálení IR, 3 měření IR
  volatile uint8_t spo2Beats;     // změřené údery v aktuální fázi
  volatile uint8_t spo2Msg;       // 0 ok, 1 saturace (sniž zisk), 2 slabý signál
  volatile bool ppgLedIr;         // právě svítí IR
};
extern SigStatus sig;

enum CompSrc : uint8_t { CMP_OFF = 0, CMP_PPG, CMP_BIO };
void signalsBegin();
void signalsSetPpgLed(uint8_t mode);   // 0 vyp, 1 s prstem, 2 trvale, 3 SpO2 (střídá R/IR)
uint8_t signalsPpgLedMode();
// ladicí události SpO2 pro sériovou konzoli (typ 'b' úder, 'p' změna fáze, 'r' výsledek)
struct Spo2Dbg { char type; uint8_t phase, cnt, clip, flag; float v, v2; };
bool signalsSpo2Dbg(Spo2Dbg &e);
float spo2FromR(float R);              // SpO2 [%] z poměru R podle kalibrace
bool spo2Calibrate(int refPct);        // aktuální R odpovídá refPct (např. z referenčního oxymetru)
void signalsSetComparator(CompSrc s);
void signalsSetAnalogPin(uint8_t pin); // 0 = nevzorkovat
// Osciloskop: rychlý záznam vstupu (úloha na jádře 0), časová základna rychlejší než 250 Hz
#define SCOPE_N 256
struct ScopeCap { int16_t mv[SCOPE_N]; float periodUs; uint32_t seq; };   // periodUs = naměřená perioda
void scopeCapture(uint8_t pin, uint32_t periodUs);   // periodUs 0 = zastavit
bool scopeGet(ScopeCap &out);                        // kopie posledního hotového záznamu, false = zatím žádný
float scopePeriodUs();                               // naměřená perioda posledního záznamu (ladění)
void signalsSetDacGen(uint8_t mode);   // 0 vyp, 1.. tvary
void signalsSetPwmGen(uint16_t hz);    // 0 = vyp
void signalsSetDigital(bool on);
void signalsResetBeats();
void emgCalibStart();                  // spustí kalibraci (klid -> max)
uint8_t emgCalibPhase();               // 0 nic, 1 klid, 2 zatni, 3 hotovo
float emgCalibProgress();
void emgCalibClear();
uint32_t sampleIndex();                // aktuální index vzorku (= rPpg.w)
extern const char *const DACGEN_NAMES[];
extern const uint8_t DACGEN_COUNT;

struct DigInfo {
  volatile uint32_t edges;
  volatile float freq, duty;
  volatile bool level;
  volatile bool noisy;    // pomalý/analogový signál dělal záplavu hran -> přerušení dočasně vypnuté
};
extern DigInfo dig;
void signalsUpdate();   // volá se ze smyčky

// ============================ MPU6050 ============================
#define IMU_HIST 256
struct ImuState {
  bool present;
  uint8_t whoami;
  float ax, ay, az;          // [g]
  float gx, gy, gz;          // [°/s]
  float amag;                // |a| [g]
  float temp;                // [°C]
  float roll, pitch, yaw;    // [°]
  float intRate;             // přerušení INT za sekundu
  uint32_t samples;
  uint32_t steps;
  float cadence;             // kroků/min
  uint32_t lastStepMs;
  uint32_t fallEvents, freeFalls;
  uint32_t lastFallMs;
  float peakG;
  int16_t hx[IMU_HIST], hy[IMU_HIST], hz[IMU_HIST], hm[IMU_HIST];   // [mg], 100 Hz
  uint32_t hw;
  uint8_t calib;             // 0 nic, 1 probíhá
  float am[3];               // zrychlení v osách MODULU [g]
  float amLp[3];             // totéž vyhlazené (pro průvodce orientací)
};
extern ImuState imu;
bool imuBegin();
void imuUpdate();
void imuZero();
void imuResetSteps();
void imuDefaultRotation();
bool imuSetOrientation(const float *flat, const float *tiltRight);   // průvodce orientací
void imuMigrateSettings();   // převod nastavení os uloženého starším FW (volá settingsLoad)
void imuReleaseIntPin(bool release);   // osciloskop na IO34: MPU přestane budit svůj INT

// Náklon desky [°] v souřadnicích displeje – JEDINÁ společná orientace os pro Pohyb, hry i LED.
// Kladný směr = kam se po displeji skutálí kulička, tj. na nižší okraj desky:
//   x > 0 = pravý okraj níž -> doprava,  y > 0 = spodní okraj níž (horní nahoru) -> dolů.
// Už obsahuje matici modulu (cfg.imuRot) i Nastavení -> IMU horizontální / IMU vertikální.
// Kdo kreslí náklon na displej nebo LED, bere ho odsud – pak jedno nastavení os platí všude.
struct Tilt { float x, y; };
Tilt imuTilt();

// ============================ UI ============================
// Klávesové značky v textu nápověd
#define KU "\x01"   // BTN1 (horní)
#define KD "\x02"   // BTN2 (dolní)
#define KO "\x03"   // dotyk
#define KB "\x04"   // BOOT

void uiBegin();
void uiHeader(const char *title, const char *right = nullptr);
void uiHint(const char *text, uint16_t ms = 2600);
void uiHintClear();
void uiToast(const char *text, uint16_t ms = 1300);
void uiDrawOverlays();
void uiTransition(uint8_t kind);   // 1 = zoom do aplikace, 2 = zpět do menu, 3 = posun
void uiCompose();
void uiFrameDone();
void uiScreenshot();
void uiStatusIcons(int xr);

int  textW(const char *s);
void textC(int cx, int y, const char *s);
void textR(int xr, int y, const char *s);
int  hintText(int x, int y, const char *s);
void drawKeyGlyph(int x, int y, Key k);
void fillRectS(int x, int y, int w, int h);
void frameRectS(int x, int y, int w, int h);
void rboxS(int x, int y, int w, int h, int r);
void rframeS(int x, int y, int w, int h, int r);
void drawDashedH(int x0, int x1, int y, int on = 2, int off = 2);
void drawDottedH(int x0, int x1, int y);
void drawRing(int cx, int cy, int r, float frac, int thick = 2);
void drawHeart(int cx, int cy, float s);
void drawIcon(uint8_t id, int x, int y, uint32_t t);
void drawSprite(const char *const *rows, int h, int x, int y, bool flipX = false);
void drawCheck(int x, int y);
void drawCross(int x, int y);
void drawThickLine(int x0, int y0, int x1, int y1);
void drawWifiIcon(int x, int y);
// Graf z kruhového bufferu: n vzorků končících indexem end, autoscale (lo/hi se plynule přizpůsobí)
void drawTrace(const Ring16 &r, uint32_t end, int n, int x, int y, int w, int h,
               float &lo, float &hi, float minSpan, bool autoscale = true);
int  traceY(float v, int y, int h, float lo, float hi);
void pushClip(int x0, int y0, int x1, int y1);
void popClip();
void drawCube(int cx, int cy, float size, float rx, float ry, float rz);
int  chip(int x, int y, const char *s, bool inv = false);   // štítek, vrací šířku
void drawBar(int x, int y, int w, int h, float frac);        // vodorovný ukazatel
void drawProgressDots(int cx, int y, int n, int active);

// pozice ikony na kartě menu (zoom přechod do aplikace z ní vychází)
#define CARD_ICON_X  5
#define CARD_ICON_Y  15
#define CARD_ICON_S  34

enum IconId : uint8_t {
  IC_HEART = 0, IC_ECG, IC_EMG, IC_IMU, IC_TOUCH, IC_SCOPE, IC_LOGIC, IC_GAME,
  IC_REACT, IC_LEDS, IC_MUSIC, IC_WIFI, IC_SETTINGS, IC_INFO, IC_HAPTIC, IC_GAMES, IC_COUNT
};

// ============================ Aplikace ============================
class App {
public:
  virtual const char *name() const = 0;
  virtual const char *desc1() const { return ""; }
  virtual const char *desc2() const { return ""; }
  virtual const char *category() const { return ""; }
  virtual uint8_t icon() const = 0;
  virtual uint32_t accent() const { return 0x00C0FF; }
  virtual void enter() {}
  virtual void exit() {}
  virtual void update() {}
  virtual void draw() = 0;
  virtual bool onEvent(const Event &e) { return false; }  // true = zpracováno
  virtual bool allowSaver() const { return false; }
  virtual bool touchHaptic() const { return true; }   // cvaknout vibrací při dotyku (screensEvent)
};
extern App *const APPS[];
extern const uint8_t APP_COUNT;
void appOpen(App *a);
void appBack();
App *appCurrent();
bool appInMenu();
void appOpenIndex(uint8_t i);
void menuSelect(uint8_t i);

// ============================ Hudba (pro web) ============================
uint8_t musicSongCount();
const char *musicSongName(uint8_t i);
void musicPlay(int i);   // -1 = stop

// ============================ Telemetrie ============================
void telemetryStart();
void telemetryCmd(char *q);            // "klic=hodnota&..." jako /cmd (i ze sériové konzole)
void telemetryStop();
bool telemetryOn();
void telemetryLoop();
uint8_t telemetryClients();
const char *telemetrySsid();
const char *telemetryUrl();
uint32_t telemetryBytes();
extern char remoteMsg[96];
extern uint32_t remoteMsgUntil;
