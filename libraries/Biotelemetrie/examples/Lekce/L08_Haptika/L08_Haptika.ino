// =====================================================================
//  Lekce 08 – Vibrace
//  Vibrační motorek přehrává „tep“ (lub-dub, 60 tepů za minutu) bez delay().
//  BTN1 tep zapne / vypne, BTN2 přepíná sílu vibrace (PWM: slabá, střední,
//  silná) a novou sílu potvrdí krátkým ťuknutím. Výpis: Serial Monitor 115200.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (Vibrator, BTN1, BTN2...)

// ---------- Síla vibrace ----------
int sily[] = {110, 180, 255};   // slabá, střední, silná (0–255); první číslo si uprav podle kroku 3
int indexSily = 1;              // která síla je vybraná (začínáme střední)
int sila = 180;                 // síla, kterou se právě vibruje

// ---------- Vibrační vzor „tep“ ----------
unsigned long vzor[] = {100, 150, 100, 650};   // zap, vyp, zap, vyp [ms] -> dohromady 1 s = 60 tepů/min
const int delkaVzoru = sizeof(vzor) / sizeof(vzor[0]);   // počet položek vzoru (tady 4)
int krokVzoru = 0;              // kterou položku vzoru právě přehráváme
unsigned long casKroku = 0;     // kdy tahle položka začala
bool tepZapnuty = false;        // přehrává se vzor?

// Přehrává vzor: když aktuální položka skončila, přejde na další.
void prehravejVzor() {
  if (millis() - casKroku < vzor[krokVzoru]) {
    return;                         // aktuální položka ještě trvá
  }
  casKroku = millis();
  krokVzoru = krokVzoru + 1;        // další položka
  if (krokVzoru >= delkaVzoru) {
    krokVzoru = 0;                  // na konci vzoru začni znovu
  }
  if (krokVzoru % 2 == 0) {         // sudá položka (0, 2...) = vibruj
    ledcWrite(Vibrator, sila);
  } else {                          // lichá položka (1, 3...) = ticho
    ledcWrite(Vibrator, 0);
  }
}

// Krátké ťuknutí jako potvrzení (haptická odezva)
void tuknuti() {
  ledcWrite(Vibrator, sila);
  delay(80);                        // ~80 ms je nejkratší puls, který spolehlivě ucítíš
  ledcWrite(Vibrator, 0);
}

// ---------- Tlačítka (blok z lekce 03 zabalený do funkcí, jako v lekci 07) ----------
const unsigned long ZAKMITY = 50;   // ms po změně tlačítka, kdy další změny ignorujeme
int minule1 = HIGH;                 // stav BTN1, který jsme naposledy uznali
unsigned long zmena1 = 0;           // kdy se BTN1 naposledy změnilo
int minule2 = HIGH;                 // totéž pro BTN2
unsigned long zmena2 = 0;

// Vrátí true jen v okamžiku stisku BTN1
bool stiskBTN1() {
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && millis() - zmena1 >= ZAKMITY) {   // změna, a ne zákmit
    zmena1 = millis();
    minule1 = stav1;
    if (stav1 == LOW) {
      return true;
    }
  }
  return false;
}

// Vrátí true jen v okamžiku stisku BTN2
bool stiskBTN2() {
  int stav2 = digitalRead(BTN2);
  if (stav2 != minule2 && millis() - zmena2 >= ZAKMITY) {
    zmena2 = millis();
    minule2 = stav2;
    if (stav2 == LOW) {
      return true;
    }
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN1, INPUT);             // stisk = LOW (pull-up je na desce)
  pinMode(BTN2, INPUT);
  ledcAttach(Vibrator, 20000, 8);   // PWM na motorek: 20 kHz (neslyšíš), 8 bitů = síla 0–255
  ledcWrite(Vibrator, 0);           // motorek stojí
  sila = sily[indexSily];
}

void loop() {
  if (stiskBTN1()) {                // BTN1: tep zapnout / vypnout
    tepZapnuty = !tepZapnuty;
    if (tepZapnuty) {
      Serial.println("Tep zapnut");
      krokVzoru = 0;                // začni prvním „lub“
      casKroku = millis();
      ledcWrite(Vibrator, sila);
    } else {
      Serial.println("Tep vypnut");
      ledcWrite(Vibrator, 0);
    }
  }

  if (stiskBTN2()) {                // BTN2: další síla
    indexSily = indexSily + 1;
    if (indexSily > 2) {
      indexSily = 0;
    }
    sila = sily[indexSily];
    Serial.print("Síla: ");
    Serial.println(sila);
    if (!tepZapnuty) {
      tuknuti();                    // novou sílu hned ucítíš (při běžícím tepu ji ucítíš v něm)
    }
  }

  if (tepZapnuty) {
    prehravejVzor();
  }
}
