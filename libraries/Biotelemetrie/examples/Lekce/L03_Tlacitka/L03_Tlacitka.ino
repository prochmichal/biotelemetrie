// =====================================================================
//  Lekce 03 – Tlačítka
//  BTN1 zapíná a vypíná červenou LED PPG senzoru (jeden stisk = jedno
//  přepnutí), BTN2 přepíná mezi trvalým svícením a blikáním.
//  Stisky jsou ošetřené proti zákmitům. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PPG_R, BTN1, BTN2...)

const unsigned long ZAKMITY = 50;    // ms po změně tlačítka, kdy další změny ignorujeme
const unsigned long BLIKANI = 250;   // ms mezi přepnutími LED při blikání

bool zapnuto = false;     // má LED vůbec svítit? (true = ano, false = ne)
bool blika = false;       // false = svítí trvale, true = bliká

int minule1 = HIGH;               // stav BTN1, který jsme naposledy uznali (HIGH = puštěno)
unsigned long zmena1 = 0;         // kdy se BTN1 naposledy změnilo
int minule2 = HIGH;               // totéž pro BTN2
unsigned long zmena2 = 0;

unsigned long posledniBliknuti = 0;   // časovač blikání (jako v lekci 02)
bool faze = false;                    // ve které půlce bliknutí jsme (true = rozsvíceno)

void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);      // stisk = LOW (pull-up je na desce)
  pinMode(BTN2, INPUT);
}

void loop() {
  unsigned long ted = millis();

  // --- BTN1: zapnout / vypnout ---
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {   // změna, a ne zákmit
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {        // tlačítko se právě stisklo (změna HIGH -> LOW)
      zapnuto = !zapnuto;      // přepni: true <-> false
    }
  }

  // --- BTN2: svítit / blikat ---
  int stav2 = digitalRead(BTN2);
  if (stav2 != minule2 && ted - zmena2 >= ZAKMITY) {
    zmena2 = ted;
    minule2 = stav2;
    if (stav2 == LOW) {
      blika = !blika;
    }
  }

  // --- časovač blikání ---
  if (ted - posledniBliknuti >= BLIKANI) {
    posledniBliknuti = ted;
    faze = !faze;
  }

  // --- co má LED právě teď dělat ---
  if (!zapnuto) {
    digitalWrite(PPG_R, LOW);      // vypnuto -> tma
  } else if (blika) {
    digitalWrite(PPG_R, faze);     // bliká (true = HIGH, false = LOW)
  } else {
    digitalWrite(PPG_R, HIGH);     // svítí trvale
  }
}
