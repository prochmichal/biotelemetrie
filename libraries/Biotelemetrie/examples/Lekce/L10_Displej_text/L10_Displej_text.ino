// =====================================================================
//  Lekce 10 – Displej: text
//  Stopky na displeji: BTN1 = start / stop, BTN2 = vynulovat (když stojí).
//  Hodí se na ruční měření tepu: počítej údery 15 s a vynásob je čtyřmi.
//  Potřebuje knihovnu U8g2 (Správce knihoven). Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (BTN1, BTN2...)
#include <U8g2lib.h>         // knihovna pro displej

// OLED 128×64 s řadičem SH1106 na I²C (SDA 21, SCL 22)
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

bool bezi = false;              // běží stopky?
unsigned long start = 0;        // kdy (millis) se stopky naposledy rozběhly
unsigned long namereno = 0;     // čas naměřený před posledním zastavením [ms]

// ---------- Tlačítka (funkce z lekcí 07 a 08) ----------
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

// ---------- Displej ----------
// Napíše text vodorovně doprostřed displeje; y = účaří (spodní hrana písmen)
void naStred(String text, int y) {
  int sirka = u8g2.getUTF8Width(text.c_str());   // šířka textu v bodech (aktuálním písmem)
  u8g2.setCursor((128 - sirka) / 2, y);
  u8g2.print(text);
}

void setup() {
  pinMode(BTN1, INPUT);         // stisk = LOW (pull-up je na desce)
  pinMode(BTN2, INPUT);
  u8g2.begin();                 // spusť displej
  u8g2.enableUTF8Print();       // print() umí česká písmena
}

void loop() {
  // --- tlačítka ---
  if (stiskBTN1()) {
    if (bezi) {
      namereno = namereno + (millis() - start);   // stop: přičti právě uběhlý úsek
      bezi = false;
    } else {
      start = millis();                           // start: začni měřit nový úsek
      bezi = true;
    }
  }
  if (stiskBTN2() && !bezi) {   // vynulovat jdou jen zastavené stopky
    namereno = 0;
  }

  // --- kolik je na stopkách ---
  unsigned long ms = namereno;
  if (bezi) {
    ms = ms + (millis() - start);
  }
  float sekundy = ms / 1000.0;

  String stav = "stojí";
  String napoveda = "BTN1 start  BTN2 nula";
  if (bezi) {
    stav = "běží";
    napoveda = "BTN1 stop";
  }

  // --- kreslení: vymaž paměť obrazu, nakresli, pošli na displej ---
  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_helvB10_te);          // nadpis: tučné písmo s češtinou
  u8g2.setCursor(0, 12);
  u8g2.print("Stopky");

  u8g2.setFont(u8g2_font_6x12_te);             // stav vpravo nahoře, zarovnaný k pravému okraji
  u8g2.setCursor(128 - u8g2.getUTF8Width(stav.c_str()), 12);
  u8g2.print(stav);

  u8g2.setFont(u8g2_font_logisoso28_tn);       // velké číslice (jen čísla, bez písmen)
  naStred(String(sekundy, 1), 48);             // čas s jedním desetinným místem doprostřed
  u8g2.setFont(u8g2_font_helvB10_te);
  u8g2.print(" s");                            // jednotka hned za číslem

  u8g2.setFont(u8g2_font_6x12_te);             // nápověda dole
  naStred(napoveda, 62);

  u8g2.sendBuffer();
}
