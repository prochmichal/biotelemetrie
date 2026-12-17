// =====================================================================
//  Lekce 02 – Blikání
//  Červená LED PPG senzoru bliká bez delay(): čas hlídáme funkcí millis().
//  Normálně bliká pomalu (jako alarm střední priority), dokud držíš BTN1,
//  bliká rychle (alarm vysoké priority). Tlačítko reaguje okamžitě.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PPG_R, BTN1...)

const unsigned long POMALU = 700;   // ms mezi přepnutími LED -> asi 0,7 bliknutí za sekundu
const unsigned long RYCHLE = 200;   // ms mezi přepnutími LED -> 2,5 bliknutí za sekundu

unsigned long posledniZmena = 0;    // kdy (v ms od zapnutí) jsme LED naposledy přepnuli
int stavLed = LOW;                  // LOW = nesvítí, HIGH = svítí

void setup() {
  pinMode(PPG_R, OUTPUT);    // červená LED = výstup
  pinMode(BTN1, INPUT);      // horní tlačítko = vstup (stisk = LOW)
}

void loop() {
  unsigned long ted = millis();        // kolik ms uběhlo od zapnutí desky

  unsigned long pauza = POMALU;        // normálně blikáme pomalu
  if (digitalRead(BTN1) == LOW) {      // tlačítko je stisknuté -> blikej rychle
    pauza = RYCHLE;
  }

  // Uplynula od posledního přepnutí celá pauza? Když ne, nic nedělej
  // a hned pokračuj dál – program nikde nečeká.
  if (ted - posledniZmena >= pauza) {
    posledniZmena = ted;               // zapamatuj si, kdy jsme přepnuli
    if (stavLed == LOW) {              // přepni stav: nesvítí <-> svítí
      stavLed = HIGH;
    } else {
      stavLed = LOW;
    }
    digitalWrite(PPG_R, stavLed);
  }
}
