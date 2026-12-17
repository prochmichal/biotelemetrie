// Tep – tepová frekvence z PPG senzoru (polož prst na senzor vpravo dole)
// ppg.tep() měří na pozadí a vrací tepy za minutu (0 = zatím nezměřeno).
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  ppg.svetlo(PPG_CERVENA);               // nebo PPG_INFRA
}

void loop() {
  int tep = ppg.tep();
  // Nástroje -> Sériový plotter
  Serial.print("PPG:");
  Serial.print(ppg.signal());            // [mV]
  Serial.print(",tep:");
  Serial.println(tep);
  delay(60);                             // plotter ukazuje 50 bodů -> 3 s průběhu
}
