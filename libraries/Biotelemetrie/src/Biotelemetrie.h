// =====================================================================
//  Biotelemetrie.h – podpora výukové desky Biotelemetrie
//
//  Stačí vložit do sketche:      #include <Biotelemetrie.h>
//
//  Deska se pak dá kdykoli vrátit do demonstračního programu:
//  podrž tlačítko BOOT 10 sekund -> deska přepne do "obnovy",
//  připojí se k WiFi a stáhne z GitHubu nejnovější demo.
//  (Funguje na pozadí, ve vlastním kódu nemusíš nic volat.)
// =====================================================================
#pragma once
#include <Arduino.h>

// ---------------- Piny desky ----------------
#ifndef PIN_VIBRO
#define PIN_VIBRO      2   // vibrační motorek (přes BSS138)
#endif
#ifndef PIN_TOUCH
#define PIN_TOUCH      4   // dotyková plôška kolem PPG senzoru (T0)
#endif
#ifndef PIN_BUZZER
#define PIN_BUZZER    13   // piezo
#endif
#ifndef PIN_PPG_IR
#define PIN_PPG_IR    14   // infračervená LED PPG
#endif
#ifndef PIN_PPG_R
#define PIN_PPG_R     15   // červená LED PPG
#endif
#ifndef PIN_BTN1
#define PIN_BTN1      16   // horní tlačítko, stisk = LOW
#endif
#ifndef PIN_BTN2
#define PIN_BTN2      17   // dolní tlačítko, stisk = LOW
#endif
#ifndef PIN_BOOT
#define PIN_BOOT       0   // tlačítko BOOT na DevKitu, stisk = LOW
#endif
#ifndef PIN_DAC_THR
#define PIN_DAC_THR   25   // DAC -> práh komparátoru
#endif
#ifndef PIN_DAC_GEN
#define PIN_DAC_GEN   26   // DAC na konektoru SV13
#endif
#ifndef PIN_LED
#define PIN_LED       27   // data pro 5x WS2812B
#endif
#ifndef PIN_PWM_GEN
#define PIN_PWM_GEN   32   // PWM na konektoru SV13
#endif
#ifndef PIN_IN_A
#define PIN_IN_A      33   // SV11 pin 3
#endif
#ifndef PIN_IN_B
#define PIN_IN_B      34   // SV11 pin 4 (= INT z MPU6050)
#endif
#ifndef PIN_BIO_INT
#define PIN_BIO_INT   35   // výstup komparátoru (LOW = signál nad prahem)
#endif
#ifndef PIN_BIO
#define PIN_BIO       36   // EKG/EMG (VP)
#endif
#ifndef PIN_PPG
#define PIN_PPG       39   // PPG (VN)
#endif
#ifndef PIN_SDA
#define PIN_SDA       21
#endif
#ifndef PIN_SCL
#define PIN_SCL       22
#endif

namespace Biotelemetrie {
// Přepne desku do obnovy hned (stejně jako podržení BOOT 10 s).
// Při úspěchu se deska restartuje a funkce se nevrátí.
// Vrátí false, když na desce záchranný firmware není.
bool spustObnovu();

// true, když je na desce platný záchranný firmware
bool obnovaDostupna();
}  // namespace Biotelemetrie
