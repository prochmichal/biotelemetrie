// Displej – OLED 128x64 (řadič SH1106) s knihovnou U8g2, písmo s češtinou
// Potřebuje knihovnu U8g2 (Správce knihoven).
#include <Biotelemetrie.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);   // I2C: SDA 21, SCL 22

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();                // print() s češtinou
}

void loop() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);       // písmo 6x12 s háčky a čárkami
  u8g2.setCursor(0, 12);
  u8g2.print("Ahoj, Biotelemetrie!");
  u8g2.setCursor(0, 26);
  u8g2.print("Běžím už ");
  u8g2.print(millis() / 1000);
  u8g2.print(" s");
  u8g2.drawFrame(0, 34, 128, 30);
  u8g2.drawDisc(16 + (millis() / 20) % 96, 49, 6);
  u8g2.sendBuffer();
}
