// =====================================================================
//  Lekce 16 – EKG a EMG
//  Signál ze zesilovače EKG/EMG měříme 500× za sekundu. Odfiltrujeme
//  rušení 50 Hz, spočítáme sílu stahu svalu (obálku EMG) a ta ovládá LED
//  a zvuk. Práh hardwarového komparátoru nastavíš tlačítky BTN1 a BTN2.
//  Křivky: Nástroje -> Sériový plotter (115200 Bd).
//
//  BEZPEČNOST: s elektrodami na těle napájej desku JEN z notebooku
//  odpojeného od nabíječky nebo z powerbanky!
//  Potřebuje knihovnu Adafruit NeoPixel. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>      // názvy pinů (BioAmp, BioTHRS, BioINT...)
#include <Adafruit_NeoPixel.h>  // 5 RGB LED

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

const unsigned long PERIODA_US = 2000;   // 2000 µs = 2 ms -> 500 vzorků za sekundu
const int KAZDY = 10;                    // každý 10. vzorek (50× za sekundu) jde do plotteru
const int N = 10;                        // filtr 50 Hz: 10 vzorků = 20 ms = 1 perioda sítě
const int PRAH_SILY = 150;               // [mV] od této síly je sval "stažený" – nastav si
const int PLNA_SILA = 600;               // [mV] síla, při které svítí všech 5 LED
const int KROK_DAC = 4;                  // krok prahu komparátoru (4 × 12,9 mV ≈ 52 mV)

int historie[N];                         // posledních 10 vzorků pro filtr 50 Hz
float zaklad = 1650;                     // klidová hodnota signálu [mV]
float sila = 0;                          // obálka EMG = síla stahu [mV]
bool stah = false;                       // je sval právě stažený?
int prahDac = 150;                       // práh komparátoru 0–255 (150 ≈ 1,94 V)
bool nadPrahem = false;                  // komparátor hlásil "nad prahem" od posledního výpisu
bool btn1Minule = false;                 // pro hlídání stisku tlačítek (lekce 3)
bool btn2Minule = false;
unsigned long posledniVzorek = 0;        // kdy jsme měřili naposledy [µs]
int pocitadlo = 0;

void setup() {
  Serial.begin(115200);
  pixels.begin();
  pixels.setBrightness(40);
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);
  pinMode(BioINT, INPUT);                // výstup komparátoru (LOW = nad prahem)
  dacWrite(BioTHRS, prahDac);            // nastav práh komparátoru

  zaklad = analogReadMilliVolts(BioAmp);
  for (int i = 0; i < N; i++) {
    historie[i] = zaklad;
  }
  posledniVzorek = micros();
}

void loop() {
  if (micros() - posledniVzorek >= PERIODA_US) {   // uplynuly 2 ms?
    posledniVzorek += PERIODA_US;
    int mv = analogReadMilliVolts(BioAmp);         // signál EKG/EMG [mV]

    // 1) filtr 50 Hz: průměr posledních 10 vzorků = přesně 1 perioda sítě
    for (int i = 0; i < N - 1; i++) {
      historie[i] = historie[i + 1];
    }
    historie[N - 1] = mv;
    long soucet = 0;
    for (int i = 0; i < N; i++) {
      soucet += historie[i];
    }
    int cisty = soucet / N;

    // 2) klidová hodnota: velmi pomalý průměr (posun signálu sleduje asi za 1 s)
    zaklad = zaklad + (mv - zaklad) * 0.002;

    // 3) obálka EMG: o kolik se signál liší od klidu, vyhlazené (asi 0,1 s)
    sila = sila + (abs(mv - zaklad) - sila) * 0.02;

    // 4) komparátor: zachyť i krátký impuls mezi dvěma výpisy
    if (digitalRead(BioINT) == LOW) {
      nadPrahem = true;
    }

    // každých 20 ms: tlačítka, LED, zvuk a plotter
    pocitadlo++;
    if (pocitadlo >= KAZDY) {
      pocitadlo = 0;
      nastavPrah();
      svalLedZvuk();
      vypis(cisty);
    }
  }
}

// BTN1 zvedá a BTN2 snižuje práh komparátoru (reaguje jen na nový stisk).
void nastavPrah() {
  bool btn1 = digitalRead(BTN1) == LOW;
  bool btn2 = digitalRead(BTN2) == LOW;
  if (btn1 && !btn1Minule) {
    prahDac = constrain(prahDac + KROK_DAC, 0, 255);
    dacWrite(BioTHRS, prahDac);
  }
  if (btn2 && !btn2Minule) {
    prahDac = constrain(prahDac - KROK_DAC, 0, 255);
    dacWrite(BioTHRS, prahDac);
  }
  btn1Minule = btn1;
  btn2Minule = btn2;
}

// LED ukazují sílu stahu. Když síla překročí práh, deska pípne.
// Hystereze: stah začne nad PRAH_SILY a skončí až pod 70 % prahu.
void svalLedZvuk() {
  if (!stah && sila > PRAH_SILY) {
    stah = true;
    tone(PiezoBuzz, 880, 60);
  } else if (stah && sila < PRAH_SILY * 0.7) {
    stah = false;
  }

  int pocet = constrain(map(sila, 0, PLNA_SILA, 0, 5), 0, 5);   // kolik LED rozsvítit
  pixels.clear();
  for (int i = 0; i < pocet; i++) {
    if (stah) {
      pixels.setPixelColor(i, pixels.Color(255, 0, 0));   // stažený sval: červeně
    } else {
      pixels.setPixelColor(i, pixels.Color(0, 255, 0));   // jinak zeleně
    }
  }
  pixels.show();
}

// Pět křivek do Sériového plotteru.
void vypis(int cisty) {
  int komparator = 0;
  if (nadPrahem) {
    komparator = 500;                    // v grafu jako schod 0 / 500
  }
  nadPrahem = false;

  Serial.print("signal:");
  Serial.print(cisty);                   // signál bez rušení 50 Hz [mV]
  Serial.print(",sila:");
  Serial.print((int)sila);               // obálka EMG [mV]
  Serial.print(",prah:");
  Serial.print(PRAH_SILY);
  Serial.print(",prahDAC:");
  Serial.print(prahDac * 3300 / 255);    // práh komparátoru v mV
  Serial.print(",komparator:");
  Serial.println(komparator);
}
