# Lekce 01 – Rozsviť LED

> **Motivace:** Každý lékařský přístroj nejdřív ukáže, že žije: rozsvítí kontrolku. Pulzní oxymetr,
> který ti v nemocnici nasadí na prst, navíc svítí do prstu červeným světlem a z toho, kolik světla
> prstem projde, měří tep. Na desce Biotelemetrie je přesně taková LED – a dnes ji ovládneš ty.

| | |
|---|---|
| **Naučíš se** | `setup()` a `loop()`, `pinMode`, `digitalWrite`, `digitalRead`, podmínka `if` |
| **Na desce použiješ** | červenou LED PPG senzoru (`PPG_R`, vpravo dole), horní tlačítko `BTN1` |
| **Čas** | 20 minut |
| **Hotový program** | `L01_LED.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L01_LED*) |

## Jak to funguje
Mikrokontrolér ESP32 má desítky **pinů** (GPIO). Každý pin může být **výstup** – pak na něj
program „pustí“ napětí 3,3 V (`HIGH`) nebo 0 V (`LOW`) – nebo **vstup**, kdy program zjišťuje,
jaké napětí na pin přichází zvenku. LED je připojená k výstupu: `HIGH` = svítí, `LOW` = nesvítí.

Program pro Arduino má vždy dvě části:
- `setup()` – proběhne **jednou** po zapnutí (tady se nastavují piny),
- `loop()` – opakuje se **stále dokola**, dokud má deska proud.

Knihovna `Biotelemetrie.h` pojmenovává piny tak, jak jsou popsané na desce: místo čísla 15 píšeš
`PPG_R`, místo 16 `BTN1`. Kód je pak čitelnější. Tlačítka mají i srozumitelnější
jména: `BTN_UP` (= `BTN1`, horní) a `BTN_DOWN` (= `BTN2`, dolní) – použij, co se ti líp čte.

## Krok za krokem

### Krok 1 – Prázdný program, který jde nahrát
V Arduino IDE vyber desku **ESP32 Dev Module** a port, napiš a nahraj (šipka →):
```cpp
#include <Biotelemetrie.h>

void setup() {
}

void loop() {
}
```
Nic se nestane – ale ověřil sis, že nahrávání funguje. Řádek `#include <Biotelemetrie.h>` nech
v každém programu: díky němu jde deska kdykoli vrátit do dema podržením **BOOT na 10 s**.

### Krok 2 – Rozsviť LED
```cpp
void setup() {
  pinMode(PPG_R, OUTPUT);      // pin bude výstup
  digitalWrite(PPG_R, HIGH);   // a pustíme na něj napětí
}
```
Po nahrání se rozsvítí červená LED u PPG senzoru (vpravo dole).
Zkus `HIGH` přepsat na `LOW` – LED zhasne.

### Krok 3 – Ovládej LED tlačítkem
Tlačítko je **vstup**. Na desce je k němu odpor do 3,3 V, takže v klidu pin čte `HIGH`
a **stisk** ho stáhne na `LOW`:
```cpp
void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);
}

void loop() {
  if (digitalRead(BTN1) == LOW) {   // stisknuto
    digitalWrite(PPG_R, LOW);
  } else {
    digitalWrite(PPG_R, HIGH);
  }
}
```
Teď LED svítí a stiskem horního tlačítka zhasne. Celý program je v `L01_LED.ino`.

## Úkoly
1. ★ Otoč logiku: LED ať svítí jen **při stisku**.
2. ★★ Rozsviť infračervenou LED `PPG_IR` místo červené. Proč ji nevidíš? Zkus se na ni podívat
   kamerou mobilu – kamera infračervené světlo zachytí.
3. ★★ Druhé tlačítko `BTN2` ať rozsvítí infračervenou LED a `BTN1` červenou.
4. ★★★ Rozsviť LED jen tehdy, když jsou stisknutá **obě** tlačítka naráz (operátor `&&`).

## Na co si dát pozor
- Tlačítko je stisknuté, když čte **`LOW`** – na desce je u něj odpor do 3,3 V. V příkladech
  pro jiné desky bývá zapojení obrácené (stisk = `HIGH`).
- `LED_BUILTIN` u desky ESP32 Dev Module neexistuje (překlad skončí chybou) a na pinu 2 je na desce
  Biotelemetrie vibrační motorek, ne LED. Používej názvy pinů z desky: `PPG_R`, `BTN1`…
- Řádek `#include <Biotelemetrie.h>` nemaž – bez něj program nezná názvy pinů a deska se nedá
  vrátit do dema tlačítkem BOOT.

## Najdi chybu
Tenhle program měl rozsvítit LED, dokud držíš BTN1. Nahraje se, ale nedělá, co má.
Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(PPG_R, OUTPUT);
  pinMode(BTN1, INPUT);
}

void loop() {
  if (digitalRead(BTN1) == HIGH) {
    digitalWrite(PPG_R, HIGH);
  } else {
    digitalWrite(PPG_R, LOW);
  }
}
```
<details><summary>Řešení</summary>

Na desce je u tlačítka odpor do 3,3 V, takže v klidu pin čte `HIGH` a **stisk** ho stáhne na `LOW`.
Podmínka `== HIGH` proto platí, když tlačítko stisknuté **není** – LED svítí přesně obráceně.
Správně je `if (digitalRead(BTN1) == LOW)`. Tuhle chybu snadno udělá každý, kdo zná tlačítka
z jiných desek – tam bývají zapojená obráceně.
</details>

## Co dál
→ [Lekce 02 – Blikání](../L02_Blikani/README.md): LED rozblikáme a naučíme se měřit čas.
