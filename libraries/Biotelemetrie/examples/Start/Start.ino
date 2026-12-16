// Start – šablona pro vlastní program na desce Biotelemetrie
//
// Řádek #include <Biotelemetrie.h> nemaž: díky němu jde deska kdykoli
// vrátit do demonstračního programu – stačí podržet tlačítko BOOT 10 sekund.
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BTN1, INPUT);
  pinMode(PIN_BTN2, INPUT);
  Serial.println("Ahoj! Tady běží můj program.");
}

void loop() {
  if (digitalRead(PIN_BTN1) == LOW) tone(PIN_BUZZER, 880, 80);   // horní tlačítko pípne
  if (digitalRead(PIN_BTN2) == LOW) tone(PIN_BUZZER, 440, 80);   // dolní tlačítko pípne níž
  delay(20);
}
