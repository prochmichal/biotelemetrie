// Ledky – 5 RGB LED WS2812 zespodu desky (0 = vlevo ... 4 = vpravo), knihovna Adafruit NeoPixel
// Potřebuje knihovnu Adafruit NeoPixel (Správce knihoven).
#include <Biotelemetrie.h>
#include <Adafruit_NeoPixel.h>

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

void setup() {
  pixels.begin();
  pixels.setBrightness(40);              // 0-255, LED jsou hodně jasné
}

void loop() {
  for (int i = 0; i < 5; i++) {          // běžící červené světlo
    pixels.clear();
    pixels.setPixelColor(i, pixels.Color(255, 0, 0));
    pixels.show();
    delay(150);
  }
  if (digitalRead(BTN1) == LOW) {        // BTN1 = všechny zeleně
    pixels.fill(pixels.Color(0, 255, 0));
    pixels.show();
    delay(500);
  }
}
