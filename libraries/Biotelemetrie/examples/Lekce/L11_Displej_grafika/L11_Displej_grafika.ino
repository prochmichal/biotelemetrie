// =====================================================================
//  Lekce 11 – Displej: grafika
//  Ukazatel signálu PPG: číslo v mV, vodorovný sloupec se stupnicí a kruh,
//  který se nafukuje se signálem. Polož prst na PPG senzor (vpravo dole)
//  a pár sekund počkej – sloupec i kruh začnou pulzovat s tepem.
//  Potřebuje knihovnu U8g2. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>   // názvy pinů podle popisků na desce (PPG, PPG_R...)
#include <U8g2lib.h>         // knihovna pro displej

// OLED 128×64 s řadičem SH1106 na I²C (SDA 21, SCL 22)
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);    // červená LED PPG svítí do prstu (lekce 01)
  u8g2.begin();
  u8g2.enableUTF8Print();
}

void loop() {
  int mv = analogReadMilliVolts(PPG);        // signál PPG v mV (lekce 04)

  int sirka = map(mv, 0, 3000, 0, 124);      // mV -> délka sloupce v bodech
  sirka = constrain(sirka, 0, 124);          // nikdy mimo rámeček
  int polomer = map(mv, 0, 3000, 1, 14);     // mV -> poloměr kruhu
  polomer = constrain(polomer, 1, 14);

  u8g2.clearBuffer();

  // číslo nahoře
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 10);
  u8g2.print("PPG ");
  u8g2.print(mv);
  u8g2.print(" mV");

  // sloupec: rámeček a výplň
  u8g2.drawFrame(0, 14, 128, 14);            // x, y, šířka, výška
  u8g2.drawBox(2, 16, sirka, 10);            // výplň uvnitř rámečku

  // stupnice: 5 čárek po 750 mV (0, 750, 1500, 2250, 3000 mV)
  for (int i = 0; i <= 4; i++) {
    int x = 2 + i * 31;                      // 124 bodů / 4 dílky = 31 bodů na dílek
    u8g2.drawLine(x, 29, x, 32);             // svislá čárka
  }

  // kruh: obrys stojí, plný kruh uvnitř roste se signálem
  u8g2.drawCircle(111, 48, 15);
  u8g2.drawDisc(111, 48, polomer);

  // nápověda
  u8g2.setCursor(0, 47);
  u8g2.print("Polož prst");
  u8g2.setCursor(0, 60);
  u8g2.print("na senzor");

  u8g2.sendBuffer();
}
