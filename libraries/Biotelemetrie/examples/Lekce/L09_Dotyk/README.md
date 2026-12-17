# Lekce 09 – Dotykové tlačítko

> **Motivace:** Chytré hodinky měří tep jen tehdy, když je máš na ruce – samy poznají, že leží na
> kůži. Pulzní oxymetr začne měřit, až do něj vložíš prst. A dotykové ovládání mají i přístroje na
> operačních sálech: nemají škvíry, kam by zalezla nečistota, a dají se snadno dezinfikovat.
> Na desce Biotelemetrie je dotyková ploška přímo kolem PPG senzoru, takže deska pozná, že na
> senzoru leží prst. Dnes z ní uděláš spolehlivé tlačítko.

| | |
|---|---|
| **Naučíš se** | `touchRead()`, jak funguje kapacitní dotyk, kalibrace klidové hodnoty, relativní práh, hystereze |
| **Na desce použiješ** | dotykovou plošku `FinTouch` (měděná plocha kolem PPG senzoru vpravo dole), červenou LED `PPG_R`, 5 RGB LED, vibrační motorek |
| **Čas** | 40 minut |
| **Hotový program** | `L09_Dotyk.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L09_Dotyk*) |

## Jak to funguje
Ploška a tvůj prst tvoří **kondenzátor**: dvě vodivé plochy oddělené izolantem (lakem desky).
ESP32 plošku pořád dokola nabíjí a vybíjí a počítá, jak rychle to jde. Když přiložíš prst, kapacita
vzroste, nabíjení trvá déle a **číslo z `touchRead(FinTouch)` klesne**.
```cpp
touchSetCycles(0x4000, 0x0800);      // v setup(): měř déle -> jemnější hodnoty
int hodnota = touchRead(FinTouch);   // bez prstu asi 120, s prstem o 10–40 % méně
```
`0x4000` je číslo 16384 zapsané **šestnáctkově** (předpona `0x`) – tolik taktů trvá jedno měření.
Bez `touchSetCycles` měří jádro ESP32 3.x krátce, vrací jen hodnoty kolem 30 a rozdíl mezi prstem
a klidem je pak malý.

**Kalibrace.** Klidová hodnota (bez prstu) se liší deska od desky a mění se i s vlhkostí vzduchu.
Pevné číslo v programu by proto na jiné desce nefungovalo. Program si klidovou hodnotu změří sám
hned po startu a práh nastaví **relativně**: dotyk = pokles pod 88 % klidové hodnoty.

**Hystereze.** Hodnota z plošky trochu šumí. Kdyby byl práh jen jeden, při lehkém dotyku by se stav
rychle přepínal sem a tam a LED by blikala. Proto máme **dva prahy**: dotyk začne pod 88 % klidu,
ale skončí až nad 93 %. Mezi nimi se stav nemění. Stejně pracuje termostat: topit přestane
při 22 °C, ale znovu začne až pod 21 °C – jinak by cvakal každou chvíli.

## Krok za krokem

### Krok 1 – Co ploška měří
```cpp
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  touchSetCycles(0x4000, 0x0800);   // delší měření -> jemnější hodnoty
}

void loop() {
  Serial.println(touchRead(FinTouch));
  delay(200);
}
```
Otevři Serial Monitor (115200). Bez prstu vidíš čísla kolem 120. Polož prst na měděnou plochu kolem
PPG senzoru (vpravo dole) – číslo klesne. Zkus lehký dotyk, celý prst, dotyk přes papír nebo přes
rukáv. Pak řádek s `touchSetCycles` zakomentuj (`//` na začátek) a nahraj znovu: čísla budou kolem
30 a rozdíl mezi dotykem a klidem mnohem menší.

### Krok 2 – Pevný práh
```cpp
#include <Biotelemetrie.h>

void setup() {
  Serial.begin(115200);
  touchSetCycles(0x4000, 0x0800);
  pinMode(PPG_R, OUTPUT);
}

void loop() {
  int hodnota = touchRead(FinTouch);
  Serial.println(hodnota);
  if (hodnota < 105) {              // 105 = práh odečtený z kroku 1
    digitalWrite(PPG_R, HIGH);      // prst -> červená LED pod ním svítí
  } else {
    digitalWrite(PPG_R, LOW);
  }
  delay(50);
}
```
Když se dotkneš, rozsvítí se pod prstem červená LED – jako u pulzního oxymetru. Funguje to, ale
číslo `105` platí jen pro tvoji desku a dnešní počasí. A když se plošky dotýkáš jen lehce, LED
občas problikne.

### Krok 3 – Kalibrace: klidová hodnota a relativní práh
Klidovou hodnotu změříme v `setup()` jako průměr z 20 měření. **Při startu na plošku nesahej.**
```cpp
#include <Biotelemetrie.h>

float klid = 0;              // hodnota touchRead bez prstu (změří se při startu)

void setup() {
  Serial.begin(115200);
  pinMode(PPG_R, OUTPUT);
  touchSetCycles(0x4000, 0x0800);

  // Kalibrace: průměr z 20 měření bez prstu
  touchRead(FinTouch);              // první měření zahoď
  delay(50);
  float soucet = 0;
  for (int i = 0; i < 20; i++) {
    soucet = soucet + touchRead(FinTouch);
    delay(10);
  }
  klid = soucet / 20;
  Serial.print("Klidová hodnota: ");
  Serial.println(klid);
}

void loop() {
  int hodnota = touchRead(FinTouch);
  if (hodnota < klid * 0.88) {      // pokles pod 88 % klidu = dotyk
    digitalWrite(PPG_R, HIGH);
  } else {
    digitalWrite(PPG_R, LOW);
  }
}
```
Klidovou hodnotu uvidíš, když máš Serial Monitor otevřený a stiskneš na DevKitu tlačítko **EN**
(reset). `klid` je `float` (desetinné číslo, lekce 04), aby průměr nepřišel o desetinná místa.
Program teď funguje na každé desce bez úprav. Zkus ale desku zapnout **s prstem** na plošce – co se
stane a proč?

### Krok 4 – Hystereze
Přidej proměnnou, která si pamatuje, jestli prst leží na plošce, a `loop()` přepiš na dva prahy:
```cpp
bool dotyk = false;          // leží prst právě na plošce?

void loop() {
  int hodnota = touchRead(FinTouch);

  // Hystereze: dotyk začne pod 88 % klidové hodnoty, skončí až nad 93 %
  if (!dotyk && hodnota < klid * 0.88) {
    dotyk = true;                      // prst přišel
  } else if (dotyk && hodnota > klid * 0.93) {
    dotyk = false;                     // prst odešel
  }

  digitalWrite(PPG_R, dotyk);          // červená LED pod prstem svítí, dokud se dotýkáš
}
```
`digitalWrite(PPG_R, dotyk)` funguje, protože `true` je totéž co `HIGH` a `false` totéž co `LOW`.
LED teď svítí klidně, i když se plošky dotýkáš jen zlehka. Hodnota mezi 88 a 93 % stav nezmění.

### Krok 5 – Dotyk jako vypínač
Teď z plošky uděláme vypínač světla. Přepnout se má jen ve chvíli, kdy prst **přijde** – to je
přesně místo, kde nastavujeme `dotyk = true`. Je to hrana, stejně jako stisk tlačítka v lekci 03.
Nahoru přidej knihovnu NeoPixel, objekt `pixels` (lekce 06) a proměnné:
```cpp
bool svetlo = false;         // svítí RGB LED?
unsigned long casVypisu = 0; // kdy jsme naposledy psali do Serial Monitoru
```
Do `setup()` přidej `pinMode(Vibrator, OUTPUT);`, `pixels.begin();`, `pixels.setBrightness(40);`
a zhasnutí LED (`pixels.clear(); pixels.show();`). Větev „prst přišel“ v `loop()` rozšiř:
```cpp
  if (!dotyk && hodnota < klid * 0.88) {
    dotyk = true;                      // prst právě přišel -> přepni světlo
    svetlo = !svetlo;
    if (svetlo) {
      pixels.fill(pixels.Color(255, 160, 60));   // teplá bílá
    } else {
      pixels.clear();
    }
    pixels.show();
    digitalWrite(Vibrator, HIGH);      // ťuknutí jako potvrzení (lekce 08)
    delay(80);
    digitalWrite(Vibrator, LOW);
  } else if (dotyk && hodnota > klid * 0.93) {
    dotyk = false;                     // prst odešel
  }
```
A na konec `loop()` přidej výpis, ať vidíš, co se děje – ale jen 5× za sekundu, aby Serial
Monitor nezahltil:
```cpp
  if (millis() - casVypisu >= 200) {   // do Serial Monitoru 5× za sekundu
    casVypisu = millis();
    Serial.print("hodnota: ");
    Serial.print(hodnota);
    Serial.print("   práh: ");
    Serial.print(klid * 0.88, 1);
    Serial.print("   dotyk: ");
    Serial.println(dotyk);
  }
```
Každý dotyk rozsvítí nebo zhasne pět LED a deska ti krátce ťukne do prstu, že dotyk přijala.
Dokud prst držíš, svítí pod ním červená LED. Celý program je v `L09_Dotyk.ino`.

## Úkoly
1. ★ Změň barvu světla a délku ťuknutí. Jak krátké ťuknutí ještě ucítíš přímo pod prstem?
2. ★★ Změř, jak dlouho držíš prst na plošce: při dotyku si ulož `millis()` a při puštění vypiš
   rozdíl do Serial Monitoru.
3. ★★ Dotyk jako „hlasitost“: každý dotyk ať rozsvítí o jednu LED víc (0 → 1 → … → 5 → 0).
4. ★★★ Plovoucí klid: když se nikdo nedotýká, pomalu přizpůsobuj `klid` aktuální hodnotě
   (`klid = klid + (hodnota - klid) * 0.01;`). Proč to pomůže desce, která leží celý den na stole?
   (Stejně to dělá knihovna Biotelemetrie ve funkci `ppg.prst()`.)
5. ★★★ Pojistka proti náhodnému dotyku: světlo ať jde přepnout jen tehdy, když zároveň držíš `BTN1`
   – jako u infuzní pumpy, kde se důležitá volba musí potvrdit.

## AI jako pomocník
AI ti s kódem ráda pomůže, ale **jak program funguje, musíš pochopit ty**. Úkoly nejdřív zkus
sám. AI se hodí na vysvětlení, nápovědu a kontrolu – ne na hotová řešení. Nevěř jí naslepo:
plete se, a často velmi sebejistě.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Co je hystereze a proč dotykové tlačítko potřebuje dva prahy místo jednoho? Vysvětli to jednoduše.“

Vysvětlení si ověř pokusem: v programu z kroku 4 nastav oba prahy stejně (`0.93` přepiš na `0.88`)
a plošky se dotýkej jen zlehka, nebo k ní pomalu přibližuj prst. Problikává LED? Pak vrať `0.93`
a zkus totéž. Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód s dotykem, zkontroluj:
- že v `setup()` volá `touchSetCycles(0x4000, 0x0800)` – bez toho jsou hodnoty jen kolem 30,
- že práh počítá z klidové hodnoty změřené při startu – pevné číslo z příkladu na internetu
  (třeba `< 40`) na této desce nefunguje,
- že dotyk pozná podle **poklesu** hodnoty (`<`),
- že má dva prahy (hysterezi), jinak stav při lehkém dotyku problikává.

**Najdi chybu.** Tenhle kód napsala AI na zadání „Dokud se dotýkám plošky FinTouch, ať svítí
červená LED PPG_R. Použij kalibraci a hysterezi.“ Nahraje se, ale nedělá, co má. Než rozbalíš
řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>

float klid = 0;
bool dotyk = false;

void setup() {
  pinMode(PPG_R, OUTPUT);
  touchSetCycles(0x4000, 0x0800);
  touchRead(FinTouch);                  // první měření zahoď
  delay(50);
  float soucet = 0;
  for (int i = 0; i < 20; i++) {        // kalibrace bez prstu
    soucet = soucet + touchRead(FinTouch);
    delay(10);
  }
  klid = soucet / 20;
}

void loop() {
  int hodnota = touchRead(FinTouch);
  if (!dotyk && hodnota > klid * 1.12) {           // dotyk začne nad 112 % klidu
    dotyk = true;
  } else if (dotyk && hodnota < klid * 1.07) {     // skončí pod 107 %
    dotyk = false;
  }
  digitalWrite(PPG_R, dotyk);
}
```
<details><summary>Řešení</summary>

LED se nerozsvítí, ať se plošky dotýkáš jakkoli. Program čeká, že hodnota při dotyku **stoupne**
nad 112 % klidu. Na desce Biotelemetrie (čip ESP32) ale hodnota s prstem **klesá** – to už znáš
z kroku 1. Správně je:
```cpp
  if (!dotyk && hodnota < klid * 0.88) {           // dotyk začne pod 88 % klidu
    dotyk = true;
  } else if (dotyk && hodnota > klid * 0.93) {     // skončí nad 93 %
    dotyk = false;
  }
```
AI míchá příklady pro různé čipy: u novějších ESP32-S2 a ESP32-S3 hodnota při dotyku opravdu
roste. Zbytek programu je napsaný pěkně – kalibrace i dva prahy. Proto ověřuj každou podmínku,
i když kód vypadá profesionálně.
</details>

## Co dál
← [Lekce 08 – Vibrace](../L08_Haptika/README.md)

→ [Lekce 10 – Displej: text](../L10_Displej_text/README.md): rozsvítíme displej a naučíme ho psát česky.
