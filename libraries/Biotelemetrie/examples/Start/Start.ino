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

bool btn1Minule = false, btn2Minule = false;

void loop() {
  bool btn1 = digitalRead(BTN1) == LOW;          // stisk = LOW
  bool btn2 = digitalRead(BTN2) == LOW;
  // pípnout jen v okamžiku stisku: tóny s délkou se řadí do fronty, při volání v každém
  // průchodu loop() by se nahromadily a pípalo by se ještě dlouho po puštění tlačítka
  if (btn1 && !btn1Minule) tone(PiezoBuzz, 880, 80);   // horní tlačítko pípne
  if (btn2 && !btn2Minule) tone(PiezoBuzz, 440, 80);   // dolní tlačítko pípne níž
  btn1Minule = btn1;
  btn2Minule = btn2;
  delay(20);
}
