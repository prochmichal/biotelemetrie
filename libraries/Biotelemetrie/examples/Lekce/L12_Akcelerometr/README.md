# Lekce 12 – Akcelerometr

> **Motivace:** Chytré hodinky poznají, že jejich majitel upadl, a samy zavolají pomoc. Krokoměr počítá
> kroky, spánková laboratoř podle pohybů zápěstí pozná, kdy spíš, a neurolog akcelerometrem změří třes
> ruky u Parkinsonovy nemoci. Ve všech je stejný drobný čip – **akcelerometr**. Na desce je v konektoru
> SV12 modul MPU6050 a dnes z něj přečteš první čísla.

| | |
|---|---|
| **Naučíš se** | knihovnu Adafruit MPU6050, sběrnici I²C, zrychlení v m/s² a v g, osy desky (`osyDesky`), velikost vektoru (`sqrt`), rozsah senzoru |
| **Na desce použiješ** | akcelerometr MPU6050 (modul v konektoru SV12), displej, bzučák `PiezoBuzz` |
| **Čas** | 45 minut |
| **Hotový program** | `L12_Akcelerometr.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L12_Akcelerometr*) |

## Jak to funguje
**Akcelerometr** měří zrychlení ve třech navzájem kolmých směrech – **osách** X, Y a Z. Uvnitř čipu je
mikroskopické závaží na pružinkách. Když deskou pohneš, závaží se kvůli setrvačnosti opozdí a čip změří,
o kolik se vychýlilo.

Akcelerometr cítí i **gravitaci**. Deska v klidu ukazuje zrychlení 9,81 m/s² směrem **nahoru** – stejně,
jako kdyby seděla v raketě, která zrychluje vzhůru. Této hodnotě se říká **1 g**. Díky tomu akcelerometr
pozná, kde je „nahoře“ (tak mobil otáčí obrazovku). Celkové zrychlení je:
- v klidu **1 g** (ať je deska otočená jakkoli),
- při volném pádu skoro **0 g** – proto jde pád poznat,
- při nárazu nebo prudkém pohybu krátce i **několik g**.

**Sběrnice I²C.** MPU6050 je s ESP32 propojený dvěma vodiči: SDA (data) a SCL (hodiny). Na stejných
dvou vodičích visí i displej. Každé zařízení má svou **adresu** (MPU6050 0x68, displej 0x3C), takže
si zprávy nepletou.

**Knihovna Adafruit MPU6050** obstará komunikaci a vrátí zrychlení v **m/s²**. Pozor: modul stojí
v konektoru kolmo k desce a je otočený, jeho osy proto nesedí s osami desky. Funkce `osyDesky(x, y, z)`
z `Biotelemetrie.h` hodnoty přepočítá na osy desky:
- **X** míří doprava,
- **Y** nahoru po desce (k displeji),
- **Z** ven z desky – když deska leží na stole, je z ≈ +9,81 m/s².

**Rozsah.** MPU6050 umí měřit do ±2, ±4, ±8 nebo ±16 g. Malý rozsah měří jemněji, velký se nezahltí
při nárazu. Knihovna začíná na ±2 g.

## Krok za krokem

### Krok 1 – Nainstaluj knihovnu a najdi senzor
V Arduino IDE otevři *Nástroje → Spravovat knihovny…*, vyhledej **Adafruit MPU6050** a nainstaluj ji.
Když se IDE zeptá na závislosti (Adafruit Unified Sensor, Adafruit BusIO), zvol **Instalovat vše**.
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_MPU6050.h>

Adafruit_MPU6050 mpu;          // objekt pro akcelerometr

void setup() {
  Serial.begin(115200);
  if (mpu.begin()) {           // begin() vrátí true, když senzor odpoví
    Serial.println("MPU6050 nalezen");
  } else {
    Serial.println("MPU6050 nenalezen - je modul zasunutý v SV12?");
  }
}

void loop() {
}
```
Otevři Sériový monitor (115200 Bd). Když zprávu nevidíš, stiskni na DevKitu tlačítko **EN** (reset) –
program se spustí znovu.

### Krok 2 – První čísla
```cpp
void loop() {
  sensors_event_t a, g, temp;        // a = zrychlení, g = gyroskop, temp = teplota
  mpu.getEvent(&a, &g, &temp);       // přečti všechno najednou
  Serial.print("x: ");
  Serial.print(a.acceleration.x);
  Serial.print("  y: ");
  Serial.print(a.acceleration.y);
  Serial.print("  z: ");
  Serial.println(a.acceleration.z);
  delay(200);                        // jen aby se výpis dal číst
}
```
`sensors_event_t` je **struktura** – jedna proměnná, ve které je víc hodnot. Zrychlení ve směru x je
v `a.acceleration.x`. Znak `&` před `a` znamená „adresa proměnné `a`“: funkce `getEvent` tak ví, kam
má výsledek zapsat.

Polož desku na stůl. Hodnota kolem 9,8 je u **x**, ne u z! To jsou osy modulu, který na desce stojí
nastojato.

### Krok 3 – Osy desky
```cpp
  float x = a.acceleration.x;
  float y = a.acceleration.y;
  float z = a.acceleration.z;
  osyDesky(x, y, z);                 // osy modulu -> osy desky
```
`osyDesky` dostane přímo tvoje proměnné (ne jen jejich kopie), a proto je může přepsat. Vypiš `x`, `y`,
`z` a vyzkoušej:

| Poloha desky | Kde je ≈ 9,8 m/s² |
|---|---|
| leží na stole displejem nahoru | z ≈ +9,8 |
| leží displejem dolů | z ≈ −9,8 |
| stojí na spodní hraně, displej nahoře | y ≈ +9,8 |
| stojí na levé hraně, pravý okraj nahoře | x ≈ +9,8 |

Pravidlo: osa, která míří **nahoru**, ukazuje +9,8.

### Krok 4 – Jednotky g a celkové zrychlení
```cpp
const float JEDNO_G = 9.81;          // 1 g = 9,81 m/s² (nad setup)
...
  x = x / JEDNO_G;                   // m/s² -> g
  y = y / JEDNO_G;
  z = z / JEDNO_G;
  float celkem = sqrt(x * x + y * y + z * z);   // Pythagorova věta ve 3D
  Serial.print("celkem: ");
  Serial.println(celkem, 2);         // 2 desetinná místa
```
Desku jakkoli natoč a nech v klidu – `celkem` je pořád asi **1,00 g**. Zatřes s ní: hodnota vyskočí
nad 2 g. Rychle s deskou pohni dolů: na okamžik klesne pod 1 g – stejně jako když se rozjede výtah
směrem dolů a ty se cítíš lehčí.

### Krok 5 – Displej a detektor nárazu
Teď čísla přeneseme na displej (lekce 10 a 11) a přidáme hlídání nárazu. Náraz trvá jen pár milisekund,
ale překreslení displeje trvá asi 35 ms. Proto senzor čteme **v každém průchodu `loop()`** a displej
kreslíme jen 5× za sekundu pomocí `millis()`:
```cpp
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);   // v setup(): měř až ±8 g
...
  if (celkem > PRAH_NARAZU) {
    if (millis() - casNarazu > 1000) {    // nový náraz – pípni nejvýš jednou za sekundu
      tone(PiezoBuzz, 2000, 100);
      casNarazu = millis();
      silaNarazu = 0;
    }
    if (celkem > silaNarazu) {
      silaNarazu = celkem;                // zapamatuj si vrchol nárazu
    }
  }

  if (millis() - posledniKresleni >= 200) {
    posledniKresleni = millis();
    kresli();                             // vlastní funkce, která vše nakreslí
  }
```
Na displeji uvidíš X, Y, Z v g, u každé osy sloupec (doprava = kladná hodnota), celkové zrychlení
a sílu posledního nárazu. Zatřes deskou – pípne a ukáže, kolik g to bylo. Celý program je
v `L12_Akcelerometr.ino`.

## Úkoly
1. ★ Změň `PRAH_NARAZU` na 1,5 g a pak na 4 g. Jak silně musíš zatřást, aby deska pípla?
2. ★★ **Která strana je nahoře?** Podle největší osy napiš na displej „displejem nahoru“, „displejem
   dolů“ nebo „stojí“ (třeba `if (z > 0.8)`). Tak mobil pozná, jak otočit obrazovku.
3. ★★ **Gyroskop:** `g.gyro.x`, `g.gyro.y`, `g.gyro.z` je rychlost otáčení v rad/s. Převeď je také
   funkcí `osyDesky` a vynásob `RAD_TO_DEG` – dostaneš °/s. Ukaž na displeji, jak rychle desku točíš
   kolem osy Z.
4. ★★★ **Krokoměr:** při chůzi celkové zrychlení s každým krokem poskočí nad ~1,2 g. Počítej, kolikrát
   `celkem` překročí práh (jen při přechodu zdola nahoru, jako u tlačítka v lekci 3) a mezi kroky
   nech aspoň 300 ms. Projdi se s deskou v ruce a porovnej s krokoměrem v mobilu.

## AI jako pomocník
U akcelerometru AI často „ví“ věci, které na téhle desce neplatí – modul je tu otočený a knihovna
počítá v jiných jednotkách, než by AI čekala. Úkoly proto zkus nejdřív sám a od AI chtěj vysvětlení,
nápovědu nebo kontrolu. **Rozumět programu musíš ty** – AI se plete, a to velmi sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč akcelerometr ukazuje zrychlení 1 g (9,81 m/s²), i když deska leží v klidu na stole a nikam
> nezrychluje? A proč by při volném pádu ukazoval skoro 0?“

Vysvětlení si ověř s hotovým programem `L12_Akcelerometr.ino`: desku natáčej do různých poloh
a vždy ji nech chvíli v klidu. Kolik ukazuje `celkem`? A která osa má +1 g, když desku postavíš
na spodní hranu? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že hodnoty z knihovny převádí funkcí `osyDesky(x, y, z)` – osy modulu nesedí s osami desky
  (na stole je 9,8 u x, ne u z),
- že nemíchá jednotky: knihovna vrací **m/s²**, ne g – práh v g se musí porovnávat s hodnotou
  vydělenou 9,81,
- že při hlídání nárazů nastaví větší rozsah (`MPU6050_RANGE_8_G`) – výchozí ±2 g se při ráně
  „zasekne“ na 2 g,
- že používá knihovnu **Adafruit MPU6050** – jiné knihovny pro MPU6050 mají jiné funkce i jednotky.

**Najdi chybu.** Tenhle kód napsala AI na zadání „pípni, když deskou prudce zatřeseš (náraz nad
4 g)“. Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_MPU6050.h>

Adafruit_MPU6050 mpu;
const float PRAH = 4.0;                   // [g] od kolika je to náraz

void setup() {
  mpu.begin();
}

void loop() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x;
  float y = a.acceleration.y;
  float z = a.acceleration.z;
  float celkem = sqrt(x * x + y * y + z * z);   // celkové zrychlení

  if (celkem > PRAH) {
    tone(PiezoBuzz, 2000, 100);           // náraz -> pípni
  }
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. Knihovna vrací zrychlení v **m/s²**. V klidu je `celkem` asi 9,8 – a to je víc než 4. Deska
   proto pípá pořád, i když leží na stole. Správně:
   `float celkem = sqrt(x * x + y * y + z * z) / 9.81;   // m/s² -> g`
2. Výchozí rozsah je ±2 g. Každá osa se zastaví na 2 g, takže `celkem` nikdy nepřekročí asi 3,5 g
   (√(2² + 2² + 2²)). Ani po opravě jednotek by deska nepípla. Do `setup()` patří
   `mpu.setAccelerometerRange(MPU6050_RANGE_8_G);`.

A naopak: `osyDesky()` tu chybí, ale nevadí – délka vektoru je v osách modulu i desky stejná.
Ne všechno, co vypadá jako chyba, je chyba; vždycky si řekni proč. AI jednotky plete, protože zná
i knihovny, které vracejí zrychlení v g. O výchozím rozsahu ±2 g většinou vůbec neví.
</details>

## Co dál
← [Lekce 11 – Displej: grafika](../L11_Displej_grafika/README.md)

→ [Lekce 13 – Vodováha](../L13_Vodovaha/README.md): ze zrychlení spočítáme náklon a kulička na displeji
se skutálí na nižší stranu.
