// =====================================================================
//  biotel_mpu.cpp – osy MPU6050 na desce Biotelemetrie
//  Modul GY-521 stojí v SV12 kolmo k desce: osa X modulu míří ven z desky, Y modulu doleva,
//  Z modulu ke spodnímu okraji a v konektoru je opřený o ~8°. Stejná matice jako v demu (imu.cpp).
// =====================================================================
#include "Biotelemetrie.h"

void osyDesky(float &x, float &y, float &z) {
  const float c = 0.990268f, s = 0.139173f;    // cos 8°, sin 8°
  float mx = x, my = y, mz = z;
  x = -my;
  y = -s * mx - c * mz;
  z = c * mx - s * mz;
}
float naklonX(float x, float y, float z) { return atan2f(-x, z) * RAD_TO_DEG; }
float naklonY(float x, float y, float z) { return atan2f(y, sqrtf(x * x + z * z)) * RAD_TO_DEG; }
