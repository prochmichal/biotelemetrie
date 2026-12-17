# Deska Biotelemetrie – technická dokumentace

Výuková deska **Biotelemetrie** je nástavec (shield) pro **ESP32 DevKit V1 s 30 piny**. Na jedné desce
je všechno, co potřebuješ k prvním pokusům s biosignály:

- **PPG**: optické měření tepu a orientační SpO2 (červená a infračervená LED + fotodioda),
- **EKG / EMG**: elektrická aktivita srdce a svalů (3 elektrody),
- **komparátor**, který hlídá, kdy signál překročí nastavitelný práh,
- 2 tlačítka, dotyková plôška, vibrační motorek, piezo a 5 RGB LED,
- displej OLED, konektor pro akcelerometr a gyroskop MPU6050 a rozšiřující konektory.

> **Bezpečnost:** Deska je učební pomůcka, ne zdravotnický prostředek. Tep, SpO2 i EKG z ní jsou jen
> orientační. Při měření EKG a EMG napájej desku z baterie: z notebooku odpojeného od nabíječky nebo
> z powerbanky.

## Obsah

1. [Schéma zapojení](#schéma-zapojení)
2. [Piny ESP32](#piny-esp32)
3. [Propojky (jumpery)](#propojky-jumpery)
4. [Popis bloků](#popis-bloků)
5. [Konektory](#konektory)

---

## Schéma zapojení

Schéma je rozdělené na 7 listů podle funkčních bloků. Všechny listy najdeš i v jednom PDF:
[**biotelemetrie-schema.pdf**](schema/biotelemetrie-schema.pdf) – náhled na GitHubu ukáže prvních 5 stran,
listy 6 a 7 se načtou po kliknutí na **More Pages** pod pátou stranou (nebo PDF stáhni).

| List | Obsah |
|---|---|
| [1 – Přehled](schema/01-prehled.svg) | blokové schéma: co je na desce a na který pin ESP32 to vede |
| [2 – ESP32 a napájení](schema/02-napajeni-esp32.svg) | piny DevKitu s funkcemi, napájení, jistící žárovka B1 |
| [3 – PPG](schema/03-ppg.svg) | snímač, dva stupně zesílení, filtry, propojky HP1, A1, HP2, A2, DP |
| [4 – EKG/EMG: vstup](schema/04-ekg-emg-vstup.svg) | elektrody, sledovače, přístrojový zesilovač, servo (horní propust) |
| [5 – EKG/EMG: filtry](schema/05-ekg-emg-filtry.svg) | zesílení 330×, filtry, obálka EMG, propojky SV2 a SV9 |
| [6 – Komparátor a ovládání](schema/06-komparator-ovladani.svg) | komparátor se SV10, tlačítka, vibrace, piezo, 5× WS2812B |
| [7 – Konektory](schema/07-konektory.svg) | displej OLED (SV7), I2C, MPU6050 (SV12), SV11, SV13 |

![Blokové schéma desky](schema/01-prehled.svg)

### Jak schéma číst

- **Štítek** (třeba `D39 PPG`) je spojení. Stejně pojmenované štítky jsou propojené, i když leží na
  jiném listu. Štítky jsou napsané **stejně jako popisky na desce**: `D39` je pin DevKitu (GPIO39)
  a `PPG` je název, kterým pin voláš v programu (`analogReadMilliVolts(PPG)`, funguje i `D39`).
- Všechny piny s jejich názvy jsou v tabulce [Piny ESP32](#piny-esp32).
- **▽ VGND** je virtuální zem 1,65 V, tedy polovina napájení. Zesilovače mají jen 0 V a 3,3 V, proto se
  analogové signály „houpou“ kolem 1,65 V a mohou jít nahoru i dolů.
- **Žlutý obdélník** na liště je propojka ve výchozí poloze.
- **Tečka** znamená spojení vodičů. Vodiče, které se jen kříží (bez tečky), spojené nejsou.
- IC1 až IC4 jsou čtyřnásobné operační zesilovače **TLC274**. Například IC2A je zesilovač A v pouzdře IC2.
- Označení součástek (R13, C2, IC2A…) je stejné jako v původním návrhu desky. Překreslené zapojení bylo
  vývod po vývodu strojově porovnané s originálem.

---

## Piny ESP32

Seřazeno podle čísla GPIO. Sloupec *V programu* je název pinu z knihovny `Biotelemetrie.h` –
stejný jako popisek na desce. Funguje i číslo z desky, třeba `D13`.

| GPIO | Pin DevKitu | V programu | Funkce na desce | Směr |
|---|---|---|---|---|
| IO0 | BOOT | `BOOT` | tlačítko BOOT na DevKitu | vstup, stisk = LOW |
| IO2 | D2 | `Vibrator` | vibrační motorek přes tranzistor Q1 (BSS138) | výstup, PWM |
| IO4 | D4 | `FinTouch` | dotyková plôška kolem PPG senzoru (touch T0) | dotykový vstup |
| IO5 | D5 | `CS` | SV13 pin 3 (SPI CS) | volný |
| IO12 | D12 | `touch5` | SV13 pin 8 | volný |
| IO13 | D13 | `PiezoBuzz` | piezo P1 | výstup, PWM (tón) |
| IO14 | D14 | `PPG_IR` | infračervená LED senzoru PPG (D2) | výstup |
| IO15 | D15 | `PPG_R` | červená LED senzoru PPG (D1) | výstup |
| IO16 | RX2 | `BTN1`, `BTN_UP` | horní tlačítko | vstup, stisk = LOW |
| IO17 | TX2 | `BTN2`, `BTN_DOWN` | dolní tlačítko | vstup, stisk = LOW |
| IO18 | D18 | `CLK` | SV13 pin 5 (SPI CLK) | volný |
| IO19 | D19 | `MISO` | SV13 pin 7 (SPI MISO) | volný |
| IO21 | D21 | `SDA` | I2C data: OLED, MPU6050, SV12, SV13 | I2C |
| IO22 | D22 | `SCL` | I2C hodiny: OLED, MPU6050, SV12, SV13 | I2C |
| IO23 | D23 | `MOSI` | SV13 pin 9 (SPI MOSI) | volný |
| IO25 | D25 | `BioTHRS` | DAC1: práh komparátoru IC4C | analogový výstup |
| IO26 | D26 | `DAC2` | DAC2 na SV13 pin 11 (v demu generátor průběhů a PWM) | analogový výstup |
| IO27 | D27 | `WS2812` | data pro 5× RGB LED WS2812B | výstup |
| IO32 | D32 | `touch9` | SV13 pin 10 | volný |
| IO33 | D33 | `DI`, `touch8` | SV11 pin 3 a SV13 pin 12 | analogový i digitální vstup/výstup |
| IO34 | D34 | `AI` | SV11 pin 4, zároveň INT z MPU6050 | jen vstup |
| IO35 | D35 | `BioINT` | výstup komparátoru (LOW = signál nad prahem) | jen vstup |
| IO36 | VP | `BioAmp` | signál EKG/EMG (výběr propojkou SV9) | analogový vstup |
| IO39 | VN | `PPG` | signál PPG | analogový vstup |

Ostatní piny DevKitu: **3V3** napájí celou desku, **GND** je zem, **TX0/RX0** (IO1/IO3) jsou obsazené
převodníkem USB pro sériovou linku a deska je nepoužívá, **VIN** (5 V z USB) deska nepoužívá, **EN** je reset.

### Na co si dát pozor

- **IO34, IO35, IO36 a IO39 jsou jen vstupy.** Nemají ani vnitřní pull-up, takže `INPUT_PULLUP` na nich nefunguje.
- **Analogové vstupy desky jsou na převodníku ADC1** (IO32 až IO39), takže fungují i se zapnutou WiFi.
  Převodník ADC2 (IO0, 2, 4, 12–15, 25–27) při zapnuté WiFi měřit nejde.
- **Strapping piny IO0, IO2, IO5, IO12 a IO15** ovlivňují start ESP32. Na IO12 nepřipojuj nic, co ho při
  startu drží v H: ESP32 by pak nastavil špatné napětí pro paměť flash a nenastartoval.
- **IO2:** na většině DevKitů V1 je na IO2 i modrá LED, takže svítí spolu s vibracemi.

---

## Propojky (jumpery)

Propojka je malá zkratovací čepička, kterou nasadíš na dva sousední piny lišty. Na desce volí zesílení,
filtry a režim měření. Čísla pinů jsou stejná jako ve schématu.

### PPG: HP1, A1, HP2, A2, DP (list 3)

Pět lišt 2×3. Na každé je vždy **jedna** propojka: na pinech 1–2, 3–4 nebo 5–6.

| Propojka | Co nastavuje | 1–2 | 3–4 (výchozí) | 5–6 |
|---|---|---|---|---|
| **HP1** | horní propust 1. stupně (C2 = 1 µF) | 320 kΩ → 0,50 Hz | 1,5 MΩ → 0,11 Hz | 3,3 MΩ → 0,05 Hz |
| **A1** | zesílení 1. stupně IC2A: 1 + 330 kΩ / R | 3,92 kΩ → 85× | 5,62 kΩ → 60× | 8,66 kΩ → 39× |
| **HP2** | horní propust 2. stupně (C5 = 1 µF) | 320 kΩ → 0,50 Hz | 1,5 MΩ → 0,11 Hz | 3,3 MΩ → 0,05 Hz |
| **A2** | zesílení 2. stupně IC2C: 330 kΩ / R | 8,66 kΩ → 38× | 5,62 kΩ → 59× | 3,92 kΩ → 84× |
| **DP** | dolní propust na výstupu (R41 = 100 kΩ) | 82 nF → 19 Hz | 100 nF → 16 Hz | 150 nF → 11 Hz |

- Ve výchozí poloze (všude 3–4) je celkové zesílení asi 60 × 59 ≈ 3 500×.
- **Signál naráží na horní nebo dolní okraj** (je „useknutý“)? Sniž zesílení: A1 na 5–6 a A2 na 1–2
  (obě 8,66 kΩ, celkem asi 1 500×).
- **Slabý signál?** Zvyš zesílení: A1 na 1–2 a A2 na 5–6 (asi 7 200×).
- Pozor, u A1 a A2 jdou hodnoty opačně: nejnižší zesílení je u A1 na pinech 5–6, u A2 na pinech 1–2.
- Nižší kmitočet horní propusti (HP na 5–6) propustí i pomalé změny, ale signál se po přiložení prstu
  nebo přepnutí LED ustaluje déle (několik sekund).
- Demo umí spočítat frekvenční charakteristiku pro tvoje nastavení: aplikace **Tep srdce → Zesilovač**.

### EKG / EMG: SV2 (listy 4 a 5)

Lišta 2×6 přepíná celý řetězec EKG/EMG. Propojky jsou tři a **vždy je přendej všechny tři najednou**:

| Pár pinů | EMG (piny 1–6) | EKG (piny 7–12) |
|---|---|---|
| horní propust (servo IC3C) | **1–2**: R33 82 kΩ → 19 Hz | **11–12**: R32 3,3 MΩ → 0,5 Hz |
| dolní propust zesilovače IC3B | **3–4**: C13 100 pF → 480 Hz | **9–10**: C14 1,5 nF → 32 Hz |
| výstupní filtr | **5–6**: C19 3,3 pF → prakticky bez filtru | **7–8**: C16 100 nF → 16 Hz |

EKG je pomalý signál (asi 0,5 až 40 Hz), EMG naopak obsahuje rychlé kmity svalových vláken (asi 20 až
500 Hz). Proto se filtry pro oba režimy tolik liší.

### SV9: co jde do IO36 (list 5)

| Poloha | Do ESP32 (IO36) jde |
|---|---|
| 1–2 | obálka EMG: usměrněný a vyhlazený signál, roste se silou stahu svalu |
| **2–3** (výchozí) | surový signál EKG/EMG; demo si obálku EMG počítá v programu |

### SV10: co sleduje komparátor (list 6)

| Poloha | Komparátor IC4C porovnává s prahem |
|---|---|
| 1–2 | signál PPG |
| 2–3 | signál EKG/EMG (ten, který vybírá SV9) |

### Pájecí propojky

| Propojka | Kde | Co dělá |
|---|---|---|
| **SJ1** | list 4 | spojuje kontakty 3 a 4 konektoru jack X1 s virtuální zemí EKG |
| **U$1, U$2** | list 7 | volí, který z pinů 3 a 4 konektoru displeje SV7 je napájení a který zem (viz [Konektor displeje](#konektor-displeje-sv7)) |

---

## Popis bloků

### Napájení

Deska se napájí přes USB kabel do DevKitu. Stabilizátor na DevKitu z 5 V vyrobí 3,3 V a ty přes pin
**3V3** napájejí celou desku (síť **+3V3**): operační zesilovače, LED, motorek a piezo.

Konektory pro moduly (displej, MPU6050, SV11, SV13) a pull-up rezistory sběrnice I2C jsou napájené ze sítě
**+3V3_SAFE**, která vede přes malou **žárovku B1 (3 V)**. Když na konektoru omylem zkratuješ 3,3 V se zemí,
vlákno žárovky se rozžhaví, jeho odpor vzroste a omezí proud. Žárovka přitom svítí jako varování.

Zesilovače se napájejí jen 0 V a 3,3 V. Aby signál mohl jít nahoru i dolů, pracují kolem **virtuální země
1,65 V**. Na desce jsou dvě:

- **VGND_PPG**: dělič R1/R2 (2× 100 kΩ), posílený sledovačem IC2D, kondenzátor C1 1 µF (list 3),
- **VGND_EKG**: dělič R25/R26 (2× 10 kΩ) s kondenzátorem C8 1 µF (list 4).

### ESP32 DevKit V1

Mozek desky: dvoujádrový procesor 240 MHz s WiFi a Bluetooth. Programuje se přes USB (Arduino IDE, deska
*ESP32 Dev Module*). Na listu 2 je nakreslený pohled shora na DevKit s popisem, kam vede každý pin.

### PPG – tep a saturace kyslíkem (list 3)

**Jak to funguje:** Přiložíš prst na senzor. Červená LED **D1** (IO15) nebo infračervená LED **D2** (IO14)
ho prosvítí a fotodioda **BPW34 (D3)** měří, kolik světla prošlo. S každým úderem srdce se v prstu na
okamžik zvětší objem krve, takže prošlého světla je nepatrně méně. Tahle změna je ale mnohem menší než
samotné světlo, proto signál projde řetězcem:

1. **Horní propust HP1** (C2 + rezistor zvolený propojkou HP1) odstraní stálou složku (okolní světlo,
   tloušťku prstu) a nechá jen pulzující část.
2. **1. zesilovač IC2A** (neinvertující) zesílí 39× až 85× podle propojky A1. R14 ‖ C4 omezí pásmo na 22 Hz.
3. **Horní propust HP2** (C5 + propojka HP2) a **sledovač IC2B**, který ji oddělí od dalšího stupně.
4. **2. zesilovač IC2C** (invertující) zesílí 38× až 84× podle propojky A2.
5. **Dolní propust DP** (R41 + kondenzátor zvolený propojkou DP) vyhladí šum.

Výsledný signál **PPG** jde do ESP32 na **IO39** a na propojku SV10 komparátoru.

Fotodioda pracuje bez napájení (fotovoltaicky): katoda je na virtuální zemi a anoda vede jen přes
kondenzátor C2. Saturaci kyslíkem (SpO2) demo odhaduje z poměru pulzů při červeném a infračerveném
světle. Okysličená a odkysličená krev totiž pohlcují tyhle dvě barvy různě.

**Dotyková plôška** kolem senzoru je připojená na **IO4** (dotykový vstup T0). Když na senzoru leží prst,
hodnota `touchRead(FinTouch)` výrazně klesne. Tak program pozná, že může měřit.

### EKG a EMG (listy 4 a 5)

**Elektrody** se připojují konektorem jack 3,5 mm **X1**, nebo vodiči do lišty **SV1**:

- **R** a **L** jsou měřicí elektrody. Pro EKG je dej na pravou a levou ruku (zápěstí), pro EMG obě na
  sval, pár centimetrů od sebe.
- **F** je referenční elektroda. Zesilovač IC3D ji drží na virtuální zemi 1,65 V. Dej ji na místo bez
  svalu, třeba na kost u lokte nebo na nohu.

**Cesta signálu:**

1. **Sledovače IC1A, IC1D** mají obrovský vstupní odpor, takže elektrody nezatěžují. Rezistory R5, R6
   (390 kΩ) chrání vstupy.
2. **Přístrojový zesilovač IC1B + IC1C** zesílí **rozdíl** napětí R − L asi 8× (G = 4,9 + 78 kΩ / R21).
   Rušení, které je na obou elektrodách stejné (hlavně 50 Hz ze sítě), skoro úplně potlačí.
3. **Servo IC3C** je integrátor. Sleduje pomalý posun výstupu a vrací ho do reference zesilovače, takže
   působí jako horní propust: 0,5 Hz pro EKG nebo 19 Hz pro EMG (SV2). Odstraní posun napětí na elektrodách.
4. **IC3B** zesílí signál ještě 330× (R39 / R31). Kondenzátor ve zpětné vazbě omezí vysoké kmitočty:
   32 Hz pro EKG, 480 Hz pro EMG (SV2).
5. **Výstupní filtr R40 + C16** EKG dál vyhladí (16 Hz). Pro EMG je místo něj C19, který skoro nefiltruje.

Celkové zesílení je asi 8 × 330 ≈ **2 700×**: z kmitu EKG o velikosti 0,5 mV na kůži je asi 1,3 V.
Výsledný signál **EKG_EMG** se točí kolem 1,65 V.

**Obálka EMG (IC4D, IC4A, IC4B):** IC4A s diodami D4 a D7 tvoří dvoucestný usměrňovač. Z kmitů kolem
1,65 V udělá jen výchylky jedním směrem (absolutní hodnotu). R49 a C20 je vyhladí (asi 17 Hz). Vznikne
plynulá křivka, **obálka**, která roste se silou stahu svalu.

Propojka **SV9** vybírá, co jde do ESP32 na **IO36**: surový signál, nebo obálku.

### Komparátor (list 6)

Operační zesilovač **IC4C** zapojený jako komparátor porovnává signál vybraný propojkou **SV10** (PPG nebo
EKG/EMG) s **prahem**, který nastaví program na **DAC IO25**:

- signál **nad** prahem: výstup **BIO_INT (IO35) = LOW** a svítí červená LED **D5**,
- signál **pod** prahem: BIO_INT = HIGH, D5 nesvítí.

Rezistor R47 (220 kΩ) přidává malou hysterezi (asi 0,1 V), aby výstup při průchodu prahem nekmital.
V programu: `dacWrite(BioTHRS, 0–255)` nastaví práh 0 až 3,3 V a `digitalRead(BioINT)` přečte
výsledek. Na IO35 jde zachytit i přerušení, takže ESP32 může reagovat na každý tep okamžitě.

### Tlačítka (list 6)

Dvě tlačítka na levém okraji desky: **BTN1** (horní) na **IO16** a **BTN2** (dolní) na **IO17**. Rezistor
3,3 kΩ (R37, R22) drží vstup v klidu na 3,3 V (HIGH). Stisk ho spojí se zemí (LOW). Kondenzátor 100 nF
(C10, C7) tlumí zákmity kontaktů. Třetí tlačítko **BOOT** je přímo na DevKitu (IO0).

### Vibrační motorek (list 6)

Motorek **BR1** je napájený z +3V3 a k zemi ho spíná tranzistor MOSFET **Q1 (BSS138)**, řízený z **IO2**.
Pinem ESP32 by se motorek roztočit nedal, potřebuje víc proudu. Rezistor R50 (1 MΩ) drží tranzistor
vypnutý při startu. Dioda D6 pohltí napěťovou špičku, která vznikne při vypnutí motoru. Sílu vibrací
nastavíš PWM.

### Piezo (list 6)

Piezoměnič **P1** je připojený přímo na **IO13**. Tón vyrobíš PWM signálem, třeba `tone()` nebo
`ledcWriteTone()`.

### 5× RGB LED WS2812B (list 6)

Pět „chytrých“ LED v řetězci. Data jdou z **IO27** do první LED, ta si vezme svou barvu a zbytek pošle
dál. Každá LED má vlastní blokovací kondenzátor 100 nF. LED jsou napájené z 3,3 V. WS2812B jsou stavěné
na 5 V, takže při 3,3 V svítí o něco slaběji (hlavně modrá a bílá). Knihovna: například **Adafruit NeoPixel**
(`NEO_GRB + NEO_KHZ800`).

### Displej OLED (SV7)

Displej 1,3″ s řadičem **SH1106**, 128 × 64 bodů, na sběrnici I2C s adresou **0x3C**. Demo používá knihovnu
**U8g2** (`U8G2_SH1106_128X64_NONAME_F_HW_I2C`).

### MPU6050 (SV12)

Modul **GY-521** s akcelerometrem a gyroskopem **MPU6050** (I2C adresa **0x68**) se zasouvá do lišty
**SV12**. Jeho poslední pin **INT** přitom dosedne do SV11 pin 4, takže přerušení z MPU6050 jde na **IO34**.

### Sběrnice I2C

Displej, MPU6050 i moduly na SV12 a SV13 sdílejí dva vodiče: **SDA (IO21)** a **SCL (IO22)**. Pull-up
rezistory R42 a R43 (10 kΩ) je drží v klidu na 3,3 V. Každé zařízení na sběrnici má svou adresu.

---

## Konektory

### Konektor displeje (SV7)

| Pin SV7 | Signál |
|---|---|
| 1 | SDA (IO21) |
| 2 | SCL (IO22) |
| 3 | VCC nebo GND podle propojky U$2 |
| 4 | GND nebo VCC podle propojky U$1 |

Displeje se prodávají s prohozeným napájením. Pájecí propojky nastav podle pořadí pinů na tvém displeji:

| Piny na displeji | SV7 pin 3 (U$2) | SV7 pin 4 (U$1) |
|---|---|---|
| GND VCC SCL SDA | VCC (3,3 V) | GND |
| VCC GND SCL SDA | GND | VCC (3,3 V) |

U každé propojky spoj střední plošku vždy jen s jednou krajní.

### I2C / MPU6050 (SV12)

| Pin SV12 | Signál | Pin modulu GY-521 |
|---|---|---|
| 1 | SDA (IO21) | SDA |
| 2 | SCL (IO22) | SCL |
| 3 | GND | GND |
| 4 | +3V3_SAFE | VCC |

Pin **INT** modulu GY-521 dosedne do SV11 pin 4 (IO34).

### Analogové vstupy (SV11)

| Pin SV11 | Signál |
|---|---|
| 1 | +3V3_SAFE |
| 2 | GND |
| 3 | IO33 (`DI`): analog i digitál, vstup i výstup |
| 4 | IO34 (`AI`): jen vstup; se zasunutým GY-521 je na něm INT z MPU6050 |

### Rozšiřující konektor (SV13, 2×7)

| Pin | Signál | | Pin | Signál |
|---|---|---|---|---|
| 1 | +3V3_SAFE | | 2 | +3V3_SAFE |
| 3 | CS (IO5) | | 4 | SCL (IO22) |
| 5 | CLK (IO18) | | 6 | SDA (IO21) |
| 7 | MISO (IO19) | | 8 | IO12 |
| 9 | MOSI (IO23) | | 10 | IO32 |
| 11 | IO26 (DAC2) | | 12 | IO33 |
| 13 | GND | | 14 | GND |

Piny IO5, IO18, IO19 a IO23 jsou výchozí piny sběrnice SPI na ESP32 (VSPI).

### Elektrody (X1 a SV1)

| Signál | Jack X1 | Lišta SV1 | Elektroda |
|---|---|---|---|
| R | pin 1 | pin 9 | měřicí (pravá ruka / sval) |
| L | pin 5 | pin 5 | měřicí (levá ruka / sval) |
| F | pin 2 | pin 1 | referenční |
| – | piny 3, 4 | – | přes pájecí propojku SJ1 na virtuální zem EKG |
| VGND_EKG | – | piny 2, 3, 4, 6, 7, 8, 10 | virtuální zem EKG (1,65 V) |

---

*Dokumentace k výukové desce Biotelemetrie. Všechna práva vyhrazena, jen pro studijní účely.*
