# Lekce 10 – Displej: text

> **Motivace:** Monitor u lůžka ukazuje tep, saturaci a tlak tak velkými číslicemi, aby je sestra
> přečetla už ode dveří. Teploměr, glukometr i tlakoměr mají malý displej s jedním jasným číslem
> a jednotkou. Displej je hlavní cesta, kterou přístroj mluví s člověkem. Dnes ho rozsvítíš,
> naučíš ho psát česky a uděláš si stopky – se kterými se dá i ručně změřit tep.

| | |
|---|---|
| **Naučíš se** | knihovna U8g2, kreslení do paměti a odeslání na displej (`clearBuffer`, `sendBuffer`), souřadnice a účaří, písma s češtinou, výpis čísel, text v proměnné `String`, zarovnání na střed |
| **Na desce použiješ** | OLED displej 128 × 64 bodů (řadič SH1106), tlačítka `BTN1` a `BTN2` |
| **Čas** | 45 minut |
| **Hotový program** | `L10_Displej_text.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L10_Displej_text*) |

## Jak to funguje
Displej má 128 × 64 bodů (**pixelů**). Každý bod je malá svítivá dioda (OLED), proto je černá
opravdu černá. S procesorem si displej povídá po dvou vodičích sběrnice **I²C** (piny `SDA`
a `SCL`). Ovládáme ho knihovnou **U8g2** a na desce je řadič **SH1106**:
```cpp
#include <U8g2lib.h>
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
```
Dlouhý název říká: řadič SH1106, 128 × 64 bodů, `F` = celý obraz se drží v paměti, `HW_I2C` =
hardwarová sběrnice I²C. `U8G2_R0` znamená „neotáčet“ a `U8X8_PIN_NONE` „bez resetovacího pinu“.
Pozor: AI často navrhne podobný řadič SSD1306 – s ním by byl obraz posunutý nebo rozsypaný.

**Nejdřív kreslíš do paměti, pak posíláš.** `clearBuffer()` vymaže obraz v paměti procesoru,
potom do něj kreslíš (text, čísla…) a teprve `sendBuffer()` pošle celý obraz na displej. Odeslání
trvá asi 30 ms, takže displej stačí obnovovat zhruba 30× za sekundu.

**Souřadnice.** Bod (0, 0) je vlevo nahoře, x roste doprava (0–127), y **dolů** (0–63).
U textu je y **účaří** – spodní hrana písmen (bez ocásků, jako má „y“ nebo „p“). Text na
`setCursor(0, 0)` by tak byl celý nad horním okrajem.

**Písma.** U8g2 má stovky písem. Česká písmena (ě, š, č, ř, ž, ů…) mají jen písma, jejichž název
končí na **`_te`**, například `u8g2_font_6x12_te`, `u8g2_font_helvB10_te` nebo
`u8g2_font_helvB18_te`. Číslo v názvu zhruba udává výšku písma v bodech, `B` znamená tučné.
Písma s koncovkou **`_tn`** obsahují jen číslice a pár znaků (`.` `:` `-`) – hodí se na velká čísla,
třeba `u8g2_font_logisoso28_tn`. Aby `print()` česká písmena správně poslal, zavolej v `setup()`
`u8g2.enableUTF8Print()`.

## Krok za krokem

### Krok 1 – Nainstaluj knihovnu a napiš „Ahoj!“
V Arduino IDE otevři *Nástroje → Spravovat knihovny…*, vyhledej **U8g2** (autor oliver)
a klikni na *Instalovat*. Pak nahraj:
```cpp
#include <Biotelemetrie.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  u8g2.begin();                         // spusť displej
  u8g2.clearBuffer();                   // vymaž obraz v paměti
  u8g2.setFont(u8g2_font_helvB10_te);   // vyber písmo
  u8g2.setCursor(0, 14);                // x = 0, účaří y = 14
  u8g2.print("Ahoj!");
  u8g2.sendBuffer();                    // pošli obraz na displej
}

void loop() {
}
```
Vlevo nahoře se objeví „Ahoj!“. Zkus změnit souřadnice v `setCursor` a text posunout.

### Krok 2 – Čeština a víc řádků
`setup()` přepiš takto:
```cpp
void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();               // print() umí česká písmena
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);      // 6 bodů široké, 12 vysoké, s češtinou
  u8g2.setCursor(0, 11);
  u8g2.print("Příliš žluťoučký kůň");
  u8g2.setCursor(0, 25);
  u8g2.print("úpěl ďábelské ódy.");
  u8g2.setFont(u8g2_font_helvB18_te);   // velké tučné písmo
  u8g2.setCursor(0, 54);
  u8g2.print("Řeřicha");
  u8g2.sendBuffer();
}
```
Tři řádky textu, poslední velkým písmem. Teď schválně zkoušej chyby:
- `6x12_te` přepiš na `6x12_tr` – písmena s háčky a čárkami zmizí (písmo je nemá).
- smaž `enableUTF8Print()` – místo českých písmen se objeví nesmysly.
- u prvního řádku dej `setCursor(0, 4)` – text se ořízne, protože y je spodní hrana písmen.

### Krok 3 – Číslo, které se mění
Displej teď obnovujeme v `loop()`: pokaždé celý obraz vymažeme, nakreslíme znovu a pošleme.
```cpp
void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();
}

void loop() {
  u8g2.clearBuffer();                   // každý snímek kreslíme znovu od začátku
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 12);
  u8g2.print("Čas od zapnutí:");
  u8g2.setCursor(0, 30);
  u8g2.print(millis() / 1000.0, 1);     // sekundy s jedním desetinným místem
  u8g2.print(" s");
  u8g2.sendBuffer();
}
```
Čas běží po desetinách sekundy. `print(cislo, 1)` vypíše číslo s jedním desetinným místem (stejně
jako `Serial.print` v lekci 04). Dělíme `1000.0`, ne `1000` – jinak by se dělilo celými čísly
a desetiny by se ztratily. Zkus vynechat `clearBuffer()`: číslice se začnou kreslit přes sebe.

### Krok 4 – Velké číslo uprostřed
Aby šlo číslo zarovnat na střed, potřebujeme vědět, jak bude široké. Proto ho nejdřív převedeme na
**text** – proměnnou typu `String`. `u8g2.getUTF8Width()` pak řekne šířku textu v bodech
(aktuálním písmem). Funkce U8g2 chtějí text v „céčkové“ podobě, tu vrátí `text.c_str()`.
Napíšeme si na to vlastní funkci (lekce 07) – nad `setup()` přidej:
```cpp
// Napíše text vodorovně doprostřed displeje; y = účaří (spodní hrana písmen)
void naStred(String text, int y) {
  int sirka = u8g2.getUTF8Width(text.c_str());   // šířka textu v bodech (aktuálním písmem)
  u8g2.setCursor((128 - sirka) / 2, y);
  u8g2.print(text);
}
```
A v `loop()` nahraď tři řádky `setCursor(0, 30)`, `print(millis() …)` a `print(" s")` tímhle:
```cpp
  float sekundy = millis() / 1000.0;
  u8g2.setFont(u8g2_font_logisoso28_tn);   // velké číslice (jen čísla, bez písmen)
  naStred(String(sekundy, 1), 48);         // číslo -> text s jedním desetinným místem, doprostřed
  u8g2.setFont(u8g2_font_helvB10_te);
  u8g2.print(" s");                        // jednotka hned za číslem
```
`String(sekundy, 1)` udělá z čísla text, třeba `"12.3"`. Písmo `logisoso28_tn` nemá písmena,
proto jednotku „s“ píšeme jiným písmem. `print` pokračuje tam, kde předchozí text skončil.

### Krok 5 – Stopky
Zdravotníci často měří tep ručně: 15 sekund počítají údery na zápěstí a výsledek vynásobí čtyřmi.
Na to se hodí stopky. Přidej tlačítkové funkce `stiskBTN1()` a `stiskBTN2()` z lekce 08 (i s jejich
proměnnými) a nahoru proměnné stopek:
```cpp
bool bezi = false;              // běží stopky?
unsigned long start = 0;        // kdy (millis) se stopky naposledy rozběhly
unsigned long namereno = 0;     // čas naměřený před posledním zastavením [ms]
```
Do `setup()` přidej `pinMode(BTN1, INPUT);` a `pinMode(BTN2, INPUT);`. Na začátek `loop()`
přijde obsluha tlačítek a výpočet času:
```cpp
  // --- tlačítka ---
  if (stiskBTN1()) {
    if (bezi) {
      namereno = namereno + (millis() - start);   // stop: přičti právě uběhlý úsek
      bezi = false;
    } else {
      start = millis();                           // start: začni měřit nový úsek
      bezi = true;
    }
  }
  if (stiskBTN2() && !bezi) {   // vynulovat jdou jen zastavené stopky
    namereno = 0;
  }

  // --- kolik je na stopkách ---
  unsigned long ms = namereno;
  if (bezi) {
    ms = ms + (millis() - start);
  }
  float sekundy = ms / 1000.0;

  String stav = "stojí";
  String napoveda = "BTN1 start  BTN2 nula";
  if (bezi) {
    stav = "běží";
    napoveda = "BTN1 stop";
  }
```
Kreslení v `loop()` pak vypadá takto (řádek `float sekundy = millis() / 1000.0;` z kroku 4 smaž):
```cpp
  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_helvB10_te);          // nadpis: tučné písmo s češtinou
  u8g2.setCursor(0, 12);
  u8g2.print("Stopky");

  u8g2.setFont(u8g2_font_6x12_te);             // stav vpravo nahoře, zarovnaný k pravému okraji
  u8g2.setCursor(128 - u8g2.getUTF8Width(stav.c_str()), 12);
  u8g2.print(stav);

  u8g2.setFont(u8g2_font_logisoso28_tn);       // velké číslice (jen čísla, bez písmen)
  naStred(String(sekundy, 1), 48);             // čas s jedním desetinným místem doprostřed
  u8g2.setFont(u8g2_font_helvB10_te);
  u8g2.print(" s");                            // jednotka hned za číslem

  u8g2.setFont(u8g2_font_6x12_te);             // nápověda dole
  naStred(napoveda, 62);

  u8g2.sendBuffer();
```
`BTN1` stopky spustí a zastaví, `BTN2` je vynuluje. Stav vpravo nahoře a nápověda dole se mění podle
toho, jestli stopky běží. Stopky „pamatují“ i přerušené měření: po dalším startu pokračují.
Celý program je v `L10_Displej_text.ino`.

## Úkoly
1. ★ Změň nadpis a vyzkoušej jiná písma s češtinou (`u8g2_font_ncenB10_te`, `u8g2_font_t0_16b_te`…).
2. ★★ Po 15 sekundách ať stopky krátce pípnou bzučákem (`tone`, lekce 05) – znamení, že máš
   přestat počítat údery. Pípnout musí jen jednou, ne 30× za sekundu.
3. ★★ Zobrazuj čas ve tvaru minuty:sekundy (např. `1:05.3`). Nápověda: `ms / 60000` jsou celé
   minuty a `%` (lekce 07) dá zbytek.
4. ★★★ Kalkulačka tepu: po zastavení stopek zadávej tlačítkem `BTN2` počet napočítaných úderů
   (každý stisk +1) a na displeji ukaž tep za minutu: `údery × 60 / sekundy`.

## AI jako pomocník
AI ti napíše i program pro displej – ale **rozumět mu musíš ty**. Úkoly nejdřív zkus sám a AI
používej na vysvětlení, nápovědu a kontrolu, ne na hotová řešení. Nevěř jí naslepo: u displejů
se plete obzvlášť často, a přitom velmi sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč knihovna U8g2 kreslí nejdřív do paměti a na displej pošle celý obraz až příkazem `sendBuffer()`? Jak dlouho takové odeslání trvá?“

Vysvětlení si ověř měřením: v programu z kroku 3 si těsně před `u8g2.sendBuffer()` ulož
`unsigned long t = millis();` a hned za ním vypiš `Serial.println(millis() - t);` (do `setup()`
přidej `Serial.begin(115200);`). Kolik milisekund odeslání trvá a kolikrát za sekundu se tedy dá
displej obnovit? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód pro displej, zkontroluj:
- že používá řadič **SH1106** (`U8G2_SH1106_128X64_NONAME_F_HW_I2C`) – s SSD1306 nebo knihovnou
  Adafruit_SSD1306 bude obraz posunutý nebo rozsypaný,
- že text s háčky a čárkami píše písmem s koncovkou `_te` a v `setup()` volá `enableUTF8Print()`,
- že každý snímek začíná `clearBuffer()` a končí `sendBuffer()`,
- že y v `setCursor()` bere jako účaří – s `setCursor(0, 0)` je text celý nad okrajem.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Nahoře ať je nápis ‚Čas od zapnutí:‘ a pod ním
velkými číslicemi celé sekundy“. Nahraje se, ale nedělá, co má – chyby jsou v něm dvě. Než
rozbalíš řešení, zkus je najít a říct, co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();
}

void loop() {
  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.setCursor(0, 12);
  u8g2.print("Čas od zapnutí:");
  u8g2.setFont(u8g2_font_logisoso28_tn);    // velké číslice
  u8g2.setCursor(0, 50);
  u8g2.print(millis() / 1000);              // celé sekundy
  u8g2.sendBuffer();
}
```
<details><summary>Řešení</summary>

**V nápisu chybí písmena s háčky a čárkami.** Písmo `u8g2_font_6x12_tr` česká písmena nemá –
koncovka `_tr` znamená jen základní anglické znaky. Správně je `u8g2_font_6x12_te`. AI sahá
po `_tr`, protože je v anglických příkladech nejčastější.

**Číslice se kreslí přes sebe.** V `loop()` chybí `u8g2.clearBuffer();`. Obraz v paměti se nikdy
nevymaže a každé nové číslo se nakreslí přes to staré – po pár sekundách je z něj nečitelná
skvrna. Každý snímek má začínat takhle:
```cpp
void loop() {
  u8g2.clearBuffer();                       // každý snímek kresli od začátku
  u8g2.setFont(u8g2_font_6x12_te);          // _te = písmo s češtinou
```
AI na `clearBuffer()` ráda zapomene: v programu, který kreslí jen jednou v `setup()`, by to
nevadilo, v `loop()` ano.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (čas ve tvaru minuty:sekundy), nech si od AI napsat její
verzi a porovnej je. Čím se liší? Která se ti čte líp? Ukáže ta od AI správně `1:05.3`, nebo
třeba `1:5.3`?

## Co dál
← [Lekce 09 – Dotykové tlačítko](../L09_Dotyk/README.md)

→ [Lekce 11 – Displej: grafika](../L11_Displej_grafika/README.md): na displej nakreslíme čáry, kruhy a ukazatel, který se hýbe se signálem z prstu.
