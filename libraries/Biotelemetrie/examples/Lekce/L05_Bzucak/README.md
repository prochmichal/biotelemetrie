# Lekce 05 – Zvuky

> **Motivace:** Na operačním sále monitor pípne při každém úderu srdce. Pulzní oxymetr navíc mění
> **výšku tónu** podle saturace: čím méně kyslíku v krvi, tím nižší pípnutí. Anesteziolog tak pozná,
> že se pacient zhoršuje, aniž by se podíval na obrazovku. I alarmy mají svůj zvukový kód – alarm
> střední priority jsou 3 tóny, vysoké priority rychlá série 10 tónů. Dnes deska dostane hlas.

| | |
|---|---|
| **Naučíš se** | `tone()` a `noTone()`, frekvence a výška tónu, pole (`[]`), cyklus `for`, melodie |
| **Na desce použiješ** | piezo bzučák (`PiezoBuzz`), tlačítka `BTN1` a `BTN2` |
| **Čas** | 40 minut |
| **Hotový program** | `L05_Bzucak.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L05_Bzucak*) |

## Jak to funguje
**Zvuk** je chvění vzduchu. Čím rychleji se vzduch chvěje, tím vyšší tón slyšíme. Počet kmitů
za sekundu je **frekvence** v hertzích (Hz): 440 Hz je komorní „a“, na které se ladí orchestr.
Člověk slyší zhruba 20 až 20 000 Hz.

**Piezo** je destička, která se ohne, když na ni přivedeš napětí. `tone(PiezoBuzz, 880)` na jejím
pinu velmi rychle střídá `HIGH` a `LOW` (880× za sekundu), destička kmitá a vydává tón.
- `tone(PiezoBuzz, frekvence, ms)` zahraje tón dané délky. **Nečeká**, až dozní – program hned
  pokračuje a tón hraje na pozadí.
- `tone(PiezoBuzz, frekvence)` bez délky hraje, dokud nezavoláš `noTone(PiezoBuzz)`.

**Pole** je proměnná, ve které je víc hodnot za sebou pod jedním jménem:
`int znelka[] = {523, 659, 784};`. Jednotlivé hodnoty (prvky) mají pořadová čísla – **indexy** –
a ty začínají **nulou**: `znelka[0]` je 523, `znelka[2]` je 784.

**Cyklus `for`** opakuje kus programu:
```cpp
for (int i = 0; i < 3; i++) {   // začni s i = 0; opakuj, dokud i < 3; po každém kole i++
  // tohle proběhne pro i = 0, 1 a 2
}
```
`i++` znamená „zvětši `i` o jedna“. Pole a `for` patří k sobě: `i` postupně projde všechny indexy.

## Krok za krokem

### Krok 1 – Pípni
```cpp
#include <Biotelemetrie.h>

void setup() {
  tone(PiezoBuzz, 880, 200);   // tón 880 Hz po dobu 200 ms
}

void loop() {
}
```
Po nahrání deska jednou pípne. Zkus frekvence 220, 440, 2000 a 4000 Hz. Které tóny jsou nejhlasitější?
Piezo nehraje všechny stejně – obvykle je nejsilnější kolem několika tisíc Hz.

### Krok 2 – Tón, dokud držíš tlačítko
Tón spustíme při stisku a vypneme při puštění. Použijeme ošetřené tlačítko z lekce 03:
```cpp
const unsigned long ZAKMITY = 50;
int minule1 = HIGH;
unsigned long zmena1 = 0;

void setup() {
  pinMode(BTN1, INPUT);
}

void loop() {
  unsigned long ted = millis();
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {
      tone(PiezoBuzz, 1000);     // stisk: tón bez délky zní, dokud ho nevypneme
    } else {
      noTone(PiezoBuzz);         // puštění: ticho
    }
  }
}
```
Dokud držíš `BTN1`, zní tón 1000 Hz – jako tlačítko „zkouška alarmu“ na přístroji.

> **Pozor:** Nevolej `tone(PiezoBuzz, f, ms)` v `loop()` pořád dokola, dokud je tlačítko stisknuté.
> Na ESP32 se tóny řadí do fronty a hrají jeden po druhém – bzučák by pak pípal ještě dlouho po
> puštění tlačítka. Proto tón spouštíme jen jednou, při stisku.

### Krok 3 – Pole a cyklus `for`: znělka po zapnutí
Přístroje po zapnutí zahrají krátkou znělku – ví se tak, že reproduktor funguje. Tóny not si
pojmenujeme konstantami a uložíme do pole:
```cpp
// frekvence not v hertzích (5. oktáva – piezo zní ve vyšších tónech hlasitěji)
const int NOTA_C5 = 523;
const int NOTA_D5 = 587;
const int NOTA_E5 = 659;
const int NOTA_F5 = 698;
const int NOTA_G5 = 784;

const int znelka[] = {NOTA_C5, NOTA_E5, NOTA_G5};

void setup() {
  pinMode(BTN1, INPUT);

  for (int i = 0; i < 3; i++) {          // i postupně 0, 1, 2
    tone(PiezoBuzz, znelka[i], 120);     // hraj tón číslo i po dobu 120 ms
    delay(150);                          // počkej, než dozní (+ krátká mezera)
  }
}
```
Proč `delay(150)`? Protože `tone()` nečeká, až tón dozní, a program by hned běžel dál. S `delay()`
přesně víme, kdy začne další tón, a mezi tóny zůstane krátká mezera (150 − 120 = 30 ms).
Názvy `NOTA_...` mají předponu proto, že jméno `D5` už knihovna používá pro pin D5.

### Krok 4 – Melodie
Melodie potřebuje ke každému tónu i jeho délku – použijeme dvě pole stejně dlouhá. Prvek číslo `i`
v poli `melodie` patří k prvku číslo `i` v poli `delky`:
```cpp
// Óda na radost (L. van Beethoven): tóny a k nim délky v ms
const int melodie[] = {
  NOTA_E5, NOTA_E5, NOTA_F5, NOTA_G5, NOTA_G5, NOTA_F5, NOTA_E5, NOTA_D5,
  NOTA_C5, NOTA_C5, NOTA_D5, NOTA_E5, NOTA_E5, NOTA_D5, NOTA_D5,
  NOTA_E5, NOTA_E5, NOTA_F5, NOTA_G5, NOTA_G5, NOTA_F5, NOTA_E5, NOTA_D5,
  NOTA_C5, NOTA_C5, NOTA_D5, NOTA_E5, NOTA_D5, NOTA_C5, NOTA_C5
};
const int delky[] = {
  400, 400, 400, 400, 400, 400, 400, 400,
  400, 400, 400, 400, 600, 200, 800,
  400, 400, 400, 400, 400, 400, 400, 400,
  400, 400, 400, 400, 600, 200, 800
};
// počet not = velikost celého pole / velikost jednoho prvku
const int POCET_NOT = sizeof(melodie) / sizeof(melodie[0]);
```
`POCET_NOT` si počet not spočítá sám, takže když melodii prodloužíš, nemusíš nic přepisovat.
Do `setup()` přidej `pinMode(BTN2, INPUT);` a na konec `loop()`:
```cpp
  if (digitalRead(BTN2) == LOW) {
    for (int i = 0; i < POCET_NOT; i++) {
      tone(PiezoBuzz, melodie[i], delky[i] - 50);   // o 50 ms kratší -> noty se neslijí
      delay(delky[i]);                              // počkej celou délku noty
    }
  }
```
Stiskni `BTN2` a deska zahraje Ódu na radost. Během melodie deska na tlačítka nereaguje – `delay()`
ji blokuje, to už znáš z lekce 02. Celý program je v `L05_Bzucak.ino`.

## Úkoly
1. ★ Zrychli melodii (zkrať všechny délky) nebo ji zahraj o oktávu výš – stačí všechny frekvence
   vynásobit dvěma: `tone(PiezoBuzz, melodie[i] * 2, ...)`.
2. ★★ Alarm střední priority: 3 krátké tóny (třeba 150 ms tón, 100 ms pauza), pak 2 s ticho a znovu.
   Ať zní, dokud držíš `BTN2` místo melodie.
3. ★★ Siréna: cyklem `for` měň frekvenci od 600 do 1500 Hz po krocích 10 Hz (`i = i + 10`)
   a pak zase dolů. Každý krok ať trvá 5 ms.
4. ★★★ Zvukový oxymetr: rozsviť červenou LED `PPG_R`, každých 50 ms změř napětí `PPG` (lekce 04)
   a pomocí `map()` ho převeď na frekvenci 400–1500 Hz. Tón ať hraje, dokud držíš `BTN1`.
   S prstem na senzoru uslyšíš svůj tep.
5. ★★★ Napiš vlastní melodii. Frekvence dalších not najdeš snadno: o oktávu výš je vždy dvojnásobek.

## AI jako pomocník
AI ti program napíše raz dva – ale **vědět, co v něm je, musíš ty**. Úkoly si nejdřív zkus sám.
AI využij na vysvětlení, nápovědu a kontrolu, ne jako automat na hotová řešení. Naslepo jí
nevěř: mýlí se, a často dost sebevědomě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč piezo bzučák hraje některé frekvence mnohem hlasitěji než jiné? Co je rezonance a při jaké frekvenci bude asi nejhlasitější?“

Vysvětlení si ověř pokusem: cyklem `for` zahraj tóny od 500 do 5000 Hz po 500 Hz (každý 300 ms,
za ním `delay(400)`) a frekvenci každého tónu vypiš do Sériového monitoru. Který tón je
nejhlasitější? Trefila se AI? Jaký přesně bzučák na desce je, AI neví – číslo jen odhaduje.

**Kontroluj, co AI napíše.** Když ti AI napíše program se zvuky, zkontroluj:
- že `tone(PiezoBuzz, f, ms)` volá jen při události (stisk, začátek noty), ne v každém průchodu
  `loop()` – na ESP32 se tóny řadí do fronty,
- že mezi notami je mezera: tón je kratší než `delay()` za ním, jinak stejné noty splynou,
- že cyklus `for` nepřeleze konec pole – indexy začínají nulou a počet prvků spočítá
  `sizeof(pole) / sizeof(pole[0])`,
- že noty sedí – zazpívej si melodii a porovnej (AI se v notách často plete).

**Najdi chybu.** Tenhle kód napsala AI na zadání „Dokud držím BTN1, ať zní tón 1000 Hz“. Nahraje
se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(BTN1, INPUT);
}

void loop() {
  if (digitalRead(BTN1) == LOW) {    // tlačítko je stisknuté
    tone(PiezoBuzz, 1000, 100);      // hraj tón 1000 Hz
  }
}
```
<details><summary>Řešení</summary>

Dokud tlačítko držíš, tón zní – jenže po puštění hraje bzučák ještě asi 13 sekund. `loop()`
proběhne mnohotisíckrát za sekundu a pokaždé zavolá `tone()` s délkou 100 ms. Na ESP32 nový tón
ten předchozí nepřeruší, ale **zařadí se do fronty** a tóny hrají jeden po druhém. Do fronty se
vejde 128 tónů, tedy 128 × 100 ms ≈ 13 s zvuku, který dohraje i po puštění tlačítka.
Tón se má spustit jen jednou, při stisku, a při puštění vypnout – jako v kroku 2. Do bloku
tlačítka s `minule1` a `zmena1` (lekce 03) patří:
```cpp
    if (stav1 == LOW) {
      tone(PiezoBuzz, 1000);     // stisk: tón bez délky, zní, dokud ho nevypneš
    } else {
      noTone(PiezoBuzz);         // puštění: ticho
    }
```
AI tu chybu dělá, protože zná hlavně Arduino Uno: tam nové `tone()` předchozí tón přeruší
a program by fungoval.
</details>

## Co dál
← [Lekce 04 – Měříme napětí](../L04_Analog/README.md)

→ [Lekce 06 – Barevné LED](../L06_RGB_LED/README.md): rozsvítíme pět barevných LED a namícháme
libovolnou barvu.
