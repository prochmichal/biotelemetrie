# Biotelemetrie – výuková deska

Všechno k výukové desce Biotelemetrie (shield pro ESP32 DevKit V1) na jednom místě:
knihovna pro vlastní programy, demonstrační firmware a dokumentace.

| Potřebuju… | Kde |
|---|---|
| vrátit na desku demo | podržet **BOOT 10 s**, nebo [webová obnova desky](https://prochmichal.github.io/biotelemetrie/) |
| naučit se programovat desku | [Výuka a lekce: 20 lekcí od LED po vlastní demo](#výuka-a-lekce) |
| napsat vlastní program | knihovna [Biotelemetrie.zip](https://github.com/prochmichal/biotelemetrie/releases/latest/download/Biotelemetrie.zip) + [oficiální knihovny](#potřebné-knihovny) |
| pochopit zapojení desky | [popis desky, pinů a propojek](docs/README.md) |
| schéma zapojení vývojové desky | [PDF, všech 7 listů](docs/schema/biotelemetrie-schema.pdf) (GitHub ukáže prvních 5, další po kliknutí na *More Pages*) nebo [po jednotlivých listech](docs/README.md#schéma-zapojení) |
| podívat se do kódu dema | [`Biotelemetrie_FW/`](Biotelemetrie_FW/) |

## Pro studenty: vlastní program

1. Stáhni knihovnu [Biotelemetrie.zip](https://github.com/prochmichal/biotelemetrie/releases/latest/download/Biotelemetrie.zip).
2. Arduino IDE: *Sketch → Include Library → Add .ZIP Library…*
3. Deska **ESP32 Dev Module** (ESP32 core 3.x).
4. Začni šablonou *File → Examples → Biotelemetrie → Start*. První řádek programu je vždy

   ```cpp
   #include <Biotelemetrie.h>
   ```

   Díky němu jde deska kdykoli vrátit do dema podržením BOOT 10 s, ať nahraješ cokoli.
   Piny se v programu jmenují **přesně tak, jak jsou popsané na desce**. Mezera se píše
   jako podtržítko (`PPG IR` → `PPG_IR`). Funguje i číslo z desky: `D13` = `13` = `PiezoBuzz`.

   ```cpp
   digitalWrite(Vibrator, HIGH);   // zapne vibrace
   tone(PiezoBuzz, 440, 200);      // pípne
   int tep = analogRead(PPG);      // změří signál PPG
   ```

| Na desce | V programu | Funkce |
|---|---|---|
| D16 BTN1 / D17 BTN2 | `BTN1` / `BTN2` (nebo `BTN_UP` / `BTN_DOWN`) | horní / dolní tlačítko (stisk = LOW) |
| D4 FinTouch | `FinTouch` | dotyková plôška kolem PPG senzoru (`touchRead`) |
| D2 Vibrator | `Vibrator` | vibrační motorek |
| D13 PiezoBuzz | `PiezoBuzz` | piezo (`tone`) |
| D27 WS2812 | `WS2812` | 5× RGB LED WS2812B (starší desky mají jen jednu) |
| D15 PPG R / D14 PPG IR | `PPG_R` / `PPG_IR` | červená / infračervená LED PPG |
| D39 PPG | `PPG` | signál PPG (`analogRead`) |
| D36 BioAmp | `BioAmp` | signál EKG/EMG (`analogRead`) |
| D35 BioINT | `BioINT` | výstup komparátoru (LOW = signál nad prahem) |
| D25 BioTHRS | `BioTHRS` | práh komparátoru (`dacWrite`) |
| D21 SDA / D22 SCL | `SDA` / `SCL` | I²C (OLED SH1106 0x3C, MPU6050 0x68) |
| D5 CS, D18 CLK, D19 MISO, D23 MOSI | `CS`, `CLK`, `MISO`, `MOSI` | SPI na konektoru |
| D26 DAC2 | `DAC2` | DAC na konektoru |
| D12 touch5, D33 touch8, D32 touch9 | `touch5`, `touch8`, `touch9` | dotykové vstupy na konektoru |
| AI/D34, DI/D33 | `AI`, `DI` | lišta Analog (D34 jen vstup) |
| BOOT (na DevKitu) | `BOOT` | tlačítko BOOT |


### Potřebné knihovny

Na displej, 5 RGB LED a akcelerometr se používají **běžné oficiální knihovny**, se kterými se setkáš v tisících příkladů na internetu.
Nejsou naše – patří jejich autorům a mají vlastní licence. Jednou je nainstaluj přes
*Sketch → Include Library → Manage Libraries…* (vyhledej podle názvu; u MPU6050 potvrď
„Install all“, doinstaluje i Adafruit Unified Sensor a Adafruit BusIO):

| Knihovna (název ve Správci knihoven) | V programu | Autor | Zdroj |
|---|---|---|---|
| **U8g2** | `#include <U8g2lib.h>` | Oliver Kraus | [github.com/olikraus/u8g2](https://github.com/olikraus/u8g2) |
| **Adafruit NeoPixel** | `#include <Adafruit_NeoPixel.h>` | Adafruit | [github.com/adafruit/Adafruit_NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) |
| **Adafruit MPU6050** | `#include <Adafruit_MPU6050.h>` | Adafruit | [github.com/adafruit/Adafruit_MPU6050](https://github.com/adafruit/Adafruit_MPU6050) |
| Adafruit Unified Sensor, Adafruit BusIO (závislosti MPU6050) | nevkládají se – načte je Adafruit MPU6050 sama | Adafruit | [Adafruit_Sensor](https://github.com/adafruit/Adafruit_Sensor), [Adafruit_BusIO](https://github.com/adafruit/Adafruit_BusIO) |
| ESP32 pro Arduino (*Boards Manager*, „esp32“ od Espressif, verze 3.x) | nevkládá se – v *Tools → Board* vyber **ESP32 Dev Module** | Espressif | [github.com/espressif/arduino-esp32](https://github.com/espressif/arduino-esp32) |

Jak se používají na této desce:

| Část desky | Knihovna | V programu |
|---|---|---|
| OLED 128×64 (SH1106) | **U8g2** | `U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);` písmo s češtinou `u8g2_font_6x12_te` |
| 5× RGB LED | **Adafruit NeoPixel** | `Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);` |
| MPU6050 | **Adafruit MPU6050** | `mpu.getEvent(&a, &g, &t);` a pak `osyDesky(x, y, z);` – modul je na desce otočený |

Knihovna Biotelemetrie přidává jen to, co je pro desku zvláštní: názvy pinů, návrat do dema,
heslo ke školní WiFi, převod os MPU6050 (`osyDesky`, `naklonX`, `naklonY`) a tep z PPG (`ppg.tep()`).
Příklady: *File → Examples → Biotelemetrie* (Displej, Ledky, Naklon, Tep, VseNaDesce, SkolniWifi).

### AI jako pomocník

Kdo si při programování pomáhá AI (ChatGPT a podobně), ať do ní nejdřív vloží
[popis desky pro AI](libraries/Biotelemetrie/extras/PRO_AI.md) – AI pak zná piny, displej i otočený
akcelerometr. Co napíše, je ale potřeba přečíst, pochopit a ověřit na desce.

### Školní WiFi: stačí napsat `heslo`

Heslo ke školní WiFi nemusíš znát ani opisovat. V knihovně je pod jménem `heslo`
a název sítě pod jménem `sit`. Deska si je bere ze své paměti (uložila se do ní při nahrání
vydání), v knihovně ani na GitHubu nejsou. Příklad *File → Examples → Biotelemetrie → SkolniWifi*.

```cpp
#include <Biotelemetrie.h>
#include <WiFi.h>

void setup() {
  pripojWifi();                 // připojí se ke školní WiFi
  // nebo ručně:  WiFi.begin(sit, heslo);
}
```

Ve vlastním programu proto nepojmenovávej proměnné `heslo` ani `sit`.

## Výuka a lekce

Kurz o **20 lekcích** vede od rozsvícení první LED přes displej, akcelerometr, tep a EKG až k WiFi,
hře a vlastnímu demu s menu. Každá lekce začíná motivačním zadáním, vysvětlí, jak věc funguje,
a program staví **po krocích**; na konci jsou úkoly ★ až ★★★, typické záludnosti a cvičení *Najdi chybu*. Hotové programy jsou v Arduino IDE
v *Soubor → Příklady → Biotelemetrie → Lekce* – nejdřív si ale zkus program napsat sám.

Postupuj popořadě, každá lekce stojí na těch předchozích. Přehled kurzu s návodem, jak s ním
pracovat: [Kurz: programujeme desku Biotelemetrie](libraries/Biotelemetrie/examples/Lekce/README.md).

### Základy
| # | Lekce | Naučíš se |
|---|---|---|
| 01 | [Rozsviť LED](libraries/Biotelemetrie/examples/Lekce/L01_LED/README.md) | `setup` a `loop`, výstup a vstup, `if` |
| 02 | [Blikání](libraries/Biotelemetrie/examples/Lekce/L02_Blikani/README.md) | `delay()`, měření času `millis()` |
| 03 | [Tlačítka](libraries/Biotelemetrie/examples/Lekce/L03_Tlacitka/README.md) | stav, stisk jen jednou, odrušení zákmitů |
| 04 | [Měříme napětí](libraries/Biotelemetrie/examples/Lekce/L04_Analog/README.md) | analogový vstup, Sériový monitor |
| 05 | [Zvuky](libraries/Biotelemetrie/examples/Lekce/L05_Bzucak/README.md) | `tone()`, pole, cyklus `for`, melodie |

### Světlo a dotek
| # | Lekce | Naučíš se |
|---|---|---|
| 06 | [Barevné LED](libraries/Biotelemetrie/examples/Lekce/L06_RGB_LED/README.md) | RGB LED WS2812, knihovna Adafruit NeoPixel |
| 07 | [Světelné efekty](libraries/Biotelemetrie/examples/Lekce/L07_Efekty/README.md) | vlastní funkce, animace, duha |
| 08 | [Vibrace](libraries/Biotelemetrie/examples/Lekce/L08_Haptika/README.md) | haptika, vzory vibrací, PWM |
| 09 | [Dotykové tlačítko](libraries/Biotelemetrie/examples/Lekce/L09_Dotyk/README.md) | `touchRead()`, kalibrace, hystereze |

### Displej a pohyb
| # | Lekce | Naučíš se |
|---|---|---|
| 10 | [Displej: text](libraries/Biotelemetrie/examples/Lekce/L10_Displej_text/README.md) | U8g2, čeština na displeji, čísla |
| 11 | [Displej: grafika](libraries/Biotelemetrie/examples/Lekce/L11_Displej_grafika/README.md) | čáry, tvary, ukazatele, animace |
| 12 | [Akcelerometr](libraries/Biotelemetrie/examples/Lekce/L12_Akcelerometr/README.md) | MPU6050, osy desky, zrychlení |
| 13 | [Vodováha](libraries/Biotelemetrie/examples/Lekce/L13_Vodovaha/README.md) | náklon, kulička na displeji |

### Biosignály
| # | Lekce | Naučíš se |
|---|---|---|
| 14 | [Sériový plotter](libraries/Biotelemetrie/examples/Lekce/L14_Plotter/README.md) | grafy v počítači, pravidelné vzorkování, filtr |
| 15 | [Tep z prstu](libraries/Biotelemetrie/examples/Lekce/L15_Tep/README.md) | PPG, tepová frekvence, srdce na displeji |
| 16 | [EKG a EMG](libraries/Biotelemetrie/examples/Lekce/L16_EKG_EMG/README.md) | elektrody, filtry, práh, komparátor |

### Komunikace a aplikace
| # | Lekce | Naučíš se |
|---|---|---|
| 17 | [WiFi a web](libraries/Biotelemetrie/examples/Lekce/L17_WiFi/README.md) | školní WiFi, vlastní webová stránka |
| 18 | [Živá data v prohlížeči](libraries/Biotelemetrie/examples/Lekce/L18_Web_graf/README.md) | JSON, graf v prohlížeči, ovládání z mobilu |
| 19 | [Hra: Lovec srdíček](libraries/Biotelemetrie/examples/Lekce/L19_Hra/README.md) | herní smyčka, náklon jako ovladač, skóre |
| 20 | [Menu a vlastní demo](libraries/Biotelemetrie/examples/Lekce/L20_Menu/README.md) | stavový automat, menu, spojení všeho dohromady |

> **Bezpečnost:** elektrody (lekce 16) připojuj jen k desce napájené z notebooku na baterii nebo
> z powerbanky. Deska je učební pomůcka, ne zdravotnický prostředek.

## Návrat do dema: BOOT 10 sekund

1. Podrž tlačítko **BOOT** na DevKitu 10 sekund, dokud deska nezavibruje, a pusť ho.
2. Deska přejde do **obnovy**, připojí se k WiFi a stáhne nejnovější demo z tohoto repozitáře.
   Průběh ukazuje na displeji a na LED.
3. Po stažení se demo samo spustí.

Když deska po 10 s jen **3× krátce blikne** (modrá LED na DevKitu) a zabzučí, **záchranný firmware
v ní chybí** – deska ještě nedostala celé vydání. Nahraj ho jednou
[webovou obnovou desky](https://prochmichal.github.io/biotelemetrie/) (nebo vyučující nástrojem
`tools/nahraj_desky.py`); od té doby už BOOT 10 s funguje.

V obnově: **BTN1** = nastavit WiFi mobilem, **BTN2** = vrátit se k původnímu programu.
Když deska žádnou známou WiFi nenajde, vytvoří vlastní síť `Biotelemetrie-XXXX`.
Připoj se k ní mobilem a na adrese 192.168.4.1 vyber síť a zadej heslo. Deska si síť zapamatuje.

Když program na desce knihovnu nemá (nebo nic nefunguje), použij
[webovou obnovu desky](https://prochmichal.github.io/biotelemetrie/) v Chrome nebo Edge přes USB.

## Jak to funguje

Záchranný firmware („obnova“) leží v části paměti, kam nahrávání z Arduino IDE nikdy nezapisuje:

| Adresa | Obsah | Přepisuje Arduino IDE? |
|---|---|---|
| 0x1000 | bootloader | ano |
| 0x8000 | tabulka oddílů | ano (obnova si ji opraví) |
| 0x10000 | demo nebo studentský program (až 2,5 MB) | ano |
| 0x290000 | obnova (1,4 MB) | **ne** |

Hlídač tlačítka BOOT je součástí knihovny a běží na pozadí každého programu, který ji vkládá.
Po 10 s držení ověří, že je obnova na desce celá (kontrolní součet a značka). Pak případně
vrátí tabulku oddílů, kterou Arduino IDE přepsalo, a přepne spouštění na obnovu.

## Obsah repozitáře

| Složka | Co v ní je |
|---|---|
| [`Biotelemetrie_FW/`](Biotelemetrie_FW/) | demonstrační firmware |
| [`Biotelemetrie_Obnova/`](Biotelemetrie_Obnova/) | záchranný firmware (obnova) |
| [`libraries/Biotelemetrie/`](libraries/Biotelemetrie/) | knihovna pro Arduino IDE |
| [`docs/`](docs/) | dokumentace a schéma zapojení |
| [`web/`](web/) | stránka webové obnovy (GitHub Pages) |
| [`tools/`](tools/) | skripty pro sestavení vydání a hromadné nahrání desek (`nahraj_desky.py`) |

## Pro vyučující

**Nová verze dema:** `git tag v2.1 && git push origin v2.1`. GitHub Actions přeloží demo i obnovu,
vytvoří vydání a aktualizuje webovou obnovu. Desky si novou verzi stáhnou při příštím podržení BOOT.

**WiFi napevno:** secret `OBNOVA_WIFI` v nastavení repozitáře, jedna síť na řádek ve tvaru
`NAZEV;HESLO`. Po úpravě vydej novou verzi. Obnova na deskách se při příštím použití
sama aktualizuje (pokud se připojí k některé už známé síti), jinak ji nastav mobilem.
Pozor: hesla sítí napevno jsou ve staženém firmwaru čitelná.

**Nová deska:** webová obnova, nebo v Arduino IDE nahraj sketch `Biotelemetrie_Obnova`
(sám se nainstaluje do svého oddílu a stáhne demo).

## Licence

© 2026 prochmichal. Všechna práva vyhrazena, použití jen pro výuku. Podrobnosti v souboru [LICENSE](LICENSE).
Výroba desky nebo jejích kopií bez souhlasu autora je zakázána.
