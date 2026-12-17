// =====================================================================
//  Biotelemetrie – výuková deska (ESP32 DevKit V1 shield)
//  config.h – piny a konstanty (podle Biotelemetrie.sch / .brd)
// =====================================================================
#pragma once
#include <Arduino.h>

#define FW_VERSION   "2.2"
#define FW_DATE      __DATE__

// ---------------- Haptika ----------------
// Délky vibrací z vibrate()/vibratePattern() (tedy i gVibe a hapticTick) se násobí: za kratší
// pulz se motorek nestihne roztočit – je slyšet, ale nejde cítit. Pulzy od 1 s se nenásobí.
#define HAPTIC_TIME_SCALE 2

// ---------------- Piny ----------------
#define PIN_VIBRO      2   // BRR -> BSS138 (Q1) -> vibrační motorek
#define PIN_TOUCH      4   // T0 – měděná plôška kolem PPG senzoru (detekce prstu)
#define PIN_BUZZER    13   // piezo P1
#define PIN_PPG_IR    14   // IR LED D2 (přes R4)
#define PIN_PPG_R     15   // červená LED D1 (přes R3)
#define PIN_BTN1      16   // horní tlačítko (RX2), aktivní v L
#define PIN_BTN2      17   // dolní tlačítko (TX2), aktivní v L
#define PIN_BOOT       0   // tlačítko BOOT na DevKitu
#define PIN_DAC_THR   25   // DAC -> práh komparátoru IC4 (R45)
#define PIN_DAC_GEN   26   // DAC na konektoru SV13 – generátor
#define PIN_LED       27   // data pro 5x WS2812B
// IO32 (SV13) firmware nepoužívá – PWM generátor je na IO26 spolu s generátorem průběhů
#define PIN_IN_A      33   // SV11 pin 3 – analogový / digitální vstup
#define PIN_IN_B      34   // SV11 pin 4 – analogový vstup (= INT z MPU6050!)
#define PIN_IMU_INT   34   // INT modulu GY-521 dosedá na SV11 pin 4
#define PIN_BIO_INT   35   // výstup komparátoru IC4 (L = signál nad prahem, svítí D5)
#define PIN_BIO       36   // VP – EKG/EMG (SV9 volí surový signál / obálku)
#define PIN_PPG       39   // VN – PPG
#define PIN_SDA       21
#define PIN_SCL       22

#define LED_COUNT      5
#define OLED_ADDR   0x3C
#define IMU_ADDR    0x68

// ---------------- Vzorkování ----------------
#define FS_HZ        250      // vzorkovací frekvence biosignálů [Hz]
#define RING_LEN    1024      // délka kruhových bufferů (4,1 s při 250 Hz)

// ---------------- Dotyk ----------------
// Jádro ESP32 3.x vrací s výchozím měřicím oknem jen ~32 (bez dotyku).
// Delší okno 0x4000 dá ~126 bez dotyku a 58–117 s prstem -> jemnější rozlišení.
#define TOUCH_MEAS_CYCLES   0x4000
#define TOUCH_SLEEP_CYCLES  0x0800

// ---------------- Orientace MPU6050 ----------------
// Osy modulu se na osy desky přepočítávají maticí cfg.imuRot (výchozí: modul stojí
// v SV12 kolmo k desce). Přesnou orientaci nastaví průvodce v aplikaci Pohyb
// (BOOT dlouze): deska rovně -> nakloň doprava.

// Sériová ladicí konzole (ovládání tlačítek, screenshoty displeje)
#define DEBUG_CONSOLE 1
