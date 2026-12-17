# Lekce 08 – Vibrace

> **Motivace:** Chytré hodinky ti ťuknou do zápěstí, když přijde zpráva – nebo když naměří
> nepravidelný tep. Inzulinová pumpa schovaná pod oblečením upozorní na problém vibrací a neslyšícím
> lidem vibrační budík nahrazuje zvonění. Vibrace je soukromá zpráva: ucítíš ji jen ty a nemusíš
> se při tom dívat. Dnes naučíš desku ťukat, měnit sílu vibrace a přehrávat vibrační vzory.

| | |
|---|---|
| **Naučíš se** | vibrační motorek, nejkratší cítitelný puls, síla vibrace přes PWM (`ledcAttach`, `ledcWrite`), vibrační vzor v poli, haptická odezva tlačítek |
| **Na desce použiješ** | vibrační motorek (`Vibrator`), tlačítka `BTN1` a `BTN2`, Serial Monitor |
| **Čas** | 45 minut |
| **Hotový program** | `L08_Haptika.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L08_Haptika*) |

## Jak to funguje
Na desce je malý motorek s **nevyváženým závažím** na hřídeli. Když se točí, závaží celou desku
rozkmitá. Pin `Vibrator` (GPIO2) by motorek sám neutáhl – jen spíná tranzistor, který motorku pustí
proud. Proto stačí `digitalWrite(Vibrator, HIGH)` a motorek běží.

**Setrvačnost.** Motorek se musí nejdřív roztočit. Puls kratší než asi 50 ms ho skoro nerozhýbe,
zhruba od **80 ms** už ho spolehlivě ucítíš. Proto „ťuknutí“ hodinek trvá desítky milisekund.

**PWM – síla vibrace.** Pin umí jen dvě napětí: 0 V a 3,3 V. Když ho ale tisíckrát za sekundu
zapneš a vypneš, motorek dostane jen část energie a točí se pomaleji. Tomu se říká **PWM**
(pulzně šířková modulace) a poměru „doba zapnutí : celá perioda“ **střída**. ESP32 umí PWM
vyrábět sám, na pozadí:
```cpp
ledcAttach(Vibrator, 20000, 8);   // PWM na pin: 20 000 period za sekundu, 8 bitů = střída 0–255
ledcWrite(Vibrator, 128);         // zhruba poloviční výkon
```
Frekvenci 20 kHz volíme, protože je nad hranicí lidského sluchu – motorek nepíská.
Po `ledcAttach` už pin ovládej jen přes `ledcWrite` (0 = stojí, 255 = naplno), ne `digitalWrite`.

**Vibrační vzor.** Vzor je jen řada časů: zapnuto, vypnuto, zapnuto, vypnuto… Takovou řadu uložíme
do pole (lekce 05) a přehráváme ji položku po položce – bez `delay()`, s hlídáním času jako
v lekci 07. Položky na sudých místech (0, 2, …) znamenají „vibruj“, na lichých „ticho“.

## Krok za krokem

### Krok 1 – Zavibruj
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(Vibrator, OUTPUT);
}

void loop() {
  digitalWrite(Vibrator, HIGH);   // motorek běží
  delay(300);
  digitalWrite(Vibrator, LOW);    // motorek stojí
  delay(1000);
}
```
Deska každou sekundu krátce zabzučí. Polož ji na stůl a pak do dlaně – kde vibraci cítíš líp?

### Krok 2 – Jak krátké ťuknutí ještě ucítíš?
Délky pulsů dáme do pole a projdeme je cyklem `for` (lekce 05):
```cpp
#include <Biotelemetrie.h>

int delky[] = {10, 20, 40, 80, 150};   // délky pulsů v ms

void setup() {
  Serial.begin(115200);
  pinMode(Vibrator, OUTPUT);
}

void loop() {
  for (int i = 0; i < 5; i++) {
    Serial.print("Puls ");
    Serial.print(delky[i]);
    Serial.println(" ms");
    digitalWrite(Vibrator, HIGH);
    delay(delky[i]);
    digitalWrite(Vibrator, LOW);
    delay(1500);                     // pauza, abys pulsy rozlišil
  }
}
```
Otevři Serial Monitor (115200) a drž desku v dlani. Pulsy 10 a 20 ms skoro necítíš, 40 ms slabě,
80 ms zřetelně. Zapiš si, od kolika milisekund cítíš puls ty – a zkus to i se sousedem.
Tady `delay()` nevadí: program nic jiného nedělá.

### Krok 3 – Síla vibrace přes PWM
```cpp
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  ledcAttach(Vibrator, 20000, 8);    // PWM: 20 kHz, síla 0–255
}

void loop() {
  for (int sila = 0; sila <= 250; sila = sila + 25) {   // síla po krocích 0, 25, 50 ... 250
    Serial.print("Síla: ");
    Serial.println(sila);
    ledcWrite(Vibrator, sila);
    delay(700);
  }
  ledcWrite(Vibrator, 0);            // a zase stop
  delay(2000);
}
```
Vibrace postupně sílí. Při malých hodnotách se motorek **vůbec nerozběhne** – nemá dost síly
překonat tření. Zapiš si nejmenší sílu, při které ho ucítíš; použiješ ji v kroku 5 jako „slabou“
vibraci.

### Krok 4 – Vibrační vzor „tep“ bez `delay()`
Srdce nebije rovnoměrně: ozve se dvojice „lub-dub“ a pak pauza. Takový vzor uložíme do pole:
```cpp
#include <Biotelemetrie.h>

int sila = 180;                 // síla, kterou se právě vibruje

unsigned long vzor[] = {100, 150, 100, 650};   // zap, vyp, zap, vyp [ms] -> dohromady 1 s = 60 tepů/min
const int delkaVzoru = sizeof(vzor) / sizeof(vzor[0]);   // počet položek vzoru (tady 4)
int krokVzoru = 0;              // kterou položku vzoru právě přehráváme
unsigned long casKroku = 0;     // kdy tahle položka začala

// Přehrává vzor: když aktuální položka skončila, přejde na další.
void prehravejVzor() {
  if (millis() - casKroku < vzor[krokVzoru]) {
    return;                         // aktuální položka ještě trvá
  }
  casKroku = millis();
  krokVzoru = krokVzoru + 1;        // další položka
  if (krokVzoru >= delkaVzoru) {
    krokVzoru = 0;                  // na konci vzoru začni znovu
  }
  if (krokVzoru % 2 == 0) {         // sudá položka (0, 2...) = vibruj
    ledcWrite(Vibrator, sila);
  } else {                          // lichá položka (1, 3...) = ticho
    ledcWrite(Vibrator, 0);
  }
}

void setup() {
  ledcAttach(Vibrator, 20000, 8);
}

void loop() {
  prehravejVzor();
}
```
Deska „tepe“ 60× za minutu. Pole je typu `unsigned long`, stejně jako `millis()` – časy se tak
porovnávají bez potíží. `sizeof(vzor)` je velikost celého pole v bajtech, `sizeof(vzor[0])`
velikost jedné položky; jejich podíl je **počet položek**, takže vzor můžeš prodloužit a nic
dalšího měnit nemusíš. `krokVzoru % 2 == 0` (zbytek po dělení dvěma je nula) znamená „krok je sudý“.

### Krok 5 – Haptická odezva tlačítek
Teď přidáme ovládání: `BTN1` tep zapne a vypne, `BTN2` přepne sílu a potvrdí to krátkým
**ťuknutím** – přesně tak, jak dotykový displej přístroje „cvakne“ pod prstem. Tlačítka čteme
funkcí `stiskBTN1()` z lekce 07. Nad `setup()` ji zkopíruj i s jejími proměnnými (`ZAKMITY`,
`minule1`, `zmena1`) a vedle ní udělej stejnou funkci `stiskBTN2()` s vlastními proměnnými
`minule2` a `zmena2`. Nahoru pak přidej:
```cpp
int sily[] = {110, 180, 255};   // slabá, střední, silná (0–255); první číslo si uprav podle kroku 3
int indexSily = 1;              // která síla je vybraná (začínáme střední)
bool tepZapnuty = false;        // přehrává se vzor?

// Krátké ťuknutí jako potvrzení (haptická odezva)
void tuknuti() {
  ledcWrite(Vibrator, sila);
  delay(80);                        // ~80 ms je nejkratší puls, který spolehlivě ucítíš
  ledcWrite(Vibrator, 0);
}
```
Krátké `delay(80)` tady nevadí – po stisku tlačítka se nic jiného nemusí dít hned. Do `setup()`
přidej `Serial.begin(115200);`, `pinMode` pro obě tlačítka a `sila = sily[indexSily];`.
`loop()` přepiš takto:
```cpp
void loop() {
  if (stiskBTN1()) {                // BTN1: tep zapnout / vypnout
    tepZapnuty = !tepZapnuty;
    if (tepZapnuty) {
      Serial.println("Tep zapnut");
      krokVzoru = 0;                // začni prvním „lub“
      casKroku = millis();
      ledcWrite(Vibrator, sila);
    } else {
      Serial.println("Tep vypnut");
      ledcWrite(Vibrator, 0);
    }
  }

  if (stiskBTN2()) {                // BTN2: další síla
    indexSily = indexSily + 1;
    if (indexSily > 2) {
      indexSily = 0;
    }
    sila = sily[indexSily];
    Serial.print("Síla: ");
    Serial.println(sila);
    if (!tepZapnuty) {
      tuknuti();                    // novou sílu hned ucítíš (při běžícím tepu ji ucítíš v něm)
    }
  }

  if (tepZapnuty) {
    prehravejVzor();
  }
}
```
Po startu je klid. `BTN1` spustí „tep“, další stisk ho zastaví. `BTN2` přepíná slabou, střední
a silnou vibraci a každou změnu ucítíš. Celý program je v `L08_Haptika.ino`.

> **Pozor na bzučák:** `tone()` (lekce 05) používá stejné PWM obvody jako `ledcAttach`. Kdybys
> v jednom programu chtěl vibraci přes PWM i zvuk, napiš na začátek `setup()` řádek
> `setToneChannel(2);` – bzučák si pak vezme jiný časovač a motorek nepřeladí.

## Úkoly
1. ★ Přepiš pole `vzor` na „SOS“ Morseovou abecedou (tečka 100 ms, čárka 300 ms, mezery 100 ms
   a dlouhá pauza na konci). Pole musí mít **sudý** počet položek (vždy dvojice zap + vyp).
2. ★★ Tep podle čísla: přidej proměnnou `tepMin` (třeba 90) a délku poslední pauzy ve vzoru spočítej
   tak, aby celý vzor trval `60000 / tepMin` ms. Nápověda: do položky pole jde zapisovat,
   `vzor[3] = ...;`.
3. ★★ Resuscitační metronom: při masáži srdce se stlačuje hrudník 100–120× za minutu.
   Udělej vzor s jedním ťuknutím, který tempo 110/min udává. Kolik milisekund trvá jedno kolo?
4. ★★★ Ke každému „lub“ přidej krátké pípnutí `tone(PiezoBuzz, 880, 50)`. Vyzkoušej nejdřív bez
   `setToneChannel(2)` a pak s ním – co se stane s vibrací?
5. ★★★ Vibrace ať sílí postupně: při každém „lub“ zvyš sílu o 15, a když dojde na 255, začni
   znovu od slabé – jako budík, který se pomalu přidává.

## AI jako pomocník
AI ti s programem pomůže – **pochopit ho ale musíš ty**. Úkoly nejdřív zkus sám a AI ber jako
pomocníka na vysvětlení, nápovědu a kontrolu, ne jako zdroj hotových řešení. Nevěř jí naslepo:
plete se, i když zní jistě – a vibraci sama necítí, tu musíš vyzkoušet ty.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Jak může PWM zeslabit vibrační motorek, když pin umí jen 0 V a 3,3 V? Co je střída a proč se pro motorek volí frekvence 20 kHz?“

Vysvětlení si ověř pokusem: v programu z kroku 3 změň v `ledcAttach` frekvenci `20000` na `500`
a poslouchej. Co slyšíš? Pak vrať `20000` – zmizí to? Sedí to s tím, co AI tvrdila o frekvenci?

**Kontroluj, co AI napíše.** Když ti AI napíše program s vibracemi, zkontroluj:
- že PWM nastavuje `ledcAttach(pin, frekvence, rozlišení)` a `ledcWrite(pin, střída)` – staré
  `ledcSetup` a `ledcAttachPin` v jádře ESP32 3.x nejsou a program nepůjde přeložit,
- že pulsy, které máš ucítit, trvají aspoň ~80 ms,
- že po `ledcAttach` už motorek neovládá přes `digitalWrite`,
- že program s vibrací přes PWM a zároveň se zvukem `tone()` volá na začátku `setup()`
  `setToneChannel(2);`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Po stisku BTN1 ať deska dvakrát krátce ťukne
jako potvrzení“. Nahraje se, ale nedělá, co má – chyby jsou v něm dvě. Než rozbalíš řešení, zkus
je najít a říct, co bys změnil.
```cpp
#include <Biotelemetrie.h>

void setup() {
  pinMode(BTN1, INPUT);
  ledcAttach(Vibrator, 20000, 8);     // PWM na motorek, síla 0–255
}

void loop() {
  if (digitalRead(BTN1) == LOW) {     // stisk -> dvě krátká ťuknutí
    for (int i = 0; i < 2; i++) {
      ledcWrite(Vibrator, 180);
      delay(30);
      ledcWrite(Vibrator, 0);
      delay(30);
    }
  }
}
```
<details><summary>Řešení</summary>

**Ťuknutí skoro necítíš.** Puls 30 ms je moc krátký: motorek se za tu dobu ani pořádně neroztočí
(krok 2). Pulsy prodluž aspoň na 80 ms, třeba `delay(100)` vibrace a `delay(150)` pauza.

**Dokud tlačítko držíš, ťuká pořád dokola.** Podmínka `digitalRead(BTN1) == LOW` platí po celou
dobu držení, takže se dvojité ťuknutí opakuje. Má proběhnout jednou **za stisk** – reaguj na hranu
funkcí `stiskBTN1()` z lekce 07 (zkopíruj ji i s jejími proměnnými):
```cpp
  if (stiskBTN1()) {                  // jen v okamžiku stisku
```
AI délku pulsu jen odhaduje – nemůže si vyzkoušet, co ucítíš. A rozdíl mezi „je stisknuto“
a „právě se stisklo“ přehlíží často.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (resuscitační metronom), nech si od AI napsat její verzi
a porovnej je. Čím se liší? Která se ti čte líp? Ťuká ta od AI opravdu 110× za minutu?

## Co dál
← [Lekce 07 – Světelné efekty](../L07_Efekty/README.md)

→ [Lekce 09 – Dotykové tlačítko](../L09_Dotyk/README.md): z měděné plošky kolem senzoru uděláme tlačítko, které pozná prst.
