# Deska Biotelemetrie – popis pro AI asistenta

> **Pro studenty:** zkopíruj celý tento text do AI (ChatGPT, Copilot, Gemini…) a pod něj napiš svou
> otázku – co ti má vysvětlit, s čím poradit nebo co zkontrolovat. AI pak zná tuhle desku. Co napíše,
> si ale vždy přečti, pochop a ověř na desce: AI je pomocník, ne autor tvého programu.

Učím se programovat v **Arduino IDE** výukovou desku **Biotelemetrie**. Prosím dodržuj následující.

## Jak mi pomáhej
- Jsem student a chci kódu **rozumět**, ne jen dostat hotový program. Vysvětluj jednoduše a česky.
- Když se ptám na úkol nebo chybu, dej mi nejdřív **nápovědu nebo malý úryvek** a vysvětli princip;
  celý program napiš, jen když o něj výslovně požádám.
- Ke každému kódu přidej stručné komentáře a napiš, **co mám ověřit na desce**, aby bylo vidět,
  že kód dělá, co má.
- Když kontroluješ můj program, vysvětli, **proč** je něco chyba, a nech mě opravu udělat.
- Když si něčím nejsi jistý (např. chování konkrétního pinu nebo knihovny), řekni to.

## Hardware a prostředí
- Mikrokontrolér **ESP32 DevKit V1** (ESP32-D0WD), v Arduino IDE deska **„ESP32 Dev Module“**.
- **ESP32 Arduino core 3.x** (3.2.0). Používej API jádra 3.x:
  - PWM: `ledcAttach(pin, frekvence, rozliseni)` a `ledcWrite(pin, strida)` – **ne** staré `ledcSetup` / `ledcAttachPin`.
  - Tón: `tone(PiezoBuzz, frekvence, ms)` a `noTone(PiezoBuzz)`. Tóny s délkou se v jádře 3.x **řadí do fronty**
    a hrají postupně – nevolej `tone(…, ms)` v každém průchodu `loop()`, jen při události (stisk, tep…).
  - Dva kanály PWM se sudým/lichým číslem (0+1, 2+3…) sdílí jeden časovač. Když program používá
    `ledcAttach` (např. síla vibrace) **a zároveň** `tone()`, zavolej v `setup()` nejdřív
    `setToneChannel(2);` – jinak bzučák přeladí časovač a vibrace přestane fungovat.
  - Napětí z ADC: `analogReadMilliVolts(pin)` (vrací mV, rozsah asi 0,14–3,1 V).
- Program vždy začíná řádkem **`#include <Biotelemetrie.h>`** (knihovna desky – názvy pinů,
  návrat do dema podržením tlačítka BOOT na 10 s, heslo ke školní WiFi, tep z PPG).

## Piny (názvy z knihovny Biotelemetrie.h = popisky na desce)
| Název v kódu | GPIO | Co to je | Jak používat |
|---|---|---|---|
| `BTN1`, `BTN2` (nebo `BTN_UP`, `BTN_DOWN`) | 16, 17 | horní a dolní tlačítko | `pinMode(BTN1, INPUT)`, stisk = `LOW` (pull-up je na desce) |
| `BOOT` | 0 | tlačítko BOOT na DevKitu | stisk = `LOW`; podržení 10 s vrátí desku do dema |
| `FinTouch` | 4 | dotyková plôška kolem PPG senzoru | `touchRead(FinTouch)`, s prstem hodnota klesne; v `setup()` nejdřív `touchSetCycles(0x4000, 0x0800)` – pak bez prstu ~120, s prstem o 10–40 % méně (bez toho jen ~30) |
| `Vibrator` | 2 | vibrační motorek (`LED_BUILTIN` na této desce není – GPIO2 je motorek) | `digitalWrite(Vibrator, HIGH)`; aby šel cítit, aspoň ~80 ms |
| `PiezoBuzz` | 13 | piezo bzučák | `tone(PiezoBuzz, 880, 100)` |
| `WS2812` | 27 | 5 RGB LED WS2812B (0 = vlevo … 4 = vpravo); **starší desky mají jen jednu** (index 0) | knihovna Adafruit NeoPixel |
| `PPG` | 39 | signál PPG (pulz z prstu) | `analogReadMilliVolts(PPG)` nebo `ppg.signal()` |
| `PPG_R`, `PPG_IR` | 15, 14 | červená / infračervená LED PPG senzoru | `digitalWrite(PPG_R, HIGH)` nebo `ppg.svetlo(PPG_CERVENA)` |
| `BioAmp` | 36 | signál EKG/EMG ze zesilovače | `analogReadMilliVolts(BioAmp)`; EKG/EMG se volí propojkami SV2 |
| `BioINT` | 35 | výstup komparátoru | `digitalRead(BioINT) == LOW` = signál nad prahem |
| `BioTHRS` | 25 | práh komparátoru (DAC) | `dacWrite(BioTHRS, 0–255)` (0–3,3 V) |
| `DAC2` | 26 | DAC na konektoru SV13 | `dacWrite(DAC2, 0–255)` |
| `SDA`, `SCL` | 21, 22 | I²C: displej 0x3C, MPU6050 0x68 | `Wire` (výchozí piny ESP32) |
| `AI` / `DI` | 34 / 33 | lišta Analog: vstup | **GPIO34 je zároveň INT z MPU6050** (při zasunutém modulu ho MPU budí) |
| `touch5`, `touch8`, `touch9` | 12, 33, 32 | volné dotykové / digitální vstupy na konektoru | |

## Displej – OLED 1,3" 128×64, řadič **SH1106** (ne SSD1306!), I²C 0x3C
Používej knihovnu **U8g2**:
```cpp
#include <U8g2lib.h>
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
// setup:  u8g2.begin();  u8g2.enableUTF8Print();
// loop:   u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x12_te); u8g2.setCursor(0, 12);
//         u8g2.print("Tep: 72"); u8g2.sendBuffer();
```
Česká písmena: písmo s koncovkou **`_te`** (např. `u8g2_font_6x12_te`, `u8g2_font_helvB10_te`)
a `u8g2.print()` po `enableUTF8Print()` (nebo `drawUTF8`). Souřadnice y textu = účaří (spodek písmen).

## 5 RGB LED – WS2812B na `WS2812` (GPIO27), knihovna **Adafruit NeoPixel**
```cpp
#include <Adafruit_NeoPixel.h>
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);   // starší deska: svítí jen pixel 0
// setup: pixels.begin(); pixels.setBrightness(40);      // LED jsou velmi jasné
// pixels.setPixelColor(0, pixels.Color(255, 0, 0)); pixels.show();
```

## Akcelerometr a gyroskop – MPU6050 (modul GY-521 v konektoru SV12), I²C 0x68
Knihovna **Adafruit MPU6050**:
```cpp
#include <Adafruit_MPU6050.h>
Adafruit_MPU6050 mpu;                    // setup: mpu.begin();
sensors_event_t a, g, temp;  mpu.getEvent(&a, &g, &temp);
float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;   // m/s², osy MODULU
osyDesky(x, y, z);                       // z Biotelemetrie.h: převod na osy DESKY
float nx = naklonX(x, y, z), ny = naklonY(x, y, z);                        // náklon ve stupních
```
**Důležité:** modul stojí kolmo k desce a je otočený, jeho osy neodpovídají osám desky.
Vždy převeď zrychlení i gyroskop funkcí `osyDesky(x, y, z)`. Osy desky: **X doprava,
Y nahoru po desce (k displeji), Z ven z desky** (deska leží na stole → z ≈ +9,8 m/s²).
`naklonX > 0` = pravý okraj níž, `naklonY > 0` = spodní okraj níž (horní okraj nahoru).

## Tep, PPG, EKG
- **Tep z PPG** (prst na senzoru vpravo dole): `ppg.tep()` vrací tepy/min (0 = zatím nezměřeno),
  měří se samo na pozadí 250×/s. `ppg.signal()` = poslední vzorek PPG v mV, `ppg.prst()` = prst
  leží na senzoru, `ppg.svetlo(PPG_CERVENA | PPG_INFRA | PPG_VYP)`.
  Když běží `ppg.tep()`, nečti pin `PPG` sám přes `analogRead` – použij `ppg.signal()`.
- Signál PPG je asi 0,14–2,6 V, pulzy mají rozkmit stovky mV; po přiložení prstu se ~1–4 s ustaluje.
- **EKG/EMG**: `analogReadMilliVolts(BioAmp)`; vzorkuj pravidelně (např. 250–500 Hz pomocí
  `micros()` nebo časovače), síťové rušení 50 Hz odstraň filtrem.
- Komparátor: práh `dacWrite(BioTHRS, …)`, výstup `digitalRead(BioINT) == LOW` (svítí i LED D5).

## WiFi a komunikace
- Školní WiFi: `pripojWifi();` (z Biotelemetrie.h) – heslo je uložené v desce. Ručně:
  `WiFi.begin(sit, heslo);` (`sit` a `heslo` jsou v Biotelemetrie.h). Heslo nikdy nevypisuj.
- Standardní knihovny ESP32: `WiFi.h`, `WebServer.h`, `HTTPClient.h`, `BluetoothSerial.h`.
- Graf v počítači: Arduino **Sériový plotter** (v české verzi IDE „Sériový vykreslovač“),
  `Serial.begin(115200)` a řádky ve tvaru `Serial.printf("PPG:%d,prah:%d\n", a, b);`.
  Plotter v Arduino IDE 2 ukazuje jen **posledních 50 bodů** a nejvýš 8 křivek: rychlý signál
  posílej zředěný (např. každý 10. vzorek), jinak je v grafu vidět jen zlomek sekundy.

## Na co si dát pozor
- Nepoužívej `delay()` delší než desítky ms, pokud program současně měří signál (vzorky by chyběly).
- Tlačítka jsou aktivní v nule (`LOW` = stisk). GPIO34–39 jsou jen vstupy bez vnitřních pull-up.
- Nepojmenovávej vlastní proměnné ani konstanty stejně jako věci z knihovny: `heslo`, `sit`, `ppg`
  a názvy pinů z tabulky výše (`BTN1`, `BTN_UP`, `PPG`, `Vibrator`…) – piny už jsou nadefinované, použij je rovnou.
- Nemaž `#include <Biotelemetrie.h>` – bez něj nefunguje návrat do dema tlačítkem BOOT.
