// =====================================================================
//  Lekce 07 – Světelné efekty
//  Tři animace na 5 RGB LED: běžící světlo, duha a „dýchání“.
//  Horní tlačítko BTN1 přepíná efekty. Každý efekt je vlastní funkce
//  a běží bez delay() – čas hlídá millis(). Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>       // názvy pinů podle popisků na desce (WS2812, BTN1...)
#include <Adafruit_NeoPixel.h>   // knihovna pro RGB LED WS2812 (lekce 06)

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);   // 5 LED, 0 = vlevo ... 4 = vpravo

int efekt = 0;   // který efekt běží: 0 = běžící světlo, 1 = duha, 2 = dýchání

// ---------- Pomocná funkce: všech 5 LED jednou barvou ----------
void rozsvitVse(uint32_t barva) {
  pixels.fill(barva);
  pixels.show();
}

// ---------- Efekt 0: běžící světlo ----------
int pozice = 0;                  // která LED právě svítí
unsigned long casKroku = 0;      // kdy se světlo naposledy posunulo

void efektBeh() {
  if (millis() - casKroku < 150) {   // ještě neuběhlo 150 ms?
    return;                          // pak nic nedělej a vrať se do loop()
  }
  casKroku = millis();
  pixels.clear();                                             // všechny LED zhasni
  pixels.setPixelColor(pozice, pixels.Color(0, 150, 255));    // a jednu rozsviť
  pixels.show();
  pozice = pozice + 1;               // příště o LED dál
  if (pozice >= 5) {
    pozice = 0;                      // za poslední LED začni zase od první
  }
}

// ---------- Efekt 1: duha ----------
void efektDuha() {
  uint16_t odstin = millis() * 20;             // odstín se s časem posouvá (0–65535 pořád dokola)
  for (int i = 0; i < 5; i++) {
    uint16_t odstinLed = odstin + i * 13107;   // každá LED o pětinu barevného kruhu dál (65536 / 5)
    pixels.setPixelColor(i, pixels.gamma32(pixels.ColorHSV(odstinLed)));
  }
  pixels.show();
}

// ---------- Efekt 2: dýchání ----------
void efektDychani() {
  int faze = (millis() / 8) % 512;   // počítá 0, 1 ... 511 a znovu od 0; jedno kolo ≈ 4 s
  int jas = faze;                    // první polovina kola: jas roste 0 -> 255
  if (faze > 255) {
    jas = 511 - faze;                // druhá polovina: jas klesá 255 -> 0
  }
  rozsvitVse(pixels.Color(0, 0, pixels.gamma8(jas)));   // modře, s korekcí jasu
}

// ---------- Tlačítko: blok z lekce 03 zabalený do funkce ----------
const unsigned long ZAKMITY = 50;   // ms po změně tlačítka, kdy další změny ignorujeme
int minule1 = HIGH;                 // stav BTN1, který jsme naposledy uznali
unsigned long zmena1 = 0;           // kdy se BTN1 naposledy změnilo

// Vrátí true jen v okamžiku stisku BTN1 (jednou za stisk), jinak false.
bool stiskBTN1() {
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && millis() - zmena1 >= ZAKMITY) {   // změna, a ne zákmit
    zmena1 = millis();
    minule1 = stav1;
    if (stav1 == LOW) {    // tlačítko se právě stisklo
      return true;
    }
  }
  return false;
}

void setup() {
  pinMode(BTN1, INPUT);       // stisk = LOW (pull-up je na desce)
  pixels.begin();
  pixels.setBrightness(40);   // LED jsou velmi jasné, 40 z 255 stačí
}

void loop() {
  if (stiskBTN1()) {          // nový stisk -> další efekt
    efekt = efekt + 1;
    if (efekt > 2) {
      efekt = 0;
    }
  }

  if (efekt == 0) {
    efektBeh();
  } else if (efekt == 1) {
    efektDuha();
  } else {
    efektDychani();
  }
}
