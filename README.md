# Biotelemetrie – výuková deska

Všechno k výukové desce Biotelemetrie (shield pro ESP32 DevKit V1) na jednom místě:
knihovna pro vlastní programy, demonstrační firmware a dokumentace.

| Potřebuju… | Kde |
|---|---|
| vrátit na desku demo | podržet **BOOT 10 s**, nebo [webová obnova desky](https://prochmichal.github.io/biotelemetrie/) |
| napsat vlastní program | knihovna [Biotelemetrie.zip](https://github.com/prochmichal/biotelemetrie/releases/latest/download/Biotelemetrie.zip) |
| pochopit zapojení desky | [`docs/`](docs/) |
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
| D16 BTN1 / D17 BTN2 | `BTN1` / `BTN2` | horní / dolní tlačítko (stisk = LOW) |
| D4 FinTouch | `FinTouch` | dotyková plôška kolem PPG senzoru (`touchRead`) |
| D2 Vibrator | `Vibrator` | vibrační motorek |
| D13 PiezoBuzz | `PiezoBuzz` | piezo (`tone`) |
| D27 WS2812 | `WS2812` | 5× RGB LED WS2812B |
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

   Starší názvy `PIN_BTN1`, `PIN_BUZZER`, `PIN_PPG`… fungují dál.

## Návrat do dema: BOOT 10 sekund

1. Podrž tlačítko **BOOT** na DevKitu 10 sekund, dokud deska nezavibruje, a pusť ho.
2. Deska přejde do **obnovy**, připojí se k WiFi a stáhne nejnovější demo z tohoto repozitáře.
   Průběh ukazuje na displeji a na LED.
3. Po stažení se demo samo spustí.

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
