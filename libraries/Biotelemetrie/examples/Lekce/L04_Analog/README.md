# Lekce 04 – Měříme napětí

> **Motivace:** Teploměr, tlakoměr, pulzní oxymetr i EKG dělají v jádru totéž: převedou to, co měří,
> na **elektrické napětí**. Mikrokontrolér napětí změří a udělá z něj číslo – a teprve s čísly se dá
> počítat tep, saturace nebo spustit alarm. Dnes poprvé uvidíš čísla, která vznikají, když ti světlo
> prosvítí prst a srdce do něj pumpuje krev.

| | |
|---|---|
| **Naučíš se** | analogový vstup `analogReadMilliVolts()`, Sériový monitor (`Serial.begin`, `print`, `println`), celá čísla `int` a desetinná `float`, přepočet `map()` |
| **Na desce použiješ** | signál PPG senzoru (`PPG`), červenou LED senzoru (`PPG_R`), USB kabel do počítače |
| **Čas** | 40 minut |
| **Hotový program** | `L04_Analog.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L04_Analog*) |

## Jak to funguje
**Analogový vstup.** Tlačítko zná jen dva stavy, `HIGH` a `LOW`. Senzor ale dává napětí, které
plynule roste a klesá. To měří **A/D převodník** (ADC): napětí 0–3,3 V převede na číslo 0–4095
(to vrací `analogRead()`). Pohodlnější je **`analogReadMilliVolts(pin)`**, která rovnou vrátí
napětí v milivoltech (1000 mV = 1 V). ESP32 spolehlivě měří zhruba od 140 do 3100 mV.

Analogové vstupy desky jsou `PPG` (senzor tepu), `BioAmp` (EKG/EMG) a na liště Analog `AI` a `DI`.
Pozor: na `AI` je zároveň signál z akcelerometru, takže se zasunutým modulem MPU6050 neměří nic užitečného.

**Senzor PPG.** Červená LED svítí do prstu a **fotodioda** pod ním měří, kolik světla prošlo.
S každým úderem srdce se v prstu nepatrně zvětší objem krve a prošlého světla je o kousek méně.
Ta změna je tak malá, že ji deska zesiluje několik tisíckrát. Zesilovač přitom propouští **jen
změny**: když se světlo nemění, signál se ustálí uprostřed rozsahu, kolem **1650 mV** (polovina
z 3,3 V). Každá změna světla ho rozhoupe nahoru nebo dolů.

**Sériová linka.** USB kabel neslouží jen k nahrávání – deska po něm může posílat text do počítače.
`Serial.begin(115200)` linku zapne (115200 je rychlost v bitech za sekundu), `Serial.print()` pošle
text nebo číslo a `Serial.println()` totéž a navíc odřádkuje. V Arduino IDE text uvidíš
v **Nástroje → Sériový monitor** (nebo ikona lupy vpravo nahoře). Tam nastav rychlost **115200 baud**.

**Celá a desetinná čísla.** `int` umí jen celá čísla, `float` i desetinná. Pozor na dělení:
`1650 / 1000` jsou dvě celá čísla, takže výsledek je taky celé číslo – **1**. Teprve
`1650 / 1000.0` dá **1.65**. V kódu se desetinná čísla píšou s **tečkou**, ne s čárkou.

## Krok za krokem

### Krok 1 – Ahoj z desky
```cpp
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);                       // zapni sériovou linku
  Serial.println("Ahoj, tady deska Biotelemetrie!");
}

void loop() {
  Serial.print("Běžím už ");
  Serial.print(millis());                     // číslo se vypíše jako text
  Serial.println(" ms");
  delay(1000);
}
```
Nahraj a otevři Sériový monitor, nastav **115200 baud**. Každou sekundu přibude řádek s časem.
První pozdrav možná neuvidíš – deska ho poslala dřív, než se monitor otevřel. Stiskni tlačítko
**EN** na DevKitu (restart) a objeví se.

### Krok 2 – Změř napětí PPG
```cpp
void loop() {
  int mv = analogReadMilliVolts(PPG);   // napětí na pinu PPG v milivoltech
  Serial.println(mv);
  delay(100);                           // 10 měření za sekundu
}
```
Když se světlo nad senzorem nemění, čísla se ustálí kolem 1650 mV. Teď nad senzorem
(vpravo dole) zamávej rukou nebo na něj posviť baterkou mobilu: čísla vyskočí nahoru nebo
dolů a během pár sekund se vrátí zpátky. Senzor reaguje na **změny** světla.

### Krok 3 – Posviť si do prstu
Rozsvítíme červenou LED a místo `delay()` použijeme časovač z lekce 02 – v dalších lekcích budeme
měřit a zároveň hlídat tlačítka, a tam by `delay()` vadil:
```cpp
const unsigned long PERIODA = 100;   // ms mezi měřeními
unsigned long posledniMereni = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);         // červená LED svítí do prstu
  Serial.println("Lekce 04: měříme napětí PPG");
}

void loop() {
  unsigned long ted = millis();
  if (ted - posledniMereni >= PERIODA) {
    posledniMereni = ted;
    int mv = analogReadMilliVolts(PPG);
    Serial.println(mv);
  }
}
```
Polož prst **lehce** na senzor (na červené světlo) a nehýbej s ním. Asi 5 sekund se signál
ustaluje, pak začnou čísla pravidelně stoupat a klesat zhruba jednou za sekundu – to je tvůj
**tep**. Silně zmáčknutý prst krev vytlačí a pulz zeslábne.

### Krok 4 – Volty jako desetinné číslo
```cpp
    int mv = analogReadMilliVolts(PPG);
    float volty = mv / 1000.0;          // ".0" je nutné, jinak vyjde celé číslo
    Serial.print(mv);
    Serial.print(" mV = ");
    Serial.print(volty, 2);             // 2 desetinná místa
    Serial.println(" V");
```
Několik `Serial.print()` za sebou skládá jeden řádek, až `println()` odřádkuje. Zkus schválně
smazat `.0` z `1000.0` – volty pak budou jen 0, 1 nebo 2.

### Krok 5 – Přepočet na procenta: `map()`
Zesilovač dává signál zhruba od 140 do 2650 mV. Kolik je to procent rozsahu? Na takové přepočty
má Arduino funkci `map(hodnota, odMin, odMax, doMin, doMax)`:
```cpp
    int procenta = map(mv, 140, 2650, 0, 100);   // 140 mV -> 0 %, 2650 mV -> 100 %
```
`map()` počítá s celými čísly a výsledek **neořezává**: hodnota mimo rozsah dá i víc než 100 %.
Výpis doplň o `Serial.print(" V, úroveň ");`, `Serial.print(procenta);` a `Serial.println(" %");`
(a z předchozího řádku s volty udělej `print`). Celý program je v `L04_Analog.ino`.

## Úkoly
1. ★ Vypisuj jen samotné číslo (`Serial.println(mv);`), nastav `PERIODA` na 20 ms a místo
   monitoru otevři **Nástroje → Sériový plotter**. Uvidíš křivku tepu! (Víc o plotteru v lekci 14.)
2. ★★ Rozsviť místo červené LED infračervenou `PPG_IR`. Je pulz větší, nebo menší?
3. ★★ Když je napětí nad 2600 mV, vypiš za číslo ještě `STROP!` – signál narazil na horní mez
   zesilovače.
4. ★★ Máš propojovací vodič? Na liště Analog jsou vývody 3,3 V, GND, `DI` a `AI`. Měř
   `analogReadMilliVolts(DI)` a propoj `DI` vodičem nejdřív s GND, pak s 3,3 V. Uvidíš meze převodníku.
5. ★★★ Rozkmit pulzu: pamatuj si nejvyšší a nejnižší naměřené napětí a vypisuj i jejich rozdíl.
   Stisk `BTN1` ať je vynuluje (aby šlo měřit znovu).

## AI jako pomocník
AI ti s programem ochotně pomůže – ale **chápat ho musíš ty**. Úkoly nejdřív zkus sám a AI
používej, když potřebuješ něco vysvětlit, napovědět nebo zkontrolovat. Bez ověření jí nevěř:
i nesmysl řekne naprosto sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč se signál PPG na desce Biotelemetrie bez prstu ustálí kolem 1650 mV, a když na senzor posvítím baterkou, vyskočí a za chvíli se vrátí zpátky? Co znamená, že zesilovač propouští jen změny?“

Vysvětlení si ověř pokusem: spusť program z kroku 2, posviť na senzor baterkou mobilu a **nech ji
svítit**. Vrátí se čísla ke 1650 mV, i když světlo pořád svítí? Za jak dlouho? Sedí to s tím,
co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše program na měření, zkontroluj:
- že napětí čte `analogReadMilliVolts()` – přepočet `analogRead() * 3.3 / 4095` na ESP32 nesedí,
  převodník není přesně lineární,
- že při dělení je aspoň jedno číslo desetinné (`1000.0`), jinak se desetiny ztratí,
- že `Serial.begin()` má stejnou rychlost, jakou máš nastavenou v Sériovém monitoru (v kurzu 115200),
- že měří časovačem `millis()`, ne dlouhým `delay()`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Desetkrát za sekundu vypisuj napětí PPG ve
voltech se dvěma desetinnými místy“. Sériový monitor máš nastavený na 115200. Program se nahraje,
ale nedělá, co má – chyby jsou v něm dvě. Než rozbalíš řešení, zkus je najít a říct, co bys změnil.
```cpp
#include <Biotelemetrie.h>

const unsigned long PERIODA = 100;   // 10 měření za sekundu
unsigned long posledniMereni = 0;

void setup() {
  Serial.begin(9600);
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);         // červená LED svítí do prstu
}

void loop() {
  unsigned long ted = millis();
  if (ted - posledniMereni >= PERIODA) {
    posledniMereni = ted;
    int mv = analogReadMilliVolts(PPG);
    float volty = mv / 1000;         // převod na volty
    Serial.print(volty, 2);
    Serial.println(" V");
  }
}
```
<details><summary>Řešení</summary>

**V Sériovém monitoru jsou nesmysly.** `Serial.begin(9600)` posílá jinou rychlostí, než jakou
monitor čte (115200). Rychlosti musí sedět, proto změň řádek na `Serial.begin(115200);`. AI píše
9600, protože tak začíná většina starých návodů pro Arduino.

**Vychází jen 0.00, 1.00, 2.00 nebo 3.00 V.** `mv / 1000` je dělení dvou celých čísel, takže
i výsledek je celé číslo – desetiny se useknou dřív, než se číslo uloží do `float`. Správně je:
```cpp
    float volty = mv / 1000.0;       // aspoň jedno číslo desetinné -> desetinný výsledek
```
AI tuhle chybu dělá, protože v jiných jazycích (třeba v Pythonu) `/` vrací desetinné číslo vždycky.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (`STROP!`), nech si od AI napsat její verzi a porovnej je.
Čím se liší? Která se ti čte líp? Hlídá ta od AI opravdu stejnou mez?

## Co dál
← [Lekce 03 – Tlačítka](../L03_Tlacitka/README.md)

→ [Lekce 05 – Zvuky](../L05_Bzucak/README.md): deska se rozezní – pípání, alarmy i melodie.
