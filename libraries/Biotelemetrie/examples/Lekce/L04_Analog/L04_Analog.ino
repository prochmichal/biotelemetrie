// =====================================================================
//  Lekce 04 – Měříme napětí
//  Červená LED PPG senzoru svítí do prstu, fotodioda měří prošlé světlo.
//  Program 10× za sekundu změří napětí signálu PPG a pošle ho do počítače:
//  v milivoltech, ve voltech a v procentech rozsahu.
//  Otevři Nástroje -> Sériový monitor a nastav rychlost 115200.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PPG, PPG_R...)

const unsigned long PERIODA = 100;   // ms mezi měřeními (10 měření za sekundu)
unsigned long posledniMereni = 0;    // kdy jsme naposledy měřili

void setup() {
  Serial.begin(115200);              // zapni sériovou linku do počítače (115200 bitů/s)
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);         // červená LED svítí do prstu
  Serial.println("Lekce 04: měříme napětí PPG");
}

void loop() {
  unsigned long ted = millis();
  if (ted - posledniMereni >= PERIODA) {          // je čas na další měření?
    posledniMereni = ted;

    int mv = analogReadMilliVolts(PPG);           // napětí na pinu PPG v milivoltech
    float volty = mv / 1000.0;                    // ve voltech – ".0" je nutné, jinak by vyšlo celé číslo
    int procenta = map(mv, 140, 2650, 0, 100);    // rozsah signálu 140–2650 mV -> 0–100 %

    Serial.print("PPG: ");
    Serial.print(mv);
    Serial.print(" mV = ");
    Serial.print(volty, 2);                       // 2 desetinná místa
    Serial.print(" V, úroveň ");
    Serial.print(procenta);
    Serial.println(" %");                         // println = na konci odřádkuj
  }
}
