// =====================================================================
//  Lekce 13 – Vodováha
//  Z akcelerometru spočítáme náklon desky ve stupních. Kulička na displeji
//  se kutálí na nižší stranu, LED ukazují náklon doleva/doprava, a když je
//  deska vodorovně, krátce zavibruje.
//  Potřebuje knihovny Adafruit MPU6050, U8g2 a Adafruit NeoPixel.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>      // názvy pinů, osyDesky(), naklonX(), naklonY()
#include <Adafruit_MPU6050.h>   // akcelerometr
#include <U8g2lib.h>            // displej
#include <Adafruit_NeoPixel.h>  // 5 RGB LED

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
Adafruit_MPU6050 mpu;

const float MERITKO = 2.0;          // o kolik bodů displeje se kulička posune na 1° náklonu
const float ROVNE = 1.5;            // [°] pod tímto náklonem je deska "vodorovně"
bool vodorovne = false;             // leží deska právě vodorovně?
unsigned long zacatekVibrace = 0;   // kdy jsme zapnuli vibrace [ms]

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();
  u8g2.setFont(u8g2_font_6x12_te);
  pixels.begin();
  pixels.setBrightness(40);
  pinMode(Vibrator, OUTPUT);

  if (!mpu.begin()) {               // senzor neodpověděl
    u8g2.clearBuffer();
    u8g2.setCursor(0, 12);
    u8g2.print("MPU6050 nenalezen");
    u8g2.sendBuffer();
    while (true) delay(100);
  }
  mpu.setFilterBandwidth(MPU6050_BAND_10_HZ);   // filtr přímo v čipu: kulička se netřese
}

void loop() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x;
  float y = a.acceleration.y;
  float z = a.acceleration.z;
  osyDesky(x, y, z);                // osy modulu -> osy desky

  float nx = naklonX(x, y, z);      // [°] > 0 = pravý okraj je níž
  float ny = naklonY(x, y, z);      // [°] > 0 = spodní okraj je níž

  hlidejVodorovnou(nx, ny);
  ukazLed(nx);
  kresli(nx, ny);
}

// Vodorovně = oba náklony pod ROVNE. Zpátky "nakřivo" až nad dvojnásobkem
// (hystereze) – jinak by vibrace cukala, když je deska právě na hranici.
void hlidejVodorovnou(float nx, float ny) {
  if (!vodorovne && abs(nx) < ROVNE && abs(ny) < ROVNE) {
    vodorovne = true;
    digitalWrite(Vibrator, HIGH);   // krátce zavibruj
    zacatekVibrace = millis();
  } else if (vodorovne && (abs(nx) > 2 * ROVNE || abs(ny) > 2 * ROVNE)) {
    vodorovne = false;
  }
  if (millis() - zacatekVibrace > 150) {
    digitalWrite(Vibrator, LOW);    // po 150 ms vibrace vypni
  }
}

// Vodorovně: všech 5 LED zeleně. Jinak svítí oranžově LED na nižší straně.
void ukazLed(float nx) {
  pixels.clear();
  if (vodorovne) {
    pixels.fill(pixels.Color(0, 255, 0));
  } else {
    int i = constrain(2 + (int)(nx / 8), 0, 4);   // každých 8° o jednu LED dál od středu
    pixels.setPixelColor(i, pixels.Color(255, 80, 0));
  }
  pixels.show();
}

// Kulička se kutálí na nižší stranu, uprostřed je terčík.
void kresli(float nx, float ny) {
  int kx = constrain(64 + nx * MERITKO, 5, 122);   // pravý okraj níž -> kulička doprava
  int ky = constrain(32 + ny * MERITKO, 5, 58);    // spodní okraj níž -> kulička dolů

  u8g2.clearBuffer();
  u8g2.drawCircle(64, 32, 8);       // terčík: sem patří kulička, když je deska rovně
  u8g2.drawDisc(kx, ky, 5);         // kulička

  u8g2.setCursor(0, 10);
  u8g2.print("X ");
  u8g2.print(nx, 1);
  u8g2.print("°");
  u8g2.setCursor(0, 63);
  u8g2.print("Y ");
  u8g2.print(ny, 1);
  u8g2.print("°");
  if (vodorovne) {
    u8g2.setCursor(68, 63);
    u8g2.print("Vodorovně");
  }
  u8g2.sendBuffer();
}
