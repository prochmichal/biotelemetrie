// =====================================================================
//  Lekce 05 – Zvuky
//  Po zapnutí deska zahraje znělku (tři stoupající tóny). Dokud držíš
//  BTN1, zní tón 1000 Hz (zkouška alarmu). BTN2 zahraje Ódu na radost.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PiezoBuzz, BTN1...)

// frekvence not v hertzích (5. oktáva – piezo zní ve vyšších tónech hlasitěji)
const int NOTA_C5 = 523;
const int NOTA_D5 = 587;
const int NOTA_E5 = 659;
const int NOTA_F5 = 698;
const int NOTA_G5 = 784;

// znělka po zapnutí: pole se třemi tóny
const int znelka[] = {NOTA_C5, NOTA_E5, NOTA_G5};

// Óda na radost (L. van Beethoven): tóny a k nim délky v ms
const int melodie[] = {
  NOTA_E5, NOTA_E5, NOTA_F5, NOTA_G5, NOTA_G5, NOTA_F5, NOTA_E5, NOTA_D5,
  NOTA_C5, NOTA_C5, NOTA_D5, NOTA_E5, NOTA_E5, NOTA_D5, NOTA_D5,
  NOTA_E5, NOTA_E5, NOTA_F5, NOTA_G5, NOTA_G5, NOTA_F5, NOTA_E5, NOTA_D5,
  NOTA_C5, NOTA_C5, NOTA_D5, NOTA_E5, NOTA_D5, NOTA_C5, NOTA_C5
};
const int delky[] = {
  400, 400, 400, 400, 400, 400, 400, 400,
  400, 400, 400, 400, 600, 200, 800,
  400, 400, 400, 400, 400, 400, 400, 400,
  400, 400, 400, 400, 600, 200, 800
};
// počet not = velikost celého pole / velikost jednoho prvku
const int POCET_NOT = sizeof(melodie) / sizeof(melodie[0]);

// tlačítko BTN1 s ošetřením zákmitů (jako v lekci 03)
const unsigned long ZAKMITY = 50;
int minule1 = HIGH;
unsigned long zmena1 = 0;

void setup() {
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);

  for (int i = 0; i < 3; i++) {          // i postupně 0, 1, 2
    tone(PiezoBuzz, znelka[i], 120);     // hraj tón číslo i po dobu 120 ms
    delay(150);                          // počkej, než dozní (+ krátká mezera)
  }
}

void loop() {
  unsigned long ted = millis();

  // --- BTN1: tón zní, dokud tlačítko držíš ---
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {
      tone(PiezoBuzz, 1000);     // stisk: tón bez délky zní, dokud ho nevypneme
    } else {
      noTone(PiezoBuzz);         // puštění: ticho
    }
  }

  // --- BTN2: zahraj melodii ---
  if (digitalRead(BTN2) == LOW) {
    for (int i = 0; i < POCET_NOT; i++) {
      tone(PiezoBuzz, melodie[i], delky[i] - 50);   // o 50 ms kratší -> noty se neslijí
      delay(delky[i]);                              // počkej celou délku noty
    }
  }
}
