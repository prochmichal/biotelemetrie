// Start – šablona pro vlastní program na desce Biotelemetrie
//
// Řádek #include <Biotelemetrie.h> nemaž: díky němu jde deska kdykoli
// vrátit do demonstračního programu – stačí podržet tlačítko BOOT 10 sekund.
//
// Piny se jmenují stejně, jak jsou popsané na desce (BTN1, PiezoBuzz, PPG…).
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);
  Serial.println("Ahoj! Tady běží můj program.");
}

void loop() {
  if (digitalRead(BTN1) == LOW) tone(PiezoBuzz, 880, 80);   // horní tlačítko pípne
  if (digitalRead(BTN2) == LOW) tone(PiezoBuzz, 440, 80);   // dolní tlačítko pípne níž
  delay(20);
}
