// =====================================================================
//  Lekce 12 – Akcelerometr
//  Čteme zrychlení z MPU6050, převedeme ho na osy desky a v jednotkách g
//  ho ukazujeme na displeji. Když deskou prudce zatřeseš, pípne.
//  Potřebuje knihovny Adafruit MPU6050 a U8g2 (Správce knihoven).
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>      // názvy pinů a osyDesky()
#include <Adafruit_MPU6050.h>   // akcelerometr a gyroskop MPU6050
#include <U8g2lib.h>            // displej

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_MPU6050 mpu;           // objekt pro akcelerometr (adresa 0x68 na I2C)

const float JEDNO_G = 9.81;         // 1 g = 9,81 m/s²
const float PRAH_NARAZU = 2.5;      // [g] od kolika je to náraz

float x, y, z;                      // zrychlení v osách desky [g]
float celkem;                       // velikost zrychlení [g]
float silaNarazu = 0;               // vrchol posledního nárazu [g]
unsigned long casNarazu = 0;        // kdy začal poslední náraz [ms]
unsigned long posledniKresleni = 0; // kdy jsme naposledy kreslili [ms]

void setup() {
  Serial.begin(115200);
  u8g2.begin();
  u8g2.enableUTF8Print();           // print() umí češtinu
  u8g2.setFont(u8g2_font_6x12_te);

  if (!mpu.begin()) {               // senzor neodpověděl
    Serial.println("MPU6050 nenalezen - je modul zasunutý v SV12?");
    u8g2.clearBuffer();
    u8g2.setCursor(0, 12);
    u8g2.print("MPU6050 nenalezen");
    u8g2.setCursor(0, 26);
    u8g2.print("Zasuň modul do SV12");
    u8g2.sendBuffer();
    while (true) delay(100);        // dál nepokračuj
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);   // měř až ±8 g (výchozí je ±2 g)
}

void loop() {
  // 1) Přečti senzor – co nejčastěji, aby nám neutekl žádný náraz.
  sensors_event_t a, g, temp;       // a = zrychlení, g = gyroskop, temp = teplota
  mpu.getEvent(&a, &g, &temp);      // knihovna zapíše výsledky do a, g, temp
  x = a.acceleration.x;             // [m/s²] v osách MODULU
  y = a.acceleration.y;
  z = a.acceleration.z;
  osyDesky(x, y, z);                // teď v osách DESKY: X doprava, Y nahoru, Z ven z desky
  x = x / JEDNO_G;                  // m/s² -> g
  y = y / JEDNO_G;
  z = z / JEDNO_G;
  celkem = sqrt(x * x + y * y + z * z);   // délka vektoru zrychlení (v klidu 1 g)

  // 2) Náraz: nad prahem pípni (nejvýš jednou za sekundu) a zapamatuj si vrchol.
  if (celkem > PRAH_NARAZU) {
    if (millis() - casNarazu > 1000) {    // nový náraz
      tone(PiezoBuzz, 2000, 100);
      casNarazu = millis();
      silaNarazu = 0;
    }
    if (celkem > silaNarazu) {
      silaNarazu = celkem;                // největší hodnota během nárazu
    }
  }

  // 3) Displej stačí překreslit 5× za sekundu (jedno překreslení trvá asi 35 ms).
  if (millis() - posledniKresleni >= 200) {
    posledniKresleni = millis();
    kresli();
  }
}

// Celá obrazovka: tři osy, celkové zrychlení a poslední náraz.
void kresli() {
  u8g2.clearBuffer();
  radek("X ", x, 11);
  radek("Y ", y, 24);
  radek("Z ", z, 37);

  u8g2.setCursor(0, 50);
  u8g2.print("celkem ");
  u8g2.print(celkem, 2);
  u8g2.print(" g");

  u8g2.setCursor(0, 63);
  if (silaNarazu > 0) {
    u8g2.print("náraz ");
    u8g2.print(silaNarazu, 1);
    u8g2.print(" g");
  } else {
    u8g2.print("Zatřes deskou!");
  }
  u8g2.sendBuffer();
}

// Jeden řádek: název osy (String = text), číslo a sloupec od středu (1 g = 20 bodů).
void radek(String nazev, float hodnota, int yRadku) {
  u8g2.setCursor(0, yRadku);
  u8g2.print(nazev);
  u8g2.print(hodnota, 2);

  int delka = constrain(hodnota * 20, -40, 40);
  u8g2.drawVLine(86, yRadku - 9, 9);                    // čárka = 0 g
  if (delka > 0) {
    u8g2.drawBox(86, yRadku - 7, delka, 5);             // sloupec doprava
  } else {
    u8g2.drawBox(86 + delka, yRadku - 7, -delka, 5);    // sloupec doleva
  }
}
