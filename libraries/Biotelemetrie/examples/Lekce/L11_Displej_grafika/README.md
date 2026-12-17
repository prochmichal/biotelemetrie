# Lekce 11 – Displej: grafika

> **Motivace:** Prstový pulzní oxymetr ukazuje vedle čísel i malý sloupeček, který s každým úderem
> srdce vyskočí nahoru – podle jeho výšky sestra pozná, jestli přístroj zachytil pulz dobře.
> Monitory v nemocnici kreslí křivky, ukazatele a ikonky, protože obrázek člověk pochopí rychleji
> než číslo. Dnes se naučíš kreslit čáry, obdélníky a kruhy, rozpohybuješ je a uděláš ukazatel,
> který pulzuje se signálem z tvého prstu.

| | |
|---|---|
| **Naučíš se** | souřadnice bodů na displeji, čáry, rámečky, obdélníky, kružnice, kruhy a trojúhelníky, animace, sloupcový ukazatel, `constrain()` |
| **Na desce použiješ** | OLED displej 128 × 64 bodů, PPG senzor (signál `PPG` a červená LED `PPG_R`) |
| **Čas** | 45 minut |
| **Hotový program** | `L11_Displej_grafika.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L11_Displej_grafika*) |

## Jak to funguje
Displej je mřížka 128 × 64 bodů. Bod (0, 0) je **vlevo nahoře**, x roste doprava (0–127)
a y **dolů** (0–63) – opačně než v grafech z matematiky. Pravý dolní roh je (127, 63).

Knihovna U8g2 (lekce 10) umí kromě textu kreslit tvary. Všechny se kreslí do paměti obrazu mezi
`clearBuffer()` a `sendBuffer()`, stejně jako text:

| Příkaz | Co nakreslí |
|---|---|
| `drawPixel(x, y)` | jeden bod |
| `drawLine(x1, y1, x2, y2)` | čáru z bodu do bodu |
| `drawFrame(x, y, sirka, vyska)` | obdélník – jen obrys (x, y = levý horní roh) |
| `drawBox(x, y, sirka, vyska)` | plný obdélník |
| `drawCircle(x, y, r)` | kružnici se středem (x, y) a poloměrem r |
| `drawDisc(x, y, r)` | plný kruh |
| `drawTriangle(x1, y1, x2, y2, x3, y3)` | plný trojúhelník |

**Animace** na displeji funguje jako film: každý průchod `loop()` je jeden snímek. Obraz vymažeš,
nakreslíš tvar o kousek posunutý a pošleš. Displej se obnoví asi 30× za sekundu, takže pohyb
vypadá plynule.

**Ukazatel** převádí číslo na délku: k tomu se hodí `map()` z lekce 04. `map()` ale hodnoty
neořízne – když přijde víc, než čekáš, sloupec by „vyjel“ z rámečku. Proto ještě použijeme
`constrain(x, min, max)`: vrátí `x`, ale nikdy méně než `min` a nikdy víc než `max`.

## Krok za krokem

### Krok 1 – Souřadnice a tvary
```cpp
#include <Biotelemetrie.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.drawFrame(0, 0, 128, 64);               // rámeček kolem celého displeje
  u8g2.drawLine(4, 56, 123, 56);               // vodorovná čára
  u8g2.drawCircle(24, 30, 14);                 // kružnice: střed (24, 30), poloměr 14
  u8g2.drawDisc(56, 24, 9);                    // srdce: dva plné kruhy...
  u8g2.drawDisc(72, 24, 9);
  u8g2.drawTriangle(47, 27, 81, 27, 64, 46);   // ...a trojúhelník pod nimi
  u8g2.drawBox(96, 18, 22, 30);                // plný obdélník
  u8g2.sendBuffer();
}

void loop() {
}
```
Na displeji je rámeček, čára, kružnice, srdce a obdélník. Srdce je složené ze dvou kruhů
a trojúhelníku – i složité obrázky se skládají z jednoduchých tvarů. Zkus tvary posunout, zvětšit
nebo nakreslit domeček.

### Krok 2 – Animace: odrážející se míček
Míček má polohu `x` a rychlost `rychlost` (o kolik bodů se posune za snímek). Když narazí na okraj,
rychlost otočíme na zápornou – a míček letí zpátky.
```cpp
int x = 64;          // poloha míčku (střed) ve směru x
int rychlost = 2;    // o kolik bodů se posune za jeden snímek (záporná = doleva)

void setup() {
  u8g2.begin();
}

void loop() {
  x = x + rychlost;                 // posuň míček
  if (x <= 5 || x >= 122) {         // narazil na levý nebo pravý okraj?
    rychlost = -rychlost;           // otoč směr
  }

  u8g2.clearBuffer();               // nový snímek
  u8g2.drawFrame(0, 0, 128, 64);
  u8g2.drawDisc(x, 32, 5);          // míček s poloměrem 5
  u8g2.sendBuffer();
}
```
Míček se odráží mezi stěnami. Okraje jsou 5 a 122, protože míček má poloměr 5 – jinak by do zdi
zajel. Zkus změnit rychlost na `4` nebo `1`. Tímhle způsobem se dělají všechny hry (lekce 19).

### Krok 3 – Sloupcový ukazatel napětí PPG
Teď místo míčku zobrazíme skutečný signál. Rozsvítíme červenou LED PPG (lekce 01), změříme napětí
z PPG senzoru (lekce 04) a převedeme ho na délku sloupce. Program z kroku 2 nahraď:
```cpp
void setup() {
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);    // červená LED PPG svítí do prstu (lekce 01)
  u8g2.begin();
  u8g2.enableUTF8Print();
}

void loop() {
  int mv = analogReadMilliVolts(PPG);        // signál PPG v mV (lekce 04)

  int sirka = map(mv, 0, 3000, 0, 124);      // mV -> délka sloupce v bodech
  sirka = constrain(sirka, 0, 124);          // nikdy mimo rámeček

  u8g2.clearBuffer();

  // číslo nahoře
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 10);
  u8g2.print("PPG ");
  u8g2.print(mv);
  u8g2.print(" mV");

  // sloupec: rámeček a výplň
  u8g2.drawFrame(0, 14, 128, 14);            // x, y, šířka, výška
  u8g2.drawBox(2, 16, sirka, 10);            // výplň uvnitř rámečku

  u8g2.sendBuffer();
}
```
Nahoře je napětí v milivoltech, pod ním sloupec. Rámeček je široký 128 bodů a výplň začíná o 2 body
dál, takže pro ni zbývá 124 bodů. Polož prst na PPG senzor (vpravo dole) a chvíli ho drž v klidu:
nejdřív sloupec „uletí“ na kraj, po pár sekundách se ustálí a začne poskakovat s každým úderem
srdce. Tep z toho pořádně spočítáme v lekci 15.

### Krok 4 – Stupnice a pulzující kruh
Sloupci přidáme stupnici a vedle něj kruh, který se se signálem nafukuje. Na začátek `loop()`
(pod výpočet `sirka`) přidej poloměr:
```cpp
  int polomer = map(mv, 0, 3000, 1, 14);     // mV -> poloměr kruhu
  polomer = constrain(polomer, 1, 14);
```
a před `u8g2.sendBuffer();` dokresli stupnici, kruh a nápovědu:
```cpp
  // stupnice: 5 čárek po 750 mV (0, 750, 1500, 2250, 3000 mV)
  for (int i = 0; i <= 4; i++) {
    int x = 2 + i * 31;                      // 124 bodů / 4 dílky = 31 bodů na dílek
    u8g2.drawLine(x, 29, x, 32);             // svislá čárka
  }

  // kruh: obrys stojí, plný kruh uvnitř roste se signálem
  u8g2.drawCircle(111, 48, 15);
  u8g2.drawDisc(111, 48, polomer);

  // nápověda
  u8g2.setCursor(0, 47);
  u8g2.print("Polož prst");
  u8g2.setCursor(0, 60);
  u8g2.print("na senzor");
```
Pod sloupcem je stupnice po 750 mV a vpravo dole kruh, který „dýchá“ spolu se sloupcem. Animaci
tu neřídí čas jako u míčku, ale naměřený signál. Celý program je v `L11_Displej_grafika.ino`.

## Úkoly
1. ★ Otoč obraz vzhůru nohama: v řádku s `u8g2(...)` nahraď `U8G2_R0` za `U8G2_R2`. K čemu by se to
   hodilo?
2. ★★ Míček z kroku 2 ať se odráží i od horní a dolní stěny – přidej `y` a druhou rychlost
   `rychlostY`.
3. ★★ Ručička vrcholu: pamatuj si největší hodnotu `vrchol` a nakresli na jejím místě svislou čáru
   přes sloupec. Každý snímek ji o kousek sniž (třeba o 10 mV), aby pomalu padala – jako ukazatel
   hlasitosti v rádiu.
4. ★★ Místo kruhu nakresli srdce z kroku 1, které se při velkém signálu (třeba nad 2000 mV) zvětší.
5. ★★★ Minimonitor: ulož posledních 128 hodnot do pole a nakresli je jako křivku – `drawLine` mezi
   každými dvěma sousedními body. Nová hodnota přijde vpravo, starší se posouvají doleva. Získáš
   pulzní křivku jako na monitoru u lůžka.

## AI jako pomocník
AI ti s kreslením na displej ráda pomůže – ale **programu musíš rozumět ty**. Úkoly zkus nejdřív
sám, souřadnice si klidně načrtni na papír. AI používej na vysvětlení, nápovědu a kontrolu.
A dávej pozor: zrovna u souřadnic se AI plete často, a přitom velmi sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč musím u animace v každém snímku nejdřív zavolat `clearBuffer()` a na konci `sendBuffer()`?
> Co se stane, když `clearBuffer()` vynechám?“

Vysvětlení si ověř pokusem: v programu s míčkem z kroku 2 dej řádek `u8g2.clearBuffer();` do
komentáře (`//`) a nahraj. Co zůstává na displeji za míčkem? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že displej zakládá jako SH1106 (`U8G2_SH1106_128X64_NONAME_F_HW_I2C`) – s ovladačem pro SSD1306
  je obraz posunutý nebo rozsypaný,
- že počítá s tím, že y roste **dolů**: větší hodnota má být na displeji výš, tedy mít **menší** y,
- že výsledek `map()` ořízne pomocí `constrain()` – jinak tvar „vyjede“ z rámečku nebo z displeje.

**Najdi chybu.** Tenhle kód napsala AI na zadání „svislý sloupec vpravo ať roste odspodu podle
napětí PPG – jako sloupeček na pulzním oxymetru“. Nahraje se, ale nedělá, co má. Než rozbalíš
řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  pinMode(PPG_R, OUTPUT);
  digitalWrite(PPG_R, HIGH);              // LED svítí do prstu
  u8g2.begin();
}

void loop() {
  int mv = analogReadMilliVolts(PPG);
  int vyska = map(mv, 0, 3000, 0, 64);    // mV -> výška sloupce v bodech

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 12);
  u8g2.print(mv);
  u8g2.print(" mV");
  u8g2.drawBox(100, 0, 20, vyska);        // sloupec roste odspodu nahoru
  u8g2.sendBuffer();
}
```
<details><summary>Řešení</summary>

`drawBox(x, y, sirka, vyska)` kreslí od levého **horního** rohu (x, y) směrem dolů. Sloupec proto
visí od horního okraje a s větším signálem se prodlužuje **dolů** – komentář v kódu nemluví pravdu.
Aby rostl odspodu, musí jeho horní roh ležet ve výšce `64 - vyska`:
```cpp
  vyska = constrain(vyska, 0, 64);         // pojistka: map() hodnoty neořízne
  u8g2.drawBox(100, 64 - vyska, 20, vyska);
```
Druhá drobnost je `constrain`: když napětí přeleze 3000 mV, `map()` vrátí víc než 64 a sloupec by
vyjel z displeje. AI tuhle chybu dělá často, protože v grafech z matematiky roste y nahoru. A klidně
k tomu napíše sebejistý komentář „roste odspodu“, i když kód dělá něco jiného.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (ručička vrcholu), nech si od AI napsat její verzi. V čem se
liší? Která je čitelnější? A padá ručička u AI opravdu pomalu – nebo skočí rovnou dolů?

## Co dál
← [Lekce 10 – Displej: text](../L10_Displej_text/README.md)

→ [Lekce 12 – Akcelerometr](../L12_Akcelerometr/README.md): deska pozná, jak s ní hýbeš – a ukáže to na displeji.
