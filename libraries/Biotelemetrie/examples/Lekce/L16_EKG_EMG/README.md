# Lekce 16 – EKG a EMG

> **Motivace:** Elektrokardiograf (EKG) je jeden z nejdůležitějších přístrojů v medicíně – z několika
> milivoltů na kůži pozná lékař infarkt nebo poruchu rytmu. Elektromyografie (EMG) zase měří
> elektřinu svalů: podle ní se ovládají moderní **bionické protézy ruky** – pacient stáhne sval
> v pahýlu a protéza sevře prsty. Na desce je zesilovač, který umí obojí. Dnes uvidíš svůj srdeční
> rytmus a rozsvítíš LED silou vlastního svalu.

| | |
|---|---|
| **Naučíš se** | co jsou EKG a EMG, propojky SV2/SV9/SV10, vzorkování 500 Hz, filtr 50 Hz, exponenciální průměr, obálku EMG, práh s hysterezí, hardwarový komparátor (`dacWrite`, `BioINT`) |
| **Na desce použiješ** | zesilovač EKG/EMG (`BioAmp`), elektrody v konektoru X1, propojky SV2, SV9 a SV10, komparátor (`BioTHRS`, `BioINT`, červená LED D5), 5 RGB LED, bzučák, tlačítka `BTN1` a `BTN2` |
| **Čas** | 90 minut |
| **Hotový program** | `L16_EKG_EMG.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L16_EKG_EMG*) |

> **BEZPEČNOST – přečti si, než si nalepíš elektrody**
> - S elektrodami na těle napájej desku **jen z baterie**: z **notebooku odpojeného od nabíječky**
>   nebo z **powerbanky**. Nikdy ze stolního počítače ani z notebooku v nabíječce – elektrody jsou
>   vodivě spojené s tvým tělem a při poruše zdroje by tě mohla zasáhnout elektřina ze zásuvky.
> - Během měření od notebooku odpoj i další kabely vedoucí do sítě (monitor, síťový kabel).
> - Elektrody lep jen na zdravou, neporaněnou kůži. Když kůže pálí nebo svědí, měření ukonči.
> - Deska je učební pomůcka, ne zdravotnický prostředek. Z naměřených křivek nic nediagnostikuj.

## Jak to funguje
**EKG.** Před každým stahem srdce se srdečním svalem šíří elektrický impulz. Na kůži z něj zbude
asi 1 mV. Na křivce EKG uvidíš malou vlnu **P** (síně), vysoký ostrý hrot **QRS** (komory, nejvyšší
je kmit **R**) a širší vlnu **T** (komory se zotavují). Jeden hrot R = jeden úder srdce.

**EMG.** Když stáhneš sval, „vystřelí“ tisíce svalových vláken. Na kůži to vypadá jako rychlé
nepravidelné kmity (asi 20–500 Hz). Čím silnější stah, tím víc vláken a tím větší kmity.

**Zesilovač** na desce zesílí rozdíl napětí mezi elektrodami **R** a **L** asi 2700×. Třetí
elektroda **F** je referenční. Deska má jen 0 V a 3,3 V, proto se signál „houpe“ kolem **1,65 V**
a může jít nahoru i dolů. EKG je pomalé, EMG rychlé – proto mají každé jiné filtry a mezi režimy
se přepíná **propojkami SV2**.

**Rušení 50 Hz.** Tvoje tělo funguje jako anténa a chytá napětí z elektrických rozvodů v místnosti.
V signálu je pak vlnka s frekvencí sítě 50 Hz (perioda 20 ms). Trik z lekce 14: průměr přes **přesně
jednu periodu** – při 500 vzorcích za sekundu je to 10 vzorků – vlnku vynuluje, protože se v něm
sečte stejně kladných i záporných půlvln.

**Exponenciální průměr** je filtr bez pole:
```cpp
prumer = prumer + (novyVzorek - prumer) * k;
```
Každý nový vzorek posune průměr jen o kousek (`k`) směrem k sobě. Malé `k` = pomalý, hladký průměr.
Při 500 vzorcích za sekundu sleduje `k = 0.002` změny asi za 1 s a `k = 0.02` asi za 0,1 s.

**Obálka EMG.** Kmity EMG jdou nahoru i dolů, takže jejich obyčejný průměr je skoro nula. Proto:
1. od signálu odečteme klidovou hodnotu (pomalý průměr, `zaklad`),
2. vezmeme absolutní hodnotu – záporné kmity překlopíme nahoru (**usměrnění**),
3. výsledek vyhladíme rychlejším průměrem.

Vznikne plynulá křivka – **obálka** – která roste se silou stahu. Přesně tak pracují protézy.

**Komparátor** je obvod na desce, který porovnává signál s **prahem**. Práh nastaví program
převodníkem DAC: `dacWrite(BioTHRS, 0–255)` dá na pin napětí 0–3,3 V (1 krok ≈ 12,9 mV). Když je signál
nad prahem, je `digitalRead(BioINT) == LOW` a svítí **červená LED D5**. Komparátor reaguje během
mikrosekund a funguje sám, bez programu.

## Krok za krokem

### Krok 1 – Zapojení a první záznam EMG
1. Nastav propojky (viz [propojky v dokumentaci desky](../../../../../docs/README.md#propojky-jumpery)):
   - **SV2 = EMG**: tři propojky na piny **1–2, 3–4 a 5–6** (vždy přendej všechny tři),
   - **SV9 na 2–3**: do ESP32 jde surový signál,
   - **SV10 na 2–3**: komparátor sleduje EKG/EMG (ne PPG).
2. Kůži otři (voda, mýdlo nebo alkohol). Kabel elektrod zapoj do jacku **X1**. Elektrody **R** a **L**
   nalep na vnitřní stranu předloktí, asi 5 cm pod loket, 2–3 cm od sebe po délce svalu. Elektrodu
   **F** nalep na kost u lokte (místo bez svalu).
3. Notebook odpoj od nabíječky a teprve pak připoj desku.

```cpp
#include <Biotelemetrie.h>

const unsigned long PERIODA_US = 2000;   // 2 ms -> 500 vzorků za sekundu
const int KAZDY = 10;                    // do plotteru každý 10. vzorek (50 bodů/s)
unsigned long posledniVzorek = 0;
int pocitadlo = 0;

void setup() {
  Serial.begin(115200);
  posledniVzorek = micros();
}

void loop() {
  if (micros() - posledniVzorek >= PERIODA_US) {
    posledniVzorek += PERIODA_US;
    int mv = analogReadMilliVolts(BioAmp);   // signál EKG/EMG [mV]

    pocitadlo++;
    if (pocitadlo >= KAZDY) {
      pocitadlo = 0;
      Serial.print("EMG:");
      Serial.println(mv);
    }
  }
}
```
Otevři Sériový plotter. Uvolněná ruka: signál kolem 1650 mV s malým šumem. Zatni pěst: signál
divoce kmitá nahoru a dolů. Plotter ukazuje 50 bodů, tedy poslední 1 sekundu.

### Krok 2 – Obálka: síla stahu
```cpp
float zaklad = 1650;                     // klidová hodnota [mV]
float sila = 0;                          // obálka = síla stahu [mV]
...
    zaklad = zaklad + (mv - zaklad) * 0.002;           // pomalý průměr (asi 1 s)
    sila = sila + (abs(mv - zaklad) - sila) * 0.02;    // usměrni a vyhlaď (asi 0,1 s)
...
      Serial.print("EMG:");
      Serial.print(mv);
      Serial.print(",sila:");
      Serial.println((int)sila);         // (int) = jen celé číslo
```
Výpočty dej hned za `analogReadMilliVolts` – musí proběhnout s **každým** vzorkem, ne jen s každým
desátým. V klidu je `sila` nízko, při stahu vyskočí – a čím silněji zatneš, tím výš. Zapamatuj si
hodnotu v klidu a při středně silném stahu. Práh zvol mezi nimi.

### Krok 3 – Sval ovládá LED a zvuk
```cpp
const int PRAH_SILY = 150;               // [mV] od této síly je sval "stažený"
const int PLNA_SILA = 600;               // [mV] síla pro všech 5 LED
bool stah = false;
...
void svalLedZvuk() {
  if (!stah && sila > PRAH_SILY) {       // stah začal -> pípni
    stah = true;
    tone(PiezoBuzz, 880, 60);
  } else if (stah && sila < PRAH_SILY * 0.7) {
    stah = false;                        // hystereze: konec až pod 70 % prahu
  }

  int pocet = constrain(map(sila, 0, PLNA_SILA, 0, 5), 0, 5);
  pixels.clear();
  for (int i = 0; i < pocet; i++) {
    if (stah) {
      pixels.setPixelColor(i, pixels.Color(255, 0, 0));
    } else {
      pixels.setPixelColor(i, pixels.Color(0, 255, 0));
    }
  }
  pixels.show();
}
```
Funkci volej jen každých 20 ms (tam, kde se posílá do plotteru) – LED a zvuk rychleji měnit nemusíš
a vzorkování tím nezdržíš. Přidej knihovnu NeoPixel jako v lekci 6. Teď jemně zatni pěst: rozsvítí se
zelený sloupec. Zatni silně: sloupec zčervená a deska pípne. Uprav `PRAH_SILY` a `PLNA_SILA` podle
svých čísel z kroku 2.

### Krok 4 – EKG a filtr 50 Hz
1. Odpoj desku. Přendej **všechny tři propojky SV2 na EKG**: piny **7–8, 9–10 a 11–12**.
2. Elektrodu **R** nalep na vnitřní stranu **pravého** zápěstí, **L** na **levé** zápěstí a **F** na
   kost u lokte. Seď v klidu a ruce polož na stůl – napjaté svaly by do EKG přidaly EMG.

Přidej filtr 50 Hz – klouzavý průměr z 10 vzorků (lekce 14):
```cpp
const int N = 10;                        // 10 vzorků = 20 ms = 1 perioda sítě
int historie[N];
...
    for (int i = 0; i < N - 1; i++) {
      historie[i] = historie[i + 1];
    }
    historie[N - 1] = mv;
    long soucet = 0;
    for (int i = 0; i < N; i++) {
      soucet += historie[i];
    }
    int cisty = soucet / N;              // signál bez rušení 50 Hz
```
Do plotteru posílej `signal:` s hodnotou `cisty`. Po přilepení elektrod se signál několik sekund
ustaluje. Pak uvidíš opakující se hroty R, před nimi vlnku P a za nimi vlnu T. Míří-li hroty dolů,
prohoď elektrody R a L. Do plotteru se vejde 1 s – nastav `KAZDY = 20` a uvidíš 2 sekundy.

Pro EMG by tenhle filtr spolkl i kus svalového signálu (ten má frekvence i nad 50 Hz). Proto
obálku `sila` počítáme ze **surového** `mv`. V režimu EKG obálka poskočí s každým hrotem R –
LED tepou se srdcem, a když nastavíš `PRAH_SILY` těsně pod vrcholy, deska pípá jako monitor u lůžka.

### Krok 5 – Hardwarový komparátor
Práh komparátoru nastavíš tlačítky: `BTN1` ho zvedne, `BTN2` sníží (reagujeme jen na nový stisk,
jako v lekci 3).
```cpp
const int KROK_DAC = 4;                  // krok prahu: 4 × 12,9 mV ≈ 52 mV
int prahDac = 150;                       // 0–255, 150 ≈ 1,94 V
bool btn1Minule = false;                 // bylo BTN1 stisknuté minule?
...
  pinMode(BioINT, INPUT);                // v setup()
  dacWrite(BioTHRS, prahDac);
...
void nastavPrah() {
  bool btn1 = digitalRead(BTN1) == LOW;
  if (btn1 && !btn1Minule) {
    prahDac = constrain(prahDac + KROK_DAC, 0, 255);
    dacWrite(BioTHRS, prahDac);
  }
  btn1Minule = btn1;
  // ... BTN2 stejně, jen s minusem
}
```
Výstup komparátoru čteme s **každým** vzorkem, aby nám neutekl ani krátký impulz:
`if (digitalRead(BioINT) == LOW) nadPrahem = true;`. Do plotteru pak posíláme `prahDAC` (práh v mV,
`prahDac * 3300 / 255`) a `komparator` (0, nebo 500 = nad prahem).

V režimu EKG nastav tlačítky práh tak, aby čára `prahDAC` ležela pod vrcholy R, ale nad vlnou T.
Červená LED D5 pak bliká s každým úderem srdce – sama od sebe, komparátor na to program nepotřebuje.
Celý program je v `L16_EKG_EMG.ino`.

## Úkoly
1. ★ Najdi svoje `PRAH_SILY` a `PLNA_SILA` tak, aby při nejsilnějším stahu svítilo všech 5 LED
   a slabý stah nepípal.
2. ★★ **Barva podle síly:** místo zelené a červené obarvi LED podle síly od zelené po červenou
   pomocí `pixels.ColorHSV()` (lekce 7).
3. ★★ **Svalový vypínač:** každý nový stah (chvíle, kdy `stah` přejde na `true`) ať přepne vibrace
   zapnuto/vypnuto. Tak se dá ovládat protéza nebo vozík.
4. ★★★ **Tep z EKG:** když `komparator` přejde z 0 na 500, změř pomocí `millis()` čas od minulého
   úderu a spočítej tep: `60000 / interval`. Porovnej ho s tepem z prstu (lekce 15).
5. ★★★ **Obálka v hardwaru:** v režimu EMG přendej SV9 na 1–2. Do ESP32 i do komparátoru teď jde
   obálka, kterou spočítal obvod na desce. Nastav práh tak, aby LED D5 svítila jen při stahu,
   a podle `BioINT` zapínej vibrace – svalový spínač skoro bez programu.

## AI jako pomocník
U biosignálů platí dvojnásob: **programu musíš rozumět ty**. AI neví, jak máš nastavené propojky
ani jak jsou nalepené elektrody – a sebejistě ti napíše i nesmysl. Úkoly zkus nejdřív sám a od AI
chtěj vysvětlení, nápovědu nebo kontrolu. A ať ti AI napíše cokoli: elektrody připojuj **jen
k desce napájené z baterie** (notebook odpojený od nabíječky nebo powerbanka).

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč u EMG nestačí spočítat obyčejný průměr signálu a musím nejdřív vzít absolutní hodnotu
> (usměrnit)? Co je to obálka?“

Vysvětlení si ověř pokusem: v programu z kroku 2 dočasně vynech `abs()`, tedy
`sila = sila + ((mv - zaklad) - sila) * 0.02;`. Zatni pěst a sleduj v plotteru křivku `sila`.
Roste se stahem jako předtím? Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že netvrdí, že režim přepne program: EKG/EMG volí **propojky SV2** (vždy všechny tři), surový
  signál nebo obálku SV9 a vstup komparátoru SV10,
- že vzorkuje pravidelně přes `micros()` (500 Hz) bez `delay()` a filtry počítá s **každým** vzorkem,
- že filtr 50 Hz průměruje přesně jednu periodu sítě (20 ms): při 500 Hz je to 10 vzorků, při jiné
  vzorkovací frekvenci jiný počet,
- že čte komparátor správně: `digitalRead(BioINT) == LOW` = signál **nad** prahem, a práh nastavuje
  `dacWrite(BioTHRS, 0–255)`, ne v milivoltech.

**Najdi chybu.** Tenhle kód napsala AI na zadání „při každém stahu svalu ať deska jednou pípne“.
Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct proč – a co bys změnil. (Když ho
budeš zkoušet, platí stejná pravidla bezpečnosti: deska jen na baterii.)
```cpp
#include <Biotelemetrie.h>

const unsigned long PERIODA_US = 2000;    // 2 ms -> 500 vzorků za sekundu
const int PRAH_SILY = 150;                // [mV] od této síly je sval stažený
unsigned long posledniVzorek = 0;
float zaklad = 1650;                      // klidová hodnota [mV]
float sila = 0;                           // obálka EMG = síla stahu [mV]

void setup() {
  posledniVzorek = micros();
}

void loop() {
  if (micros() - posledniVzorek >= PERIODA_US) {
    posledniVzorek += PERIODA_US;
    int mv = analogReadMilliVolts(BioAmp);
    zaklad = zaklad + (mv - zaklad) * 0.002;
    sila = sila + (abs(mv - zaklad) - sila) * 0.02;

    if (sila > PRAH_SILY) {
      tone(PiezoBuzz, 880, 60);           // stah -> pípni
    }
  }
}
```
<details><summary>Řešení</summary>

Vzorkování i obálka jsou v pořádku – chyba je v pípání. Podmínka `sila > PRAH_SILY` platí po
**celou dobu** stahu, a protože se kontroluje s každým vzorkem, volá se `tone()` 500× za sekundu.
V jádře 3.x se tóny řadí do fronty: deska pípá nepřetržitě a ještě dlouho po povolení svalu. Když je
fronta plná, `tone()` navíc čeká – a pravidelné vzorkování se rozpadne. Pípnout se má jen na
**začátku** stahu, se stavem a hysterezí jako v kroku 3:
```cpp
bool stah = false;                        // nad setup()
...
    if (!stah && sila > PRAH_SILY) {      // stah právě začal
      stah = true;
      tone(PiezoBuzz, 880, 60);
    } else if (stah && sila < PRAH_SILY * 0.7) {
      stah = false;                       // konec až pod 70 % prahu
    }
```
AI chybu dělá, protože větu „když je sval stažený, pípni“ přeloží doslova na `if`. Rozdíl mezi
stavem (sval je stažený) a událostí (stah právě začal) si musíš hlídat ty.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (svalový vypínač), nech si od AI napsat její verzi. Co je
jinak? Která je čitelnější? A přepne AI vibrace jednou za stah – nebo vypínač „cvaká“ celou dobu,
co sval držíš?

## Co dál
← [Lekce 15 – Tep z prstu](../L15_Tep/README.md)

→ [Lekce 17 – WiFi a web](../L17_WiFi/README.md): deska se připojí k WiFi a naměřené hodnoty
ukáže na webové stránce v mobilu.
