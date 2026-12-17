// =====================================================================
//  games.h – společné rozhraní her v aplikaci "Hry"
//
//  Hostitel (app_games.cpp) obstarává seznam her, úvodní kartu s ovládáním,
//  pauzu (BOOT), obrazovku konce hry a ukládání rekordů. Hra sama řeší jen
//  vlastní logiku a kreslení celé obrazovky 128x64.
//
//  Životní cyklus:  start() -> [update(dt) + draw() každý snímek] -> gameOver(skóre)
//  Po gameOver() hostitel dál volá update() i draw() (dohrání výbuchů apod.),
//  hra si sama hlídá, že už neběží herní logika. Když hra skončí, hostitel
//  zavolá stop() (vypnout trvalé tóny apod.).
//
//  Ovládání (desku držíš jako ovladač, displej k sobě):
//    K_UP   = BTN1 (horní tlačítko vlevo)    K_DOWN = BTN2 (dolní tlačítko vlevo)
//    K_OK   = dotyk plošky kolem PPG senzoru (vpravo dole)
//    K_ACT  = BOOT – vyhrazeno pro pauzu, hra ho nedostane
//    náklon = MPU6050 (gTiltX/gTiltY), sval = EMG (gEmg), tep = PPG (ppgBeat)
// =====================================================================
#pragma once
#include "core.h"

// co hra potřebuje (zobrazí se na úvodní kartě jako upozornění)
#define NEED_IMU  0x01   // náklon (MPU6050)
#define NEED_EMG  0x02   // elektrody EMG na svalu (jinak náhradní ovládání)
#define NEED_PPG  0x04   // prst na PPG senzoru

class Game {
public:
  virtual const char *name() const = 0;          // "Skokan"
  virtual const char *tagline() const = 0;       // krátký popis do seznamu (max ~22 znaků)
  // dva řádky ovládání pro úvodní kartu; lze použít značky KU KD KO (tlačítka/dotyk)
  virtual const char *ctl1() const = 0;
  virtual const char *ctl2() const { return ""; }
  virtual const char *unit() const { return ""; }  // jednotka skóre ("m", "Kč", "%"...)
  virtual bool lowerBetter() const { return false; } // rekord = nejnižší skóre (např. reakční čas v ms)
  virtual uint32_t accent() const { return 0x40FF00; }
  virtual uint8_t needs() const { return 0; }
  // volitelná varianta (např. ovládání EMG / tlačítka) – na úvodní kartě mění BTN2
  virtual const char *option() const { return nullptr; }
  virtual void nextOption() {}
  // animovaná ikona 32x32 pro seznam her (x, y = levý horní roh, t = ms)
  virtual void icon(int x, int y, uint32_t t) = 0;
  virtual void start() = 0;                       // nová hra (reset stavu)
  virtual void update(float dt) = 0;              // dt [s], max 0,05
  virtual void draw() = 0;                        // celá obrazovka
  virtual void onEvent(const Event &e) {}         // K_UP/K_DOWN/K_OK (PRESS/SHORT/LONG/REPEAT/RELEASE)
  virtual void stop() {}
};

// ------------------------------------------------ služby hostitele pro hry
void gameOver(uint32_t score, const char *title = nullptr);   // title např. "Zatčen!" (výchozí "Konec hry")
bool gameIsOver();                       // už bylo zavoláno gameOver()
uint32_t gameBest();                     // rekord právě hrané hry
void gameSaveProgress(uint32_t v);       // průběžně uloží rekord/postup (když je vyšší), hra běží dál
float gameTime();                        // sekundy od start()

// náklon desky vůči poloze při startu hry: -1..1 (±maxDeg), mrtvá zóna 2°
// gTiltX > 0 = pravý okraj dolů, gTiltY > 0 = horní okraj nahoru (míček se valí dolů po displeji)
// – stejná orientace jako imuTilt() a vodováha v aplikaci Pohyb
bool  gHasImu();
float gTiltX(float maxDeg = 25);
float gTiltY(float maxDeg = 25);
void  gTiltZero();                       // nová nulová poloha (hostitel volá při startu)

float gEmg();                            // síla svalu 0..1+ (vůči kalibraci EMG)
bool  gEmgCalibrated();
bool  gHeld(Key k);                      // klávesa je právě držená

// zvuk a vibrace (respektují nastavení Zvuky / Vibrace)
void gTone(uint16_t f, uint16_t ms, uint8_t vol = 40);
void gMelody(const Note *n, uint16_t count, uint8_t vol = 55);
void gVibe(uint16_t ms);
void gSfxCoin();
void gSfxJump();
void gSfxHit();
void gSfxBoom();
void gSfxLevel();

// LED (hostitel nastaví vlastníka LED na aplikaci, hra zapisuje do ledBase[])
void gLedsFill(uint32_t c);
void gLedsBar(float frac, uint32_t c, float dim = 0.04f);   // ukazatel 0..1 přes 5 LED

// otřes obrazovky: hra si posun přičte ke kreslení
void gShake(uint16_t ms, uint8_t amp = 2);
void gShakeOff(int &ox, int &oy);

// náhoda
uint32_t gRand(uint32_t n);              // 0..n-1
float gRandf(float a = 0, float b = 1);

// kreslení
bool gDither(int x, int y, float level); // 4x4 Bayer: true = rozsviť pixel pro jas level 0..1
void gHudNum(int x, int y, int32_t v, bool alignRight = false);   // malé číslo FONT_TINY
void gPanel(int x, int y, int w, int h); // černý obdélník s rámečkem (překryvné okno)

// ------------------------------------------------ seznam her
extern Game &G_SKOKAN;     // 1 plošinovka / běh se skoky
extern Game &G_RING;       // 2 bojová hra (box)
extern Game &G_RALLYE;     // 3 závody, pseudo-3D silnice
extern Game &G_MESTO;      // 4 3D město (raycasting), jízda autem, zakázky, policie
extern Game &G_VESMIR;     // 5 3D vesmírná bitva (drátové modely)
extern Game &G_BLUDISTE;   // 6 náklonové bludiště s kuličkou
extern Game &G_KOSTKY;     // 7 padající kostky (logická)
extern Game &G_PISTOLNIK;  // 8 souboj na rychlost (dotyk / EMG)
extern Game &G_SILAK;      // 9 siloměr (EMG / mačkání)
extern Game &G_BALON;      // 10 dechový balón – biofeedback z tepu (PPG)
extern Game &G_TRPELIVKA;  // 11 kuličky do jamek (náklon)
extern Game &G_CISNIK;     // 12 balancování tácu (náklon)
extern Game &G_PRISTANI;   // 13 přistání rakety (náklon = natočení, dotyk = motor)
extern Game &G_BOURAC;     // 14 rozbíjení zdi pálkou řízenou náklonem
extern Game &G_HAD;        // 15 had řízený náklonem
extern Game &G_STEHOVAK;   // 16 posouvání beden na místa (logická, chůze náklonem)
extern Game &G_PRULET;     // 17 let mezi branami (dotyk / tlačítka / EMG / náklon), dřív samostatná aplikace
extern Game &G_REAKCE;     // 18 reakční test, 5 pokusů (dotyk / tlačítko / EMG), dřív samostatná aplikace
extern Game &G_LODE;       // 19 Hvězdné lodě: 2D vesmírná střílečka (náklon / tlačítka)
#define GAME_COUNT 19      // id = pořadí v tomto seznamu (rekordy cfg.gameBest[id]); pořadí v menu určuje ORDER v app_games.cpp
