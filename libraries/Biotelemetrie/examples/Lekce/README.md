# Kurz: programujeme desku Biotelemetrie

Dvacet lekcí od rozsvícení první LED až po vlastní „demo“ s menu, hrou a měřením tepu.
Každá lekce stojí na těch předchozích: začni lekcí 01 a postupuj popořadě.

## Jak s kurzem pracovat
1. **Připrav Arduino IDE** – deska *ESP32 Dev Module* (balíček „esp32“ od Espressif, verze 3.x),
   knihovna [Biotelemetrie.zip](https://github.com/prochmichal/biotelemetrie/releases/latest/download/Biotelemetrie.zip)
   a od lekce 06 i [oficiální knihovny](../../../../README.md#potřebné-knihovny) U8g2, Adafruit NeoPixel a Adafruit MPU6050.
2. **Otevři lekci** – text lekce je v `README.md` její složky (odkazy níže), hotový program najdeš
   v Arduino IDE v *Soubor → Příklady → Biotelemetrie → Lekce*.
3. **Postupuj po krocích** – každý krok přidá kousek kódu. Program si piš sám, hotové řešení je až na konci.
4. **Úkoly** – ★ zvládne každý, ★★ chce chvilku přemýšlet, ★★★ je výzva.
5. **AI jako pomocník, ne autor** – cílem kurzu je, abys kódu **rozuměl a uměl ho napsat sám**.
   AI ti pomůže vysvětlit princip, dát nápovědu nebo zkontrolovat tvůj program – do AI vlož
   [popis desky pro AI](../../extras/PRO_AI.md) a ptej se. Co AI napíše, ale **vždy kriticky prověř**:
   přečti každý řádek, zkus říct, co dělá, a ověř to na desce. AI se plete, a často velmi sebejistě.
   Každá lekce má proto část *AI jako pomocník* s otázkou k ověření, seznamem typických chyb AI
   a cvičením *Najdi chybu*.

Deska se kdykoli vrátí do původního dema podržením tlačítka **BOOT na 10 sekund**.

## Lekce

### Základy
| # | Lekce | Naučíš se |
|---|---|---|
| 01 | [Rozsviť LED](L01_LED/README.md) | `setup` a `loop`, výstup a vstup, `if` |
| 02 | [Blikání](L02_Blikani/README.md) | `delay()`, měření času `millis()` |
| 03 | [Tlačítka](L03_Tlacitka/README.md) | stav, stisk jen jednou, odrušení zákmitů |
| 04 | [Měříme napětí](L04_Analog/README.md) | analogový vstup, Sériový monitor |
| 05 | [Zvuky](L05_Bzucak/README.md) | `tone()`, pole, cyklus `for`, melodie |

### Světlo a dotek
| # | Lekce | Naučíš se |
|---|---|---|
| 06 | [Barevné LED](L06_RGB_LED/README.md) | RGB LED WS2812, knihovna Adafruit NeoPixel |
| 07 | [Světelné efekty](L07_Efekty/README.md) | vlastní funkce, animace, duha |
| 08 | [Vibrace](L08_Haptika/README.md) | haptika, vzory vibrací, PWM |
| 09 | [Dotykové tlačítko](L09_Dotyk/README.md) | `touchRead()`, kalibrace, hystereze |

### Displej a pohyb
| # | Lekce | Naučíš se |
|---|---|---|
| 10 | [Displej: text](L10_Displej_text/README.md) | U8g2, čeština na displeji, čísla |
| 11 | [Displej: grafika](L11_Displej_grafika/README.md) | čáry, tvary, ukazatele, animace |
| 12 | [Akcelerometr](L12_Akcelerometr/README.md) | MPU6050, osy desky, zrychlení |
| 13 | [Vodováha](L13_Vodovaha/README.md) | náklon, kulička na displeji |

### Biosignály
| # | Lekce | Naučíš se |
|---|---|---|
| 14 | [Sériový plotter](L14_Plotter/README.md) | grafy v počítači, pravidelné vzorkování, filtr |
| 15 | [Tep z prstu](L15_Tep/README.md) | PPG, tepová frekvence, srdce na displeji |
| 16 | [EKG a EMG](L16_EKG_EMG/README.md) | elektrody, filtry, práh, komparátor |

### Komunikace a aplikace
| # | Lekce | Naučíš se |
|---|---|---|
| 17 | [WiFi a web](L17_WiFi/README.md) | školní WiFi, vlastní webová stránka |
| 18 | [Živá data v prohlížeči](L18_Web_graf/README.md) | JSON, graf v prohlížeči, ovládání z mobilu |
| 19 | [Hra: Lovec srdíček](L19_Hra/README.md) | herní smyčka, náklon jako ovladač, skóre |
| 20 | [Menu a vlastní demo](L20_Menu/README.md) | stavový automat, menu, spojení všeho dohromady |

## Bezpečnost
Elektrody (lekce 16) připojuj jen k desce napájené z notebooku **na baterii** nebo z powerbanky –
nikdy z počítače připojeného do zásuvky přes nabíječku. Deska není zdravotnický prostředek.
