# Lekce 03 – Tlačítka

> **Motivace:** Na infuzní pumpě sestra nastavuje rychlost, jakou kape lék do žíly. Jeden stisk
> klávesy musí znamenat **přesně jeden** krok. U skutečných pump se stávalo, že se jeden stisk
> započítal dvakrát – z dávky 2 ml/h bylo rázem 22 ml/h – a výrobce musel pumpy stahovat z nemocnic.
> Dnes se naučíš tlačítko číst tak, aby se to tvému přístroji stát nemohlo.

| | |
|---|---|
| **Naučíš se** | `if` / `else if` / `else`, typ `bool` a operátor `!`, přepínání stavu, reakce jen na stisk (hrana), ošetření zákmitů |
| **Na desce použiješ** | červenou LED PPG senzoru (`PPG_R`), tlačítka `BTN1` (horní) a `BTN2` (dolní) |
| **Čas** | 45 minut |
| **Hotový program** | `L03_Tlacitka.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L03_Tlacitka*) |

## Jak to funguje
`digitalRead()` říká, jestli je tlačítko **právě teď** stisknuté (`LOW`) nebo puštěné (`HIGH`).
Často ale potřebujeme něco jiného: zjistit, že **se právě stisklo**. Tomu okamžiku, kdy se `HIGH`
změní na `LOW`, se říká **hrana**. Program ji pozná tak, že si pamatuje stav z minulého průchodu
`loop()` a porovná ho s tím současným.

**`bool`** je typ proměnné, která umí jen dvě hodnoty: `true` (pravda, ano) a `false` (nepravda, ne).
Hodí se na otázky typu „je LED zapnutá?“. Operátor **`!`** znamená „ne“ a obrací hodnotu:
`!true` je `false`. Řádek `zapnuto = !zapnuto;` proto stav přepne – jako vypínač.

**Zákmity:** kovové kontakty v tlačítku při stisku několikrát „cvrnknou“ o sebe. Během pár
milisekund se tak pin několikrát přepne mezi `HIGH` a `LOW` a program to může vzít jako několik
stisků. Pomoc je jednoduchá: po každé změně chvíli (třeba 50 ms) další změny ignorovat.

## Krok za krokem

### Krok 1 – Dvě tlačítka: zapnout a vypnout
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);
}

void loop() {
  if (digitalRead(BTN1) == LOW) {   // BTN1 = zapnout
    digitalWrite(PPG_R, HIGH);
  }
  if (digitalRead(BTN2) == LOW) {   // BTN2 = vypnout
    digitalWrite(PPG_R, LOW);
  }
}
```
Horní tlačítko LED rozsvítí, dolní zhasne. Všimni si, že LED zůstane svítit i po puštění tlačítka:
když se tlačítko nedrží, program na LED vůbec nesahá. Přístroje ale mívají tlačítek málo – co kdyby
stačilo jedno?

### Krok 2 – Jedno tlačítko přepíná (zatím špatně)
```cpp
bool zapnuto = false;     // svítí LED?

void loop() {
  if (digitalRead(BTN1) == LOW) {
    zapnuto = !zapnuto;               // přepni
    digitalWrite(PPG_R, zapnuto);     // true = HIGH, false = LOW
  }
}
```
Drž tlačítko: LED slabě svítí a po puštění zůstane náhodně zapnutá nebo zhasnutá. Proč?
`loop()` proběhne mnohotisíckrát za sekundu a při **každém** průchodu se stisknutým tlačítkem
LED přepne. My ale chceme jedno přepnutí na jeden stisk.

### Krok 3 – Reaguj jen na stisk (hranu)
Zapamatujeme si, jak bylo tlačítko při minulém průchodu:
```cpp
bool zapnuto = false;
int minule1 = HIGH;       // stav BTN1 při minulém průchodu loop()

void loop() {
  int stav1 = digitalRead(BTN1);
  if (stav1 == LOW && minule1 == HIGH) {   // teď stisknuté a minule ne = právě stisknuto
    zapnuto = !zapnuto;
    digitalWrite(PPG_R, zapnuto);
  }
  minule1 = stav1;                         // pro příští průchod
}
```
Teď každý stisk LED přepne jen jednou, ať tlačítko držíš jak dlouho chceš. Operátor `&&`
znamená „a zároveň“. Zkus BTN1 rychle mačkat několikrát za sebou – občas se může stát, že stisk
„nezabere“: LED se přepnula dvakrát (zákmit) a vrátila se zpět.

### Krok 4 – Ošetři zákmity
Tlačítka na desce mají kondenzátor, který zákmity z velké části vyhladí, takže chybu z kroku 3
možná ani neuvidíš. U obyčejných tlačítek ale přijde skoro vždycky, proto se ošetření píše pokaždé.
Novou změnu uznáme, jen když od té předchozí uběhlo aspoň 50 ms (`millis()` z lekce 02):
```cpp
const unsigned long ZAKMITY = 50;   // ms, kdy po změně další změny ignorujeme
bool zapnuto = false;
int minule1 = HIGH;                 // stav BTN1, který jsme naposledy uznali
unsigned long zmena1 = 0;           // kdy se BTN1 naposledy změnilo

void loop() {
  unsigned long ted = millis();
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {   // změna, a ne zákmit
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {        // tlačítko se právě stisklo
      zapnuto = !zapnuto;
      digitalWrite(PPG_R, zapnuto);
    }
  }
}
```
`!=` znamená „nerovná se“. Program teď uznává obě hrany (stisk i puštění), ale LED přepíná jen
při stisku. Tohle je spolehlivé tlačítko – ten blok budeš v dalších lekcích používat pořád.

### Krok 5 – Druhé tlačítko přepíná blikání
`BTN2` dostane úplně stejný blok, jen s vlastními proměnnými `minule2`, `zmena2` a místo
`zapnuto` přepíná `blika`. K tomu přidáme časovač blikání z lekce 02. Nahoru k ostatním proměnným
připiš:
```cpp
const unsigned long BLIKANI = 250;    // ms mezi přepnutími LED při blikání
bool blika = false;                   // false = svítí trvale, true = bliká
int minule2 = HIGH;                   // totéž co pro BTN1
unsigned long zmena2 = 0;
unsigned long posledniBliknuti = 0;   // časovač blikání
bool faze = false;                    // ve které půlce bliknutí jsme (true = rozsvíceno)
```
Z bloku `BTN1` smaž řádek `digitalWrite(...)` a na konec `loop()` přidej:
```cpp
  // --- časovač blikání ---
  if (ted - posledniBliknuti >= BLIKANI) {
    posledniBliknuti = ted;
    faze = !faze;
  }

  // --- co má LED právě teď dělat ---
  if (!zapnuto) {
    digitalWrite(PPG_R, LOW);      // vypnuto -> tma
  } else if (blika) {
    digitalWrite(PPG_R, faze);     // bliká
  } else {
    digitalWrite(PPG_R, HIGH);     // svítí trvale
  }
```
`else if` znamená „jinak, pokud…“: podmínky se zkoušejí popořadě a provede se jen **první**
splněná. Všimni si, že tlačítka už LED přímo neovládají – jen mění stavy `zapnuto` a `blika`.
O LED se stará jediné místo na konci programu.

`BTN1` teď LED zapíná a vypíná, `BTN2` přepíná svícení a blikání. Celý program je
v `L03_Tlacitka.ino`.

## Úkoly
1. ★ Nastav `ZAKMITY` na `0` a mačkej tlačítka. Poznáš rozdíl? A co se stane při `ZAKMITY = 1000`?
2. ★★ Stisk obou tlačítek naráz ať všechno vrátí do výchozího stavu (vypnuto, nebliká).
3. ★★ Počítadlo stisků: LED se rozsvítí až po **třetím** stisku `BTN1` a čtvrtý stisk ji zhasne
   a počítá se znovu. Nápověda: `int pocet = 0;` a při stisku `pocet = pocet + 1;`.
4. ★★★ Dlouhý stisk: krátký stisk `BTN1` LED přepne jako dosud, ale podržení déle než 1 s ji
   vždy vypne – jako vypínač přístroje. Zapamatuj si čas stisku a při puštění změř, jak dlouho trval.

## AI jako pomocník
S AI se programuje rychleji – ale **pochopit program musíš ty**. Každý úkol nejdřív zkus vyřešit
sám. AI se hodí na vysvětlení, nápovědu a kontrolu, ne na opisování hotových řešení. A pozor:
plete se a zní přitom velmi přesvědčivě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Co jsou zákmity tlačítka a proč kvůli nim může program jeden stisk započítat několikrát? Jak pomůže, když po každé změně 50 ms další změny ignoruju?“

Vysvětlení si ověř pokusem: v programu z kroku 4 nastav `ZAKMITY` na `0`, dvacetkrát stiskni
`BTN1` a počítej, kolikrát stisk „nezabral“. Sedí to s tím, co AI tvrdila? Možná vyjde, že skoro
nikdy: tlačítka na desce mají kondenzátor, o kterém AI z popisu desky neví. Její vysvětlení platí
obecně, jen tahle deska je proti zákmitům odolnější – a to zjistíš jen pokusem.

**Kontroluj, co AI napíše.** Když ti AI napíše kód s tlačítky, zkontroluj:
- že reaguje na **stisk** (hranu) – pamatuje si stav z minulého průchodu, nestačí jí „je stisknuto“,
- že zákmity neošetřuje přes `delay()` – ten blokuje program (lekce 02), správně je `millis()`,
- že každé tlačítko má vlastní proměnné (`minule1`, `minule2`…) – při kopírování bloku je AI ráda
  splete.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Každý stisk BTN1 ať LED přepne – zapne, nebo
vypne. Ošetři zákmity.“ Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co
bys změnil.
```cpp
#include <Biotelemetrie.h>

const unsigned long ZAKMITY = 50;
bool zapnuto = false;
int minule1 = HIGH;
unsigned long zmena1 = 0;

void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);
}

void loop() {
  unsigned long ted = millis();
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {
    zmena1 = ted;
    if (stav1 == LOW) {              // tlačítko se právě stisklo
      minule1 = stav1;
      zapnuto = !zapnuto;
      digitalWrite(PPG_R, zapnuto);
    }
  }
}
```
<details><summary>Řešení</summary>

První stisk LED rozsvítí, ale další už nic neudělají. Řádek `minule1 = stav1;` je schovaný uvnitř
`if (stav1 == LOW)`, takže si program zapamatuje jen stisk, nikdy puštění: `minule1` zůstane navždy
`LOW`. Při dalším stisku je `stav1` zase `LOW`, stejně jako `minule1`, a program žádnou změnu
nevidí. Program si musí pamatovat **obě** hrany, stisk i puštění, proto řádek patří před vnitřní `if`:
```cpp
    zmena1 = ted;
    minule1 = stav1;          // zapamatuj si každou změnu: stisk i puštění
    if (stav1 == LOW) {       // tlačítko se právě stisklo
```
AI tuhle chybu udělá, když se snaží kód „zjednodušit“: zdá se jí, že puštění tlačítka nás nezajímá.
</details>

## Co dál
← [Lekce 02 – Blikání](../L02_Blikani/README.md)

→ [Lekce 04 – Měříme napětí](../L04_Analog/README.md): změříme napětí ze senzoru PPG a pošleme ho do počítače.
