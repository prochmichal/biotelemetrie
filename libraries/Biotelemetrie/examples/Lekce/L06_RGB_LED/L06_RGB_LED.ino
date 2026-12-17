// =====================================================================
//  Lekce 06 – Barevné LED
//  Mícháme barvy z červené, zelené a modré. Levé tři LED ukazují každou
//  složku zvlášť (R, G, B), pravé dvě LED výslednou smíchanou barvu.
//  BTN1 vybere další barvu z palety, BTN2 přepne jas.
//  Potřebuje knihovnu Adafruit NeoPixel (Správce knihoven).
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>       // názvy pinů podle popisků na desce (WS2812, BTN1...)
#include <Adafruit_NeoPixel.h>   // knihovna pro LED WS2812

// 5 LED na pinu WS2812, pořadí barev v LED je G-R-B, rychlost 800 kHz
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

// Paleta: barva číslo i má složky cervena[i], zelena[i], modra[i] (0–255)
//                     červená oranžová žlutá zelená tyrkys. modrá fialová bílá
const int cervena[] = {   255,     255,  255,     0,     0,     0,    160,  255};
const int zelena[]  = {     0,      80,  255,   255,   255,     0,      0,  255};
const int modra[]   = {     0,       0,    0,     0,   255,   255,    255,  255};
const int POCET_BAREV = sizeof(cervena) / sizeof(cervena[0]);   // 8 barev (lekce 05)

const int jasy[] = {5, 20, 60};   // úrovně jasu (LED jsou velmi jasné, víc než 60 netřeba)
const int POCET_JASU = sizeof(jasy) / sizeof(jasy[0]);

int barva = 0;              // index vybrané barvy v paletě
int jas = 1;                // index vybraného jasu (začneme na 20)
bool prekreslit = true;     // true = LED je potřeba znovu nastavit

// tlačítka s ošetřením zákmitů (jako v lekci 03)
const unsigned long ZAKMITY = 50;
int minule1 = HIGH;
unsigned long zmena1 = 0;
int minule2 = HIGH;
unsigned long zmena2 = 0;

void setup() {
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);
  pixels.begin();            // připrav pin a LED
}

void loop() {
  unsigned long ted = millis();

  // --- BTN1: další barva ---
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {
      barva = barva + 1;
      if (barva >= POCET_BAREV) {   // za poslední barvou začni znovu od první
        barva = 0;
      }
      prekreslit = true;
    }
  }

  // --- BTN2: další jas ---
  int stav2 = digitalRead(BTN2);
  if (stav2 != minule2 && ted - zmena2 >= ZAKMITY) {
    zmena2 = ted;
    minule2 = stav2;
    if (stav2 == LOW) {
      jas = jas + 1;
      if (jas >= POCET_JASU) {
        jas = 0;
      }
      prekreslit = true;
    }
  }

  // --- nastav LED, jen když se něco změnilo ---
  if (prekreslit) {
    prekreslit = false;
    int r = cervena[barva];
    int g = zelena[barva];
    int b = modra[barva];

    pixels.setBrightness(jasy[jas]);                  // jas nastav PŘED barvami
    pixels.setPixelColor(0, pixels.Color(r, 0, 0));   // LED 0: jen červená složka
    pixels.setPixelColor(1, pixels.Color(0, g, 0));   // LED 1: jen zelená složka
    pixels.setPixelColor(2, pixels.Color(0, 0, b));   // LED 2: jen modrá složka
    pixels.setPixelColor(3, pixels.Color(r, g, b));   // LED 3 a 4: všechno smíchané
    pixels.setPixelColor(4, pixels.Color(r, g, b));
    pixels.show();                                    // teprve teď se barvy pošlou do LED
  }
}
