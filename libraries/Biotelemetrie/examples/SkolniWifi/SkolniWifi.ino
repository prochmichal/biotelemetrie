// SkolniWifi – připojení desky Biotelemetrie ke školní WiFi
//
// Heslo nemusíš znát ani opisovat: v knihovně je pod jménem  heslo
// (a název sítě pod jménem  sit). Deska si je bere ze své paměti.
#include <Biotelemetrie.h>
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  Serial.print("Připojuji se k síti ");
  Serial.println(sit);

  if (pripojWifi()) {               // nebo: WiFi.begin(sit, heslo);
    Serial.print("Připojeno, moje IP adresa: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Nepřipojeno – jsem v dosahu školní WiFi?");
  }
}

void loop() {
}
