# Lekce 07 – Světelné efekty

> **Motivace:** Světlo umí víc než jen svítit. Přístroj v pohotovostním režimu pomalu „dýchá“,
> sanitka si razí cestu blikajícími modrými majáky a lampa pro novorozence se žloutenkou svítí
> modře, protože modré světlo rozkládá v kůži žlučové barvivo bilirubin. Dnes z pěti barevných LED
> uděláš vlastní světelné efekty – a naučíš se přitom psát **vlastní funkce**, bez kterých se
> žádný větší program neobejde.

| | |
|---|---|
| **Naučíš se** | vlastní funkce (parametr, návratová hodnota, `return`), animace bez `delay()`, barvy HSV a duha, korekce jasu (gamma), operátor `%` |
| **Na desce použiješ** | 5 RGB LED (`WS2812`), horní tlačítko `BTN1` |
| **Čas** | 45 minut |
| **Hotový program** | `L07_Efekty.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L07_Efekty*) |

## Jak to funguje
**Vlastní funkce.** Funkce je pojmenovaný kousek programu. Napíšeš ho jednou a pak ho voláš jménem,
kolikrát chceš. `setup()` a `loop()` jsou taky funkce – jen je volá Arduino samo.
```cpp
void rozsvitVse(uint32_t barva) {   // void = funkce nic nevrací, barva = parametr
  pixels.fill(barva);
  pixels.show();
}

rozsvitVse(pixels.Color(255, 0, 0));   // volání: všech 5 LED červeně
```
**Parametr** (tady `barva`) je proměnná, do které se při volání dosadí hodnota ze závorky.
Funkce může také něco **vrátit**: místo `void` napíšeš typ výsledku (třeba `bool`) a výsledek
předáš příkazem `return`. `return` funkci zároveň hned ukončí – zbytek se už neprovede.
Typ `uint32_t` je velké celé číslo bez znaménka (0 až asi 4 miliardy); vejde se do něj celá barva.

**Animace bez `delay()`.** Animace je obrázek, který se s časem mění. Kdybychom mezi snímky čekali
přes `delay()`, program by mezitím nečetl tlačítka (lekce 02). Proto každá efektová funkce jen
rychle zkontroluje `millis()`: je čas na další krok? Udělá ho. Ještě není? Hned skončí.
`loop()` ji pak volá mnohokrát za sekundu.

**Barvy HSV.** Barvu nemusíš míchat z červené, zelené a modré (RGB). Jde ji zadat i jako
**odstín** (H, *hue*), **sytost** (S) a **jas** (V). Odstín je místo na barevném kruhu – v knihovně
NeoPixel číslo 0–65535: 0 = červená, asi 21845 = zelená, asi 43690 = modrá a pak zase zpátky
k červené. Duha je tedy jen odstín, který se plynule posouvá: `pixels.ColorHSV(odstin)`.
Proměnná typu `uint16_t` drží právě čísla 0–65535 a když přeteče přes 65535, začne znovu od 0 –
přesně jako barevný kruh.

**Gamma korekce.** Oko nevnímá jas lineárně: rozdíl mezi jasem 0 a 20 je obrovský, mezi 200 a 255
skoro žádný. Funkce `pixels.gamma8(jas)` (pro jedno číslo) a `pixels.gamma32(barva)` (pro celou
barvu) jas přepočítají tak, aby přechody vypadaly plynule.

## Krok za krokem

### Krok 1 – První vlastní funkce: majáček
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_NeoPixel.h>

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

// Rozsvítí všech 5 LED jednou barvou
void rozsvitVse(uint32_t barva) {
  pixels.fill(barva);
  pixels.show();
}

void setup() {
  pixels.begin();
  pixels.setBrightness(40);
}

void loop() {
  rozsvitVse(pixels.Color(0, 0, 255));   // modrá
  delay(300);
  rozsvitVse(pixels.Color(0, 0, 0));     // zhasnuto
  delay(300);
}
```
LED blikají modře jako maják sanitky. Funkci `rozsvitVse` jsme napsali jednou a voláme ji dvakrát,
pokaždé s jinou barvou. Funkci je potřeba napsat **nad** místo, kde ji voláš (tady nad `setup()`).

### Krok 2 – Běžící světlo bez `delay()`
Nad `setup()` přidej funkci, která posune světlo o jednu LED dál – ale jen když od minulého posunu
uběhlo 150 ms. `loop()` z kroku 1 nahraď voláním nové funkce:
```cpp
int pozice = 0;                  // která LED právě svítí
unsigned long casKroku = 0;      // kdy se světlo naposledy posunulo

void efektBeh() {
  if (millis() - casKroku < 150) {   // ještě neuběhlo 150 ms?
    return;                          // pak nic nedělej a vrať se do loop()
  }
  casKroku = millis();
  pixels.clear();                                             // všechny LED zhasni
  pixels.setPixelColor(pozice, pixels.Color(0, 150, 255));    // a jednu rozsviť
  pixels.show();
  pozice = pozice + 1;               // příště o LED dál
  if (pozice >= 5) {
    pozice = 0;                      // za poslední LED začni zase od první
  }
}

void loop() {
  efektBeh();
}
```
Světlo běží zleva doprava. `loop()` přitom nikde nečeká: `efektBeh()` se volá pořád dokola, ale
něco udělá jen jednou za 150 ms. Zbytek času má procesor volný – třeba pro tlačítka.
Zkus změnit `150` na `50`.

### Krok 3 – Duha
Přidej další funkci. Tentokrát si čas ani nemusíme pamatovat – barvu spočítáme rovnou z `millis()`:
```cpp
void efektDuha() {
  uint16_t odstin = millis() * 20;             // odstín se s časem posouvá (0–65535 pořád dokola)
  for (int i = 0; i < 5; i++) {
    uint16_t odstinLed = odstin + i * 13107;   // každá LED o pětinu barevného kruhu dál (65536 / 5)
    pixels.setPixelColor(i, pixels.gamma32(pixels.ColorHSV(odstinLed)));
  }
  pixels.show();
}
```
V `loop()` zavolej `efektDuha();` místo `efektBeh();`. Pět LED ukazuje pět barev duhy a celá duha
se plynule otáčí – jedna otáčka trvá asi 3 s. Zkus číslo `20` zmenšit nebo zvětšit.

### Krok 4 – Dýchání
LED se pomalu rozsvěcí a zhasíná jako dech. Nový operátor **`%`** dává **zbytek po dělení**:
`7 % 3` je 1, `512 % 512` je 0. Výraz `(millis() / 8) % 512` proto počítá 0, 1, 2 … 511 a pak
znovu od nuly.
```cpp
void efektDychani() {
  int faze = (millis() / 8) % 512;   // počítá 0, 1 ... 511 a znovu od 0; jedno kolo ≈ 4 s
  int jas = faze;                    // první polovina kola: jas roste 0 -> 255
  if (faze > 255) {
    jas = 511 - faze;                // druhá polovina: jas klesá 255 -> 0
  }
  rozsvitVse(pixels.Color(0, 0, pixels.gamma8(jas)));   // modře, s korekcí jasu
}
```
V `loop()` zavolej `efektDychani();`. Jedno kolo trvá 512 × 8 ms ≈ 4 s, to je 15 nádechů
za minutu – klidová dechová frekvence dospělého člověka (12–20 za minutu). Všimni si, že jsme znovu
použili funkci `rozsvitVse` z kroku 1. Zkus `pixels.gamma8(jas)` nahradit jen `jas` – „dech“
pak vypadá, jako by většinu času svítil naplno.

### Krok 5 – Přepínání efektů tlačítkem
Spolehlivé čtení tlačítka z lekce 03 zabalíme do funkce. Ta vrací `bool`: `true` jen v okamžiku
stisku, jinak `false`. Nad `setup()` přidej:
```cpp
const unsigned long ZAKMITY = 50;   // ms po změně tlačítka, kdy další změny ignorujeme
int minule1 = HIGH;                 // stav BTN1, který jsme naposledy uznali
unsigned long zmena1 = 0;           // kdy se BTN1 naposledy změnilo

// Vrátí true jen v okamžiku stisku BTN1 (jednou za stisk), jinak false.
bool stiskBTN1() {
  int stav1 = digitalRead(BTN1);
  if (stav1 != minule1 && millis() - zmena1 >= ZAKMITY) {   // změna, a ne zákmit
    zmena1 = millis();
    minule1 = stav1;
    if (stav1 == LOW) {    // tlačítko se právě stisklo
      return true;
    }
  }
  return false;
}
```
Úplně nahoru (pod `pixels`) přidej proměnnou `int efekt = 0;`, do `setup()` řádek
`pinMode(BTN1, INPUT);` a `loop()` přepiš takto:
```cpp
void loop() {
  if (stiskBTN1()) {          // nový stisk -> další efekt
    efekt = efekt + 1;
    if (efekt > 2) {
      efekt = 0;
    }
  }

  if (efekt == 0) {
    efektBeh();
  } else if (efekt == 1) {
    efektDuha();
  } else {
    efektDychani();
  }
}
```
Každý stisk `BTN1` přepne na další efekt a efekty na tlačítko reagují okamžitě, protože žádný
z nich nečeká. `loop()` je teď krátký a čitelný – co dělá který efekt, je schované ve funkcích.
Celý program je v `L07_Efekty.ino`.

## Úkoly
1. ★ Změň barvu a rychlost běžícího světla. Jakou barvou by svítil přístroj „v pořádku“ a jakou
   při alarmu?
2. ★★ Přidej čtvrtý efekt `efektAlarm()`: všech 5 LED bliká červeně – 250 ms svítí, 250 ms ne –
   bez `delay()`. Nezapomeň v `loop()` upravit `if (efekt > 2)`. Nápověda: `millis() % 500 < 250`.
3. ★★ Dolním tlačítkem `BTN2` měň rychlost duhy: místo čísla `20` použij proměnnou `rychlost`
   a při každém stisku ji zdvojnásob (po 160 začni znovu od 10). Funkci `stiskBTN2()` napiš podle
   `stiskBTN1()` – s vlastními proměnnými `minule2` a `zmena2`.
4. ★★★ Běžící světlo „tam a zpátky“: přidej proměnnou `smer` (hodnota `1` nebo `-1`), přičítej ji
   k `pozice` a na krajích (LED 0 a 4) směr otoč.
5. ★★★ Efekt `efektSrdce()`: dvojité červené bliknutí („lub-dub“) jednou za sekundu, jako
   kontrolka tepu na pulzním oxymetru. Nápověda: `int t = millis() % 1000;` a sviť, když je `t`
   mezi 0 a 100 nebo mezi 200 a 300.

## AI jako pomocník
AI ti napíše i delší program – ale **rozumět mu musíš ty**, hlavně teď, když se program dělí do
funkcí. Úkoly nejdřív zkus sám. AI používej na vysvětlení, nápovědu a kontrolu, ne na hotová
řešení. A nevěř jí naslepo: plete se, a často velmi sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Jak v efektu dýchání funguje výraz `(millis() / 8) % 512`? Jak dlouho trvá jeden nádech a co se stane, když osmičku změním na 16?“

Vysvětlení si ověř pokusem: zapiš si, kolik sekund AI předpověděla. Pak v `efektDychani()` změň
`8` na `16`, nahraj program a stopkami v mobilu změř pět nádechů. Výsledek vyděl pěti – trefila
se AI?

**Kontroluj, co AI napíše.** Když ti AI napíše nový efekt, zkontroluj:
- že ve funkci efektu není `delay()` – jinak přestane reagovat tlačítko na přepínání efektů,
- že proměnné, které si efekt pamatuje mezi voláními (čas, pozice), jsou deklarované **mimo**
  funkci – uvnitř by se při každém volání vynulovaly,
- že nový efekt nesdílí proměnnou pro čas (`casKroku`) s jiným efektem – navzájem by se rušily,
- že funkce po nastavení barev volá `pixels.show()`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Všech 5 LED ať plynule mění barvu dokola přes
celou duhu, jedno kolo za 5 sekund. Barvu nastavuj vlastní funkcí.“ Nahraje se, ale nedělá, co
má. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_NeoPixel.h>

Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);

// Rozsvítí všech 5 LED barvou podle odstínu
void rozsvitOdstin(int odstin) {
  pixels.fill(pixels.ColorHSV(odstin));
  pixels.show();
}

void setup() {
  pixels.begin();
  pixels.setBrightness(40);
}

void loop() {
  int odstin = (millis() / 14) % 360;   // odstín 0–359 stupňů, jedno kolo asi za 5 s
  rozsvitOdstin(odstin);
}
```
<details><summary>Řešení</summary>

LED svítí pořád skoro stejně červeně a žádná duha se neobjeví. AI počítá odstín ve **stupních**
0–359, jak je zvykem v kreslicích programech. Knihovna NeoPixel ale chce odstín 0–65535 a čísla
0–359 jsou pro ni jen malinký kousek barevného kruhu hned u červené (asi dva stupně). Stupně
stačí přepočítat (65536 / 360 ≈ 182):
```cpp
  pixels.fill(pixels.ColorHSV(odstin * 182));   // stupně -> 0–65535
```
AI tu chybu dělá, protože míchá dohromady různé knihovny – každá měří odstín jinak. Funkce
i výpočet času jsou přitom napsané dobře: chyba se schovala do jediného rozsahu čísel.
</details>

## Co dál
← [Lekce 06 – Barevné LED](../L06_RGB_LED/README.md)

→ [Lekce 08 – Vibrace](../L08_Haptika/README.md): světlo vidíš, vibraci ucítíš – rozhýbeme vibrační motorek.
