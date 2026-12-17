// =====================================================================
//  Lekce 15 – Tep z prstu
//  Polož prst na senzor PPG vpravo dole. Na displeji uvidíš tepovou
//  frekvenci a křivku pulzu, deska s každým úderem srdce pípne a bliknou
//  LED. Potřebuje knihovny U8g2 a Adafruit NeoPixel.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>      // názvy pinů a ppg (tep, signál, prst, světlo)
#include <U8g2lib.h>            // displej
#include <Adafruit_NeoPixel.h>  // 5 RGB LED

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

const int SIRKA = 128;              // bodů křivky = šířka displeje
int krivka[SIRKA];                  // vzorky PPG [mV], krivka[SIRKA - 1] = nejnovější
int nejmin, nejmax;                 // nejmenší a největší hodnota v křivce
unsigned long posledniVzorek = 0;   // kdy jsme vzali vzorek do křivky [ms]
unsigned long posledniUder = 0;     // kdy byl poslední úder srdce [ms]
bool nabito = false;                // signál byl dole, čekáme na vzestup = úder
bool ledSviti = false;

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();
  pixels.begin();
  pixels.setBrightness(40);

  ppg.svetlo(PPG_CERVENA);          // svítíme do prstu červeně
  ppg.prst();                       // 1. volání změří plôšku bez prstu: teď na senzor nesahej
  for (int i = 0; i < SIRKA; i++) {
    krivka[i] = ppg.signal();       // křivku na začátku vyplníme aktuální hodnotou
  }
  ppg.tep();                        // spustí měření tepu na pozadí
}

void loop() {
  int tep = ppg.tep();              // tepů za minutu (0 = zatím nezměřeno)
  bool prst = ppg.prst();           // leží prst na senzoru?

  // 25× za sekundu: nový bod křivky, hledání úderu a překreslení displeje
  if (millis() - posledniVzorek >= 40) {
    posledniVzorek = millis();
    pridejVzorek(ppg.signal());
    if (prst) {
      hledejUder();
    }
    kresli(tep, prst);
  }

  // 100 ms po úderu LED zhasni
  if (ledSviti && millis() - posledniUder > 100) {
    pixels.clear();
    pixels.show();
    ledSviti = false;
  }
}

// Posune křivku o jeden bod doleva, nový vzorek dá na konec
// a najde nejmenší a největší hodnotu (pro měřítko i pro práh).
void pridejVzorek(int mv) {
  for (int i = 0; i < SIRKA - 1; i++) {
    krivka[i] = krivka[i + 1];
  }
  krivka[SIRKA - 1] = mv;

  nejmin = krivka[0];
  nejmax = krivka[0];
  for (int i = 1; i < SIRKA; i++) {
    if (krivka[i] < nejmin) nejmin = krivka[i];
    if (krivka[i] > nejmax) nejmax = krivka[i];
  }
  if (nejmax - nejmin < 100) {
    nejmax = nejmin + 100;          // bez prstu nezvětšuj šum přes celý displej
  }
}

// Úder = signál vystoupá nad 60 % rozkmitu poté, co byl pod 40 % (hystereze).
// Mezi dvěma údery musí být aspoň 300 ms (víc než 200 tepů/min neumíme).
void hledejUder() {
  int v = krivka[SIRKA - 1];
  int horni = nejmin + (nejmax - nejmin) * 60 / 100;
  int dolni = nejmin + (nejmax - nejmin) * 40 / 100;

  if (v < dolni) {
    nabito = true;
  }
  if (nabito && v > horni && millis() - posledniUder > 300) {
    nabito = false;
    posledniUder = millis();
    tone(PiezoBuzz, 1000, 30);                    // pípni
    pixels.fill(pixels.Color(255, 0, 0));         // blikni červeně
    pixels.show();
    ledSviti = true;
  }
}

// Nahoře tep (nebo nápověda), dole křivka pulzu.
void kresli(int tep, bool prst) {
  u8g2.clearBuffer();

  if (!prst) {
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.setCursor(0, 14);
    u8g2.print("Polož prst na senzor");
  } else if (tep == 0) {
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.setCursor(0, 14);
    u8g2.print("Měřím tep...");
  } else {
    u8g2.setFont(u8g2_font_helvB18_te);
    u8g2.setCursor(0, 19);
    u8g2.print(tep);
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.print(" tepů/min");
  }

  // srdíčko 150 ms po každém úderu
  if (prst && millis() - posledniUder < 150) {
    u8g2.drawDisc(115, 6, 4);
    u8g2.drawDisc(123, 6, 4);
    u8g2.drawTriangle(111, 8, 127, 8, 119, 17);
  }

  // křivka: hodnoty nejmin..nejmax roztáhneme na řádky 63..24 displeje
  for (int i = 1; i < SIRKA; i++) {
    int y1 = map(krivka[i - 1], nejmin, nejmax, 63, 24);
    int y2 = map(krivka[i], nejmin, nejmax, 63, 24);
    u8g2.drawLine(i - 1, y1, i, y2);
  }
  u8g2.sendBuffer();
}
