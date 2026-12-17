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

// ---------------- Názvy pinů tak, jak jsou napsané na desce ----------------
// V programu stačí použít popis z desky:
//   digitalWrite(Vibrator, HIGH);   tone(PiezoBuzz, 440);   analogRead(PPG);
// Mezera se píše jako podtržítko (PPG IR -> PPG_IR). Funguje i číslo pinu
// z desky: D13 = 13 = PiezoBuzz. SDA, SCL, MISO, MOSI a DAC2 má už jádro ESP32.
constexpr uint8_t Vibrator  = 2;    // D2  vibrační motorek
constexpr uint8_t FinTouch  = 4;    // D4  dotyková plôška kolem PPG senzoru
constexpr uint8_t PiezoBuzz = 13;   // D13 piezo
constexpr uint8_t PPG_IR    = 14;   // D14 infračervená LED PPG
constexpr uint8_t PPG_R     = 15;   // D15 červená LED PPG
constexpr uint8_t BTN1      = 16;   // D16 horní tlačítko, stisk = LOW
constexpr uint8_t BTN2      = 17;   // D17 dolní tlačítko, stisk = LOW
constexpr uint8_t BioTHRS   = 25;   // D25 DAC: práh komparátoru
constexpr uint8_t BioINT    = 35;   // D35 výstup komparátoru, LOW = signál nad prahem
constexpr uint8_t BioAmp    = 36;   // D36 signál EKG/EMG
constexpr uint8_t PPG       = 39;   // D39 signál PPG
#ifndef FASTLED_VERSION              // FastLED má vlastní typ WS2812 – s ní použij PIN_LED
constexpr uint8_t WS2812    = 27;   // D27 data pro 5x RGB LED
#endif
constexpr uint8_t touch5 = 12, touch8 = 33, touch9 = 32;   // dotykové vstupy na konektoru
constexpr uint8_t CS = 5, CLK = 18;                         // SPI na konektoru
constexpr uint8_t AI = 34, DI = 33;                         // lišta Analog: AI/D34, DI/D33
constexpr uint8_t BOOT = 0;                                 // tlačítko BOOT na DevKitu
#ifndef D2
constexpr uint8_t D2 = 2, D4 = 4, D5 = 5, D12 = 12, D13 = 13, D14 = 14, D15 = 15, D16 = 16,
                  D17 = 17, D18 = 18, D19 = 19, D21 = 21, D22 = 22, D23 = 23, D25 = 25,
                  D26 = 26, D27 = 27, D32 = 32, D33 = 33, D34 = 34, D35 = 35, D36 = 36, D39 = 39;
#endif

namespace Biotelemetrie {
// Přepne desku do obnovy hned (stejně jako podržení BOOT 10 s).
// Při úspěchu se deska restartuje a funkce se nevrátí.
// Vrátí false, když na desce záchranný firmware není.
bool spustObnovu();

// true, když je na desce platný záchranný firmware
bool obnovaDostupna();
}  // namespace Biotelemetrie
