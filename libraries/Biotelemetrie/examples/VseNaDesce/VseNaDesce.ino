// VseNaDesce – ukázka všeho na desce: displej, 5 LED, akcelerometr, tep, tlačítka,
// dotyk, bzučák a vibrace. Potřebuje knihovny U8g2, Adafruit NeoPixel a Adafruit MPU6050.
#include <Biotelemetrie.h>
#include <U8g2lib.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_MPU6050.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
Adafruit_MPU6050 mpu;
bool mpuOk = false;
bool btn1Minule = false;

void setup() {
  Serial.begin(115200);
  u8g2.begin();
  u8g2.enableUTF8Print();
  pixels.begin();
  pixels.setBrightness(30);
  mpuOk = mpu.begin();
  pinMode(Vibrator, OUTPUT);
  pinMode(BTN1, INPUT);                  // tlačítka mají pull-up na desce, stisk = LOW
  pinMode(BTN2, INPUT);
}

void loop() {
  float nx = 0, ny = 0;
  if (mpuOk) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;
    osyDesky(x, y, z);
    nx = naklonX(x, y, z);
    ny = naklonY(x, y, z);
  }
  int tep = ppg.tep();
  bool prst = ppg.prst();

  bool btn1 = digitalRead(BTN1) == LOW;
  if (btn1 && !btn1Minule) tone(PiezoBuzz, 880, 80);   // BTN1 pípne (jen při stisku – tóny se řadí do fronty)
  btn1Minule = btn1;
  digitalWrite(Vibrator, digitalRead(BTN2) == LOW ? HIGH : LOW);   // BTN2 vibruje

  // LED: světlo jde na nižší stranu desky
  pixels.clear();
  int i = constrain(2 + (int)(nx / 10), 0, 4);
  pixels.setPixelColor(i, prst ? pixels.Color(255, 0, 0) : pixels.Color(0, 255, 0));
  pixels.show();

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 12);
  if (mpuOk) { u8g2.print("Náklon X "); u8g2.print(nx, 0); u8g2.print("° Y "); u8g2.print(ny, 0); u8g2.print("°"); }
  else u8g2.print("MPU6050 nenalezen");
  u8g2.setCursor(0, 28);
  if (!prst) u8g2.print("Polož prst na senzor");
  else if (tep) { u8g2.print("Tep: "); u8g2.print(tep); u8g2.print("/min"); }
  else u8g2.print("Měřím tep...");
  u8g2.setCursor(0, 44);
  u8g2.print("BTN1 pípá, BTN2 vibruje");
  u8g2.sendBuffer();

  Serial.printf("naklonX:%.1f,naklonY:%.1f,tep:%d,prst:%d\n", nx, ny, tep, prst);
  delay(30);
}
