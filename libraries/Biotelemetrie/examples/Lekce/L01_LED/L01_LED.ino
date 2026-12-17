// =====================================================================
//  Lekce 01 – Rozsviť LED
//  Rozsvítíme červenou LED PPG senzoru (vpravo dole) a tlačítkem BTN1
//  ji zhasneme. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PPG_R, BTN1...)

// setup() proběhne jednou po zapnutí nebo resetu desky
void setup() {
  pinMode(PPG_R, OUTPUT);    // pin s červenou LED bude VÝSTUP
  pinMode(BTN1, INPUT);      // horní tlačítko bude VSTUP (pull-up je na desce)
}

// loop() se pak opakuje pořád dokola
void loop() {
  if (digitalRead(BTN1) == LOW) {   // tlačítko je stisknuté (stisk = LOW)
    digitalWrite(PPG_R, LOW);       // zhasni
  } else {
    digitalWrite(PPG_R, HIGH);      // rozsviť (HIGH = 3,3 V na pinu)
  }
}
