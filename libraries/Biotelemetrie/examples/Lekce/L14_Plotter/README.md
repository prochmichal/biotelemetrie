# Lekce 14 – Sériový plotter

> **Motivace:** Lékař na JIP se nedívá jen na čísla. Na monitoru u lůžka sleduje **křivky** – EKG, pulz
> z oxymetru, dech – a z jejich tvaru pozná víc než z jednoho čísla. Každý takový přístroj měří signál
> v přesně pravidelných okamžicích a vyhlazuje z něj šum. Dnes si totéž postavíš sám: Arduino IDE má
> vlastní „monitor křivek“ a tvůj prst mu dodá pulz.

| | |
|---|---|
| **Naučíš se** | Sériový plotter a formát `název:hodnota`, víc křivek najednou, pravidelné vzorkování s `micros()`, vzorkovací frekvenci, klouzavý průměr (filtr) |
| **Na desce použiješ** | senzor PPG (`PPG`, červená LED `PPG_R`, vpravo dole) |
| **Čas** | 45 minut |
| **Hotový program** | `L14_Plotter.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L14_Plotter*) |

## Jak to funguje
**Sériový plotter** (*Nástroje → Sériový plotter*, v české verzi IDE *Sériový vykreslovač*) kreslí
čísla, která deska posílá po sériové lince, jako graf. Pravidla:
- jeden řádek = jeden bod každé křivky, řádek končí `println`,
- hodnoty se oddělují čárkou a každá může mít jméno: `PPG:1234,prumer:1200`,
- jméno bez mezer a bez dvojtečky, nejvýš 8 křivek,
- rychlost (115200) musí být stejná jako v `Serial.begin`.

Plotter v Arduino IDE 2 ukazuje vždy jen **posledních 50 bodů**. Když posíláš 25 řádků za sekundu,
vidíš poslední 2 sekundy – na tep z prstu akorát.

**Vzorkování.** Signál měříme v pravidelných okamžicích – vzorcích. Počet vzorků za sekundu je
**vzorkovací frekvence** (v Hz). Přístroje na tep a EKG obvykle vzorkují 100–500×
za sekundu, my budeme 250× (každé 4 ms). Pravidelnost je důležitá: filtry a výpočty tepu počítají
s tím, že vzorky mají stejné rozestupy. `delay(4)` to nezaručí, protože k němu se přičte ještě čas,
který zabere samotné měření a posílání.

**`micros()`** vrací počet mikrosekund od zapnutí desky – jako `millis()` z lekce 2, jen 1000× jemněji.
Po asi 71 minutách přeteče a začne znovu od nuly, ale odčítání `micros() - posledniVzorek` to zvládne
správně (stejně jako u `millis()`).

**Klouzavý průměr** je nejjednodušší filtr: z každých N posledních vzorků spočítá průměr. S každým novým
vzorkem se okno „posune“ o jeden dál. Náhodný šum se v průměru vyruší, ale pomalý pulz zůstane.
Čím delší průměr, tím hladší křivka – a tím víc se zpožďuje a zplošťuje rychlé změny.

## Krok za krokem

### Krok 1 – První křivka
```cpp
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);             // rozsviť červenou LED senzoru
}

void loop() {
  Serial.println(analogReadMilliVolts(PPG));   // napětí PPG v mV
  delay(40);                                    // asi 25 bodů za sekundu
}
```
Nahraj, otevři Sériový plotter a nastav 115200. Polož bříško prstu lehce na senzor vpravo dole
a nehýbej se. Signál se pár sekund ustaluje, pak uvidíš pravidelné vlny – **tvůj tep**. Když prst
přitlačíš silně, pulz zmizí: vytlačíš z prstu krev.

### Krok 2 – Pojmenované křivky
```cpp
void loop() {
  Serial.print("PPG:");
  Serial.print(analogReadMilliVolts(PPG));
  Serial.println(",dole:0,nahore:3000");       // dvě pevné čáry
  delay(40);
}
```
V legendě plotteru teď vidíš jména křivek. Plotter sám mění měřítko podle dat – pevné čáry `dole`
a `nahore` mu měřítko „přišpendlí“ na 0–3000 mV. Jednotlivé křivky můžeš v legendě vypínat kliknutím.

### Krok 3 – Pravidelně s `micros()`
`delay` nahradíme hlídáním času. Měříme každé 4 ms (250 Hz), ale do plotteru posíláme jen každý
10. vzorek, aby se do 50 bodů vešly 2 sekundy:
```cpp
const unsigned long PERIODA_US = 4000;   // 4 ms -> 250 vzorků za sekundu
const int KAZDY = 10;                    // posílej každý 10. vzorek
unsigned long posledniVzorek = 0;
int pocitadlo = 0;

void loop() {
  if (micros() - posledniVzorek >= PERIODA_US) {
    posledniVzorek += PERIODA_US;        // přesně o 4 ms dál, ne "od teď"
    int mv = analogReadMilliVolts(PPG);

    pocitadlo++;
    if (pocitadlo >= KAZDY) {
      pocitadlo = 0;
      Serial.print("PPG:");
      Serial.println(mv);
    }
  }
}
```
(Do `setup()` přidej `posledniVzorek = micros();`.) Proč `posledniVzorek += PERIODA_US` a ne
`posledniVzorek = micros()`? Když se jeden vzorek o kousek opozdí, další se tím neposune – časová osa
zůstane přesná.

### Krok 4 – Klouzavý průměr
Posledních 50 vzorků si budeme pamatovat v poli (pole znáš z lekce 5). Nový vzorek dáme na konec
a ostatní posuneme o jedno místo doleva – nejstarší vypadne:
```cpp
const int N = 50;
int historie[N];                         // historie[N - 1] = nejnovější vzorek
...
    for (int i = 0; i < N - 1; i++) {
      historie[i] = historie[i + 1];
    }
    historie[N - 1] = mv;

    long soucet10 = 0;
    for (int i = N - 10; i < N; i++) {   // 10 nejnovějších vzorků
      soucet10 += historie[i];
    }
    int prumer10 = soucet10 / 10;
```
Součet ukládáme do `long` (velké celé číslo) – na menších Arduinech by se do `int` nevešel.
Pošli do plotteru obě křivky: `PPG:...,prumer10:...`. Průměr je hladší – zmizí drobné zoubky šumu.

Bonus: 10 vzorků po 4 ms = 40 ms, to jsou přesně **2 periody síťového napětí 50 Hz**. Rušení
ze zásuvek se v takovém průměru skoro úplně vyruší (víc o tom v lekci 16).

### Krok 5 – Delší průměr a tři křivky
Přidej průměr ze všech 50 vzorků (200 ms) a pošli tři křivky:
```cpp
    long soucet50 = 0;
    for (int i = 0; i < N; i++) {        // všech 50 vzorků
      soucet50 += historie[i];
    }
    int prumer50 = soucet50 / N;
...
      Serial.print("PPG:");
      Serial.print(mv);
      Serial.print(",prumer10:");
      Serial.print(prumer10);
      Serial.print(",prumer50:");
      Serial.println(prumer50);
```
Porovnej je: `prumer50` je nejhladší, ale vrcholy pulzu jsou nižší a celá křivka je **posunutá
doprava** – filtr se zpožďuje. To je věčný kompromis každého filtru: víc vyhladit = pomaleji reagovat.
Celý program je v `L14_Plotter.ino`.

## Úkoly
1. ★ Přidej do hotového programu pevné čáry `dole:0,nahore:3000` z kroku 2.
2. ★ Změň `KAZDY` na 5 a na 20. Kolik sekund záznamu se teď vejde do plotteru?
3. ★★ **Ověř vzorkovací frekvenci:** počítej vzorky a jednou za sekundu (pomocí `millis()`) vypiš
   do Sériového monitoru, kolik jich bylo. Mělo by vyjít 250.
4. ★★ Rozsviť místo červené infračervenou LED `PPG_IR`. Jak velké jsou pulzy teď? (Po přepnutí se
   signál několik sekund ustaluje.)
5. ★★★ Pošli do plotteru zrychlení X, Y, Z z lekce 12 (tři křivky, 25 bodů za sekundu). Ťukni
   prstem do desky a zkus filtrem `prumer10` ťuknutí vyhladit.

## AI jako pomocník
Plotter je skvělý pomocník i při práci s AI: hned vidíš, jestli program dělá to, co tvrdí. Úkoly
zkus nejdřív sám a AI používej na vysvětlení, nápovědu a kontrolu. **Programu musíš rozumět ty** –
AI se plete stejně sebejistě, jako když má pravdu.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč je pro pravidelné vzorkování lepší hlídat čas přes `micros()` a `posledniVzorek += PERIODA_US`,
> než dát na konec `loop()` `delay(4)`? Vždyť 4 ms jsou 4 ms.“

Vysvětlení si ověř pokusem (je to vlastně úkol 3): počítej vzorky a jednou za sekundu vypiš, kolik
jich bylo – nejdřív s `delay(4)` na konci `loop()`, pak s hlídáním času přes `micros()`. Kde vyjde
přesně 250? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že posílá řádky ve tvaru `název:hodnota`, oddělené čárkou, s názvem bez mezer a s `println`
  na konci – jinak plotter křivky nepozná,
- že posílá nejvýš 8 křivek a rychlý signál **zředěný** (třeba každý 10. vzorek) – plotter ukazuje
  jen posledních 50 bodů,
- že vzorkuje pravidelně přes `micros()`, ne pomocí `delay()`,
- že filtr (průměr) počítá z **každého** vzorku, i když do plotteru posílá jen každý desátý.

**Najdi chybu.** Tenhle kód napsala AI na zadání „vzorkuj PPG 250× za sekundu, spočítej klouzavý
průměr z 10 vzorků (40 ms) a do plotteru pošli každý 10. vzorek – surový signál i průměr“. Nahraje
se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>

const int N = 10;                         // průměr z 10 vzorků
int historie[N];
int pocitadlo = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);
}

void loop() {
  int mv = analogReadMilliVolts(PPG);
  pocitadlo++;

  if (pocitadlo >= 10) {                  // každý 10. vzorek
    pocitadlo = 0;
    for (int i = 0; i < N - 1; i++) {
      historie[i] = historie[i + 1];
    }
    historie[N - 1] = mv;
    long soucet = 0;
    for (int i = 0; i < N; i++) {
      soucet += historie[i];
    }
    Serial.print("PPG:");
    Serial.print(mv);
    Serial.print(",prumer:");
    Serial.println(soucet / N);
  }
  delay(4);                               // 250 vzorků za sekundu
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. `delay(4)` nedá přesně 250 vzorků za sekundu: ke 4 ms se pokaždé přičte čas měření a posílání.
   Vzorků je méně a nemají stejné rozestupy (ověř počítadlem z úkolu 3).
2. Historie a průměr se počítají jen uvnitř `if` – tedy jen z **každého desátého** vzorku. Průměr
   pak není z 40 ms, ale ze 400 ms a pulz rozmaže. Filtr musí dostat každý vzorek, ředí se jen
   posílání do plotteru:
```cpp
void loop() {
  if (micros() - posledniVzorek >= 4000) {   // přesně každé 4 ms
    posledniVzorek += 4000;
    int mv = analogReadMilliVolts(PPG);
    // ... posuň historii a spočítej průměr – s každým vzorkem ...
    pocitadlo++;
    if (pocitadlo >= 10) {
      pocitadlo = 0;
      // ... jen posílání do plotteru ...
    }
  }
}
```
(Nahoře přidej `unsigned long posledniVzorek = 0;` a do `setup()` `posledniVzorek = micros();`.)
AI tyhle chyby dělá, protože `delay()` je v návodech na Arduino všude. A počítat průměr jen při
odeslání vypadá jako šikovná úspora – dokud se nepodíváš, z jakých vzorků vlastně je.
</details>

## Co dál
← [Lekce 13 – Vodováha](../L13_Vodovaha/README.md)

→ [Lekce 15 – Tep z prstu](../L15_Tep/README.md): z pulzu spočítáme tepovou frekvenci, ukážeme ji
na displeji a deska bude pípat s každým úderem srdce.
