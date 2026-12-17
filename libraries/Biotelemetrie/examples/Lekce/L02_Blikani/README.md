# Lekce 02 – Blikání

> **Motivace:** Když se pacientovi na JIP zhorší stav, monitor začne blikat. Rychlost blikání není
> náhodná: norma pro alarmy zdravotnických přístrojů předepisuje, že alarm **vysoké priority** bliká
> asi 1,4–2,8× za sekundu a alarm **střední priority** jen 0,4–0,8× za sekundu. Sestra tak z druhého
> konce chodby pozná, jak moc spěchá. Dnes naprogramuješ obojí – a naučíš desku hlídat čas.

| | |
|---|---|
| **Naučíš se** | `delay()`, proměnné (`int`, `unsigned long`, `const`), měření času `millis()`, proč `delay()` blokuje program |
| **Na desce použiješ** | červenou LED PPG senzoru (`PPG_R`, vpravo dole), horní tlačítko `BTN1` |
| **Čas** | 30 minut |
| **Hotový program** | `L02_Blikani.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L02_Blikani*) |

## Jak to funguje
**`delay(ms)`** zastaví program na zadaný počet **milisekund** (1000 ms = 1 s). Je to jednoduché,
ale má to háček: během čekání procesor **nedělá vůbec nic** – nečte tlačítka, neměří, nepíše.

**`millis()`** vrací, kolik milisekund uběhlo od zapnutí desky. Je to jako stopky, které běží
pořád. Místo čekání se program jen **podívá na hodinky**: „Uběhlo od posledního bliknutí už 500 ms?
Ano → přepni LED. Ne → dělej něco jiného.“ Takovému programu se říká **neblokující**.

**Proměnná** je pojmenovaná „krabička“ v paměti, do které si program ukládá číslo. Má **typ**,
který říká, jaká čísla se do ní vejdou:
- `int` – celé číslo (asi ±2 miliardy), třeba délka pauzy nebo stav LED,
- `unsigned long` – celé číslo **bez znaménka** do asi 4,3 miliardy; přesně na to, co vrací
  `millis()` (vystačí na 49 dní),
- `const` před typem znamená **konstantu**: hodnotu, která se za běhu nemění. Konstanty píšeme
  VELKÝMI PÍSMENY, ať je na první pohled poznáš.

## Krok za krokem

### Krok 1 – Blikání s `delay()`
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(PPG_R, OUTPUT);
}

void loop() {
  digitalWrite(PPG_R, HIGH);   // rozsviť
  delay(500);                  // počkej 500 ms = půl sekundy
  digitalWrite(PPG_R, LOW);    // zhasni
  delay(500);                  // počkej
}
```
Červená LED bliká jednou za sekundu. Zkus místo `500` napsat `100` nebo `1000`.

### Krok 2 – Délka pauzy v proměnné
Číslo `500` je v programu dvakrát. Když ho chceš změnit, musíš ho přepsat na dvou místech – a na
jedno zapomeneš. Ulož ho proto do proměnné:
```cpp
int pauza = 500;               // délka pauzy v milisekundách

void loop() {
  digitalWrite(PPG_R, HIGH);
  delay(pauza);
  digitalWrite(PPG_R, LOW);
  delay(pauza);
}
```
Proměnná deklarovaná **nad** funkcemi (mimo `setup()` a `loop()`) je **globální** – vidí ji celý
program. Teď stačí změnit jedno číslo.

### Krok 3 – Tlačítko a problém s `delay()`
Ať LED bliká pomalu (0,7× za sekundu) a se stisknutým `BTN1` rychle (2,5× za sekundu):
```cpp
int pauza = 700;

void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);
}

void loop() {
  if (digitalRead(BTN1) == LOW) {   // se stisknutým BTN1 blikej rychle
    pauza = 200;
  } else {
    pauza = 700;
  }
  digitalWrite(PPG_R, HIGH);
  delay(pauza);
  digitalWrite(PPG_R, LOW);
  delay(pauza);
}
```
Funguje to – ale zkus tlačítko jen **krátce ťuknout**. Většinou si toho program vůbec nevšimne
a na dlouhé stisknutí reaguje se zpožděním až 1,4 s. Tlačítko se totiž čte jen jednou za celé
bliknutí, zbytek času procesor „spí“ v `delay()`. Přístroj, který si alarmu všimne o sekundu
později, nechceš.

### Krok 4 – Hodinky místo spánku: `millis()`
Smaž obsah `loop()` i proměnnou `pauza` a nahraď je tímhle:
```cpp
unsigned long posledniZmena = 0;   // kdy jsme LED naposledy přepnuli
int stavLed = LOW;                 // LOW = nesvítí, HIGH = svítí

void loop() {
  unsigned long ted = millis();          // kolik ms uběhlo od zapnutí
  if (ted - posledniZmena >= 500) {      // uběhlo od přepnutí už 500 ms?
    posledniZmena = ted;                 // zapamatuj si, kdy jsme přepnuli
    if (stavLed == LOW) {                // přepni stav
      stavLed = HIGH;
    } else {
      stavLed = LOW;
    }
    digitalWrite(PPG_R, stavLed);
  }
}
```
LED bliká stejně jako v kroku 1. Rozdíl nevidíš, ale je obrovský: `loop()` teď proběhne
**mnohotisíckrát za sekundu** a skoro pokaždé jen zjistí, že ještě není čas. Mezitím může
dělat cokoli jiného. Proměnná `stavLed` si pamatuje, jestli LED zrovna svítí.

### Krok 5 – Tlačítko reaguje hned
Teď přidáme tlačítko. Rychlosti dáme jména pomocí konstant:
```cpp
const unsigned long POMALU = 700;   // alarm střední priority
const unsigned long RYCHLE = 200;   // alarm vysoké priority

void loop() {
  unsigned long ted = millis();

  unsigned long pauza = POMALU;        // normálně blikáme pomalu
  if (digitalRead(BTN1) == LOW) {      // tlačítko je stisknuté -> blikej rychle
    pauza = RYCHLE;
  }

  if (ted - posledniZmena >= pauza) {
    // ... přepnutí LED stejně jako v kroku 4 ...
  }
}
```
Proměnná `pauza` je teď deklarovaná **uvnitř** `loop()` – je **lokální**, vznikne při každém
průchodu znovu a mimo `loop()` o ní nikdo neví. Nezapomeň na `pinMode(BTN1, INPUT)` v `setup()`.

Stiskni `BTN1` – LED okamžitě zrychlí, pusť – zpomalí. Celý program je v `L02_Blikani.ino`.

## Úkoly
1. ★ Zkus zmenšovat `RYCHLE`. Při jaké pauze už blikání nevidíš a LED jen svítí slaběji?
   (Oko přestane blikání rozlišovat zhruba nad 50 bliknutími za sekundu.)
2. ★★ Kontrolka „přístroj běží“: LED ať svítí jen **100 ms** a pak **900 ms** nesvítí. Nápověda:
   pauza může být jiná, když `stavLed` je `HIGH`, a jiná, když je `LOW`.
3. ★★ Srdeční rytmus: s pomocí `delay()` naprogramuj dvojité bliknutí „tu-dum“ jednou za sekundu.
4. ★★★ Dva nezávislé časovače: červená LED ať bliká jednou za sekundu a infračervená `PPG_IR`
   3× za sekundu – obě současně, bez `delay()`. Potřebuješ dvě proměnné pro čas a dvě pro stav.
   Infračervené světlo uvidíš kamerou mobilu.

## AI jako pomocník
AI napíše program za pár sekund – **rozumět mu ale musíš ty**. Úkoly proto nejdřív zkus sám
a AI ber jako parťáka, který vysvětlí, napoví nebo zkontroluje. Naslepo jí nevěř: chybuje,
a často s naprostou jistotou.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč program, který bliká LED pomocí `delay()`, nereaguje na krátké ťuknutí do tlačítka, a program s `millis()` ano? Vysvětli to jednoduše.“

Vysvětlení si ověř pokusem: v programu z kroku 3 změň ve větvi `else` pauzu `700` na `2000`
a krátce ťukni do `BTN1`. Pak v programu z kroku 5 nastav `POMALU = 2000` a ťukni znovu.
Který program si ťuknutí všimne? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše program na blikání, zkontroluj:
- že nebliká „vestavěnou LED“ (`LED_BUILTIN` nebo pin `2`) – na desce Biotelemetrie je na GPIO2
  vibrační motorek,
- že program, který má zároveň hlídat tlačítko, nečeká v `delay()` – hledej v něm `millis()`,
- že čas z `millis()` ukládá do `unsigned long`, ne do `int`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Bez `delay()` blikej LED jednou za sekundu“.
Nahraje se, ale nedělá, co má – chyby jsou v něm dvě. Než rozbalíš řešení, zkus je najít a říct,
co bys změnil.
```cpp
#include <Biotelemetrie.h>

const int LED = 2;            // vestavěná LED na ESP32 DevKit
int stavLed = LOW;

void setup() {
  pinMode(LED, OUTPUT);
}

void loop() {
  unsigned long posledniZmena = 0;    // kdy jsme LED naposledy přepnuli
  unsigned long ted = millis();
  if (ted - posledniZmena >= 500) {
    posledniZmena = ted;
    if (stavLed == LOW) {
      stavLed = HIGH;
    } else {
      stavLed = LOW;
    }
    digitalWrite(LED, stavLed);
  }
}
```
<details><summary>Řešení</summary>

**Špatný pin.** AI zvolila pin 2, protože na mnoha deskách s ESP32 je tam modrá LED. Na desce
Biotelemetrie je ale na GPIO2 vibrační motorek – místo blikání se rozběhne motorek. Řádek
`const int LED = 2;` smaž a místo `LED` piš `PPG_R`.

**Proměnná, která zapomíná.** `posledniZmena` je deklarovaná **uvnitř** `loop()`, je tedy
lokální: při každém průchodu vznikne znovu s hodnotou 0. Podmínka `ted - 0 >= 500` pak po první
půlsekundě platí pořád a LED se přepne při každém průchodu, mnohotisíckrát za sekundu. Oko vidí
jen slabé svícení. Deklaraci přesuň nad `setup()` mezi globální proměnné:
```cpp
unsigned long posledniZmena = 0;   // globální: pamatuje si čas mezi průchody loop()
```
AI proměnnou ráda píše tam, kde ji poprvé potřebuje – a přehlédne, že `loop()` začíná pořád znovu.
</details>

**Porovnej.** Až sám vyřešíš úkol 2 (kontrolka 100 ms / 900 ms), nech si od AI napsat její verzi
a porovnej je. Čím se liší? Která se ti čte líp? A dělá ta od AI opravdu totéž?

## Co dál
← [Lekce 01 – Rozsviť LED](../L01_LED/README.md)

→ [Lekce 03 – Tlačítka](../L03_Tlacitka/README.md): jedním stiskem přepneme LED, jako vypínač.
