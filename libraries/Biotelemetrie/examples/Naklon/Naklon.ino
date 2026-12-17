// Náklon – akcelerometr MPU6050 (modul GY-521 v SV12) s knihovnou Adafruit MPU6050
// Potřebuje knihovnu Adafruit MPU6050 (Správce knihoven, i se závislostmi).
// Modul je na desce otočený: osyDesky() převede hodnoty na osy desky
// (X doprava, Y nahoru po desce k displeji, Z ven z desky).
#include <Biotelemetrie.h>
#include <Adafruit_MPU6050.h>

Adafruit_MPU6050 mpu;

void setup() {
  Serial.begin(115200);
  if (!mpu.begin()) {
    Serial.println("MPU6050 nenalezen - je modul zasunutý v SV12?");
    while (true) delay(100);
  }
}

void loop() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;   // [m/s²]
  osyDesky(x, y, z);

  // Nástroje -> Sériový plotter
  Serial.print("naklonX:");
  Serial.print(naklonX(x, y, z));        // > 0 = pravý okraj níž
  Serial.print(",naklonY:");
  Serial.println(naklonY(x, y, z));      // > 0 = spodní okraj níž
  delay(20);
}
