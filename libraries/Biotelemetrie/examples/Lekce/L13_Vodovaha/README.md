# Lekce 13 – Vodováha

> **Motivace:** Fyzioterapeut po úrazu kolena měří, o kolik stupňů pacient ohne nohu – dnes často
> elektronickým goniometrem s akcelerometrem. Nemocniční lůžka a senzory na hrudníku hlídají, jestli
> ležící pacient mění polohu (prevence proleženin), a Holter zapisuje, kdy jsi ležel a kdy chodil.
> Všechno to stojí na jednom triku: z gravitace spočítat **náklon**. Dnes si z něj postavíš vodováhu.

| | |
|---|---|
| **Naučíš se** | náklon ve stupních (`naklonX`, `naklonY`, funkce `atan2`), převod náklonu na pozici na displeji, filtr v čipu MPU6050, `abs()`, hysterezi u vodorovné polohy |
| **Na desce použiješ** | akcelerometr MPU6050, displej, 5 RGB LED `WS2812`, vibrační motorek `Vibrator` |
| **Čas** | 45 minut |
| **Hotový program** | `L13_Vodovaha.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L13_Vodovaha*) |

## Jak to funguje
V minulé lekci jsi viděl, že deska v klidu měří zrychlení 1 g směrem nahoru. Když desku nakloníš,
tahle „šipka gravitace“ se rozloží do dvou os. Čím víc je deska nakloněná doprava, tím víc gravitace
připadne na osu X a tím méně na osu Z.

Úhel spočítá funkce **`atan2(protilehlá, přilehlá)`** – z odvěsen pravoúhlého trojúhelníku vrátí úhel
(v radiánech, takže se násobí `RAD_TO_DEG`). Knihovna desky to dělá za tebe:
- `naklonX(x, y, z)` – náklon doleva/doprava ve stupních, **> 0 = pravý okraj je níž**,
- `naklonY(x, y, z)` – náklon dopředu/dozadu, **> 0 = spodní okraj je níž** (horní nahoru).

Obě funkce potřebují zrychlení **v osách desky**, tedy po `osyDesky()`.

Náklon z akcelerometru platí, jen když deska stojí nebo se hýbe pomalu. Když s ní zatřeseš, přidá se
k gravitaci zrychlení pohybu a úhel „poskočí“. Drobné chvění utlumí **filtr přímo v čipu MPU6050**:
`mpu.setFilterBandwidth(MPU6050_BAND_10_HZ)` propustí jen změny pomalejší než asi 10× za sekundu.

**Kulička na displeji** se kutálí na nižší stranu, jako opravdová kulička na nakloněném tácu.
Střed displeje je bod (64, 32). Pozici spočítáme jako *střed + náklon × měřítko*: při měřítku 2 se
kulička posune o 2 body na každý stupeň.

## Krok za krokem

### Krok 1 – Náklon ve stupních
Začni programem z lekce 12 (MPU6050 a `osyDesky`) a v `loop()` vypiš náklon:
```cpp
  float nx = naklonX(x, y, z);      // > 0 = pravý okraj je níž
  float ny = naklonY(x, y, z);      // > 0 = spodní okraj je níž
  Serial.print("naklonX: ");
  Serial.print(nx, 1);
  Serial.print("  naklonY: ");
  Serial.println(ny, 1);
  delay(200);
```
Polož desku na stůl a pak sklop pravý okraj dolů – `naklonX` roste. Zvedni horní okraj (u displeje) –
roste `naklonY`. Na stole nemusíš vidět přesně 0°: zespodu jsou součástky a modul nemusí sedět
úplně rovně.

### Krok 2 – Kulička na displeji
Přidej displej (lekce 10 a 11) a místo výpisu kresli kuličku:
```cpp
const float MERITKO = 2.0;          // bodů displeje na 1° (nad setup)
...
  int kx = constrain(64 + nx * MERITKO, 5, 122);   // pravý okraj níž -> kulička doprava
  int ky = constrain(32 + ny * MERITKO, 5, 58);    // spodní okraj níž -> kulička dolů

  u8g2.clearBuffer();
  u8g2.drawCircle(64, 32, 8);       // terčík uprostřed
  u8g2.drawDisc(kx, ky, 5);         // kulička o poloměru 5
  u8g2.sendBuffer();
```
`constrain` drží kuličku na displeji: i při velkém náklonu zůstane u okraje a nevypadne.
Nakláněj desku – kulička se kutálí na nižší stranu. Když je deska rovně, leží v terčíku.

### Krok 3 – Uklidni kuličku
Kulička se nejspíš trochu chvěje. V `setup()` za `mpu.begin()` zapni filtr v čipu:
```cpp
  mpu.setFilterBandwidth(MPU6050_BAND_10_HZ);   // propustí jen pomalé změny
```
Kulička se uklidní, ale na rychlé naklonění reaguje pořád dost svižně. Zkus i `MPU6050_BAND_5_HZ`
a `MPU6050_BAND_260_HZ` (bez filtru) a porovnej. K displeji přidej i čísla náklonu:
```cpp
  u8g2.setCursor(0, 10);
  u8g2.print("X ");
  u8g2.print(nx, 1);
  u8g2.print("°");
```

### Krok 4 – LED ukazují náklon
Na nižší straně ať svítí jedna LED (0 = vlevo, 4 = vpravo):
```cpp
void ukazLed(float nx) {
  pixels.clear();
  int i = constrain(2 + (int)(nx / 8), 0, 4);   // každých 8° o jednu LED dál od středu
  pixels.setPixelColor(i, pixels.Color(255, 80, 0));
  pixels.show();
}
```
`(int)` z desetinného čísla uřízne desetinnou část: `(int)(12.0 / 8)` je 1, takže při náklonu 12°
doprava svítí LED číslo 3. Funkci volej z `loop()`: `ukazLed(nx);`.

### Krok 5 – Zavibruj, když je deska vodorovně
Deska je vodorovně, když jsou oba náklony malé. Funkce `abs()` vrátí absolutní hodnotu, takže nezáleží
na tom, na kterou stranu je deska nakloněná. Vibrovat chceme jen **jednou**, ve chvíli, kdy deska
do vodorovné polohy přijde. Proto si pamatujeme stav `vodorovne` a používáme **hysterezi** (lekce 9):
dovnitř pod 1,5°, ven až nad 3°.
```cpp
  if (!vodorovne && abs(nx) < ROVNE && abs(ny) < ROVNE) {
    vodorovne = true;
    digitalWrite(Vibrator, HIGH);   // krátce zavibruj
    zacatekVibrace = millis();
  } else if (vodorovne && (abs(nx) > 2 * ROVNE || abs(ny) > 2 * ROVNE)) {
    vodorovne = false;
  }
  if (millis() - zacatekVibrace > 150) {
    digitalWrite(Vibrator, LOW);    // po 150 ms vibrace vypni
  }
```
Vibrace se vypne pomocí `millis()`, ne `delay()` – kulička se mezitím kutálí dál. Ve vodorovné poloze
navíc svítí všech 5 LED zeleně a na displeji je nápis „Vodorovně“. Celý program je v `L13_Vodovaha.ino`.

## Úkoly
1. ★ Změň `MERITKO` na 4. Co se stane s citlivostí vodováhy? A co při velkém náklonu?
2. ★★ **Bublinka místo kuličky:** opravdová vodováha má bublinku, která jde na **vyšší** stranu.
   Uprav výpočet `kx` a `ky`, aby se kreslila bublinka (třeba `drawCircle` místo `drawDisc`).
3. ★★ **Parkovací senzor:** čím blíž je deska vodorovné poloze, tím rychleji ať bzučák pípá
   (interval pípání spočítej z `abs(nx)` funkcí `map`).
4. ★★★ **Nulování:** stiskem `BTN1` si ulož aktuální náklon jako nový nulový bod (`nulaX = nx; nulaY = ny;`)
   a dál zobrazuj `nx - nulaX`. Vodováha pak funguje i na šikmém stole. Tak se kalibrují i lékařské
   goniometry.

## AI jako pomocník
Náklon je kus matematiky (úhly, `atan2`) a AI ji umí pěkně vysvětlit. Úkoly ale zkus nejdřív sám
a od AI chtěj vysvětlení, nápovědu nebo kontrolu – ne hotové řešení. **Programu musíš rozumět ty.**
A ověřuj na desce: AI často splete směr nebo osu, a sama to nepozná.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč náklon spočítaný z akcelerometru platí, jen když deska stojí nebo se hýbe pomalu? A co přesně
> dělá filtr `MPU6050_BAND_10_HZ`?“

Vysvětlení si ověř pokusem: polož desku s hotovým programem na stůl a rychle s ní posouvej sem
a tam do stran – nenakláněj ji. Zůstane kulička v terčíku? Pak v `setup()` změň filtr na
`MPU6050_BAND_260_HZ` a zkus to znovu. Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že `naklonX` a `naklonY` dostávají hodnoty **po** `osyDesky()` – a když AI počítá úhel sama
  přes `atan2`, že i tam použije osy desky,
- že výsledek `atan2` převádí z radiánů na stupně (`* RAD_TO_DEG`),
- že směry sedí: `naklonX > 0` = pravý okraj níž, `naklonY > 0` = spodní okraj níž – a na displeji
  y roste dolů,
- že vibruje nebo pípá jen **jednou**, když deska do vodorovné polohy přijde (stav a hystereze),
  ne v každém průchodu `loop()`.

**Najdi chybu.** Tenhle kód napsala AI na zadání „goniometr: ukaž velkým písmem, o kolik stupňů je
deska nakloněná dopředu nebo dozadu“. Nahraje se, ale nedělá, co má. Než rozbalíš řešení, zkus říct
proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <Adafruit_MPU6050.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_MPU6050 mpu;

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();
  mpu.begin();
  mpu.setFilterBandwidth(MPU6050_BAND_10_HZ);
}

void loop() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x;
  float y = a.acceleration.y;
  float z = a.acceleration.z;
  float uhel = atan2(y, z);               // náklon dopředu/dozadu

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_helvB18_te);
  u8g2.setCursor(10, 40);
  u8g2.print(uhel, 1);
  u8g2.print("°");
  u8g2.sendBuffer();
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. Úhel se počítá z os **modulu**, chybí `osyDesky()`. Modul stojí v konektoru kolmo k desce a je
   otočený, takže `atan2(y, z)` z jeho os měří úplně jiný úhel, než chceš.
2. `atan2` vrací úhel v **radiánech** (nejvýš asi 3,14), ne ve stupních.

Obojí vyřeší knihovna desky:
```cpp
  osyDesky(x, y, z);                      // osy modulu -> osy desky
  float uhel = naklonY(x, y, z);          // [°], > 0 = spodní okraj níž
```
AI chybu dělá, protože běžný modul MPU6050 leží naplocho a vzorec `atan2(y, z)` pro něj zhruba
funguje. Že je na téhle desce modul otočený, ví jen z popisu desky – a i tak na to občas zapomene.
</details>

**Porovnej.** Až sám vyřešíš úkol 3 (parkovací senzor), nech si od AI napsat její verzi. Co je
jinak? Která je čitelnější? A nepoužila AI na pípání `delay()` – kutálí se kulička pořád plynule?

## Co dál
← [Lekce 12 – Akcelerometr](../L12_Akcelerometr/README.md)

→ [Lekce 14 – Sériový plotter](../L14_Plotter/README.md): signál uvidíme jako křivku v počítači,
naučíme se měřit pravidelně a vyhlazovat šum.
