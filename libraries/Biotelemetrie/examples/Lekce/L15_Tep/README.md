# Lekce 15 – Tep z prstu

> **Motivace:** Pulzní oxymetr – kolíček, který ti v nemocnici nasadí na prst – svítí do prstu
> a z toho, kolik světla projde, měří tep a okysličení krve. Chytré hodinky dělají totéž zespodu na
> zápěstí. Metoda se jmenuje **fotopletysmografie (PPG)** a deska Biotelemetrie ji má vpravo dole.
> V lekci 14 jsi pulz viděl jako křivku. Dnes z něj uděláš skutečný měřič tepu: číslo, křivku na
> displeji a pípnutí s každým úderem srdce – jako monitor u lůžka.

| | |
|---|---|
| **Naučíš se** | `ppg.tep()`, `ppg.signal()`, `ppg.prst()`, `ppg.svetlo()`, měření na pozadí, křivku z pole na displeji, automatické měřítko (min/max), detekci úderu s pohyblivým prahem |
| **Na desce použiješ** | senzor PPG (vpravo dole), dotykovou plôšku kolem něj, displej, 5 RGB LED, bzučák `PiezoBuzz` |
| **Čas** | 60 minut |
| **Hotový program** | `L15_Tep.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L15_Tep*) |

## Jak to funguje
**PPG.** LED prosvítí prst a fotodioda pod ním měří, kolik světla prošlo. S každým úderem srdce
se do prstu natlačí trochu víc krve, ta pohltí víc světla a signál se nepatrně změní. Zesilovač
na desce tuhle drobnou změnu zesílí asi 3500× – proto v plotteru vidíš velké vlny.

**Tepová frekvence** se udává v tepech za minutu. Když jsou mezi údery 0,8 s (800 ms), je tep
60 000 / 800 = **75 tepů/min**.

**Knihovna desky měří tep za tebe.** Stačí volat `ppg.tep()`. První volání spustí měření
**na pozadí**: ESP32 umí střídat několik úloh (tasků) najednou. Knihovna spustí vlastní úlohu, která
250× za sekundu změří signál – přesně jako tvůj program z lekce 14, jen nezávisle na `loop()`.
I když `loop()` zrovna kreslí na displej, úloha ho na okamžik přeruší a vzorek změří, takže žádný
nechybí. Úloha hledá údery a tep počítá jako **medián** posledních 5 intervalů (prostřední hodnota
po seřazení) – jeden špatný úder výsledek nezkazí.

| Funkce | Co vrací / dělá |
|---|---|
| `ppg.tep()` | tepů za minutu, **0** = zatím nezměřeno (prvních pár sekund) |
| `ppg.signal()` | poslední vzorek PPG v mV – použij ho místo `analogReadMilliVolts(PPG)`, když běží `ppg.tep()` |
| `ppg.prst()` | `true`, když leží prst na senzoru (pozná to dotyková plôška z lekce 9) |
| `ppg.svetlo(...)` | `PPG_CERVENA`, `PPG_INFRA` nebo `PPG_VYP` – kterou LED svítit do prstu |

`ppg.prst()` si při prvním volání změří plôšku **bez prstu** – při startu programu na senzor nesahej.

**Pohyblivý práh.** Abychom mohli pípat s každým úderem, hledáme údery i sami. Pevný práh by
nefungoval: každý prst dává jinak velké pulzy. Proto si pamatujeme posledních 128 bodů křivky
(asi 5 s), najdeme v nich minimum a maximum a práh nastavíme mezi ně. Úder = signál vystoupá nad
60 % rozkmitu poté, co byl pod 40 %. To je **hystereze** z lekce 9 – zabrání dvojitému pípnutí.

> **Pozor:** deska je učební pomůcka, ne zdravotnický prostředek. Naměřený tep je jen orientační.

## Krok za krokem

### Krok 1 – Tep v Sériovém monitoru
```cpp
#include <Biotelemetrie.h>

unsigned long posledniVypis = 0;

void setup() {
  Serial.begin(115200);
  ppg.svetlo(PPG_CERVENA);           // svítíme do prstu červeně
}

void loop() {
  int tep = ppg.tep();               // tepů za minutu (0 = zatím nezměřeno)
  if (millis() - posledniVypis >= 1000) {
    posledniVypis = millis();
    Serial.print("tep: ");
    Serial.print(tep);
    Serial.print("  signal: ");
    Serial.println(ppg.signal());    // [mV]
  }
}
```
Polož prst lehce na senzor a nehýbej se. Prvních pár sekund vidíš `tep: 0` – signál se ustaluje
a knihovna sbírá údery. Pak se objeví tvůj tep. Porovnej ho s tepem nahmataným na zápěstí
(počítej údery 15 s a vynásob čtyřmi).

### Krok 2 – Tep na displeji
Přidej displej (lekce 10) a podle situace ukaž nápovědu nebo tep velkým písmem:
```cpp
  bool prst = ppg.prst();            // leží prst na senzoru?
  u8g2.clearBuffer();
  if (!prst) {
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.setCursor(0, 14);
    u8g2.print("Polož prst na senzor");
  } else if (tep == 0) {
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.setCursor(0, 14);
    u8g2.print("Měřím tep...");
  } else {
    u8g2.setFont(u8g2_font_helvB18_te);   // velké tučné písmo
    u8g2.setCursor(0, 19);
    u8g2.print(tep);
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.print(" tepů/min");
  }
  u8g2.sendBuffer();
```
Do `setup()` přidej `ppg.prst();` – první volání změří plôšku, dokud na ní není prst.
Zvedni prst – za chvíli se objeví nápověda.

### Krok 3 – Křivka pulzu na displeji
Displej má 128 sloupců, takže si budeme pamatovat 128 posledních hodnot. Každých 40 ms přidáme
novou na konec a ostatní posuneme doleva (stejně jako v lekci 14). 128 × 40 ms ≈ 5 s záznamu:
```cpp
const int SIRKA = 128;
int krivka[SIRKA];                   // krivka[SIRKA - 1] = nejnovější
...
void pridejVzorek(int mv) {
  for (int i = 0; i < SIRKA - 1; i++) {
    krivka[i] = krivka[i + 1];
  }
  krivka[SIRKA - 1] = mv;
  // ... a najdi nejmin a nejmax (viz hotový program)
}
```
Velikost pulzu se liší prst od prstu, proto si měřítko nastavíme sami: nejmenší hodnotu v křivce
dáme na spodní řádek displeje (63) a největší na řádek 24. Přepočet udělá `map()` z lekce 4
a body spojíme čárami (lekce 11):
```cpp
  for (int i = 1; i < SIRKA; i++) {
    int y1 = map(krivka[i - 1], nejmin, nejmax, 63, 24);
    int y2 = map(krivka[i], nejmin, nejmax, 63, 24);
    u8g2.drawLine(i - 1, y1, i, y2);
  }
```
Bez prstu by měřítko roztáhlo drobný šum přes celý displej, proto držíme rozsah aspoň 100 mV
(`if (nejmax - nejmin < 100) nejmax = nejmin + 100;`). Displej kreslíme jen každých 40 ms
pomocí `millis()` – měření tepu přitom na pozadí běží dál.

### Krok 4 – Pípni a blikni s každým úderem
```cpp
void hledejUder() {
  int v = krivka[SIRKA - 1];                              // nejnovější hodnota
  int horni = nejmin + (nejmax - nejmin) * 60 / 100;      // 60 % rozkmitu
  int dolni = nejmin + (nejmax - nejmin) * 40 / 100;      // 40 % rozkmitu

  if (v < dolni) {
    nabito = true;                                        // signál byl dole
  }
  if (nabito && v > horni && millis() - posledniUder > 300) {
    nabito = false;
    posledniUder = millis();
    tone(PiezoBuzz, 1000, 30);                            // pípni
    pixels.fill(pixels.Color(255, 0, 0));                 // blikni červeně
    pixels.show();
    ledSviti = true;
  }
}
```
Mezi dvěma údery musí uplynout aspoň 300 ms (víc než 200 tepů/min nečekáme). LED po 100 ms
zhasneme v `loop()` pomocí `millis()` a na displeji na chvíli bliká srdíčko ze dvou kruhů
a trojúhelníku (`drawDisc`, `drawTriangle`). Úder hledáme, jen když leží prst na senzoru.
Celý program je v `L15_Tep.ino`.

Signál se po přiložení prstu 1–4 sekundy ustaluje, první pípnutí proto můžou být nepravidelná.

## Úkoly
1. ★ Změň výšku pípnutí a barvu bliknutí LED. Zkus pípání úplně vypnout.
2. ★★ **Pásma tepu:** pod 60 tepů/min ať LED blikají modře (bradykardie, pomalý tep), 60–100
   zeleně (klidový tep) a nad 100 červeně (tachykardie, rychlý tep).
3. ★★ Tlačítkem `BTN1` přepínej `ppg.svetlo(PPG_CERVENA)` a `ppg.svetlo(PPG_INFRA)`.
   Jak se změní velikost pulzu? (Po přepnutí se signál ustaluje několik sekund.)
4. ★★★ **Zotavení po zátěži:** udělej 20 dřepů, polož prst na senzor a na displeji ukazuj nejvyšší
   naměřený tep a čas od začátku měření. Za jak dlouho klesne tep o 20 tepů/min? Rychlé zotavení
   je známka dobré kondice.
5. ★★★ Spočítej tep sám z intervalu mezi svými údery (`60000 / (teď - posledniUder)`) a ukaž ho
   vedle `ppg.tep()`. Proč tvoje číslo víc skáče? (Nápověda: medián.)

## Zeptej se AI
Vlož do AI nejdřív [popis desky pro AI](../../../extras/PRO_AI.md) a pak napiš například:
> „Pomocí ppg.tep() ukaž tep na displeji. Když je tep nad 100, ať LED svítí červeně a deska
> jednou za 2 s krátce zavibruje. Když prst na senzoru neleží, ať je na displeji nápověda.“

Zkontroluj, že AI nečte pin `PPG` sama přes `analogRead`, když běží `ppg.tep()` – má použít
`ppg.signal()`.

## Co dál
← [Lekce 14 – Sériový plotter](../L14_Plotter/README.md)

→ [Lekce 16 – EKG a EMG](../L16_EKG_EMG/README.md): místo světla budeme měřit elektřinu – signál
srdce a svalů z elektrod na kůži.
