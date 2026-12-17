// =====================================================================
//  Lekce 14 – Sériový plotter
//  Pravidelně (250× za sekundu) měříme signál PPG z prstu, vyhlazujeme ho
//  klouzavým průměrem a posíláme tři křivky do Sériového plotteru
//  (Nástroje -> Sériový plotter, v české verzi IDE "Sériový vykreslovač",
//  115200 Bd). Prst polož na senzor vpravo dole.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů (PPG, PPG_R...)

const unsigned long PERIODA_US = 4000;   // 4000 µs = 4 ms -> 250 vzorků za sekundu
const int KAZDY = 10;                    // do plotteru posíláme každý 10. vzorek (25 bodů/s)
const int N = 50;                        // kolik posledních vzorků si pamatujeme

int historie[N];                         // historie[N - 1] = nejnovější vzorek
unsigned long posledniVzorek = 0;        // kdy jsme měřili naposledy [µs]
int pocitadlo = 0;                       // počítá vzorky do dalšího odeslání

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);             // rozsviť červenou LED senzoru PPG
  posledniVzorek = micros();
}

void loop() {
  if (micros() - posledniVzorek >= PERIODA_US) {   // uplynuly 4 ms?
    posledniVzorek += PERIODA_US;                  // další vzorek přesně o 4 ms později
    int mv = analogReadMilliVolts(PPG);            // změř napětí PPG [mV]

    // posuň historii o jedno místo doleva (nejstarší vzorek vypadne)
    // a nový vzorek dej na konec
    for (int i = 0; i < N - 1; i++) {
      historie[i] = historie[i + 1];
    }
    historie[N - 1] = mv;

    // klouzavý průměr z 10 nejnovějších vzorků (10 × 4 ms = 40 ms)
    long soucet10 = 0;
    for (int i = N - 10; i < N; i++) {
      soucet10 += historie[i];
    }
    int prumer10 = soucet10 / 10;

    // klouzavý průměr ze všech 50 vzorků (50 × 4 ms = 200 ms)
    long soucet50 = 0;
    for (int i = 0; i < N; i++) {
      soucet50 += historie[i];
    }
    int prumer50 = soucet50 / N;

    // plotter ukazuje posledních 50 bodů -> posíláme 25 bodů za sekundu = 2 s záznamu
    pocitadlo++;
    if (pocitadlo >= KAZDY) {
      pocitadlo = 0;
      Serial.print("PPG:");
      Serial.print(mv);
      Serial.print(",prumer10:");
      Serial.print(prumer10);
      Serial.print(",prumer50:");
      Serial.println(prumer50);
    }
  }
}
