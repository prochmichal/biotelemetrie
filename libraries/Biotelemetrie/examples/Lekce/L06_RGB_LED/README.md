# Lekce 06 – Barevné LED

> **Motivace:** Barva světla je v medicíně nástroj. Pulzní oxymetr svítí do prstu červeně
> a infračerveně, protože okysličená a odkysličená krev tyhle barvy pohlcuje různě – z toho se počítá
> saturace. Modré světlo léčí v porodnicích novorozeneckou žloutenku. A barva kontrolky na monitoru
> říká, jak vážný je alarm: červená = vysoká priorita, žlutá = střední. Dnes namícháš libovolnou barvu
> z pouhých tří.

| | |
|---|---|
| **Naučíš se** | knihovnu Adafruit NeoPixel (`begin`, `setBrightness`, `Color`, `setPixelColor`, `show`, `fill`, `clear`), míchání barev RGB |
| **Na desce použiješ** | 5 RGB LED `WS2812` (zespodu desky, 0 = vlevo … 4 = vpravo), tlačítka `BTN1` a `BTN2` |
| **Čas** | 40 minut |
| **Hotový program** | `L06_RGB_LED.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L06_RGB_LED*) |

## Jak to funguje
Každá z pěti LED **WS2812B** je ve skutečnosti trojice malých LED – **červená (R), zelená (G)
a modrá (B)** – a k nim drobný čip. Jas každé složky se nastavuje číslem **0 až 255**. Barvy se
sčítají jako světlo na jevišti:

| R | G | B | výsledek |
|---|---|---|---|
| 255 | 0 | 0 | červená |
| 255 | 255 | 0 | žlutá (červená + zelená) |
| 0 | 255 | 255 | tyrkysová (zelená + modrá) |
| 255 | 0 | 255 | purpurová (červená + modrá) |
| 255 | 255 | 255 | bílá (všechno) |

To je 256 × 256 × 256 = asi 16,7 milionu barev. Stejně fungují pixely displeje v mobilu.

Všech pět LED je připojených **jedním drátem** na pin `WS2812`. Deska pošle barvy za sebou, první
LED si vezme svou a zbytek pošle další LED, a tak dál. Na tak přesné časování je potřeba **knihovna**
– hotový kód, který někdo napsal za nás. Použijeme **Adafruit NeoPixel**.

Knihovna nabízí **objekt** `pixels`, který představuje celý pásek LED. Jeho funkce se volají přes
tečku: `pixels.show()`. Nejdůležitější je tohle: `setPixelColor()` barvu jen **zapíše do paměti**,
LED se změní až po **`pixels.show()`**. Můžeš tak nachystat všech pět barev a ukázat je naráz.

## Krok za krokem

### Krok 1 – Nainstaluj knihovnu a rozsviť první LED
V Arduino IDE otevři **Správce knihoven** (ikona knih v levém panelu, nebo *Nástroje → Spravovat
knihovny…*), vyhledej **Adafruit NeoPixel** a klikni na *Instalovat*. Pak nahraj:
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_NeoPixel.h>

// 5 LED na pinu WS2812, pořadí barev v LED je G-R-B, rychlost 800 kHz
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

void setup() {
  pixels.begin();                                     // připrav pin a LED
  pixels.setBrightness(20);                           // jas 0–255; LED jsou velmi jasné
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));   // LED 0 (vlevo) = červená
  pixels.show();                                      // pošli barvy do LED
}

void loop() {
}
```
Levá LED zespodu desky svítí červeně. `pixels.Color(r, g, b)` složí barvu ze tří čísel.
Jas nedávej nad 60 – víc oči nepotřebují a LED zbytečně berou proud.

### Krok 2 – Míchej barvy
```cpp
void setup() {
  pixels.begin();
  pixels.setBrightness(20);
  pixels.setPixelColor(0, pixels.Color(255, 0, 0));       // červená
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));       // zelená
  pixels.setPixelColor(2, pixels.Color(0, 0, 255));       // modrá
  pixels.setPixelColor(3, pixels.Color(255, 255, 0));     // červená + zelená = žlutá
  pixels.setPixelColor(4, pixels.Color(255, 255, 255));   // všechny tři = bílá
  pixels.show();
}
```
Podívej se na LED 3 a 4 zblízka – možná rozeznáš jednotlivé barevné tečky, ze kterých se barva skládá.
Zkus namíchat oranžovou (hodně červené, trochu zelené) nebo fialovou.

### Krok 3 – Všech pět LED cyklem `for`
```cpp
void loop() {
  for (int i = 0; i < 5; i++) {                         // LED 0 až 4
    pixels.setPixelColor(i, pixels.Color(0, 255, 0));   // rozsviť LED číslo i zeleně
    pixels.show();
    delay(300);
  }
  pixels.fill(pixels.Color(255, 0, 0));   // všechny LED naráz červeně
  pixels.show();
  delay(500);
  pixels.clear();                         // všechny zhasnout (zatím jen v paměti)
  pixels.show();                          // ... a teď opravdu
  delay(500);
}
```
Zelené LED se rozsvěcují zleva doprava jako ukazatel úrovně, pak všechny bliknou červeně a zhasnou.
`fill()` nastaví stejnou barvu všem LED, `clear()` je všechny zhasne. Obojí platí až po `show()`.

### Krok 4 – Paleta v polích a tlačítko
Barvy si uložíme do polí (lekce 05): barva číslo `i` má složky `cervena[i]`, `zelena[i]`, `modra[i]`.
Levé tři LED budou ukazovat každou složku zvlášť, pravé dvě výsledek. `BTN1` vybere další barvu.
Nad `setup()` připiš:
```cpp
//                     červená oranžová žlutá zelená tyrkys. modrá fialová bílá
const int cervena[] = {   255,     255,  255,     0,     0,     0,    160,  255};
const int zelena[]  = {     0,      80,  255,   255,   255,     0,      0,  255};
const int modra[]   = {     0,       0,    0,     0,   255,   255,    255,  255};
const int POCET_BAREV = sizeof(cervena) / sizeof(cervena[0]);   // 8 barev (lekce 05)

int barva = 0;              // index vybrané barvy v paletě
bool prekreslit = true;     // true = LED je potřeba znovu nastavit

const unsigned long ZAKMITY = 50;   // tlačítko jako v lekci 03
int minule1 = HIGH;
unsigned long zmena1 = 0;
```
Do `setup()` přidej `pinMode(BTN1, INPUT);`, smaž `setPixelColor` a `show` a celý `loop()` nahraď:
```cpp
void loop() {
  unsigned long ted = millis();

  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && ted - zmena1 >= ZAKMITY) {
    zmena1 = ted;
    minule1 = stav1;
    if (stav1 == LOW) {
      barva = barva + 1;
      if (barva >= POCET_BAREV) {   // za poslední barvou začni znovu od první
        barva = 0;
      }
      prekreslit = true;
    }
  }

  if (prekreslit) {                 // nastav LED, jen když se něco změnilo
    prekreslit = false;
    int r = cervena[barva];
    int g = zelena[barva];
    int b = modra[barva];
    pixels.setPixelColor(0, pixels.Color(r, 0, 0));   // jen červená složka
    pixels.setPixelColor(1, pixels.Color(0, g, 0));   // jen zelená složka
    pixels.setPixelColor(2, pixels.Color(0, 0, b));   // jen modrá složka
    pixels.setPixelColor(3, pixels.Color(r, g, b));   // všechno smíchané
    pixels.setPixelColor(4, pixels.Color(r, g, b));
    pixels.show();
  }
}
```
Mačkej `BTN1` a sleduj, ze kterých složek se která barva skládá. Proměnná `prekreslit` zajistí,
že se barvy do LED posílají jen po změně – posílat pořád dokola ty samé barvy by nemělo smysl.

### Krok 5 – Jas tlačítkem
Druhé tlačítko bude přepínat jas. Úrovně jasu dáme do pole:
```cpp
const int jasy[] = {5, 20, 60};   // úrovně jasu
const int POCET_JASU = sizeof(jasy) / sizeof(jasy[0]);
int jas = 1;                      // index vybraného jasu (začneme na 20)
int minule2 = HIGH;
unsigned long zmena2 = 0;
```
Blok pro `BTN2` je stejný jako pro `BTN1`, jen zvyšuje `jas` (a za posledním jasem skočí na 0)
a nastaví `prekreslit = true`. Do `setup()` přidej `pinMode(BTN2, INPUT);`.
Ze `setup()` smaž `setBrightness` a v bloku `if (prekreslit)` nastav jas **před** barvami:
```cpp
    pixels.setBrightness(jasy[jas]);                  // jas nastav PŘED barvami
```
`setBrightness()` totiž ovlivní barvy, které nastavíš **po** něm. Celý program je v `L06_RGB_LED.ino`.

## Úkoly
1. ★ Přidej do palety růžovou a teplou bílou. Nezapomeň: každá barva musí být ve všech třech polích.
2. ★★ Přechod barev: cyklem `for` nastav LED 0 až 4 tak, aby barva plynule přecházela z červené
   do modré. Nápověda: `pixels.Color(255 - i * 60, 0, i * 60)`.
3. ★★ Kontrolka alarmu: dokud držíš `BTN1`, všechny LED blikají červeně rychle (lekce 02), dokud
   držíš `BTN2`, blikají žlutě pomalu, jinak svítí zeleně = vše v pořádku.
4. ★★★ Ukazatel úrovně: rozsviť červenou LED `PPG_R`, měř napětí `PPG` (lekce 04) a pomocí `map()`
   rozsviť 0 až 5 LED. S prstem na senzoru bude ukazatel poskakovat s tepem.
5. ★★★ Při každé změně barvy ať deska pípne (lekce 05) – každá barva jiným tónem.

## AI jako pomocník
AI ti pomůže rychle, ale **porozumět programu musíš sám**. Úkoly nejdřív zkus bez ní. Pak ji
klidně požádej o vysvětlení, nápovědu nebo kontrolu – jen ne o hotové řešení. A nevěř jí
naslepo: dělá chyby a tváří se přitom, že je všechno v pořádku.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč v knihovně Adafruit NeoPixel příkaz `setPixelColor()` LED ještě nerozsvítí a je potřeba zavolat `pixels.show()`? Jak se barvy dostanou do pěti LED po jediném drátu?“

Vysvětlení si ověř pokusem: v programu z kroku 2 vlož za každý `setPixelColor()` řádek
`delay(1000);` a `pixels.show()` nech jen jeden na konci. Rozsvítí se LED postupně, nebo všechny
naráz? Pak přidej `pixels.show();` za každý `setPixelColor()`. Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód pro RGB LED, zkontroluj:
- že používá knihovnu **Adafruit NeoPixel** – AI ráda sáhne po FastLED, která má úplně jiné příkazy,
- že pořadí barev je `NEO_GRB`,
- že jas (`setBrightness`) není nad 60,
- že po nastavení barev volá `pixels.show()`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Semafor: dvě LED vlevo zeleně, prostřední
oranžově, dvě vpravo červeně“. Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč
– a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_NeoPixel.h>

Adafruit_NeoPixel pixels(5, WS2812, NEO_RGB + NEO_KHZ800);

void setup() {
  pixels.begin();
  pixels.setBrightness(30);
  pixels.setPixelColor(0, pixels.Color(0, 255, 0));     // zelená
  pixels.setPixelColor(1, pixels.Color(0, 255, 0));     // zelená
  pixels.setPixelColor(2, pixels.Color(255, 160, 0));   // oranžová
  pixels.setPixelColor(3, pixels.Color(255, 0, 0));     // červená
  pixels.setPixelColor(4, pixels.Color(255, 0, 0));     // červená
  pixels.show();
}

void loop() {
}
```
<details><summary>Řešení</summary>

Vlevo svítí červená, vpravo zelená a uprostřed místo oranžové žlutozelená. Čip v LED WS2812B čeká
barvy v pořadí **G-R-B** (zelená, červená, modrá). S `NEO_RGB` mu knihovna pošle červenou tam,
kde čeká zelenou, a naopak. Modrá zůstává na svém místě, takže u modré si chyby ani nevšimneš.
Správně je:
```cpp
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
```
AI zvolí `NEO_RGB`, protože u „RGB LED“ to zní logicky a některé LED pásky to tak opravdu mají.
U přístroje by to byla nebezpečná chyba: stav „v pořádku“ by svítil jako alarm.
</details>

**Porovnej.** Až sám vyřešíš úkol 2 (přechod z červené do modré), nech si od AI napsat její verzi
a porovnej je. Čím se liší? Která se ti čte líp? Dělá ta od AI opravdu totéž?

## Co dál
← [Lekce 05 – Zvuky](../L05_Bzucak/README.md)

→ [Lekce 07 – Světelné efekty](../L07_Efekty/README.md): napíšeme vlastní funkce a rozpohybujeme
LED – běžící světlo a duha.
