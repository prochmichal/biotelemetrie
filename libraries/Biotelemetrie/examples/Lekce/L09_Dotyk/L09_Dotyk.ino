// =====================================================================
//  Lekce 09 – Dotykové tlačítko
//  Měděná ploška kolem PPG senzoru (vpravo dole) funguje jako tlačítko.
//  Po startu se změří klidová hodnota – na plošku teď nesahej!
//  Dokud držíš prst na plošce, svítí pod ním červená LED PPG. Každý nový
//  dotyk přepne světlo z 5 RGB LED a potvrdí se krátkým ťuknutím motorku.
//  Hodnoty: Serial Monitor 115200. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>       // názvy pinů podle popisků na desce (FinTouch, PPG_R...)
#include <Adafruit_NeoPixel.h>   // knihovna pro RGB LED WS2812 (lekce 06)

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

float klid = 0;              // hodnota touchRead bez prstu (změří se při startu)
bool dotyk = false;          // leží prst právě na plošce?
bool svetlo = false;         // svítí RGB LED?
unsigned long casVypisu = 0; // kdy jsme naposledy psali do Serial Monitoru

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  pinMode(Vibrator, OUTPUT);
  pixels.begin();
  pixels.setBrightness(40);
  pixels.clear();
  pixels.show();

  touchSetCycles(0x4000, 0x0800);   // delší měření dotyku -> jemnější hodnoty (bez něj jen ~30)

  // Kalibrace: průměr z 20 měření bez prstu
  touchRead(FinTouch);              // první měření zahoď
  delay(50);
  float soucet = 0;
  for (int i = 0; i < 20; i++) {
    soucet = soucet + touchRead(FinTouch);
    delay(10);
  }
  klid = soucet / 20;
  Serial.print("Klidová hodnota: ");
  Serial.println(klid);
}

void loop() {
  int hodnota = touchRead(FinTouch);   // s prstem hodnota klesne

  // Hystereze: dotyk začne pod 88 % klidové hodnoty, skončí až nad 93 %
  if (!dotyk && hodnota < klid * 0.88) {
    dotyk = true;                      // prst právě přišel -> přepni světlo
    svetlo = !svetlo;
    if (svetlo) {
      pixels.fill(pixels.Color(255, 160, 60));   // teplá bílá
    } else {
      pixels.clear();
    }
    pixels.show();
    digitalWrite(Vibrator, HIGH);      // ťuknutí jako potvrzení (lekce 08)
    delay(80);
    digitalWrite(Vibrator, LOW);
  } else if (dotyk && hodnota > klid * 0.93) {
    dotyk = false;                     // prst odešel
  }

  digitalWrite(PPG_R, dotyk);          // červená LED pod prstem svítí, dokud se dotýkáš

  if (millis() - casVypisu >= 200) {   // do Serial Monitoru 5× za sekundu
    casVypisu = millis();
    Serial.print("hodnota: ");
    Serial.print(hodnota);
    Serial.print("   práh: ");
    Serial.print(klid * 0.88, 1);
    Serial.print("   dotyk: ");
    Serial.println(dotyk);
  }
}
