# Lekce 19 – Hra: Lovec srdíček

> **Motivace:** Hry se dnes používají i v medicíně. Po mrtvici nebo úrazu pacienti cvičí na
> rehabilitaci s hrami, které se ovládají pohybem ruky nebo náklonem – cvičení je pak zábava
> a přístroj přitom měří, jak se pohyb zlepšuje. Takovým hrám se říká **serious games**.
> Dnes naprogramuješ vlastní hru, kterou ovládáš nakláněním desky.

| | |
|---|---|
| **Naučíš se** | herní smyčka se snímky (FPS) a časem `dt`, `struct` – vlastní datový typ, pole struktur, srážky (kolize), náhoda `random()` |
| **Na desce použiješ** | displej, akcelerometr MPU6050, 5 RGB LED, vibrace, bzučák, tlačítko `BTN1` |
| **Čas** | 90 minut |
| **Hotový program** | `L19_Hra.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L19_Hra*) |

## Jak to funguje
**Pravidla hry Lovec srdíček:** dole je košík, který jezdí podle náklonu desky. Shora padají
srdíčka a viry. Chycené srdíčko = bod, pípnutí, krátká vibrace a růžový záblesk LED.
Chycený vir = o život méně. Máš 3 životy. Čím víc bodů, tím rychleji a častěji věci padají.

**Herní smyčka.** Každá hra pořád dokola opakuje tři kroky:
1. **vstup** – přečti ovládání (tady náklon desky),
2. **pohyb** – posuň všechno ve hře a zjisti, co do čeho narazilo,
3. **kreslení** – nakresli nový obrázek (**snímek**).

Jeden snímek kreslíme každých 33 ms, to je asi 30 snímků za sekundu (**FPS**). Čas hlídá `millis()`,
ne `delay()` – jako v lekci 2. Odeslání obrázku na displej trvá asi 30 ms, takže víc snímků displej
stejně nezvládne.

**Čas mezi snímky `dt`.** Snímky nikdy nepřijdou přesně po 33 ms. Proto si spočítáme, kolik sekund
opravdu uplynulo (`dt`), a předmět posuneme o `rychlost × dt`. Srdíčko s rychlostí 30 px/s pak
padá stejně rychle, ať je snímků víc, nebo míň.

**`struct`** spojí několik proměnných do jednoho celku. Padající předmět má polohu, rychlost,
druh a informaci, jestli právě padá:
```cpp
struct Predmet {
  bool aktivni;
  bool virus;
  float x, y;
  float rychlost;
};
Predmet predmety[8];          // pole osmi předmětů
predmety[0].y = 16;           // k části se dostaneš přes tečku
```

**Srážka (kolize).** Předmět je chycený, když je ve výšce košíku a zároveň vodorovně nad ním.
Stačí porovnat souřadnice – dvě podmínky spojené `&&`.

**Náhoda.** `random(6, 122)` vrátí náhodné číslo 6 až 121. Tak se rozhodne, kde předmět začne padat
a jestli to bude vir. ESP32 má generátor náhodných čísel přímo v čipu, každá hra je jiná.

## Krok za krokem

### Krok 1 – Herní smyčka a košík
Nejdřív jen košík, který jezdí podle náklonu. Náklon −20° až +20° převedeme na polohu
0 až 106 px (displej má 128 px, košík 22 px):
```cpp
void loop() {
  unsigned long ted = millis();
  if (ted - posledniSnimek < SNIMEK_MS) return;   // ještě není čas na snímek
  posledniSnimek = ted;

  posunKosik();          // vstup
  u8g2.clearBuffer();    // kreslení
  kresliKosik();
  u8g2.sendBuffer();
}

void posunKosik() {
  // ... přečti MPU, osyDesky() a naklonX() jako v lekci 12 ...
  naklon = constrain(naklon, -MAX_NAKLON, MAX_NAKLON);
  float cil = (naklon + MAX_NAKLON) / (2 * MAX_NAKLON) * (128 - KOSIK_SIRKA);
  kosikX += (cil - kosikX) * 0.4;    // jen kus cesty k cíli = plynulý pohyb
}
```
Nakloň desku doprava (pravý okraj níž) – košík odjede doprava. Řádek s `0.4` je vyhlazení:
košík se k cíli přiblíží jen o 40 % vzdálenosti, takže necuká.

### Krok 2 – Jedno padající srdíčko
Přidej strukturu `Predmet`, jedno srdíčko a funkci, která ho nakreslí ze dvou koleček a trojúhelníku:
```cpp
void kresliSrdce(int x, int y) {
  u8g2.drawDisc(x - 2, y - 1, 2);
  u8g2.drawDisc(x + 2, y - 1, 2);
  u8g2.drawTriangle(x - 4, y, x + 5, y, x, y + 5);
}
```
V každém snímku ho posuň dolů: `p.y += p.rychlost * dt;`. Čas `dt` spočítáš na začátku snímku:
```cpp
float dt = (ted - posledniSnimek) / 1000.0;   // ms -> s
```
Až srdíčko propadne pod displej (`y > 70`), vrať ho nahoru na náhodné místo `random(6, 122)`.

### Krok 3 – Víc předmětů v poli
Jedno srdíčko je nuda. Uděláme pole `predmety[MAX_PREDMETU]`. Funkce `pridejPredmet()` najde
v poli volné místo (`aktivni == false`) a pustí z něj nový předmět:
```cpp
for (int i = 0; i < MAX_PREDMETU; i++) {
  if (!predmety[i].aktivni) {
    predmety[i].aktivni = true;
    predmety[i].x = random(6, 122);
    predmety[i].y = 16;
    predmety[i].rychlost = 18 + skore * 1.2 + random(0, 12);
    return;                    // jeden stačí
  }
}
```
Nový předmět přidáváme v čase `dalsiPredmet`. V kreslení projdi celé pole a nakresli jen
aktivní předměty.

### Krok 4 – Chytání a efekty
V `posunPredmety()` zkontroluj u každého předmětu srážku s košíkem:
```cpp
bool vyskaKosiku = p.y + 4 >= KOSIK_Y && p.y <= KOSIK_Y + 4;
bool nadKosikem = p.x >= kosikX - 3 && p.x <= kosikX + KOSIK_SIRKA + 3;
if (vyskaKosiku && nadKosikem) chytil(p);
```
Zápis `Predmet &p` znamená, že funkce pracuje přímo s předmětem v poli, ne s jeho kopií.
Když `chytil()` nastaví `p.aktivni = false`, předmět opravdu zmizí.

Vibrace a záblesk LED nesmí hru zastavit, proto žádný `delay()`. Zapneme je a zapamatujeme si,
kdy mají skončit. Funkce `obsluzEfekty()` je na začátku každého `loop()` vypne:
```cpp
void zavibruj(int ms) {
  digitalWrite(Vibrator, HIGH);
  konecVibrace = millis() + ms;
}
// v obsluzEfekty():
if (millis() >= konecVibrace) digitalWrite(Vibrator, LOW);
```

### Krok 5 – Viry, životy a zrychlování
Čtvrtina předmětů jsou viry: `predmety[i].virus = random(100) < 25;`. Vir se kreslí jako kolečko
s osmi výběžky, které se pomalu otáčejí. Chycený vir ubere život, zapípá hlubokým tónem,
zavibruje déle a LED bliknou červeně. Obtížnost roste se skóre dvěma způsoby:
- rychlost pádu `18 + skore * 1.2` px/s,
- pauza mezi předměty `max(350, 1000 - skore * 15)` ms (nikdy kratší než 350 ms).

### Krok 6 – Úvod, konec hry a rekord
Proměnná `hraBezi` říká, jestli se hraje. Když ne, kreslí se úvodní obrazovka (nebo skóre
po konci hry) a nápis „BTN1 = start“ bliká. Stisk BTN1 zavolá `novaHra()`, která vynuluje skóre,
životy a pole předmětů. Po konci hry čekáme 1 s, aby tě stisk z hraní omylem nevrátil do další hry.
Text na střed displeje spočítá funkce `naStred()`: (128 − šířka textu) / 2.
Celá hra je v `L19_Hra.ino`. Zahraj si a zkus pokořit rekord!

## Úkoly
1. ★ Uprav nastavení na začátku programu: širší košík, 5 životů, víc virů. Jak se změní hra?
2. ★ Při každých 10 bodech ať zahraje krátká melodie a LED se rozsvítí duhou (lekce 5 a 7).
3. ★★ Srdíčko, které propadne mimo košík, ať taky ubere život. Hra bude těžší.
4. ★★ Přidej třetí druh předmětu: **lékárničku** (křížek ve čtverečku), která přidá život
   (nejvýš 3). Místo `bool virus` použij číslo `druh` (0 = srdce, 1 = vir, 2 = lékárnička).
5. ★★★ Ulož rekord natrvalo, aby přežil vypnutí desky. Použij knihovnu `Preferences`
   (`#include <Preferences.h>`, `putInt("rekord", rekord)` a `getInt("rekord", 0)`).

## AI jako pomocník
Hra je už velký program a AI ti s ním umí pomoct: vysvětlí `struct` nebo `&`, poradí, jak kód
rozdělit do funkcí, a pomůže hledat chybu, když se hra chová divně. Nech si ale hlavně radit –
**každý řádek, který nahraješ, musíš umět vysvětlit**. Úkoly zkus nejdřív sám a co AI navrhne,
ověř hraním. AI se plete sebejistě, i když „jen uklízí“ kód.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč se v herní smyčce posouvá předmět o `rychlost * dt`, a ne o pevný počet bodů za snímek?
> Co by se stalo, kdyby se hra kreslila jen 12× za sekundu?“

Vysvětlení si ověř pokusem: změň v hotové hře `SNIMEK_MS` z 33 na 80 (asi 12 snímků za sekundu).
Hra víc cuká – padají ale srdíčka pořád stejně rychle? Změř, za kolik sekund srdíčko proletí
displejem, před změnou a po ní. Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že ve hře není `delay()` – ani na vibraci, pípnutí nebo záblesk LED; efekty vypíná `millis()`,
- že cykly přes pole jdou `i < MAX_PREDMETU`, ne `<=` – prvek s indexem `MAX_PREDMETU` v poli není,
- že funkce, které mají změnit předmět v poli, dostávají odkaz (`Predmet &p`), ne kopii,
- že srážka porovnává správné body: `kosikX` je **levý okraj** košíku, `p.x` **střed** předmětu
  a y roste dolů.

**Najdi chybu.** Tuhle funkci `posunPredmety()` napsala AI, když jsi ji požádal, ať hru „trochu
uklidí“. Zbytek programu je stejný jako v `L19_Hra.ino`. Nahraje se, ale hrát se nedá. Než
rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
void posunPredmety(float dt) {
  for (int i = 0; i <= MAX_PREDMETU; i++) {
    Predmet p = predmety[i];
    if (!p.aktivni) continue;
    p.y += p.rychlost * dt;                           // dráha = rychlost × čas
    bool vyskaKosiku = p.y + 4 >= KOSIK_Y && p.y <= KOSIK_Y + 4;
    bool nadKosikem = p.x >= kosikX - 3 && p.x <= kosikX + KOSIK_SIRKA + 3;
    if (vyskaKosiku && nadKosikem) chytil(p);
    else if (p.y > 70) p.aktivni = false;             // propadlo pod displej
    if (!hraBezi) return;                             // poslední život je pryč
  }
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. `Predmet p = predmety[i];` vyrobí **kopii** předmětu. Posun `p.y += …` i `p.aktivni = false`
   se zapíšou jen do kopie, která na konci průchodu cyklem zanikne. Předměty v poli se vůbec
   nehýbou – visí nahoře a nedá se nic chytit. Správně je odkaz: `Predmet &p = predmety[i];`
   (to `&` z kroku 4).
2. `i <= MAX_PREDMETU` projde i `predmety[8]`, který neexistuje – pole má prvky 0 až 7. S kopií
   se z té paměti „jen“ čte, ale po opravě první chyby by funkce zapisovala do cizí paměti a hra
   by se chovala náhodně. Správně: `i < MAX_PREDMETU`.

AI chybu dělá, protože v Pythonu nebo JavaScriptu `p = predmety[i]` opravdu pracuje s původním
objektem – v C++ je to kopie. A „úklid“ od AI vždycky vyzkoušej, i když kód vypadá skoro stejně.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (srdíčko mimo košík ubere život), nech si od AI napsat její
verzi. Co je jinak? Která je čitelnější? A ubere AI život jen za propadlé srdíčko – nebo omylem
i za vir, kterému ses šikovně vyhnul?

## Co dál
← [Lekce 18 – Živá data v prohlížeči](../L18_Web_graf/README.md)

→ [Lekce 20 – Menu a vlastní demo](../L20_Menu/README.md): spojíš hry a aplikace z kurzu do
jednoho programu s menu – do svého vlastního dema.
