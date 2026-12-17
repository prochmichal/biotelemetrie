# Lekce 20 – Menu a vlastní demo

> **Motivace:** Monitor životních funkcí, EKG přístroj i infuzní pumpa mají menu: tlačítky vybereš
> režim, potvrdíš a vrátíš se zpět. Programátoři zdravotnických přístrojů takové menu píšou jako
> **stavový automat**. Přístroj je pak vždy v jednom přesně známém stavu a dá se dobře otestovat,
> že z každého stavu vede jen povolená cesta. Dnes takový automat postavíš a poskládáš do něj
> aplikace z kurzu. Vznikne tvoje vlastní demo desky.

| | |
|---|---|
| **Naučíš se** | stavový automat (`enum` + `switch`), menu na displeji, krátký a dlouhý stisk tlačítka, úklid při přepnutí aplikace, jak přidat vlastní aplikaci |
| **Na desce použiješ** | všechno: displej, `BTN1`, `BTN2`, `BOOT`, dotykovou plošku `FinTouch`, PPG senzor, MPU6050, 5 RGB LED, bzučák, vibrace |
| **Čas** | 90 minut |
| **Hotový program** | `L20_Menu.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L20_Menu*) |

## Jak to funguje
**Stavový automat.** Program je vždy v jednom **stavu**: v menu, nebo v jedné z aplikací.
Stavy pojmenujeme pomocí `enum` (výčet). Uvnitř jsou to obyčejná čísla 0, 1, 2…, ale v kódu
čteš jména:
```cpp
enum Stav { MENU, TEP, VODOVAHA, SVETLA, REAKCE };
Stav stav = MENU;
```
V `loop()` pak `switch` spustí jen funkci aktuálního stavu. Přechod do jiného stavu = změna
proměnné `stav` (to dělá funkce `prepni()`):
```
         dotyk / BOOT                    BTN1 podržet
  MENU ───────────────►  aplikace  ──────────────────►  MENU
```

**Aplikace nesmí blokovat.** Každá aplikace je funkce, kterou `loop()` volá pořád dokola.
Udělá jeden malý krok (přečte senzor, nakreslí snímek) a hned skončí. Kdyby v ní byl `delay()`
nebo nekonečná smyčka, nefungovala by tlačítka a nešlo by se vrátit do menu. Kreslí se jen
25× za sekundu – to hlídá pomocná funkce `novySnimek()`.

**Tlačítka jako události.** Funkce `aktualizuj()` z tlačítka vyrobí tři události:

| Událost | Kdy nastane |
|---|---|
| `stisk` | tlačítko se právě stisklo |
| `kratky` | tlačítko se pustilo dřív než za 0,7 s |
| `dlouhy` | tlačítko je drženo 0,7 s |

Krátký stisk se pozná až při puštění – ve chvíli stisku ještě nevíme, jestli bude dlouhý.
Všechna tři tlačítka obslouží jedna funkce, protože jejich údaje jsou ve struktuře `Tlacitko`
(jako `struct Predmet` v lekci 19) a funkce dostane odkaz `Tlacitko &t`.

**Ovládání:**

| Kde | `BTN2` | `BTN1` krátce | `BTN1` podržet | dotyk plošky / `BOOT` |
|---|---|---|---|---|
| menu | dolů | nahoru | – | spustit aplikaci |
| aplikace | akce aplikace | – | zpět do menu | akce aplikace (Reakce) |

`BOOT` mačkej jen krátce – podržení na 10 s vrátí desku do dema.

**Úklid.** Každá aplikace začíná „na čisto“: `prepni()` zhasne LED, vypne vibrace a PPG senzor
rozsvítí jen v aplikaci Tep. Jinak by třeba duha ze Světel svítila i v menu.

**Aplikace v menu:**

| Aplikace | Z lekce | Co dělá |
|---|---|---|
| Tep | 15 | tep velkým písmem, graf pulzní vlny, LED pulzují s tepem |
| Vodováha | 13 | kulička se kutálí na nižší stranu; když je deska rovně, pípne a zavibruje |
| Světla | 7 | duha, policie a dýchání (6 dechů za minutu); `BTN2` přepíná efekt |
| Reakce | nová | až LED zezelenají, dotkni se plošky – deska změří tvou reakční dobu |

## Krok za krokem

### Krok 1 – Stavy a switch
Začni kostrou se dvěma stavy. V menu dotyk plošky (nebo `BOOT`) spustí Tep, podržený BTN1
tě vrátí zpátky:
```cpp
enum Stav { MENU, TEP };
Stav stav = MENU;

void prepni(Stav novy) {
  stav = novy;
  pixels.clear();          // úklid po předchozí aplikaci
  pixels.show();
}

void loop() {
  // ... přečti tlačítka a dotyk ...
  if (stav != MENU && btn1.dlouhy) prepni(MENU);

  switch (stav) {
    case MENU: menu(vyber); break;
    case TEP:  appTep();    break;
  }
}
```
`break` ukončí `switch` – bez něj by program pokračoval do dalšího `case`.

### Krok 2 – Krátký a dlouhý stisk
Přidej strukturu `Tlacitko` a funkci `aktualizuj()` z hotového programu. Na začátku `loop()`
ji zavolej pro všechna tlačítka a pak už jen čti události:
```cpp
aktualizuj(btn1); aktualizuj(btn2); aktualizuj(boot);
aktualizujDotyk();
bool vyber = boot.stisk || dotykStisk;    // "OK" = dotyk plošky nebo BOOT
```
Nejdůležitější je řádek, který hlídá čas držení:
```cpp
t.dlouhy = t.drzeno && !t.dlouheHotovo && ted - t.zmena >= 700;
```
`dlouheHotovo` zajistí, že se dlouhý stisk ohlásí jen jednou. Dotyková ploška funguje jako
v lekci 9: klidová hodnota se změří při startu (na plošku nesahej) a práh má hysterezi.

### Krok 3 – Menu na displeji
Názvy aplikací jsou v poli a jejich počet si program spočítá sám:
```cpp
const char *NAZVY[] = { "Tep", "Vodováha", "Světla", "Reakce" };
const int POCET_APLIKACI = sizeof(NAZVY) / sizeof(NAZVY[0]);
```
`sizeof(NAZVY)` je velikost celého pole v bajtech, `sizeof(NAZVY[0])` velikost jedné položky.
Pohyb v menu používá zbytek po dělení `%`, takže za poslední položkou je zase první:
```cpp
if (btn2.stisk) vybrano = (vybrano + 1) % POCET_APLIKACI;                    // dolů
if (btn1.kratky) vybrano = (vybrano + POCET_APLIKACI - 1) % POCET_APLIKACI;  // nahoru
```
Označená položka je světlý obdélník a v něm „černý“ text: `u8g2.setDrawColor(0)` kreslí zhasnutými
body. Výběr spustí aplikaci `prepni((Stav)(vybrano + 1))` – `+1` proto, že v `enum` je
na prvním místě `MENU`, a `(Stav)` převede číslo na stav.

### Krok 4 – Aplikace z kurzu
Vlož funkce `appTep()`, `appVodovaha()` a `appSvetla()`. Jsou to zkrácené programy z lekcí 15,
13 a 7, jen s jedním rozdílem: místo `loop()` je to funkce, která začíná takhle:
```cpp
void appVodovaha() {
  if (!novySnimek()) return;     // ještě není čas na další snímek
  // ... změř, nakresli, rozsviť LED ...
}
```
Přidej je do `enum`, do pole `NAZVY` a do `switch`. V Tepu si všimni, že LED svítí červeně podle
pulzní vlny: s každým úderem srdce se rozzáří.

### Krok 5 – Reakce: automat v automatu
Hra Reakce má vlastní malý stavový automat se třemi fázemi:
```cpp
enum Faze { CEKEJ, TED, VYSLEDEK };
```
- `CEKEJ` – náhodně 2 až 5 s čeká. Když se dotkneš dřív, je to „Moc brzy!“.
- `TED` – LED zezelenají a pípne to. Deska měří čas do tvého dotyku (nebo stisku BTN2).
- `VYSLEDEK` – ukáže čas v ms a tvůj nejlepší čas. Další dotyk = nový pokus.

Displej se tu kreslí jen při změně fáze. Odeslání obrázku trvá asi 30 ms a kdyby se kreslilo
pořád, měření reakční doby by bylo o tolik nepřesnější. Běžná reakční doba je 200–300 ms.

### Krok 6 – Přidej vlastní aplikaci
Nová aplikace se do menu přidá ve **čtyřech krocích**. Příklad: baterka (všechny LED bíle).
1. Přidej stav na konec `enum`:
   ```cpp
   enum Stav { MENU, TEP, VODOVAHA, SVETLA, REAKCE, BATERKA };
   ```
2. Přidej název na konec pole – **ve stejném pořadí** jako v `enum`:
   ```cpp
   const char *NAZVY[] = { "Tep", "Vodováha", "Světla", "Reakce", "Baterka" };
   ```
3. Napiš funkci aplikace (bez `delay()`):
   ```cpp
   void appBaterka() {
     if (!novySnimek()) return;
     pixels.fill(pixels.Color(255, 255, 255));
     pixels.show();
     u8g2.clearBuffer();
     nadpis("Baterka");
     naStred("Svítím!", 40);
     u8g2.sendBuffer();
   }
   ```
4. Přidej řádek do `switch` v `loop()`:
   ```cpp
   case BATERKA:  appBaterka();  break;
   ```
Hotovo – položka se v menu objeví sama, počet se spočítá sám a když je položek víc než čtyři,
seznam se při pohybu posouvá. Úklid při odchodu (zhasnutí LED) zařídí `prepni()`.

## Úkoly
1. ★ Přidej aplikaci Baterka podle kroku 6. Zkus, jak se menu s pěti položkami posouvá.
2. ★ Změň barvu LED v menu a tón kliknutí. Přidej do menu položku s tvým jménem a třídou.
3. ★★ Aplikace „Teploměr“: MPU6050 měří i teplotu (`temp.temperature` z `mpu.getEvent`).
   Ukaž ji velkým písmem s jedním desetinným místem.
4. ★★ Přidej do Reakce průměr z posledních pěti pokusů (pole a cyklus `for`).
5. ★★★ Přidej do menu hru Lovec srdíček z lekce 19. Obsah jejího `loop()` přesuň do funkce
   `appHra()`, start hry dej na dotyk plošky a BTN1 nech pro návrat do menu.

## AI jako pomocník
Tvoje demo je největší program kurzu – a právě tady se AI hodí nejvíc: zkontroluje strukturu,
vysvětlí cizí kód a pomůže najít chybu. Demo je ale **tvoje**: každý řádek musíš umět vysvětlit,
i ten, se kterým ti pomohla AI. Novou aplikaci zkus nejdřív napsat sám podle kroku 6 a AI ber jako
recenzenta, ne jako autora. Plete se – a v dlouhém programu se její chyba hledá o to hůř.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč se krátký stisk tlačítka pozná až ve chvíli, kdy tlačítko pustím? A k čemu je ve funkci
> `aktualizuj()` proměnná `dlouheHotovo`?“

Vysvětlení si ověř pokusem: v menu podrž BTN1 asi 2 sekundy a pak ho pusť – posune se výběr?
A když jen ťukneš? Pak spusť aplikaci a podrž BTN1: vrátíš se do menu po 0,7 s, nebo až když
tlačítko pustíš? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že každý `case` ve `switch` končí `break` – jinak program „propadne“ do další aplikace,
- že nová aplikace je v `enum` i v `NAZVY` na **stejném místě** a má svůj řádek ve `switch`,
- že aplikace neblokuje (žádný `delay()` ani čekací `while`) a že po odchodu z ní nic nezůstane
  zapnuté – co aplikace zapne (LED, vibrace, tón, světlo PPG), musí `prepni()` uklidit,
- že na tlačítka reaguje událostmi (`btn2.stisk`, `btn1.kratky`), ne `digitalRead(…) == LOW` –
  to platí v každém průchodu `loop()`, dokud tlačítko držíš.

**Najdi chybu.** Na zadání „přidej aplikaci Stopky: BTN2 je spustí a zastaví, dotyk plošky je
vynuluje“ AI upravila tvoje demo. Tady jsou jen změněné a nové řádky – zbytek je stejný jako
v `L20_Menu.ino`. Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co bys
změnil.
```cpp
enum Stav { MENU, STOPKY, TEP, VODOVAHA, SVETLA, REAKCE };
const char *NAZVY[] = { "Tep", "Vodováha", "Světla", "Reakce", "Stopky" };

bool stopkyBezi = false;
unsigned long stopkyStart = 0, stopkyCas = 0;   // stopkyCas = naměřený čas [ms]

void appStopky() {
  if (digitalRead(BTN2) == LOW) {               // BTN2 = start / stop
    stopkyBezi = !stopkyBezi;
    if (stopkyBezi) stopkyStart = millis() - stopkyCas;
  }
  if (dotykStisk) {                             // dotyk plošky = vynulovat
    stopkyCas = 0;
    stopkyStart = millis();
  }
  if (stopkyBezi) stopkyCas = millis() - stopkyStart;

  if (!novySnimek()) return;
  u8g2.clearBuffer();
  nadpis("Stopky");
  u8g2.setFont(u8g2_font_helvB14_te);
  String text = String(stopkyCas / 1000.0, 2) + " s";
  naStred(text.c_str(), 40);
  u8g2.sendBuffer();
}

// ve switch v loop():
    case STOPKY:   appStopky();                     break;
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. `STOPKY` je v `enum` na druhém místě, ale v `NAZVY` na posledním. Menu spouští
   `(Stav)(vybrano + 1)`, takže položka „Tep“ spustí Stopky, „Vodováha“ Tep… a „Stopky“ Reakci.
   Nový stav patří na **konec** `enum`, ve stejném pořadí jako v `NAZVY`:
   `enum Stav { MENU, TEP, VODOVAHA, SVETLA, REAKCE, STOPKY };`
2. `digitalRead(BTN2) == LOW` platí v **každém** průchodu `loop()`, dokud tlačítko držíš – a za
   jeden stisk jich proběhne hodně. Stopky se tak náhodně spustí, nebo zase zastaví. Použij
   událost, kterou demo už má: `if (btn2.stisk)`.

AI chybu dělá, protože program vidí po kouscích: Stopky „logicky“ dá na začátek a neohlídá, že
pořadí musí sedět s jiným řádkem o kus dál. Proto je postup o čtyřech krocích z kroku 6 tak důležitý.
</details>

**Recenze.** Až budeš mít své demo hotové, vlož ho do AI (spolu s popisem desky) a požádej
o recenzi: co je nepřehledné, kde může být chyba, co by šlo napsat jednodušeji. U každého návrhu
se pak rozhodni sám: Má AI pravdu? Ověř to na desce. Návrh, kterému nerozumíš, do programu nedávej.

## Co dál
← [Lekce 19 – Hra: Lovec srdíček](../L19_Hra/README.md)

**Gratulujeme, máš za sebou celý kurz!** Na začátku svítila jedna LED, teď máš vlastní demo
s menu, které měří tep a náklon, ovládá světla, vibruje a pípá. A umíš desku dostat i na web. To je přesně
způsob, jakým vznikají skutečné přístroje: z malých, odzkoušených kousků.

- Vrať se na [přehled kurzu](../README.md) a zopakuj si, co tě bavilo nejvíc.
- Podívej se na **oficiální demo** desky: podrž **BOOT 10 sekund** a deska si ho sama stáhne.
  Jeho kód najdeš na GitHubu ve složce
  [Biotelemetrie_FW](https://github.com/prochmichal/biotelemetrie/tree/main/Biotelemetrie_FW)
  – funguje na stejném principu (menu, aplikace, krátký a dlouhý stisk), jen má mnohem víc
  aplikací a her.
- Vymysli vlastní aplikaci, třeba pro sport nebo zdraví, a přidej ji do svého dema.
